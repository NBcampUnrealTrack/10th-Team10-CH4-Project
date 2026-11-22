#include "TowerBase.h"
#include "Augment/T10AugmentSubsystem.h"
#include "Camera/CameraComponent.h"
#include "GameState/T10GameStateBase.h"
#include "Feedback/T10TowerFeedbackSubsystem.h"

#include "Enemy/Enemy.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/WidgetComponent.h"
#include "PaperSpriteComponent.h"
#include "Paper2DModule.h"
#include "TowerProjectile.h"
#include "TowerSummoner.h"
#include "TowerSandWall.h"
#include "Engine/World.h"
#include "EngineUtils.h"

ATowerBase::ATowerBase()
{
    FacingTargetClass = TSoftClassPtr<AActor>(FSoftObjectPath(TEXT("/Game/LEVEL/NewBlueprint.NewBlueprint_C")));
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(
        TEXT("SceneRoot")
    );
    SetRootComponent(SceneRoot);

    Sprite = CreateDefaultSubobject<UPaperSpriteComponent>(
        TEXT("Sprite")
    );
    Sprite->SetupAttachment(SceneRoot);
    Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    TowerMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TowerMeshComponent"));
    TowerMeshComponent->SetupAttachment(SceneRoot);
    TowerMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    AttackLauncher = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AttackLauncher"));
    AttackLauncher->SetupAttachment(SceneRoot);
    AttackLauncher->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    AttackPreviewSprite = CreateDefaultSubobject<UPaperSpriteComponent>(TEXT("AttackPreviewSprite"));
    AttackPreviewSprite->SetupAttachment(AttackLauncher);
    AttackPreviewSprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    AttackPreviewSprite->SetVisibility(false);

    AttackChargeLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("AttackChargeLight"));
    AttackChargeLight->SetupAttachment(AttackLauncher);
    AttackChargeLight->SetMobility(EComponentMobility::Movable);
    AttackChargeLight->SetCastShadows(false);
    AttackChargeLight->SetIntensity(0.0f);
    AttackChargeLight->SetVisibility(false);

    TowerNameplate = CreateDefaultSubobject<UWidgetComponent>(TEXT("TowerNameplate"));
    TowerNameplate->SetupAttachment(SceneRoot);
    TowerNameplate->SetWidgetSpace(EWidgetSpace::Screen);
    TowerNameplate->SetDrawAtDesiredSize(true);
    TowerNameplate->SetPivot(FVector2D(0.5, 1.0));
    TowerNameplate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TowerNameplate->SetVisibility(false);

    SandChargeGauge = CreateDefaultSubobject<UWidgetComponent>(TEXT("SandChargeGauge"));
    SandChargeGauge->SetupAttachment(SceneRoot);
    SandChargeGauge->SetAbsolute(true, true, true);
    SandChargeGauge->SetWidgetSpace(EWidgetSpace::World);
    SandChargeGauge->SetPivot(FVector2D(0.5, 0.5));
    SandChargeGauge->SetCastShadow(false);
    SandChargeGauge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SandChargeGauge->SetVisibility(false);

    AttackRange = CreateDefaultSubobject<USphereComponent>(
        TEXT("AttackRange")
    );
    AttackRange->SetupAttachment(SceneRoot);
    AttackRange->SetVisibility(true);


    AttackRange->SetSphereRadius(GetEffectiveAttackRadius(), true);
    AttackRange->SetVisibility(true);

    // 물리 충돌 없이 Overlap 감지만 사용
    AttackRange->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    AttackRange->SetCollisionObjectType(ECC_WorldDynamic);

    AttackRange->SetCollisionResponseToAllChannels(ECR_Ignore);
    AttackRange->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

    AttackRange->SetGenerateOverlapEvents(true);
}

void ATowerBase::FaceCamera()
{
    if (TowerMeshComponent->GetStaticMesh())
    {
        return;
    }

    if (!IsValid(FacingTarget) && GetWorld())
    {
        if (UClass* TargetClass = FacingTargetClass.LoadSynchronous())
        {
            for (TActorIterator<AActor> It(GetWorld(), TargetClass); It; ++It)
            {
                if (IsValid(*It) && !It->IsActorBeingDestroyed())
                {
                    FacingTarget = *It;
                    break;
                }
            }
        }
    }
    if (!IsValid(FacingTarget))
    {
        return;
    }

    const UCameraComponent* Camera = FacingTarget->FindComponentByClass<UCameraComponent>();
    const FVector CameraLocation = Camera ? Camera->GetComponentLocation() : FacingTarget->GetActorLocation();
    FVector ToCamera = CameraLocation - GetActorLocation();
    ToCamera.Z = 0.0f;
    if (ToCamera.IsNearlyZero())
    {
        return;
    }

    if (!IsValid(Sprite))
    {
        return;
    }

    // PaperSprite's face normal is PaperAxisZ, rather than the actor's +X axis.
    FVector SpriteNormal = Sprite->GetComponentTransform().TransformVectorNoScale(PaperAxisZ);
    SpriteNormal.Z = 0.0f;
    if (SpriteNormal.IsNearlyZero())
    {
        return;
    }

    FRotator FacingRotation = GetActorRotation();
    FacingRotation.Yaw += FMath::FindDeltaAngleDegrees(
        SpriteNormal.Rotation().Yaw, ToCamera.Rotation().Yaw);
    SetActorRotation(FacingRotation);
}

void ATowerBase::TryAttack()
{
    // Retry even without a target, using the latest attack speed each time.
    GetWorldTimerManager().ClearTimer(AttackTimerHandle);
    if (bIsPlaced && !IsActorBeingDestroyed())
    {
        StartAttackTimer();
    }
    if (!bIsPlaced || (!ProjectileClass && AttackStyle != ETowerAttackStyle::Magic))
    {
        return;
    }

    AEnemy* Target = FindTarget();
    if (!IsValid(Target))
    {
        return;
    }

    if (AttackStyle == ETowerAttackStyle::Magic)
    {
        if (StartMagicLaser(*Target))
        {
            if (UT10TowerFeedbackSubsystem* Feedback = GetWorld()->GetSubsystem<UT10TowerFeedbackSubsystem>())
            {
                Feedback->PlayTowerAttackSound(AttackStyle, GetClass()->GetFName());
            }
        }
        return;
    }

    AimAttackLauncher(*Target, 0.0f);
    const bool bSandAttack = AttackStyle == ETowerAttackStyle::Sand;
    const UPaperSpriteComponent* LoadedProjectile = LoadedProjectiles.IsValidIndex(NextLoadedProjectile)
        ? LoadedProjectiles[NextLoadedProjectile].Get() : nullptr;
    const FVector LaunchLocation = LoadedProjectile ? LoadedProjectile->GetComponentLocation() : GetLaunchLocation();
    const FTransform SpawnTransform(FRotator::ZeroRotator, LaunchLocation);
    ATowerProjectile* Projectile = GetWorld()->SpawnActorDeferred<ATowerProjectile>(
        ProjectileClass, SpawnTransform, this, GetInstigator(),
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

    if (!IsValid(Projectile))
    {
        return;
    }

    Projectile->InitializeProjectile(Target, GetEffectiveAttackDamage(), GetInstigatorController());
    const float AttackIntervalSpeedScale = FMath::Clamp(1.0f / GetEffectiveAttackInterval(), 0.55f, 2.8f);
    const float ProjectileSpeedScale = AttackIntervalSpeedScale *
        (AttackStyle == ETowerAttackStyle::Crossbow ? 1.5f : 1.0f);
    Projectile->ConfigureAttackVisuals(ProjectileSpeedScale, AttackVisualTier, bSandAttack, AttackProjectileSprite);
    Projectile->InitializeSlow(SlowRatio, SlowDuration, SlowChance);
    Projectile->InitializeBurn(BurnDamagePerSecond, BurnDuration, BurnChance);
    static const FName FireTower(TEXT("FireTower_C"));
    static const FName IceTower(TEXT("IceTower_C"));
    static const FName LightningTower(TEXT("ElecTower_C"));
    const FName TowerClass = GetClass()->GetFName();
    if (TowerClass == FireTower || TowerClass == IceTower)
    {
        Projectile->SetImpact(ETowerImpact::Area);
    }
    else if (TowerClass == LightningTower)
    {
        Projectile->SetImpact(ETowerImpact::LightningChain);
    }
    Projectile->FinishSpawning(SpawnTransform);
    PlayAttackVisuals();
    if (UT10TowerFeedbackSubsystem* Feedback = GetWorld()->GetSubsystem<UT10TowerFeedbackSubsystem>())
    {
        Feedback->PlayTowerAttackSound(AttackStyle, GetClass()->GetFName());
    }
}

AEnemy* ATowerBase::FindTarget() const
{
    AEnemy* ClosestEnemy = nullptr;
    float ClosestDistanceSquared = TNumericLimits<float>::Max();

    for (AEnemy* Enemy : GetEnemiesInRange())
    {
        if (!IsValid(Enemy) || !Enemy->IsAlive() ||
            !IsInAttackRange(Enemy))
        {
            continue;
        }

        const float DistanceSquared = FVector::DistSquaredXY(
            GetActorLocation(),
            Enemy->GetActorLocation()
        );

        if (DistanceSquared < ClosestDistanceSquared)
        {
            ClosestDistanceSquared = DistanceSquared;
            ClosestEnemy = Enemy;
        }
    }

    return ClosestEnemy;
}

void ATowerBase::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    UpdateTowerVisual();
    InitializeAttackVisuals();

    FaceCamera();

    // 에디터에서 반지름을 바꾸면 범위에도 반영
    AttackRange->SetSphereRadius(GetEffectiveAttackRadius(), true);
    AttackRange->SetVisibility(true);
}

void ATowerBase::BeginPlay()
{
    Sprite->SetRelativeScale3D(Sprite->GetRelativeScale3D() * 1.5);
    UpdateTowerVisual();
    InitializeAttackVisuals();
    InitializeLoadedProjectiles();
    Super::BeginPlay();

    if (UT10AugmentSubsystem* Augments = GetWorld()->GetSubsystem<UT10AugmentSubsystem>())
    {
        Augments->OnAugmentAcquired.AddUniqueDynamic(this, &ATowerBase::HandleAugmentAcquired);
    }

    FaceCamera();

    AttackRange->OnComponentBeginOverlap.AddUniqueDynamic(
        this,
        &ATowerBase::HandleRangeBeginOverlap
    );

    AttackRange->OnComponentEndOverlap.AddUniqueDynamic(
        this,
        &ATowerBase::HandleRangeEndOverlap
    );

    RefreshAttackRange();

    // 포탑이 생성될 때 이미 범위 안에 있던 적도 수집
    AttackRange->UpdateOverlaps();

    TArray<AActor*> OverlappingActors;
    AttackRange->GetOverlappingActors(
        OverlappingActors,
        AEnemy::StaticClass()
    );

    for (AActor* Actor : OverlappingActors)
    {
        if (AEnemy* Enemy = Cast<AEnemy>(Actor))
        {
            EnemiesInRange.Add(TWeakObjectPtr<AEnemy>(Enemy));
        }
    }

    if (bStartPlaced || bIsPlaced)
    {
        bIsPlaced = true;
        ShowNameplate();
        SetActorTickEnabled(true);
        StartAttackTimer();
    }
}

void ATowerBase::ConfirmPlacement()
{
    if (IsActorBeingDestroyed())
    {
        return;
    }

    bIsPlaced = true;
    SetActorTickEnabled(true);
    FaceCamera();
    ShowNameplate();
    if (HasActorBegunPlay())
    {
        StartAttackTimer();
    }
}

bool ATowerBase::IsTemporarySandCastle() const
{
    return GetOwner() && GetOwner()->IsA<ATowerSandWall>();
}

bool ATowerBase::CanSell() const
{
    UWorld* World = GetWorld();
    const AT10GameStateBase* GameState = World ? World->GetGameState<AT10GameStateBase>() : nullptr;
    return HasAuthority() && bIsPlaced && !IsTemporarySandCastle() && !IsHidden() && !IsActorBeingDestroyed() &&
        GameState && !World->IsPaused() && GameState->CanSummon() &&
        GameState->GetMana() <= AT10GameStateBase::MaxMana - ATowerSummoner::SellManaRefund;
}

bool ATowerBase::TrySell()
{
    if (!CanSell())
    {
        return false;
    }

    AT10GameStateBase* GameState = GetWorld()->GetGameState<AT10GameStateBase>();
    if (!Destroy())
    {
        return false;
    }

    GameState->AddMana(ATowerSummoner::SellManaRefund);
    return true;
}

double ATowerBase::GetPlacementHeightOffset() const
{
    const UPrimitiveComponent* Visual = GetTowerVisual();
    return Visual ? FMath::Max(0.0, GetActorLocation().Z - Visual->Bounds.GetBox().Min.Z) : 0.0;
}

void ATowerBase::UpdateTowerVisual()
{
    TowerMeshComponent->SetStaticMesh(TowerMesh);
    if (!TowerMesh)
    {
        return;
    }

    if (Sprite->GetSprite())
    {
        // Use the old sprite's ground contact so existing level placements keep their footing.
        FVector MeshLocation = GetActorLocation();
        MeshLocation.Z = Sprite->CalcBounds(Sprite->GetComponentTransform()).GetBox().Min.Z;
        TowerMeshComponent->SetWorldLocation(MeshLocation);
    }
    Sprite->SetVisibility(false);
}

UPrimitiveComponent* ATowerBase::GetTowerVisual() const
{
    if (TowerMeshComponent->GetStaticMesh())
    {
        return TowerMeshComponent;
    }
    return Sprite && Sprite->GetSprite() ? Sprite.Get() : nullptr;
}

bool ATowerBase::CanRelocate(int32 CurrentWave) const
{
    return bIsPlaced && !IsTemporarySandCastle() && !IsActorBeingDestroyed() && CurrentWave >= NextRelocationWave;
}

bool ATowerBase::TryRelocate(const FVector& Destination, int32 CurrentWave, ATowerBase* SwapTower)
{
    const FVector OriginalLocation = GetActorLocation();
    if (!CanRelocate(CurrentWave) || Destination.ContainsNaN() || Destination.Equals(OriginalLocation, 1.0))
    {
        return false;
    }

    if (SwapTower && (SwapTower == this || SwapTower->GetWorld() != GetWorld() || !SwapTower->CanRelocate(CurrentWave)))
    {
        return false;
    }

    const double OriginalGroundZ = OriginalLocation.Z - GetPlacementHeightOffset();
    if (!SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics))
    {
        return false;
    }

    constexpr int32 RelocationCooldownWaves = 4;
    if (SwapTower)
    {
        FVector SwapDestination = OriginalLocation;
        SwapDestination.Z = OriginalGroundZ + SwapTower->GetPlacementHeightOffset();
        if (!SwapTower->SetActorLocation(SwapDestination, false, nullptr, ETeleportType::TeleportPhysics))
        {
            SetActorLocation(OriginalLocation, false, nullptr, ETeleportType::TeleportPhysics);
            return false;
        }
        SwapTower->NextRelocationWave = CurrentWave + RelocationCooldownWaves;
        SwapTower->FaceCamera();
    }

    NextRelocationWave = CurrentWave + RelocationCooldownWaves;
    FaceCamera();
    return true;
}

void ATowerBase::StartAttackTimer()
{
    // Repeated confirmation must not reset the attack cooldown.
    if (GetWorldTimerManager().IsTimerActive(AttackTimerHandle))
    {
        return;
    }

    GetWorldTimerManager().SetTimer(
        AttackTimerHandle,
        this,
        &ATowerBase::TryAttack,
        GetEffectiveAttackInterval(),
        false
    );
}

void ATowerBase::HandleRangeBeginOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComponent,
    int32 OtherBodyIndex,
    bool bFromSweep,
    const FHitResult& SweepResult
)
{
    AEnemy* Enemy = Cast<AEnemy>(OtherActor);

    if (!IsValid(Enemy))
    {
        return;
    }

    // 제거된 적의 오래된 참조 정리
    for (auto It = EnemiesInRange.CreateIterator(); It; ++It)
    {
        if (!(*It).IsValid())
        {
            It.RemoveCurrent();
        }
    }

    EnemiesInRange.Add(TWeakObjectPtr<AEnemy>(Enemy));
}

void ATowerBase::HandleRangeEndOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComponent,
    int32 OtherBodyIndex
)
{
    AEnemy* Enemy = Cast<AEnemy>(OtherActor);

    if (!Enemy)
    {
        return;
    }

    // 적에게 여러 충돌 컴포넌트가 있어도,
    // 다른 컴포넌트가 아직 범위 안이면 목록을 유지
    if (!AttackRange->IsOverlappingActor(Enemy))
    {
        EnemiesInRange.Remove(TWeakObjectPtr<AEnemy>(Enemy));
    }
}

TArray<AEnemy*> ATowerBase::GetEnemiesInRange() const
{
    TArray<AEnemy*> Result;
    if (!GetWorld())
    {
        return Result;
    }
    // Query independently of collision overlaps so height never excludes an enemy.
    for (TActorIterator<AEnemy> It(GetWorld()); It; ++It)
    {
        AEnemy* Enemy = *It;
        if (IsValid(Enemy) && Enemy->IsAlive() && IsInAttackRange(Enemy))
        {
            Result.Add(Enemy);
        }
    }
    return Result;
}

void ATowerBase::EndPlay(
    const EEndPlayReason::Type EndPlayReason)
{
    if (EndPlayReason == EEndPlayReason::Destroyed)
    {
        if (ATowerSandWall* Wall = ActiveSandWall.Get(); Wall && Wall->GetOwner() == this)
        {
            Wall->Destroy();
        }
    }
    GetWorldTimerManager().ClearTimer(AttackTimerHandle);
    if (UT10AugmentSubsystem* Augments = GetWorld()->GetSubsystem<UT10AugmentSubsystem>())
    {
        Augments->OnAugmentAcquired.RemoveDynamic(this, &ATowerBase::HandleAugmentAcquired);
    }

    Super::EndPlay(EndPlayReason);
}


float ATowerBase::GetEffectiveAttackDamage() const
{
    const UT10AugmentSubsystem* Augments = GetWorld() ? GetWorld()->GetSubsystem<UT10AugmentSubsystem>() : nullptr;
    const float Bonus = Augments ? Augments->GetEffectValue(ET10AugmentEffect::TowerDamage) : 0.0f;
    return FMath::Max(0.0f, AttackDamage * (1.0f + Bonus));
}

float ATowerBase::GetEffectiveAttackInterval() const
{
    const UWorld* World = GetWorld();
    const UT10AugmentSubsystem* Augments = World ? World->GetSubsystem<UT10AugmentSubsystem>() : nullptr;
    const AT10GameStateBase* GameState = World ? World->GetGameState<AT10GameStateBase>() : nullptr;
    const float AugmentBonus = Augments ? Augments->GetEffectValue(ET10AugmentEffect::TowerAttackSpeed) : 0.0f;
    const float TimeOfDayMultiplier = GameState ? GameState->GetTowerAttackSpeedMultiplier() : 1.0f;
    const float AttackSpeedMultiplier = (1.0f + AugmentBonus) * TimeOfDayMultiplier;
    return FMath::Max(0.01f, AttackInterval / FMath::Max(0.01f, AttackSpeedMultiplier));
}

float ATowerBase::GetEffectiveAttackRadius() const
{
    const UT10AugmentSubsystem* Augments = GetWorld() ? GetWorld()->GetSubsystem<UT10AugmentSubsystem>() : nullptr;
    const float Bonus = Augments ? Augments->GetEffectValue(ET10AugmentEffect::TowerRange) : 0.0f;
    return FMath::Max(1.0f, AttackRadius * (1.0f + Bonus));
}

void ATowerBase::RefreshAttackRange()
{
    AttackRange->SetSphereRadius(GetEffectiveAttackRadius(), true);
    AttackRange->SetVisibility(true);
    AttackRange->UpdateOverlaps();
    EnemiesInRange.Reset();
    TArray<AActor*> Actors;
    AttackRange->GetOverlappingActors(Actors, AEnemy::StaticClass());
    for (AActor* Actor : Actors)
    {
        if (AEnemy* Enemy = Cast<AEnemy>(Actor))
        {
            EnemiesInRange.Add(TWeakObjectPtr<AEnemy>(Enemy));
        }
    }
}

void ATowerBase::HandleAugmentAcquired(const FT10AugmentData& Augment, int32 GroupCount)
{
    // Any acquisition can change set multipliers.
    RefreshAttackRange();
}
bool ATowerBase::IsInAttackRange(const AActor* Target) const
{
    if (!IsValid(Target))
    {
        return false;
    }
    return FVector::DistSquaredXY(Target->GetActorLocation(), GetActorLocation()) <=
        FMath::Square(GetEffectiveAttackRadius());
}

void ATowerBase::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bIsPlaced)
    {
        FaceCamera();
        if (AttackStyle == ETowerAttackStyle::Magic)
        {
            UpdateMagicLaser(DeltaSeconds);
        }
        else
        {
            UpdateAttackVisuals(DeltaSeconds);
        }
        UpdateSandDefense(DeltaSeconds);
    }
}
