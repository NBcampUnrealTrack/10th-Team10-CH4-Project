#include "GameState/T10GameStateBase.h"
#include "GameMode/T10GamePhase.h"
#include "DataTable/T10TimeOfDayData.h"

AT10GameStateBase::AT10GameStateBase()
{

}

bool AT10GameStateBase::CanSummon() const
{
	return Phase == ET10GamePhase::Preparing || Phase == ET10GamePhase::InWave;
}

bool AT10GameStateBase::TrySpendMana(int32 Amount)
{
	if (Amount <= 0 || Mana < Amount)
	{
		return false;
	}

	Mana -= Amount;
	OnManaChanged.Broadcast(Mana);
	return true;
}

void AT10GameStateBase::AddMana(int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}

	Mana += Amount;
	OnManaChanged.Broadcast(Mana);
}

void AT10GameStateBase::SetPhase(ET10GamePhase NewPhase)
{
	if (Phase == NewPhase)
	{
		return;
	}

	const ET10GamePhase OldPhase = Phase;
	Phase = NewPhase;
	OnPhaseChanged.Broadcast(NewPhase, OldPhase);
}

void AT10GameStateBase::InitWave(int32 InMaxWave)
{
	MaxWave = FMath::Max(1, InMaxWave);
	CurrentWave = 0;
	OnWaveChanged.Broadcast(CurrentWave, MaxWave);
}

void AT10GameStateBase::SetWave(int32 NewWave)
{
	CurrentWave = FMath::Clamp(NewWave, 0, MaxWave);
	OnWaveChanged.Broadcast(CurrentWave, MaxWave);
}

void AT10GameStateBase::InitBaseHP(int32 InMaxHP)
{
	MaxBaseHP = FMath::Max(1, InMaxHP);
	BaseHP = MaxBaseHP;
	OnBaseHPChanged.Broadcast(BaseHP, MaxBaseHP);
}

void AT10GameStateBase::SetBaseHP(int32 NewHP)
{
	BaseHP = FMath::Clamp(NewHP, 0, MaxBaseHP);
	OnBaseHPChanged.Broadcast(BaseHP, MaxBaseHP);
}

void AT10GameStateBase::InitMana(int32 InMana)
{
	Mana = FMath::Max(0, InMana);
	OnManaChanged.Broadcast(Mana);
}

void AT10GameStateBase::SetRemainingEnemyCount(int32 NewCount)
{
	RemainingEnemyCount = FMath::Max(0, NewCount);
	OnRemainingEnemyChanged.Broadcast(RemainingEnemyCount);
}

void AT10GameStateBase::SetGameSpeed(float NewSpeed)
{
	GameSpeed = NewSpeed;
	OnGameSpeedChanged.Broadcast(GameSpeed);
}

void AT10GameStateBase::SetPaused(bool bNewPaused)
{
	if (bIsPaused == bNewPaused)
	{
		return;
	}

	bIsPaused = bNewPaused;
	OnPausedChanged.Broadcast(bIsPaused);
}

float AT10GameStateBase::GetWaveElapsedTime() const
{
	if (Phase != ET10GamePhase::InWave)
	{
		return 0.0f;
	}

	return GetWorld()->GetTimeSeconds() - WaveStartTime;
}

float AT10GameStateBase::GetCurrentTowerAttackSpeedBonus() const
{
	if (Phase != ET10GamePhase::InWave)
	{
		return 0.0f;
	}

	if (GetWaveElapsedTime() > TimeOfDayData.TowerAttackSpeedBonusDuration)
	{
		return 0.0f;
	}

	return TimeOfDayData.TowerAttackSpeedBonus;
}

void AT10GameStateBase::SetTimeOfDay(ET10TimeOfDay NewTimeOfDay, const FT10TimeOfDayData& NewData)
{
	TimeOfDay = NewTimeOfDay;
	TimeOfDayData = NewData;
	OnTimeOfDayChanged.Broadcast(TimeOfDay);
}

void AT10GameStateBase::MarkWaveStart()
{
	WaveStartTime = GetWorld()->GetTimeSeconds();
}