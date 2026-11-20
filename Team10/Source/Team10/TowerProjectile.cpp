#include "TowerProjectile.h"

#include "Enemy/Enemy.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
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
    Sprite->SetRelativeScale3D(Sprite->GetRelativeScale3D() * 2.0);
    // Preserve the sprite plane/orientation configured in the Blueprint.
    Sprite->SetRelativeRotation(
        Sprite->GetRelativeRotation().Quaternion() * SpriteRotationOffset.Quaternion());

    if (AEnemy* TargetEnemy = Target.Get())
    {
        FaceDirection(TargetEnemy->GetActorLocation() - GetActorLocation());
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
    const float StepDistance = MoveSpeed * FMath::Max(0.0f, DeltaTime);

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
