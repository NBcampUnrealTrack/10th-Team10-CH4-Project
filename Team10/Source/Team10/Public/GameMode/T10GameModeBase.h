#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameMode/T10GamePhase.h"
#include "DataTable/T10TimeOfDayData.h"
#include "T10GameModeBase.generated.h"

class ATargetPoint;
class UAudioComponent;
class USoundWave;
class UParticleSystem;
class UParticleSystemComponent;


UCLASS()
class TEAM10_API AT10GameModeBase : public AGameModeBase
{
	GENERATED_BODY()
	
public:
	AT10GameModeBase();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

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
	void NotifyWaveEnemiesScheduled(int64 Count);
	void UpdateWaveMusic(bool bContainsBoss);
	void FadeOutResultMusic(float Duration);

	UFUNCTION(BlueprintCallable, Category = "T10|Enemy")
	void NotifySpawnFinished();

	UFUNCTION(BlueprintCallable, Category = "T10|Enemy")
	void NotifyEnemyKilled(int ManaReward);

	UFUNCTION(BlueprintCallable, Category = "T10|Enemy")
	void NotifyEnemyReachedBase(int32 Damage);

private:
	friend class AEnemy;
	void ResolveEnemyKill(int32 RewardMana, int32 ResolvedCount);
	void ResolveEnemyAtBase(int32 Damage, int32 ResolvedCount);
	void GrantKillMana(int32 BaseReward);
#pragma endregion

private:
	friend class UT10GameInstance;
	void StartStagePhase();
	void PlayStageMusic(USoundWave* Track);
	void StopStageMusic(float FadeSeconds = 0.0f);
	void PlayStageResult(USoundWave* Sound);

	UPROPERTY()
	TObjectPtr<USoundWave> BattleMusic;

	UPROPERTY()
	TObjectPtr<USoundWave> MidBossMusic;

	UPROPERTY()
	TObjectPtr<USoundWave> ClearSound;

	UPROPERTY()
	TObjectPtr<USoundWave> DefeatSound;

	UPROPERTY()
	TObjectPtr<USoundWave> ResultMusic;

	UPROPERTY()
	TObjectPtr<USoundWave> DefeatMusic;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ResultMusicComponent;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> StageMusicComponent;

	UPROPERTY(Transient)
	TObjectPtr<USoundWave> CurrentMusic;


	void CheckWaveClear();
	void HandleWaveCleared();
	bool IsAugmentWave(int32 Wave) const;
	void ApplyGameSpeed(float NewSpeed);
	bool IsGameOverPhase(ET10GamePhase Phase) const;
	void SetupTimeOfDay();
	void AddNightPlacementLighting();
	void UpdateNightPlacementLighting();

	struct FNightPlacementGlow
	{
		TWeakObjectPtr<ATargetPoint> PlacementPoint;
		TWeakObjectPtr<UParticleSystemComponent> Fireflies;
		float Amount = -1.0f;
	};

	TArray<FNightPlacementGlow> NightPlacementGlows;
	FTimerHandle NightPlacementGlowTimerHandle;

	UPROPERTY()
	TObjectPtr<UParticleSystem> NightFireflyEffect;

	FName CurrentStageId = NAME_None;
#pragma region SettingValue

	// 설정값 (BP_T10GameMode에서 입력)
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	int32 MaxWave = 0;
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	int32 InitialBaseHP = 0;
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	int32 InitialMana = 200;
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
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	bool bAugmentAtStart = false;

	// Game seconds spent preparing before each automatic wave start.
	UPROPERTY(EditDefaultsOnly, Category = "T10|Config", meta = (ClampMin = "0.01"))
	float AutoWaveStartDelay = 3.0f;

	FTimerHandle AutoWaveStartTimerHandle;

	bool bIsSpawnFinished = false;
	FName ResolveStageId() const;
#pragma endregion

#pragma region Mana
private:
	UFUNCTION()
	void HandlePhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase);
	UFUNCTION()
	void HandleManaRegenTick();

	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	int32 ManaPerSecond = 0;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	int32 WaveClearMana = 0;

	FTimerHandle ManaRegenTimerHandle;
#pragma endregion

};
