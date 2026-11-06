#include "GameMode/T10GameModeBase.h"
#include "GameState/T10GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Controller/T10PlayerController.h"
#include "GameInstance/T10GameInstance.h"

AT10GameModeBase::AT10GameModeBase()
{
	GameStateClass = AT10GameStateBase::StaticClass();
	PlayerControllerClass = AT10PlayerController::StaticClass();
	DefaultPawnClass = nullptr;
}

void AT10GameModeBase::BeginPlay()
{
	Super::BeginPlay();

	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	const FName StageId = ResolveStageId();
	UE_LOG(LogTemp, Log, TEXT("Stage: %s"), *StageId.ToString());
	// TODO: DataTable 생기면 StageId로 행 찾아서 Init 값 대체

	GS->InitWave(MaxWave);
	GS->InitBaseHP(InitialBaseHP);
	GS->InitMana(InitialMana);
	GS->SetRemainingEnemyCount(0);
	GS->SetPhase(ET10GamePhase::Preparing);
}

void AT10GameModeBase::RequestStartWave()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || GS->GetPhase() != ET10GamePhase::Preparing)
	{
		return;
	}

	bIsSpawnFinished = false;
	GS->SetRemainingEnemyCount(0);
	GS->SetWave(GS->GetCurrentWave() + 1);
	GS->SetPhase(ET10GamePhase::InWave);
}

void AT10GameModeBase::CompleteAugmentSelect()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || GS->GetPhase() != ET10GamePhase::AugmentSelect)
	{
		return;
	}

	GS->SetPhase(ET10GamePhase::Preparing);
}

void AT10GameModeBase::NotifyEnemySpawned()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || GS->GetPhase() != ET10GamePhase::InWave)
	{
		return;
	}

	GS->SetRemainingEnemyCount(GS->GetRemainingEnemyCount() + 1);
}

void AT10GameModeBase::NotifySpawnFinished()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || GS->GetPhase() != ET10GamePhase::InWave)
	{
		return;
	}

	bIsSpawnFinished = true;
	CheckWaveClear();
}

void AT10GameModeBase::NotifyEnemyKilled()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || GS->GetPhase() != ET10GamePhase::InWave)
	{
		return;
	}

	GS->SetRemainingEnemyCount(GS->GetRemainingEnemyCount() - 1);
	CheckWaveClear();
}

void AT10GameModeBase::NotifyEnemyReachedBase(int32 Damage)
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || GS->GetPhase() != ET10GamePhase::InWave)
	{
		return;
	}

	GS->SetRemainingEnemyCount(GS->GetRemainingEnemyCount() - 1);
	GS->SetBaseHP(GS->GetBaseHP() - FMath::Max(0, Damage));

	// 패배 체크가 클리어 체크보다 먼저
	if (GS->GetBaseHP() <= 0)
	{
		ApplyGameSpeed(1.0f);
		GS->SetPhase(ET10GamePhase::Defeat);
		return;
	}

	CheckWaveClear();
}

void AT10GameModeBase::CheckWaveClear()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	if (bIsSpawnFinished && GS->GetRemainingEnemyCount() == 0)
	{
		HandleWaveCleared();
	}
}

void AT10GameModeBase::HandleWaveCleared()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	const int32 ClearedWave = GS->GetCurrentWave();

	if (ClearedWave >= GS->GetMaxWave())
	{
		ApplyGameSpeed(1.0f);
		GS->SetPhase(ET10GamePhase::Victory);
	}
	else if (IsAugmentWave(ClearedWave))
	{
		GS->SetPhase(ET10GamePhase::AugmentSelect);
	}
	else
	{
		GS->SetPhase(ET10GamePhase::Preparing);
	}
}

bool AT10GameModeBase::IsAugmentWave(int32 Wave)const
{
	return AugmentWaves.Contains(Wave);
}

void AT10GameModeBase::RequestToggleGameSpeed()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || IsGameOverPhase(GS->GetPhase()))
	{
		return;
	}

	const bool bIsNormalSpeed = FMath::IsNearlyEqual(GS->GetGameSpeed(), 1.0f);
	ApplyGameSpeed(bIsNormalSpeed ? FastGameSpeed : 1.0f);
}

void AT10GameModeBase::RequestTogglePause()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || IsGameOverPhase(GS->GetPhase()))
	{
		return;
	}

	const bool bNewPaused = !GS->GetIsPaused();
	UGameplayStatics::SetGamePaused(this, bNewPaused);
	GS->SetPaused(bNewPaused);
}

void AT10GameModeBase::ApplyGameSpeed(float NewSpeed)
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	UGameplayStatics::SetGlobalTimeDilation(this, NewSpeed);
	GS->SetGameSpeed(NewSpeed); 

	UE_LOG(LogTemp, Log, TEXT("GameSpeed: %.1f (TimeDilation: %.1f)"),
		NewSpeed, UGameplayStatics::GetGlobalTimeDilation(this));
}

bool AT10GameModeBase::IsGameOverPhase(ET10GamePhase Phase) const
{
	return Phase == ET10GamePhase::None
		|| Phase == ET10GamePhase::Victory
		|| Phase == ET10GamePhase::Defeat;
}

FName AT10GameModeBase::ResolveStageId() const
{
	const UT10GameInstance* GI = GetGameInstance<UT10GameInstance>();
	if (GI && !GI->GetSelectedStageId().IsNone())
	{
		return GI->GetSelectedStageId();
	}
	
	// 메뉴를 안 거치고 인게임 레벨을 바로 PIE 한 경우
	return DefaultStageId;
}