#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameMode/T10GamePhase.h"
#include "T10StageStatsSubsystem.generated.h"

// 스테이지 한 판 동안의 처치 수와 얻은 마력을 모아 결과 화면에 보여 준다
// 다시하기는 레벨을 새로 열기 때문에 판마다 자동으로 0부터 시작
UCLASS()
class TEAM10_API UT10StageStatsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// 체력이 0이 되어 쓰러진 적 수 (본진 도달은 제외)
	UFUNCTION(BlueprintPure, Category = "T10|Stats")
	int32 GetEnemiesKilled() const { return EnemiesKilled; }

	// 시작 마력을 뺀, 게임 중에 늘어난 마력의 합 (쓴 마력은 빼지 않음)
	UFUNCTION(BlueprintPure, Category = "T10|Stats")
	int32 GetManaEarned() const { return ManaEarned; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UFUNCTION()
	void HandleManaChanged(int32 CurrentMana);

	UFUNCTION()
	void HandleEnemyDestroyed(AActor* DestroyedActor);

	void HandleActorSpawned(AActor* SpawnedActor);

	int32 EnemiesKilled = 0;
	int32 ManaEarned = 0;
	int32 LastMana = 0;
	FDelegateHandle ActorSpawnedHandle;
};
