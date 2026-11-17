#include "TowerBase.h"
#include "Augment/T10AugmentSubsystem.h"

#include "Enemy/Enemy.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "PaperSpriteComponent.h"
#include "Paper2DModule.h"
#include "TowerProjectile.h"
#include "Engine/World.h"

ATowerBase::ATowerBase()
{
    PrimaryActorTick.bCanEverTick = false;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(
        TEXT("SceneRoot")
    );
    SetRootComponent(SceneRoot);

    Sprite = CreateDefaultSubobject<UPaperSpriteComponent>(
        TEXT("Sprite")
    );
    Sprite->SetupAttachment(SceneRoot);
    Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    AttackRange = CreateDefaultSubobject<USphereComponent>(
        TEXT("AttackRange")
    );
    AttackRange->SetupAttachment(SceneRoot);

    AttackRange->InitSphereRadius(AttackRadius);

    // 물리 충돌 없이 Overlap 감지만 사용
    AttackRange->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    AttackRange->SetCollisionObjectType(ECC_WorldDynamic);

    AttackRange->SetCollisionResponseToAllChannels(ECR_Ignore);
    AttackRange->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

    AttackRange->SetGenerateOverlapEvents(true);
}

void ATowerBase::FaceCamera()
{
    if (!IsValid(FacingCamera))
    {
        return;
    }

    const UCameraComponent* CameraComponent = FacingCamera->GetCameraComponent();
    if (!IsValid(CameraComponent))
    {
        return;
    }

    FVector ToCamera = CameraComponent->GetComponentLocation() - GetActorLocation();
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
    if (!bIsPlaced || !ProjectileClass)
    {
        return;
    }

    AEnemy* Target = FindTarget();
    if (!IsValid(Target))
    {
        return;
    }

    const FTransform SpawnTransform(FRotator::ZeroRotator, GetActorLocation());
    ATowerProjectile* Projectile = GetWorld()->SpawnActorDeferred<ATowerProjectile>(
        ProjectileClass, SpawnTransform, this, GetInstigator(),
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

    if (!IsValid(Projectile))
    {
        return;
    }

    Projectile->InitializeProjectile(Target, GetEffectiveAttackDamage(), GetInstigatorController());
    Projectile->InitializeSlow(SlowRatio, SlowDuration, SlowChance);
    Projectile->InitializeBurn(BurnDamagePerSecond, BurnDuration, BurnChance);
    Projectile->FinishSpawning(SpawnTransform);
}

AEnemy* ATowerBase::FindTarget() const
{
    AEnemy* ClosestEnemy = nullptr;
    float ClosestDistanceSquared = TNumericLimits<float>::Max();

    for (const TWeakObjectPtr<AEnemy>& EnemyPointer : EnemiesInRange)
    {
        AEnemy* Enemy = EnemyPointer.Get();
        if (!IsValid(Enemy) || !Enemy->IsAlive() ||
            !AttackRange->IsOverlappingActor(Enemy))
        {
            continue;
        }

        const float DistanceSquared = FVector::DistSquared(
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

    FaceCamera();

    // 에디터에서 반지름을 바꾸면 범위에도 반영
    AttackRange->SetSphereRadius(FMath::Max(1.0f, AttackRadius));
}

void ATowerBase::BeginPlay()
{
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
    FaceCamera();
    if (HasActorBegunPlay())
    {
        StartAttackTimer();
    }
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

    for (const TWeakObjectPtr<AEnemy>& EnemyPointer : EnemiesInRange)
    {
        if (AEnemy* Enemy = EnemyPointer.Get())
        {
            Result.Add(Enemy);
        }
    }

    return Result;
}

void ATowerBase::EndPlay(
    const EEndPlayReason::Type EndPlayReason)
{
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
    const UT10AugmentSubsystem* Augments = GetWorld() ? GetWorld()->GetSubsystem<UT10AugmentSubsystem>() : nullptr;
    const float Bonus = Augments ? Augments->GetEffectValue(ET10AugmentEffect::TowerAttackSpeed) : 0.0f;
    return FMath::Max(0.01f, AttackInterval / FMath::Max(0.01f, 1.0f + Bonus));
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