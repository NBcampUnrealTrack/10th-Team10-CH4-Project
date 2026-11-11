#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "T10GameInstance.generated.h"

UCLASS()
class TEAM10_API UT10GameInstance : public UGameInstance
{
	GENERATED_BODY()
	
public:
	UFUNCTION(BlueprintCallable, Category = "T10|Stage")
	void StartStage(FName StageId, FName LevelName);

	UFUNCTION(BlueprintPure, Category = "T10|Stage")
	FName GetSelectedStageId() const { return SelectedStageId; }

	// 스테이지 재 시작
	UFUNCTION(BlueprintCallable, Category = "T10|Stage")
	void RestartStage();

	// 메뉴 레벨로 이동
	UFUNCTION(BlueprintCallable, Category = "T10|Stage")
	void ReturnToMainMenu();

	UFUNCTION(BlueprintCallable, Category = "T10|Stage")
	void MarkStageCleared(FName StageId);

	UFUNCTION(BlueprintCallable, Category = "T10|Stage")
	bool IsStageCleared(FName StageId) const { return ClearedStageIds.Contains(StageId); }

private:
	// 선택한 스테이지 ID (정보)
	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	FName SelectedStageId = NAME_None; 

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	FName SelectedLevelName = NAME_None;

	// TSet => 중복 허용 x -> 같은 스테이지를 여러 번 클리어해도 하나의 Level Name만 저장됨
	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	TSet<FName> ClearedStageIds;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	FName MainMenuLevelName = NAME_None;

	
};
