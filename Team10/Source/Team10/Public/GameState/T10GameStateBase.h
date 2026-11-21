#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "GameMode/T10GamePhase.h"
#include "DataTable/T10TimeOfDayData.h"
#include "T10GameStateBase.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FT10OnPhaseChanged, ET10GamePhase, NewPhase, ET10GamePhase, OldPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FT10OnWaveChanged, int32, CurrentWave, int32, MaxValue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FT10OnBaseHPChanged, int32, CurrentHP, int32, MaxHP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FT10OnManaChanged, int32, CurrentMana);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FT10OnRemainingEnemyChanged, int32, RemainingEnemyCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FT10OnGameSpeedChanged, float, NewSpeed);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FT10OnPausedChanged, bool, bNetPaused);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FT10OnTimeOfDayChanged, ET10TimeOfDay, NewTimeOfDay);

UCLASS()
class TEAM10_API AT10GameStateBase : public AGameStateBase
{
	GENERATED_BODY()

	friend class AT10GameModeBase;
	
public:
	AT10GameStateBase();

	bool IsPaused() const
	{
		return bIsPaused;
	}


#pragma region Getter

	// Getter

	UFUNCTION(BlueprintPure, Category = "T10|Phase")
	ET10GamePhase GetPhase() const { return Phase; }

	UFUNCTION(BlueprintPure, Category = "T10|Phase")
	bool CanSummon() const;

	UFUNCTION(BlueprintPure, Category = "T10|Wave")
	int32 GetCurrentWave() const { return CurrentWave; }

	UFUNCTION(BlueprintPure, Category = "T10|Wave")
	int32 GetMaxWave() const { return MaxWave; }

	UFUNCTION(BlueprintPure, Category = "T10|Wave")
	int32 GetRemainingEnemyCount() const { return RemainingEnemyCount; }

	UFUNCTION(BlueprintPure, Category = "T10|Base")
	int32 GetBaseHP() const { return BaseHP; }

	UFUNCTION(BlueprintPure, Category = "T10|Base")
	int32 GetMaxBaseHP() const { return MaxBaseHP; }

	UFUNCTION(BlueprintPure, Category = "T10|Mana")
	int32 GetMana() const { return Mana; }

	static constexpr int32 MaxMana = 500;

	UFUNCTION(BlueprintPure, Category = "T10|Team")
	float GetGameSpeed() const { return GameSpeed; }

	UFUNCTION(BlueprintPure, Category = "T10|Team")
	bool GetIsPaused() const { return bIsPaused; }

	UFUNCTION(BlueprintPure, Category = "T10|TimeOfDay")
	ET10TimeOfDay GetTimeOfDay() const { return TimeOfDay; }

	UFUNCTION(BlueprintPure, Category = "T10|TimeOfDay")
	FT10TimeOfDayData GetTimeOfDayData() const { return TimeOfDayData; }

	UFUNCTION(BlueprintPure, Category = "T10|TimeOfDay")
	float GetWaveElapsedTime() const;
	
	UFUNCTION(BlueprintPure, Category = "T10|TimeOfDayData")
	float GetCurrentTowerAttackSpeedBonus() const;

	UFUNCTION(BlueprintPure, Category = "T10|Modifier")
	float GetTowerAttackSpeedMultiplier() const;

	UFUNCTION(BlueprintPure, Category = "T10|Modifier")
	float GetEnemyHPMultiplier() const;

	UFUNCTION(BlueprintPure, Category = "T10|Modifier")
	float GetEnemyMoveSpeedMultiplier() const;

	UFUNCTION(BlueprintPure, Category = "T10|Modifier")
	float GetKillManaMultiplier() const;

#pragma endregion

#pragma region Mana

	// 마력 (외부 호출 허용)

	UFUNCTION(BlueprintCallable, Category = "T10|Mana")
	bool TrySpendMana(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "T10|Mana")
	void AddMana(int32 Amount);
#pragma endregion

#pragma region Delegate

	// Delegate

	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnPhaseChanged OnPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnWaveChanged OnWaveChanged;

	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnBaseHPChanged OnBaseHPChanged;

	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnManaChanged OnManaChanged;

	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnRemainingEnemyChanged OnRemainingEnemyChanged;

	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnGameSpeedChanged OnGameSpeedChanged;

	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnPausedChanged OnPausedChanged;

	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnTimeOfDayChanged OnTimeOfDayChanged;

#pragma endregion

private:
#pragma region Setter
	
	// Setter (AT10GameMode 전용)

	void SetPhase(ET10GamePhase NewPhase);
	void SetWave(int32 NewWave);
	void InitWave(int32 InMaxWave);
	void InitBaseHP(int32 InMaxHP);
	void SetBaseHP(int32 NewHP);
	void InitMana(int32 InMana);
	void SetRemainingEnemyCount(int32 NewCount);
	void SetGameSpeed(float NewSpeed);
	void SetPaused(bool bNewPaused);
	void SetTimeOfDay(ET10TimeOfDay NewTimeOfDay, const FT10TimeOfDayData& NewData);
	void MarkWaveStart();

public:

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	ET10GamePhase Phase = ET10GamePhase::None;

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	int32 CurrentWave = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	int32 MaxWave = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	int32 RemainingEnemyCount = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	int32 BaseHP = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	int32 MaxBaseHP = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	int32 Mana = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	float GameSpeed = 1.0f;

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	bool bIsPaused = false;

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	ET10TimeOfDay TimeOfDay = ET10TimeOfDay::None;

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	FT10TimeOfDayData TimeOfDayData;

	float WaveStartTime = 0.0f;

#pragma endregion

};
