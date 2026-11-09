#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameMode/T10GamePhase.h"
#include "DataTable/T10TimeOfDayData.h"
#include "T10GameModeBase.generated.h"


UCLASS()
class TEAM10_API AT10GameModeBase : public AGameModeBase
{
	GENERATED_BODY()
	
public:
	AT10GameModeBase();

protected:
	virtual void BeginPlay() override;

public:
#pragma region UI

	// UI 호출

	UFUNCTION(BlueprintCallable, Category = "T10|Wave")
	void RequestStartWave();

	UFUNCTION(BlueprintCallable, Category = "T10|Augment")
	void CompleteAugmentSelect();

	UFUNCTION(BlueprintCallable, Category = "T10|Time")
	void RequestToggleGameSpeed();

	UFUNCTION(BlueprintCallable, Category = "T10|Time")
	void RequestTogglePause();
#pragma endregion

#pragma region Enemy

	// 적/스포너 호출
	UFUNCTION(BlueprintCallable, Category = "T10|Enemy")
	void NotifyEnemySpawned();

	UFUNCTION(BlueprintCallable, Category = "T10|Enemy")
	void NotifySpawnFinished();

	UFUNCTION(BlueprintCallable, Category = "T10|Enemy")
	void NotifyEnemyKilled();

	UFUNCTION(BlueprintCallable, Category = "T10|Enemy")
	void NotifyEnemyReachedBase(int32 Damage);

#pragma endregion

private:
	void CheckWaveClear();
	void HandleWaveCleared();
	bool IsAugmentWave(int32 Wave) const;
	void ApplyGameSpeed(float NewSpeed);
	bool IsGameOverPhase(ET10GamePhase Phase) const;
	void SetupTimeOfDay();

#pragma region SettingValue

	// 설정값 (BP_T10GameMode에서 입력)
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	int32 MaxWave = 0;
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	int32 InitialBaseHP = 0;
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	int32 InitialMana = 0;
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	TArray<int32> AugmentWaves;
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	float FastGameSpeed = 2.0f;
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	FName DefaultStageId = NAME_None;
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	TObjectPtr<UDataTable> TimeOfDayTable;
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	ET10TimeOfDay ForcedTimeOfDay = ET10TimeOfDay::None;

	bool bIsSpawnFinished = false;
	FName ResolveStageId() const;
#pragma endregion

};
