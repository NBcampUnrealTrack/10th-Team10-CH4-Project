// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy.h"
#include "EnemyPath.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"

#include "Components/CapsuleComponent.h"
#include "PaperFlipbook.h"
#include "PaperFlipbookComponent.h"
#include "Components/SplineComponent.h"

#include "GameMode/T10GameModeBase.h"
#include "GameState/T10GameStateBase.h"
#include "Feedback/T10TowerFeedbackSubsystem.h"
// Sets default values


namespace
{
    constexpr double EnemySpriteScale = 1.5;
    constexpr float EnemyHealthScale = 0.8f;
    constexpr float EnemyMoveSpeedScale = 0.9f;
    constexpr float StandardEnemySpeedBoost = 1.5f;
}

AEnemy::AEnemy()
{
    PrimaryActorTick.bCanEverTick = true;

    Capsule = CreateDefaultSubobject<UCapsuleComponent>(
        TEXT("Capsule")
    );
    SetRootComponent(Capsule);

    Capsule->InitCapsuleSize(34.0f, 88.0f);
    Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Capsule->SetCollisionObjectType(ECC_Pawn);

    Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
    Capsule->SetCollisionResponseToChannel(
        ECC_WorldDynamic,
        ECR_Overlap
    );

    Capsule->SetGenerateOverlapEvents(true);
    Sprite = CreateDefaultSubobject<UPaperFlipbookComponent>(TEXT("Sprite"));
    Sprite->SetupAttachment(Capsule);
    Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

// Called when the game starts or when spawned
void AEnemy::BeginPlay()
{
    // BP에서 지정한 최대 체력을 기준으로 초기화
    MaxHp = FMath::Max(1.0f, MaxHp * EnemyHealthScale);
    CombatTrait = FindCombatTrait(GetClass());
    const bool bUsesOriginalSpeed = CombatTrait == ECombatTrait::Dragon
        || CombatTrait == ECombatTrait::Griffin || GetSlimeTier(GetClass()) > 0;
    MoveSpeedMultiplier = EnemyMoveSpeedScale * (bUsesOriginalSpeed ? 1.0f : StandardEnemySpeedBoost);
    BaseDamage = GetTierBaseDamage();

    // 시간대 (오후: 적 체력 +10% 등) 배율 적용
    if (const AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>())
    {
        MaxHp *= GS->GetEnemyHPMultiplier();
        MoveSpeedMultiplier *= GS->GetEnemyMoveSpeedMultiplier();
    }

    if (bSmallSlime)
    {
        MaxHp = FMath::Max(1.0f, MaxHp * 0.5f);
    }
    CurrentHp = MaxHp;

    Super::BeginPlay();

    if (IsValid(Sprite.Get()))
    {
        Sprite->SetRelativeScale3D(Sprite->GetRelativeScale3D() * (bSmallSlime ? EnemySpriteScale * 0.55 : EnemySpriteScale));
        Sprite->SetRelativeRotation(SpriteRotationOffset);

        const UPaperFlipbook* Flipbook = Sprite->GetFlipbook();
        if (Flipbook && Flipbook->GetNumFrames() > 0)
        {
            const double CurrentFoot = Flipbook->GetRenderBounds()
                .TransformBy(Sprite->GetRelativeTransform()).GetBox().Min.Z;
            SpriteFootHeight = CurrentFoot;
            static const TSoftClassPtr<AEnemy> SkeletonClass(
                FSoftObjectPath(TEXT("/Game/Enemy/BP/Skeleton.Skeleton_C")));
            const UClass* ReferenceClass = SkeletonClass.LoadSynchronous();
            if (ReferenceClass && GetClass() != ReferenceClass)
            {
                const AEnemy* Reference = ReferenceClass->GetDefaultObject<AEnemy>();
                UPaperFlipbookComponent* ReferenceSprite = Reference->Sprite.Get();
                const UPaperFlipbook* ReferenceFlipbook = ReferenceSprite ? ReferenceSprite->GetFlipbook() : nullptr;
                if (ReferenceFlipbook && ReferenceFlipbook->GetNumFrames() > 0)
                {
                    FTransform ReferenceTransform = ReferenceSprite->GetRelativeTransform();
                    ReferenceTransform.SetScale3D(ReferenceTransform.GetScale3D() * EnemySpriteScale);
                    ReferenceTransform.SetRotation(Reference->SpriteRotationOffset.Quaternion());

                    const double ReferenceFoot = ReferenceFlipbook->GetRenderBounds()
                        .TransformBy(ReferenceTransform).GetBox().Min.Z;
                    Sprite->AddRelativeLocation(FVector(0.0, 0.0, ReferenceFoot - CurrentFoot));
                    SpriteFootHeight = ReferenceFoot;
                }
            }
        }
    }

    UpdatePathTransform();
}

float AEnemy::TakeDamage(
    float DamageAmount,
    const FDamageEvent& DamageEvent,
    AController* EventInstigator,
    AActor* DamageCauser
)
{
    if (!IsAlive() ||
        !FMath::IsFinite(DamageAmount) ||
        DamageAmount <= 0.0f)
    {
        return 0.0f;
    }

    if (CombatTrait == ECombatTrait::OrcKing)
    {
        DamageAmount *= 1.0f - 0.6f * GetMissingHealthRatio();
    }

    const float AcceptedDamage = Super::TakeDamage(
        DamageAmount,
        DamageEvent,
        EventInstigator,
        DamageCauser
    );

    if (!FMath::IsFinite(AcceptedDamage) ||
        AcceptedDamage <= 0.0f)
    {
        return 0.0f;
    }

    const float AppliedDamage =
        FMath::Min(CurrentHp, AcceptedDamage);

    CurrentHp -= AppliedDamage;
    if (UT10TowerFeedbackSubsystem* Feedback = GetWorld()->GetSubsystem<UT10TowerFeedbackSubsystem>())
    {
        Feedback->PlayEnemyHitSound();
    }
    AT10GameModeBase* GM = GetWorld()->GetAuthGameMode<AT10GameModeBase>();
    if (GM && CombatTrait == ECombatTrait::Dragon)
    {
        SummonDragonKings(*GM);
    }
    constexpr float FlashSeconds = 0.12f;
    if (Sprite)
    {
        if (!GetWorldTimerManager().IsTimerActive(HitFlashTimer))
        {
            NormalSpriteColor = Sprite->GetSpriteColor();
        }
        Sprite->SetSpriteColor(NormalSpriteColor * FLinearColor(1.0f, 0.12f, 0.12f, 1.0f));
        GetWorldTimerManager().SetTimer(HitFlashTimer, this, &AEnemy::RestoreHitColor, FlashSeconds, false);
    }

    if (CurrentHp <= 0.0f)
    {
        SetActorTickEnabled(false);

        if (GM)
        {
            const int32 Planned = GetUnresolvedWaveCount();
            const int32 Spawned = SpawnSlimeChildren();
            if (!bWaveCountReserved)
            {
                GM->NotifyWaveEnemiesScheduled(Spawned);
            }
            GM->ResolveEnemyKill(bSplitOffspring ? 0 : ManaReward, bWaveCountReserved ? Planned - Spawned : 1);
        }

        Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        SetLifeSpan(FlashSeconds);
    }

    return AppliedDamage;
}
// Called every frame
void AEnemy::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (!IsAlive())
    {
        return;
    }

    const double Now = GetWorld()->GetTimeSeconds();
    float StrongestSlowRatio = 0.0f;
    ActiveSlows.RemoveAll([Now, &StrongestSlowRatio](const FActiveSlow& Slow)
    {
        if (Slow.ExpiresAt <= Now)
        {
            return true;
        }
        StrongestSlowRatio = FMath::Max(StrongestSlowRatio, Slow.Ratio);
        return false;
    });

    if (!IsValid(Path.Get()) || !IsValid(Path->Spline.Get()))
    {
        return;
    }

    const float PathLength = Path->Spline->GetSplineLength();

    if (PathLength <= KINDA_SMALL_NUMBER)
    {
        return;
    }

    const float SafeSpeed = CalculateMoveSpeed(StrongestSlowRatio);

    const float NextDistance = FMath::Clamp(
        DistanceAlongPath + SafeSpeed * DeltaTime,
        0.0f,
        PathLength
    );
    DistanceAlongPath = Path->LimitMovement(DistanceAlongPath, NextDistance);

    UpdatePathTransform();

    if (DistanceAlongPath >= PathLength)
    {
        SetActorTickEnabled(false);

        if (AT10GameModeBase* GM = GetWorld()->GetAuthGameMode<AT10GameModeBase>())
        {
            GM->ResolveEnemyAtBase(BaseDamage, bWaveCountReserved ? GetUnresolvedWaveCount() : 1);
        }
        // 기지 피해 처리는 나중에 이 위치에 추가합니다.
        Destroy();
    }
}

void AEnemy::RestoreHitColor()
{
    if (Sprite && IsAlive())
    {
        Sprite->SetSpriteColor(NormalSpriteColor);
    }
}

void AEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(BurnTimerHandle);
    GetWorldTimerManager().ClearTimer(HitFlashTimer);
    Super::EndPlay(EndPlayReason);
}

bool AEnemy::IsBurning() const
{
    return IsAlive() && GetWorld() && ActiveBurnDamagePerSecond > 0.0f &&
        GetWorld()->GetTimeSeconds() < BurnExpiresAt;
}

void AEnemy::ApplyBurn(float DamagePerSecond, float Duration,
    AController* DamageInstigator, AActor* DamageCauser)
{
    if (!IsAlive() || !GetWorld() || !FMath::IsFinite(DamagePerSecond) ||
        !FMath::IsFinite(Duration) || DamagePerSecond <= 0.0f || Duration <= 0.0f)
    {
        return;
    }

    const double Now = GetWorld()->GetTimeSeconds();
    if (IsBurning() && DamagePerSecond < ActiveBurnDamagePerSecond)
    {
        return;
    }
    if (IsBurning() && DamagePerSecond == ActiveBurnDamagePerSecond)
    {
        BurnExpiresAt = FMath::Max(BurnExpiresAt, Now + Duration);
        return;
    }

    // Settle accrued damage before replacing or restarting the effect.
    if (ActiveBurnDamagePerSecond > 0.0f)
    {
        TickBurn();
        if (!IsAlive())
        {
            return;
        }
    }
    ActiveBurnDamagePerSecond = DamagePerSecond;
    BurnExpiresAt = Now + Duration;
    LastBurnDamageTime = Now;
    BurnInstigator = DamageInstigator;
    BurnCauser = DamageCauser;
    ScheduleBurnTick();
}

void AEnemy::ScheduleBurnTick()
{
    const double Remaining = BurnExpiresAt - GetWorld()->GetTimeSeconds();
    if (IsAlive() && Remaining > 0.0)
    {
        GetWorldTimerManager().SetTimer(BurnTimerHandle, this, &AEnemy::TickBurn,
            static_cast<float>(FMath::Min(1.0, Remaining)), false);
    }
}

void AEnemy::TickBurn()
{
    GetWorldTimerManager().ClearTimer(BurnTimerHandle);
    if (!IsAlive() || ActiveBurnDamagePerSecond <= 0.0f)
    {
        return;
    }

    const double Now = GetWorld()->GetTimeSeconds();
    const double DamageUntil = FMath::Min(Now, BurnExpiresAt);
    const float Damage = ActiveBurnDamagePerSecond * static_cast<float>(
        FMath::Max(0.0, DamageUntil - LastBurnDamageTime));
    LastBurnDamageTime = DamageUntil;
    if (Damage > 0.0f)
    {
        UGameplayStatics::ApplyDamage(this, Damage, BurnInstigator.Get(),
            BurnCauser.Get(), UDamageType::StaticClass());
    }
    if (Now >= BurnExpiresAt || !IsAlive())
    {
        ActiveBurnDamagePerSecond = 0.0f;
        BurnInstigator.Reset();
        BurnCauser.Reset();
        return;
    }
    ScheduleBurnTick();
}

void AEnemy::ApplySlow(float Ratio, float Duration)
{
    if (!IsAlive() || !GetWorld() || !FMath::IsFinite(Ratio) ||
        !FMath::IsFinite(Duration) || Ratio <= 0.0f || Duration <= 0.0f)
    {
        return;
    }

    Ratio = FMath::Clamp(Ratio, 0.0f, 1.0f);
    const double Now = GetWorld()->GetTimeSeconds();
    ActiveSlows.RemoveAll([Now](const FActiveSlow& Slow) { return Slow.ExpiresAt <= Now; });
    const double ExpiresAt = Now + Duration;
    for (FActiveSlow& Slow : ActiveSlows)
    {
        if (Slow.Ratio == Ratio)
        {
            Slow.ExpiresAt = FMath::Max(Slow.ExpiresAt, ExpiresAt);
            return;
        }
    }

    FActiveSlow& Slow = ActiveSlows.AddDefaulted_GetRef();
    Slow.Ratio = Ratio;
    Slow.ExpiresAt = ExpiresAt;
}

float AEnemy::GetCurrentSlowRatio() const
{
    if (!GetWorld())
    {
        return 0.0f;
    }

    const double Now = GetWorld()->GetTimeSeconds();
    float StrongestRatio = 0.0f;
    for (const FActiveSlow& Slow : ActiveSlows)
    {
        if (Slow.ExpiresAt > Now)
        {
            StrongestRatio = FMath::Max(StrongestRatio, Slow.Ratio);
        }
    }
    return StrongestRatio;
}

float AEnemy::CalculateMoveSpeed(float SlowRatio) const
{
    const float BaseSpeed = FMath::IsFinite(MoveSpeed) ? FMath::Max(0.0f, MoveSpeed) : 0.0f;
    return BaseSpeed * MoveSpeedMultiplier * GetTraitSpeedMultiplier() * (1.0f - SlowRatio);
}

float AEnemy::GetEffectiveMoveSpeed() const
{
    return CalculateMoveSpeed(GetCurrentSlowRatio());
}

void AEnemy::SetPath(AEnemyPath* InPath, float StartDistance)
{
    Path = InPath;
    DistanceAlongPath = StartDistance;
}

void AEnemy::UpdatePathTransform()
{
    if (!IsValid(Path.Get()) || !IsValid(Path->Spline.Get()))
    {
        return;
    }

    FVector NewLocation =
        Path->Spline->GetLocationAtDistanceAlongSpline(
            DistanceAlongPath,
            ESplineCoordinateSpace::World
        );

    if (SpriteFootHeight.IsSet())
    {
        // The spline still controls the route and the distance traveled.
        constexpr double GroundSearchAbove = 60.0;
        constexpr double GroundSearchBelow = 240.0;
        constexpr double MinimumGroundNormalZ = 0.35;
        FHitResult Ground;
        const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(EnemyPathGround), true, this);
        if (GetWorld()->LineTraceSingleByObjectType(
                Ground, NewLocation + FVector(0.0, 0.0, GroundSearchAbove),
                NewLocation - FVector(0.0, 0.0, GroundSearchBelow),
                FCollisionObjectQueryParams(ECC_WorldStatic), QueryParams) &&
            !Ground.bStartPenetrating && Ground.ImpactNormal.Z >= MinimumGroundNormalZ)
        {
            const double FootOffset = SpriteFootHeight.GetValue() * GetActorScale3D().Z;
            PathHeightCorrection = Ground.ImpactPoint.Z - NewLocation.Z - FootOffset;
        }
        // Keep the last valid correction over gaps and at the path exit.
        NewLocation.Z += PathHeightCorrection;
    }

    FVector MoveDirection =
        Path->Spline->GetDirectionAtDistanceAlongSpline(
            DistanceAlongPath,
            ESplineCoordinateSpace::World
        );

    MoveDirection.Z = 0.0f;

    FRotator NewRotation = GetActorRotation();

    if (!MoveDirection.IsNearlyZero())
    {
        NewRotation = FRotator(
            0.0f,
            MoveDirection.Rotation().Yaw,
            0.0f
        );
    }

    SetActorLocationAndRotation(
        NewLocation,
        NewRotation,
        false
    );
}
