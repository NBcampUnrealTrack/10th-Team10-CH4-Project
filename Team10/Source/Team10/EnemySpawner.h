// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "GameMode/T10GameModeBase.h"
#include "EnemySpawner.generated.h"

class AEnemy;
class AEnemyPath;

// 한 종류의 몬스터를 생성하는 설정
USTRUCT(BlueprintType)
struct FEnemySpawnGroup
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
    TSubclassOf<AEnemy> EnemyClass;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn",
        meta = (ClampMin = "1"))
    int32 Count = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn",
        meta = (ClampMin = "0.01"))
    float SpawnInterval = 1.0f;

    // 이전 그룹의 생성 완료 후 이 그룹을 시작하기까지의 시간
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn",
        meta = (ClampMin = "0.0"))
    float DelayBeforeGroup = 0.0f;
};

// 웨이브 하나의 설정
USTRUCT(BlueprintType)
struct FEnemyWave
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
    TArray<FEnemySpawnGroup> SpawnGroups;

    // 이 웨이브의 적이 전부 제거된 후 다음 웨이브까지의 시간
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave",
        meta = (ClampMin = "0.0"))
    float NextWaveDelay = 5.0f;
};

UCLASS()
class TEAM10_API AEnemySpawner : public AActor
{
    GENERATED_BODY()

public:
    AEnemySpawner();

    // 분열 또는 보스 소환으로 생성한 적도 이 함수로 등록
    UFUNCTION(BlueprintCallable, Category = "Wave")
    void RegisterEnemy(AEnemy* Enemy);

protected:
    virtual void BeginPlay() override;

    virtual void EndPlay(
        const EEndPlayReason::Type EndPlayReason
    ) override;

    // 배열 0번이 1웨이브
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
    TArray<FEnemyWave> Waves;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Spawn")
    TObjectPtr<AEnemyPath> Path;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave",
        meta = (ClampMin = "0.0"))
    float InitialDelay = 3.0f;

    // 게임에서 표시할 웨이브 번호. 시작 전에는 0
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Wave")
    int32 CurrentWaveNumber = 0;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Wave")
    int32 AliveEnemyCount = 0;

    // 나중에 UI 또는 게임모드와 연결할 수 있는 이벤트
    UFUNCTION(BlueprintImplementableEvent, Category = "Wave")
    void OnWaveStarted(int32 WaveNumber);

    UFUNCTION(BlueprintImplementableEvent, Category = "Wave")
    void OnWaveCompleted(int32 WaveNumber);

    UFUNCTION(BlueprintImplementableEvent, Category = "Wave")
    void OnAllWavesCompleted();

private:
    friend class AEnemy;
    bool ValidateSettings() const;

    // 삭제 void StartNextWave();
    // 삭제 void ScheduleNextWave(float Delay);
    void StartCurrentGroup();
    void SpawnNextEnemy();
    bool TrackEnemy(AEnemy* Enemy);
    void CheckWaveComplete();
    void StopSpawner(const FString& Reason);

    void StartWave(int32 WaveNumber);

    UFUNCTION()
    void HandleEnemyDestroyed(AActor* DestroyedActor);

    // 추가 
    UFUNCTION()
    void HandlePhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase);
    // 추가 
    AT10GameModeBase* GetT10GameMode() const;

    int32 CurrentWaveIndex = INDEX_NONE;
    int32 CurrentGroupIndex = 0;
    int32 SpawnedCountInGroup = 0;

    bool bAllGroupsSpawned = false;
    bool bWaitingForNextWave = false;
    bool bStopped = false;

    TSet<TWeakObjectPtr<AEnemy>> ActiveEnemies;

    FTimerHandle SpawnTimerHandle;
    FTimerHandle WaveTimerHandle;
};