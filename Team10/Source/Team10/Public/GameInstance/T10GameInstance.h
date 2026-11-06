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

private:
	// 선택한 스테이지 ID (정보)
	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	FName SelectedStageId = NAME_None; 
};
