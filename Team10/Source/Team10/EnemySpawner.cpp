// Fill out your copyright notice in the Description page of Project Settings.


#include "EnemySpawner.h"

#include "Enemy/Enemy.h"
#include "Enemy/EnemyPath.h"

#include "Components/SceneComponent.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"

AEnemySpawner::AEnemySpawner()
{
    PrimaryActorTick.bCanEverTick = false;

    USceneComponent* SceneRoot =
        CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));

    SetRootComponent(SceneRoot);
}

void AEnemySpawner::BeginPlay()
{
    Super::BeginPlay();

    if (!ValidateSettings())
    {
        StopSpawner(TEXT("Invalid wave settings. Check the Output Log."));
        return;
    }

    ScheduleNextWave(InitialDelay);
}

bool AEnemySpawner::ValidateSettings() const
{
    if (!IsValid(Path.Get()) || !IsValid(Path->Spline.Get()))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("EnemySpawner: Path or Spline is not assigned.")
        );
        return false;
    }

    if (Path->Spline->GetSplineLength() <= KINDA_SMALL_NUMBER)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("EnemySpawner: Spline length must be greater than zero.")
        );
        return false;
    }

    if (Waves.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("EnemySpawner: Waves is empty."));
        return false;
    }

    if (!FMath::IsFinite(InitialDelay) || InitialDelay < 0.0f)
    {
        UE_LOG(LogTemp, Error, TEXT("EnemySpawner: Invalid InitialDelay."));
        return false;
    }

    for (int32 WaveIndex = 0; WaveIndex < Waves.Num(); ++WaveIndex)
    {
        const FEnemyWave& Wave = Waves[WaveIndex];

        if (Wave.SpawnGroups.IsEmpty())
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT("EnemySpawner: Wave %d has no spawn groups."),
                WaveIndex + 1
            );
            return false;
        }

        if (!FMath::IsFinite(Wave.NextWaveDelay) ||
            Wave.NextWaveDelay < 0.0f)
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT("EnemySpawner: Wave %d has an invalid delay."),
                WaveIndex + 1
            );
            return false;
        }

        for (int32 GroupIndex = 0;
            GroupIndex < Wave.SpawnGroups.Num();
            ++GroupIndex)
        {
            const FEnemySpawnGroup& Group = Wave.SpawnGroups[GroupIndex];
            const UClass* EnemyClass = Group.EnemyClass.Get();

            if (!IsValid(EnemyClass) ||
                EnemyClass->HasAnyClassFlags(CLASS_Abstract))
            {
                UE_LOG(
                    LogTemp,
                    Error,
                    TEXT("EnemySpawner: Wave %d Group %d has an invalid class."),
                    WaveIndex + 1,
                    GroupIndex + 1
                );
                return false;
            }

            if (Group.Count <= 0 ||
                !FMath::IsFinite(Group.SpawnInterval) ||
                Group.SpawnInterval <= 0.0f ||
                !FMath::IsFinite(Group.DelayBeforeGroup) ||
                Group.DelayBeforeGroup < 0.0f)
            {
                UE_LOG(
                    LogTemp,
                    Error,
                    TEXT("EnemySpawner: Wave %d Group %d has invalid spawn settings."),
                    WaveIndex + 1,
                    GroupIndex + 1
                );
                return false;
            }
        }
    }

    return true;
}

void AEnemySpawner::ScheduleNextWave(float Delay)
{
    GetWorldTimerManager().ClearTimer(WaveTimerHandle);

    if (Delay > 0.0f)
    {
        GetWorldTimerManager().SetTimer(
            WaveTimerHandle,
            this,
            &AEnemySpawner::StartNextWave,
            Delay,
            false
        );
    }
    else
    {
        WaveTimerHandle = GetWorldTimerManager().SetTimerForNextTick(
            this,
            &AEnemySpawner::StartNextWave
        );
    }
}

void AEnemySpawner::StartNextWave()
{
    if (bStopped)
    {
        return;
    }

    ++CurrentWaveIndex;

    if (!Waves.IsValidIndex(CurrentWaveIndex))
    {
        return;
    }

    CurrentWaveNumber = CurrentWaveIndex + 1;
    CurrentGroupIndex = 0;

    bAllGroupsSpawned = false;
    bWaitingForNextWave = false;

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Wave %d started."),
        CurrentWaveNumber
    );

    OnWaveStarted(CurrentWaveNumber);

    if (!bStopped)
    {
        StartCurrentGroup();
    }
}

void AEnemySpawner::StartCurrentGroup()
{
    if (bStopped || !Waves.IsValidIndex(CurrentWaveIndex))
    {
        return;
    }

    const FEnemyWave& Wave = Waves[CurrentWaveIndex];

    // 모든 그룹의 생성을 마쳤으면 남은 적이 있는지 확인
    if (!Wave.SpawnGroups.IsValidIndex(CurrentGroupIndex))
    {
        bAllGroupsSpawned = true;
        CheckWaveComplete();
        return;
    }

    SpawnedCountInGroup = 0;

    const FEnemySpawnGroup& Group =
        Wave.SpawnGroups[CurrentGroupIndex];

    if (Group.DelayBeforeGroup > 0.0f)
    {
        GetWorldTimerManager().SetTimer(
            SpawnTimerHandle,
            this,
            &AEnemySpawner::SpawnNextEnemy,
            Group.DelayBeforeGroup,
            false
        );
    }
    else
    {
        SpawnTimerHandle =
            GetWorldTimerManager().SetTimerForNextTick(
                this,
                &AEnemySpawner::SpawnNextEnemy
            );
    }
}

void AEnemySpawner::SpawnNextEnemy()
{
    if (bStopped || !Waves.IsValidIndex(CurrentWaveIndex))
    {
        return;
    }

    if (!IsValid(Path.Get()) || !IsValid(Path->Spline.Get()))
    {
        StopSpawner(TEXT("Path was removed during spawning."));
        return;
    }

    const FEnemyWave& Wave = Waves[CurrentWaveIndex];

    if (!Wave.SpawnGroups.IsValidIndex(CurrentGroupIndex))
    {
        StopSpawner(TEXT("Invalid spawn group index."));
        return;
    }

    // FinishSpawning 중 BP 코드가 실행될 수 있으므로 값을 복사
    const FEnemySpawnGroup Group =
        Wave.SpawnGroups[CurrentGroupIndex];

    if (!IsValid(Group.EnemyClass.Get()))
    {
        StopSpawner(TEXT("Enemy class is invalid."));
        return;
    }

    const FVector SpawnLocation =
        Path->Spline->GetLocationAtDistanceAlongSpline(
            0.0f,
            ESplineCoordinateSpace::World
        );

    const FRotator SpawnRotation =
        Path->Spline->GetRotationAtDistanceAlongSpline(
            0.0f,
            ESplineCoordinateSpace::World
        );

    const FTransform SpawnTransform(
        SpawnRotation,
        SpawnLocation
    );

    AEnemy* NewEnemy = GetWorld()->SpawnActorDeferred<AEnemy>(
        Group.EnemyClass,
        SpawnTransform,
        this,
        nullptr,
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn
    );

    if (!IsValid(NewEnemy))
    {
        StopSpawner(TEXT("Failed to spawn an enemy."));
        return;
    }

    // BeginPlay 전에 경로와 제거 이벤트를 설정
    NewEnemy->SetPath(Path.Get());
    RegisterEnemy(NewEnemy);

    ++SpawnedCountInGroup;

    // 적의 Construction Script와 BeginPlay 실행
    NewEnemy->FinishSpawning(SpawnTransform);

    if (bStopped)
    {
        return;
    }

    if (SpawnedCountInGroup >= Group.Count)
    {
        ++CurrentGroupIndex;
        StartCurrentGroup();
    }
    else
    {
        GetWorldTimerManager().SetTimer(
            SpawnTimerHandle,
            this,
            &AEnemySpawner::SpawnNextEnemy,
            Group.SpawnInterval,
            false
        );
    }
}

void AEnemySpawner::RegisterEnemy(AEnemy* Enemy)
{
    if (bStopped ||
        !Waves.IsValidIndex(CurrentWaveIndex) ||
        bWaitingForNextWave ||
        !IsValid(Enemy))
    {
        return;
    }

    const TWeakObjectPtr<AEnemy> EnemyKey(Enemy);

    // 같은 적을 중복 등록하지 않음
    if (ActiveEnemies.Contains(EnemyKey))
    {
        return;
    }

    ActiveEnemies.Add(EnemyKey);
    AliveEnemyCount = ActiveEnemies.Num();

    Enemy->OnDestroyed.AddUniqueDynamic(
        this,
        &AEnemySpawner::HandleEnemyDestroyed
    );
}

void AEnemySpawner::HandleEnemyDestroyed(AActor* DestroyedActor)
{
    AEnemy* Enemy = Cast<AEnemy>(DestroyedActor);

    if (!Enemy)
    {
        return;
    }

    const int32 RemovedCount =
        ActiveEnemies.Remove(TWeakObjectPtr<AEnemy>(Enemy));

    if (RemovedCount == 0)
    {
        return;
    }

    AliveEnemyCount = ActiveEnemies.Num();

    CheckWaveComplete();
}

void AEnemySpawner::CheckWaveComplete()
{
    if (bStopped ||
        bWaitingForNextWave ||
        !bAllGroupsSpawned ||
        !ActiveEnemies.IsEmpty() ||
        !Waves.IsValidIndex(CurrentWaveIndex))
    {
        return;
    }

    // 완료 이벤트나 다음 웨이브 타이머가 중복 실행되는 것을 방지
    bWaitingForNextWave = true;

    const bool bIsLastWave =
        CurrentWaveIndex == Waves.Num() - 1;

    const float Delay =
        Waves[CurrentWaveIndex].NextWaveDelay;

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Wave %d completed."),
        CurrentWaveNumber
    );

    OnWaveCompleted(CurrentWaveNumber);

    if (bStopped)
    {
        return;
    }

    if (bIsLastWave)
    {
        bStopped = true;

        UE_LOG(LogTemp, Log, TEXT("All waves completed."));

        OnAllWavesCompleted();
        return;
    }

    ScheduleNextWave(Delay);
}

void AEnemySpawner::StopSpawner(const FString& Reason)
{
    bStopped = true;

    GetWorldTimerManager().ClearTimer(SpawnTimerHandle);
    GetWorldTimerManager().ClearTimer(WaveTimerHandle);

    UE_LOG(
        LogTemp,
        Error,
        TEXT("EnemySpawner stopped: %s"),
        *Reason
    );
}

void AEnemySpawner::EndPlay(
    const EEndPlayReason::Type EndPlayReason
)
{
    bStopped = true;

    GetWorldTimerManager().ClearTimer(SpawnTimerHandle);
    GetWorldTimerManager().ClearTimer(WaveTimerHandle);

    for (const TWeakObjectPtr<AEnemy>& EnemyPointer : ActiveEnemies)
    {
        if (AEnemy* Enemy = EnemyPointer.Get())
        {
            Enemy->OnDestroyed.RemoveDynamic(
                this,
                &AEnemySpawner::HandleEnemyDestroyed
            );
        }
    }

    ActiveEnemies.Empty();
    AliveEnemyCount = 0;

    Super::EndPlay(EndPlayReason);
}
