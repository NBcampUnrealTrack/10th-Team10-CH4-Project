// Fill out your copyright notice in the Description page of Project Settings.


#include "EnemySpawner.h"

#include "Enemy/Enemy.h"
#include "Enemy/EnemyPath.h"

#include "Components/SceneComponent.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"

#include "GameMode/T10GameModeBase.h"
#include "GameState/T10GameStateBase.h"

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

    // 웨이브 시작은 GameMode가 결정. InWave가 되면 스폰. (InWave -> 웨이브가 진행 중인 상태. T10GamePhase.h에 정의되어 있음)
    if (AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>())
    {
        GS->OnPhaseChanged.AddDynamic(this, &AEnemySpawner::HandlePhaseChanged);
    }
}

// 웨이브 시작 신호를 받는 함수
// GameState의 단계가 바뀔 때마다 (Preparing, InWave, AugmentSelect, Victory, Defeat) 이 함수가 자동으로 불린다.
// BeginPlay() 에 구독 되어 있음
void AEnemySpawner::HandlePhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase)
{
    // 게임 상태가 바뀔 때마다 InWave가 아니면 무시
    if (NewPhase != ET10GamePhase::InWave)
    {
        // 웨이브 중이 아니면 진행 중인 스폰 중단 (쯩강 선택, 승패 등)
        GetWorldTimerManager().ClearTimer(SpawnTimerHandle);
        return;
    }

    // GameState에서 지금 몇 웨이브인지 읽어서 그 웨이브를 스폰 
    if (const AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>())
    {
        StartWave(GS->GetCurrentWave());
    }
}

AT10GameModeBase* AEnemySpawner::GetT10GameMode() const
{
    return GetWorld()->GetAuthGameMode<AT10GameModeBase>();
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

// 웨이브를 시작하는 함수
void AEnemySpawner::StartWave(int32 WaveNumber)
{
    if (bStopped)
    {
        return;
    }

    // WaveNumber는 실제 웨이브 단계를 나타내기 때문에
    // 인덱스값에 저장하기 위해 1를 빼준다
    // Wave Index랑 WaveNumber를 분리해서 저장해둔 이유는 사용하는 곳이 다르기 때문
    // 웨이브 인덱스 -> 배열 접근을 위한 것. 스포너 내부에서 사용
    // 웨이브 숫자 -> 사람, 다른 시스템과 소통. 로그, BP 이벤트 등에서 사용
    CurrentWaveIndex = WaveNumber - 1;

    // 웨이브 데이터가 비어 있어도 게임이 멈추지 않고 그 웨이브를 건너뛰게 만드는 함수
    // 즉 20개의 웨이브 중 10단계 웨이브가 존재하지 않는다면
    // 10단계 웨이브가 존재하지 않는다는 로그를 띄운 뒤 다음 웨이브로 바로 이동
    // 스폰 종료는 AT10GameModeBase에 있는 NotifySpawnFinished() 함수를 통해 처리
    if (!Waves.IsValidIndex(CurrentWaveIndex))
    {
        UE_LOG(LogTemp, Warning, TEXT("EnemySpawner: Wave %d No Data"), WaveNumber);
        if (AT10GameModeBase* GM = GetT10GameMode())
        {
            GM->NotifySpawnFinished();
        }

        return;
    }

    CurrentWaveNumber = WaveNumber;
    CurrentGroupIndex = 0;

    bAllGroupsSpawned = false;
    bWaitingForNextWave = false;

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Wave %d started."),
        CurrentWaveNumber
    );

    if (AT10GameModeBase* GM = GetT10GameMode())
    {
        int64 ScheduledCount = 0;
        bool bContainsBoss = false;
        for (const FEnemySpawnGroup& Group : Waves[CurrentWaveIndex].SpawnGroups)
        {
            const UClass* EnemyClass = Group.EnemyClass.Get();
            ScheduledCount += static_cast<int64>(Group.Count) * AEnemy::GetWaveEnemyCount(EnemyClass);
            if (Group.Count > 0 && EnemyClass)
            {
                for (const UClass* Type = EnemyClass; Type && Type != AEnemy::StaticClass(); Type = Type->GetSuperClass())
                {
                    const FString Name = Type->GetName();
                    if (Name.StartsWith(TEXT("King_")))
                    {
                        break;
                    }
                    if (Name.StartsWith(TEXT("Boss_")))
                    {
                        bContainsBoss = true;
                        break;
                    }
                }
            }
        }
        GM->UpdateWaveMusic(bContainsBoss);
        GM->NotifyWaveEnemiesScheduled(ScheduledCount);
    }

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

        if (AT10GameModeBase* GM = GetT10GameMode())
        {
            GM->NotifySpawnFinished();
        }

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
    const AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>();
    if (!GS || GS->GetPhase() != ET10GamePhase::InWave)
    {
        return;
    }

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
    TrackEnemy(NewEnemy);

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
    if (TrackEnemy(Enemy))
    {
        if (AT10GameModeBase* GM = GetT10GameMode())
        {
            GM->NotifyWaveEnemiesScheduled(Enemy->bSmallSlime ? 1 : AEnemy::GetWaveEnemyCount(Enemy->GetClass()));
        }
    }
}

bool AEnemySpawner::TrackEnemy(AEnemy* Enemy)
{
    if (bStopped ||
        !Waves.IsValidIndex(CurrentWaveIndex) ||
        bWaitingForNextWave ||
        !IsValid(Enemy))
    {
        return false;
    }

    const TWeakObjectPtr<AEnemy> EnemyKey(Enemy);

    // 같은 적을 중복 등록하지 않음
    if (ActiveEnemies.Contains(EnemyKey))
    {
        return false;
    }

    Enemy->bWaveCountReserved = true;
    Enemy->WaveSpawner = this;
    ActiveEnemies.Add(EnemyKey);
    AliveEnemyCount = ActiveEnemies.Num();

    Enemy->OnDestroyed.AddUniqueDynamic(
        this,
        &AEnemySpawner::HandleEnemyDestroyed
    );
    return true;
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

    UE_LOG(
        LogTemp,
        Log,
        TEXT("Wave %d completed."),
        CurrentWaveNumber
    );

    OnWaveCompleted(CurrentWaveNumber);

    if (CurrentWaveIndex == Waves.Num() - 1)
    {
        OnAllWavesCompleted();
    }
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
