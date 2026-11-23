#include "TowerProjectile.h"

#include "Enemy/Enemy.h"
#include "Enemy/EnemyPath.h"
#include "Components/LineBatchComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "PaperSprite.h"
#include "PaperSpriteComponent.h"

namespace
{
    constexpr float SplashRadius = 240.0f;
    constexpr float SplashHeightTolerance = 160.0f;
    constexpr float ChainJumpDistance = 400.0f;
    constexpr float ChainStunSeconds = 0.25f;
    constexpr float ChainHopSeconds = 0.12f;
    constexpr int32 MaxChainTargets = 4;
}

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

    if (bHasHit && !ChainTargets.IsEmpty() && !IsActorBeingDestroyed())
    {
        TickLightningChain(DeltaTime);
        return;
    }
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
    AEnemy* TargetEnemy = Target.Get();
    if (IsValid(TargetEnemy) && TargetEnemy->IsAlive())
    {
        if (Impact == ETowerImpact::Area)
        {
            const FVector Center = TargetEnemy->GetActorLocation();
            TArray<TWeakObjectPtr<AEnemy>, TInlineAllocator<12>> Nearby;
            for (TActorIterator<AEnemy> It(GetWorld()); It; ++It)
            {
                const FVector Offset = It->GetActorLocation() - Center;
                if (*It != TargetEnemy && It->IsAlive() && FMath::Abs(Offset.Z) <= SplashHeightTolerance &&
                    Offset.SizeSquared2D() <= FMath::Square(SplashRadius))
                {
                    Nearby.Add(*It);
                }
            }
            ShowAreaImpact(TargetEnemy->GetFootLocation());
            ApplyImpact(*TargetEnemy);
            // Snapshot the victims before any lethal hit spawns new enemies.
            for (const TWeakObjectPtr<AEnemy>& Victim : Nearby)
            {
                if (AEnemy* Enemy = Victim.Get(); Enemy && Enemy->IsAlive())
                {
                    ApplyImpact(*Enemy);
                }
            }
        }
        else
        {
            if (Impact == ETowerImpact::LightningChain)
            {
                PrepareLightningChain(*TargetEnemy);
            }
            ApplyImpact(*TargetEnemy);
        }
    }

    if (ChainTargets.IsEmpty())
    {
        Destroy();
    }
}

void ATowerProjectile::ApplyImpact(AEnemy& Enemy)
{
    UGameplayStatics::ApplyDamage(&Enemy, Damage, DamageInstigator.Get(), this, UDamageType::StaticClass());
    if (!IsValid(&Enemy) || !Enemy.IsAlive())
    {
        return;
    }
    if (SlowRatio > 0.0f && SlowDuration > 0.0f && SlowChance > 0.0f &&
        (SlowChance >= 1.0f || FMath::FRand() < SlowChance))
    {
        Enemy.ApplySlow(SlowRatio, SlowDuration);
    }
    if (BurnDamagePerSecond > 0.0f && BurnDuration > 0.0f && BurnChance > 0.0f &&
        (BurnChance >= 1.0f || FMath::FRand() < BurnChance))
    {
        Enemy.ApplyBurn(BurnDamagePerSecond, BurnDuration, DamageInstigator.Get(), GetOwner());
    }
}

void ATowerProjectile::PrepareLightningChain(const AEnemy& PrimaryTarget)
{
    const AEnemyPath* Path = PrimaryTarget.GetPath();
    if (!IsValid(Path))
    {
        return;
    }

    TArray<AEnemy*, TInlineAllocator<16>> Followers;
    float PreviousDistance = PrimaryTarget.GetPathDistance();
    for (TActorIterator<AEnemy> It(GetWorld()); It; ++It)
    {
        if (It->IsAlive() && It->GetPath() == Path && It->GetPathDistance() < PreviousDistance)
        {
            Followers.Add(*It);
        }
    }
    Followers.Sort([](const AEnemy& A, const AEnemy& B) { return A.GetPathDistance() > B.GetPathDistance(); });

    for (int32 Index = 0; Index < FMath::Min(MaxChainTargets, Followers.Num()); ++Index)
    {
        AEnemy& Enemy = *Followers[Index];
        if (PreviousDistance - Enemy.GetPathDistance() > ChainJumpDistance)
        {
            break;
        }
        ChainTargets.Add(&Enemy);
        PreviousDistance = Enemy.GetPathDistance();
    }
    ChainHopStart = PrimaryTarget.GetFootLocation() + FVector(0, 0, 24);
    if (!ChainTargets.IsEmpty())
    {
        SetActorLocation(ChainHopStart);
    }
}

void ATowerProjectile::TickLightningChain(float DeltaTime)
{
    while (ChainTargets.IsValidIndex(ChainTargetIndex))
    {
        AEnemy* Enemy = ChainTargets[ChainTargetIndex].Get();
        if (!Enemy || !Enemy->IsAlive())
        {
            ChainHopStart = GetActorLocation();
            ChainHopElapsed = 0.0f;
            ++ChainTargetIndex;
            continue;
        }

        ChainHopElapsed += DeltaTime;
        const float Progress = FMath::Clamp(ChainHopElapsed / ChainHopSeconds, 0.0f, 1.0f);
        const FVector Destination = Enemy->GetFootLocation() + FVector(0, 0, 24);
        const FVector Lateral = FVector::CrossProduct(FVector::UpVector, Destination - ChainHopStart).GetSafeNormal();
        constexpr float ZigZag[] = {0.0f, 1.0f, -1.0f, 1.0f, 0.0f};
        const float Segment = Progress * (UE_ARRAY_COUNT(ZigZag) - 1);
        const int32 Index = FMath::Min(FMath::FloorToInt(Segment), static_cast<int32>(UE_ARRAY_COUNT(ZigZag)) - 2);
        const float Offset = 34.0f * FMath::Lerp(ZigZag[Index], ZigZag[Index + 1], Segment - Index);
        const FVector Previous = GetActorLocation();
        FVector Next = FMath::Lerp(ChainHopStart, Destination, Progress) + Lateral * Offset;
        if (Progress < 1.0f)
        {
            const FCollisionQueryParams GroundQuery(SCENE_QUERY_STAT(TowerLightningGround), true, this);
            FHitResult Ground;
            if (GetWorld()->LineTraceSingleByObjectType(Ground, Next + FVector(0, 0, 110), Next - FVector(0, 0, 150),
                FCollisionObjectQueryParams(ECC_WorldStatic), GroundQuery))
            {
                Next.Z = Ground.ImpactPoint.Z + 24.0;
            }
        }
        FaceDirection(Next - Previous);
        SetActorLocation(Next);
        if (ULineBatchComponent* Lines = GetWorld()->GetLineBatcher(UWorld::ELineBatcherType::WorldPersistent))
        {
            Lines->DrawLine(Previous, Next, FLinearColor(0.75f, 0.85f, 1.0f), SDPG_World, 5.0f, 0.18f);
        }

        if (Progress < 1.0f)
        {
            return;
        }
        Enemy->ApplySlow(1.0f, ChainStunSeconds);
        ++ChainTargetIndex;
        ChainHopStart = Next;
        ChainHopElapsed = 0.0f;
        if (ChainTargets.IsValidIndex(ChainTargetIndex))
        {
            return;
        }
    }
    Destroy();
}

void ATowerProjectile::ShowAreaImpact(const FVector& Center) const
{
    UWorld* World = GetWorld();
    ULineBatchComponent* Lines = World->GetLineBatcher(UWorld::ELineBatcherType::WorldPersistent);
    if (!Lines || World->GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    constexpr int32 SegmentCount = 32;
    constexpr float IndicatorLifetime = 0.35f;
    TArray<FVector> Points;
    Points.Reserve(SegmentCount + 1);
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(TowerImpactGround), true, this);
    const auto PlaceAboveGround = [World, &Params](FVector Point)
    {
        FHitResult Ground;
        if (World->LineTraceSingleByObjectType(Ground, Point + FVector(0, 0, 120), Point - FVector(0, 0, 180),
            FCollisionObjectQueryParams(ECC_WorldStatic), Params))
        {
            Point.Z = Ground.ImpactPoint.Z;
        }
        Point.Z += 5.0;
        return Point;
    };
    Points.Add(PlaceAboveGround(Center));
    for (int32 Index = 0; Index < SegmentCount; ++Index)
    {
        const float Angle = 2.0f * PI * Index / SegmentCount;
        Points.Add(PlaceAboveGround(Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * SplashRadius));
    }
    TArray<int32> Triangles;
    Triangles.Reserve(SegmentCount * 3);
    TArray<FBatchedLine, TInlineAllocator<SegmentCount>> Ring;
    for (int32 Index = 0; Index < SegmentCount; ++Index)
    {
        const int32 Current = Index + 1;
        const int32 Next = (Index + 1) % SegmentCount + 1;
        Triangles.Add(0);
        Triangles.Add(Next);
        Triangles.Add(Current);
        Ring.Emplace(Points[Current], Points[Next], FLinearColor::Red, IndicatorLifetime, 5.0f, SDPG_World);
    }
    Lines->DrawMesh(Points, Triangles, FColor(255, 0, 0, 58), SDPG_World, IndicatorLifetime);
    Lines->DrawLines(Ring);
}
