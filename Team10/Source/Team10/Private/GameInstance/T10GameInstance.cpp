#include "GameInstance/T10GameInstance.h"
#include "Kismet/GameplayStatics.h"

void UT10GameInstance::StartStage(FName StageId, FName LevelName)
{
	if (StageId.IsNone() || LevelName.IsNone())
	{
		UE_LOG(LogTemp, Warning, TEXT("UT10GameInstance::StartStage: StageId Or LevelName Empty"));
		return;
	}

	SelectedStageId = StageId;
	UGameplayStatics::OpenLevel(this, LevelName);
}