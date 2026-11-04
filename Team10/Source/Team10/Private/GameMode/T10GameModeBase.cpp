#include "GameMode/T10GameModeBase.h"
#include "GameState/T10GameStateBase.h"

AT10GameModeBase::AT10GameModeBase()
{
	GameStateClass = AT10GameStateBase::StaticClass();
}

void AT10GameModeBase::BeginPlay()
{
	Super::BeginPlay();

	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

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