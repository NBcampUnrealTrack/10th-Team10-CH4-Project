#include "TowerProjectile.h"

#include "Enemy/Enemy.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "PaperSprite.h"
#include "PaperSpriteComponent.h"

ATowerProjectile::ATowerProjectile()
{
    PrimaryActorTick.bCanEverTick = true;
    InitialLifeSpan = 10.0f;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    Sprite = CreateDefaultSubobject<UPaperSpriteComponent>(TEXT("Sprite"));
    Sprite->SetupAttachment(SceneRoot);
    Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ATowerProjectile::BeginPlay()
{
    ApplyAttackSprite(*Sprite, AttackSpriteVariant, AttackVisualTier, bUseSandArc);
    OriginalSpritePosition = Sprite->GetRelativeLocation();

    if (AEnemy* TargetEnemy = Target.Get())
    {
        const FVector Direction = TargetEnemy->GetActorLocation() - GetActorLocation();
        InitialTargetDistance = Direction.Size();
        FaceDirection(Direction);
    }

    Super::BeginPlay();
}

void ATowerProjectile::FaceDirection(const FVector& Direction)
{
    if (!Direction.IsNearlyZero())
    {
        SetActorRotation(Direction.Rotation());
    }
}

void ATowerProjectile::InitializeProjectile(AEnemy* InTarget, float InDamage,
    AController* InDamageInstigator)
{
    Target = InTarget;
    Damage = FMath::IsFinite(InDamage) ? FMath::Max(0.0f, InDamage) : 0.0f;
    DamageInstigator = InDamageInstigator;
}

void ATowerProjectile::ApplyAttackSprite(UPaperSpriteComponent& Destination, UPaperSprite* Variant,
    int32 VisualTier, bool bSandArc) const
{
    UPaperSprite* Original = Sprite->GetSprite();
    constexpr float SizeByTier[] = {2.0f, 2.6f, 3.3f, 4.1f};
    const int32 Tier = FMath::Clamp<int32>(VisualTier, 1, UE_ARRAY_COUNT(SizeByTier)) - 1;
    const float Size = SizeByTier[Tier] * 0.7f;
    const FVector TierScale = bSandArc ? FVector(Size * (1.0f + 0.08f * Tier), Size, Size) : FVector(Size);
    FVector Scale = Sprite->GetRelativeScale3D() * TierScale;

    if (Variant)
    {
        const double OriginalSize = Original ? Original->GetRenderBounds().BoxExtent.GetMax() : 12.0;
        const double VariantSize = Variant->GetRenderBounds().BoxExtent.GetMax();
        if (OriginalSize > UE_SMALL_NUMBER && VariantSize > UE_SMALL_NUMBER)
        {
            Scale *= OriginalSize / VariantSize;
        }
        Destination.SetSprite(Variant);
        Destination.SetMaterial(0, Variant->GetDefaultMaterial());
        Destination.SetSpriteColor(FLinearColor::White);
        Destination.SetRelativeRotation(FRotator::ZeroRotator);
    }
    else
    {
        Destination.SetSprite(Original);
        Destination.SetMaterial(0, Sprite->GetMaterial(0));
        Destination.SetSpriteColor(Sprite->GetSpriteColor());
        Destination.SetRelativeRotation(Sprite->GetRelativeRotation().Quaternion() * SpriteRotationOffset.Quaternion());
    }
    Destination.SetRelativeScale3D(Scale);
}

void ATowerProjectile::ConfigureAttackVisuals(float SpeedScale, int32 VisualTier, bool bSandArc, UPaperSprite* Variant)
{
    SpeedMultiplier = SpeedScale;
    AttackVisualTier = VisualTier;
    bUseSandArc = bSandArc;
    AttackSpriteVariant = Variant;
}

void ATowerProjectile::InitializeSlow(float InRatio, float InDuration, float InChance)
{
    SlowRatio = FMath::IsFinite(InRatio) ? FMath::Clamp(InRatio, 0.0f, 1.0f) : 0.0f;
    SlowDuration = FMath::IsFinite(InDuration) ? FMath::Max(0.0f, InDuration) : 0.0f;
    SlowChance = FMath::IsFinite(InChance) ? FMath::Clamp(InChance, 0.0f, 1.0f) : 0.0f;
}

void ATowerProjectile::InitializeBurn(float InDamagePerSecond, float InDuration, float InChance)
{
    BurnDamagePerSecond = FMath::IsFinite(InDamagePerSecond) ? FMath::Max(0.0f, InDamagePerSecond) : 0.0f;
    BurnDuration = FMath::IsFinite(InDuration) ? FMath::Max(0.0f, InDuration) : 0.0f;
    BurnChance = FMath::IsFinite(InChance) ? FMath::Clamp(InChance, 0.0f, 1.0f) : 0.0f;
}

void ATowerProjectile::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (bHasHit || IsActorBeingDestroyed())
    {
        return;
    }

    AEnemy* TargetEnemy = Target.Get();
    if (!IsValid(TargetEnemy) || !TargetEnemy->IsAlive() ||
        !FMath::IsFinite(MoveSpeed) || MoveSpeed <= 0.0f)
    {
        Destroy();
        return;
    }

    const FVector CurrentLocation = GetActorLocation();
    const FVector TargetLocation = TargetEnemy->GetActorLocation();
    const FVector ToTarget = TargetLocation - CurrentLocation;
    const float DistanceToTarget = ToTarget.Size();
    const float StepDistance = MoveSpeed * SpeedMultiplier * FMath::Max(0.0f, DeltaTime);

    // Update even on the impact frame, before moving onto the target.
    FaceDirection(ToTarget);

    // No sweep: this projectile ignores obstacles and only hits its target.
    if (DistanceToTarget <= StepDistance || DistanceToTarget <= KINDA_SMALL_NUMBER)
    {
        SetActorLocation(TargetLocation);
        HitTarget();
        return;
    }

    SetActorLocation(CurrentLocation + ToTarget / DistanceToTarget * StepDistance);
    if (bUseSandArc && InitialTargetDistance > KINDA_SMALL_NUMBER)
    {
        const float Progress = FMath::Clamp(1.0f - (DistanceToTarget - StepDistance) / InitialTargetDistance, 0.0f, 1.0f);
        const double ArcHeight = FMath::Sin(PI * Progress) * (50.0 + 15.0 * AttackVisualTier);
        Sprite->SetRelativeLocation(OriginalSpritePosition +
            GetActorTransform().InverseTransformVectorNoScale(FVector(0.0, 0.0, ArcHeight)));
    }
}

void ATowerProjectile::HitTarget()
{
    if (bHasHit)
    {
        return;
    }

    bHasHit = true;
    SetActorTickEnabled(false);

    AEnemy* TargetEnemy = Target.Get();
    if (IsValid(TargetEnemy) && TargetEnemy->IsAlive())
    {
        UGameplayStatics::ApplyDamage(TargetEnemy, Damage,
            DamageInstigator.Get(), this, UDamageType::StaticClass());

        if (IsValid(TargetEnemy) && TargetEnemy->IsAlive() &&
            SlowRatio > 0.0f && SlowDuration > 0.0f && SlowChance > 0.0f &&
            (SlowChance >= 1.0f || FMath::FRand() < SlowChance))
        {
            TargetEnemy->ApplySlow(SlowRatio, SlowDuration);
        }
        if (IsValid(TargetEnemy) && TargetEnemy->IsAlive() &&
            BurnDamagePerSecond > 0.0f && BurnDuration > 0.0f && BurnChance > 0.0f &&
            (BurnChance >= 1.0f || FMath::FRand() < BurnChance))
        {
            TargetEnemy->ApplyBurn(BurnDamagePerSecond, BurnDuration,
                DamageInstigator.Get(), GetOwner());
        }
    }

    Destroy();
}
