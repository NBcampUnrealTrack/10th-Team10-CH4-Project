#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/TimerHandle.h"
#include "Augment/T10AugmentTypes.h"
#include "GameMode/T10GamePhase.h"
#include "T10AugmentSubsystem.generated.h"

class UT10AugmentSelectWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FT10OnAugmentAcquired, const FT10AugmentData&, Augment, int32, GroupCount);

// 게임모드가 AugmentSelect 단계로 바뀌면 증강 선택 화면을 띄우고
// 선택이 끝나면 게임모드에 완료를 알린다
UCLASS()
class TEAM10_API UT10AugmentSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UT10AugmentSubsystem();
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

public:
	// 선택지를 뽑아 선택 화면 표시
	void OpenSelection();

	// 보유 증강과 효과 합계를 화면과 로그에 출력
	void PrintStatus() const;

	// 선택 화면에서 호출
	UFUNCTION(BlueprintCallable, Category = "T10|Augment")
	void SelectAugment(int32 OptionIndex);
	bool CanRefreshOption(int32 OptionIndex) const;
	void RefreshOption(int32 OptionIndex);

	// 보유한 증강의 효과 합계 (세트 배율 포함, 0.15 = 15%)
	UFUNCTION(BlueprintPure, Category = "T10|Augment")
	float GetEffectValue(ET10AugmentEffect Effect) const;

	UFUNCTION(BlueprintPure, Category = "T10|Augment")
	int32 GetOwnedCountInGroup(ET10AugmentGroup Group) const;

	UFUNCTION(BlueprintPure, Category = "T10|Augment")
	TArray<FT10AugmentData> GetOwnedAugments() const { return OwnedAugments; }

	// 뽑기 확률 증강이 적용된 소환 확률 (%), ★1 확률에서 차감
	UFUNCTION(BlueprintPure, Category = "T10|Augment|Summon")
	FT10SummonRates GetSummonRates() const;

	// 증강이 적용된 확률로 등급을 뽑음 (1~4)
	UFUNCTION(BlueprintCallable, Category = "T10|Augment|Summon")
	int32 RollSummonStar() const;

	// 재소환 기본 확률을 넘기면 안전장치, 대박의 기운이 적용된 확률을 돌려줌
	UFUNCTION(BlueprintPure, Category = "T10|Augment|Resummon")
	FT10ResummonRates GetResummonRates(const FT10ResummonRates& BaseRates) const;

	// 마력 절약이 적용된 재소환 비용
	UFUNCTION(BlueprintPure, Category = "T10|Augment|Resummon")
	int32 GetResummonCost(int32 BaseCost) const;

	// 증강을 얻은 순간 바뀌어야 하는 효과(사거리, 본진 HP 등)용
	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnAugmentAcquired OnAugmentAcquired;

	// 같은 그룹 보유 수에 따른 배율 (1개 1.0, 2개 1.2, 3개 1.5)
	UFUNCTION(BlueprintPure, Category = "T10|Augment")
	float GetGroupMultiplier(ET10AugmentGroup Group) const;
private:
	UPROPERTY()
	TObjectPtr<class USoundWave> AugmentConfirmSound;

	UFUNCTION()
	void HandlePhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase);

	UFUNCTION()
	void HandleBaseHPChanged(int32 CurrentHP, int32 MaxHP);

	UFUNCTION()
	void HandleEnemyDestroyed(AActor* DestroyedActor);

	void HandleActorSpawned(AActor* SpawnedActor);

	void BuildTempAugmentPool();
	void RollOptions();
	bool IsRefreshCandidate(FName AugmentId) const;
	void CloseSelection();
	void NotifySelectionComplete();

	// 마력 획득 증강
	void GrantManaInterest();
	void GrantWaveReward();
	int32 GrantMana(float Amount, float& Carry);

	// 본진 수호 증강
	void ApplyBaseMaxHP();
	void RepairBase();
	void AddBaseHP(int32 HealAmount, int32 MaxIncrease);
	void BroadcastBaseHP();

	// 날씨 증강: 웨이브 중에만 동작
	void StartWeatherTimers();
	void StopWeatherTimers();
	void TickShower();
	void TickLightning();
	void TickHeatWave();

	
	bool IsOwned(FName AugmentId) const;

	UPROPERTY()
	TArray<FT10AugmentData> AugmentPool;

	UPROPERTY()
	TArray<FT10AugmentData> CurrentOptions;

	TMap<int32, FName> RefreshedOptions;

	UPROPERTY()
	TArray<FT10AugmentData> OwnedAugments;

	UPROPERTY()
	TObjectPtr<UT10AugmentSelectWidget> SelectWidget;

	FTimerHandle ShowerTimerHandle;
	FTimerHandle LightningTimerHandle;
	FTimerHandle HeatWaveTimerHandle;

	FDelegateHandle ActorSpawnedHandle;

	// 증강 적용 전 본진 최대 HP와 직전 HP (피해량 계산용)
	int32 BaseMaxHPOriginal = 0;
	int32 LastBaseHP = 0;

	// 소수점 아래 보상이 사라지지 않도록 모아 두는 값
	float KillManaCarry = 0.0f;
	float WaveRewardCarry = 0.0f;
	float RepairCarry = 0.0f;
	float DamageReductionCarry = 0.0f;
};
