#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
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

	// 보유한 증강의 효과 합계 (세트 배율 포함, 0.15 = 15%)
	UFUNCTION(BlueprintPure, Category = "T10|Augment")
	float GetEffectValue(ET10AugmentEffect Effect) const;

	UFUNCTION(BlueprintCallable, Category = "T10|Augment")
	int32 RollSummonStar() const;

	UFUNCTION(BlueprintPure, Category = "T10|Augment")
	int32 GetOwnedCountInGroup(ET10AugmentGroup Group) const;

	UFUNCTION(BlueprintPure, Category = "T10|Augment")
	TArray<FT10AugmentData> GetOwnedAugments() const { return OwnedAugments; }

	// 증강을 얻은 순간 바뀌어야 하는 효과(사거리, 본진 HP 등)용
	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnAugmentAcquired OnAugmentAcquired;

private:
	UFUNCTION()
	void HandlePhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase);

	void BuildTempAugmentPool();
	void RollOptions();
	void CloseSelection();
	void NotifySelectionComplete();
	void GrantManaInterest();

	// 같은 그룹 보유 수에 따른 배율 (1개 1.0, 2개 1.2, 3개 1.5)
	float GetGroupMultiplier(ET10AugmentGroup Group) const;
	bool IsOwned(FName AugmentId) const;

	UPROPERTY()
	TArray<FT10AugmentData> AugmentPool;

	UPROPERTY()
	TArray<FT10AugmentData> CurrentOptions;

	UPROPERTY()
	TArray<FT10AugmentData> OwnedAugments;

	UPROPERTY()
	TObjectPtr<UT10AugmentSelectWidget> SelectWidget;
};
