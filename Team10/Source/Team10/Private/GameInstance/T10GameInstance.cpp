#include "GameInstance/T10GameInstance.h"
#include "Kismet/GameplayStatics.h"

// 스테이지 선택 화면
// UI 연결 필요
void UT10GameInstance::StartStage(FName StageId, FName LevelName)
{
	if (StageId.IsNone() || LevelName.IsNone())
	{
		UE_LOG(LogTemp, Warning, TEXT("UT10GameInstance::StartStage: StageId Or LevelName Empty"));
		return;
	}

	SelectedStageId = StageId;
	SelectedLevelName = LevelName; // 재시작용으로 기억
	UGameplayStatics::OpenLevel(this, LevelName);
}

// 스테이지 재 시작
void UT10GameInstance::RestartStage()
{
	StartStage(SelectedStageId, SelectedLevelName);
}

// 메인레벨로 이동
void UT10GameInstance::RetrunToMainMenu()
{
	if (MainMenuLevelName.IsNone())
	{
		UE_LOG(LogTemp, Warning, TEXT("ReturnToMainMenu: MainMenuLevelName 미지정"));
		return;
	}

	UGameplayStatics::OpenLevel(this, MainMenuLevelName);
}

// 스테이지 클리어 기록
void UT10GameInstance::MarkStageCleared(FName StageId)
{
	if (StageId.IsNone())
	{
		return;
	}

	ClearedStageIds.Contains(StageId);
}