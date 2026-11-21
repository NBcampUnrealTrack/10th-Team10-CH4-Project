#include "GameState/T10GameStateBase.h"
#include "GameMode/T10GamePhase.h"
#include "DataTable/T10TimeOfDayData.h"
#include "UI/T10TitleWidget.h"
#include "UI/T10StageWidget.h"
#include "UI/T10HUDWidget.h"
#include "UI/T10GameOverWidget.h"
#include "UI/T10GameClearWidget.h"

AT10GameStateBase::AT10GameStateBase()
{

}

// 소환
// 타워 연결 필요
bool AT10GameStateBase::CanSummon() const
{
	return Phase == ET10GamePhase::Preparing || Phase == ET10GamePhase::InWave;
}

// 마나 사용 트라이
// UI 연결 필요
// 타워 연결 필요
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

// 마나 획득
// UI 연결 필요
void AT10GameStateBase::AddMana(int32 Amount)
{
	if (Amount <= 0 || Mana >= MaxMana)
	{
		return;
	}

	Mana += FMath::Min(Amount, MaxMana - Mana);
	OnManaChanged.Broadcast(Mana);
}

// 페이즈 세팅 (옛 페이즈 -> 새로운 페이즈)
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

// 웨이브 초기화
void AT10GameStateBase::InitWave(int32 InMaxWave)
{
	MaxWave = FMath::Max(1, InMaxWave);
	
	// 웨이브는 시작 시 +1이 되기 때문에 0으로 초기화
	CurrentWave = 0; 
	OnWaveChanged.Broadcast(CurrentWave, MaxWave);
}

// 현재 웨이브 저장
void AT10GameStateBase::SetWave(int32 NewWave)
{
	CurrentWave = FMath::Clamp(NewWave, 0, MaxWave);
	OnWaveChanged.Broadcast(CurrentWave, MaxWave);
}

// 기본 체력 초기화
void AT10GameStateBase::InitBaseHP(int32 InMaxHP)
{
	MaxBaseHP = FMath::Max(1, InMaxHP);
	BaseHP = MaxBaseHP;
	OnBaseHPChanged.Broadcast(BaseHP, MaxBaseHP);
}

// 현재 체력 저장 
void AT10GameStateBase::SetBaseHP(int32 NewHP)
{
	BaseHP = FMath::Clamp(NewHP, 0, MaxBaseHP);
	OnBaseHPChanged.Broadcast(BaseHP, MaxBaseHP);
}

// 마나 초기화
void AT10GameStateBase::InitMana(int32 InMana)
{
	Mana = FMath::Clamp(InMana, 0, MaxMana);
	OnManaChanged.Broadcast(Mana);
}

// 남아 있는 적 수 저장
void AT10GameStateBase::SetRemainingEnemyCount(int32 NewCount)
{
	RemainingEnemyCount = FMath::Max(0, NewCount);
	OnRemainingEnemyChanged.Broadcast(RemainingEnemyCount);
}

// 게임 속도 저장
void AT10GameStateBase::SetGameSpeed(float NewSpeed)
{
	GameSpeed = NewSpeed;
	OnGameSpeedChanged.Broadcast(GameSpeed);
}

// 게임 정지 상태 저장
void AT10GameStateBase::SetPaused(bool bNewPaused)
{
	if (bIsPaused == bNewPaused)
	{
		return;
	}

	bIsPaused = bNewPaused;
	OnPausedChanged.Broadcast(bIsPaused);
}

// 현재 웨이브가 시작된 지 몇 초 지났는지 알려줌
float AT10GameStateBase::GetWaveElapsedTime() const
{
	if (Phase != ET10GamePhase::InWave)
	{
		return 0.0f;
	}

	return GetWorld()->GetTimeSeconds() - WaveStartTime;
}

// 타워 보너스 공격 속도 반환 (날씨 - 아침)
// 타워 연결 필요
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

// 날씨 저장
void AT10GameStateBase::SetTimeOfDay(ET10TimeOfDay NewTimeOfDay, const FT10TimeOfDayData& NewData)
{
	TimeOfDay = NewTimeOfDay;
	TimeOfDayData = NewData;
	OnTimeOfDayChanged.Broadcast(TimeOfDay);
}

// 웨이브가 시작되는 순간의 게임 시간을 기록
void AT10GameStateBase::MarkWaveStart()
{
	WaveStartTime = GetWorld()->GetTimeSeconds();
}

// 타워 공격 속도 배율 (날씨 - 아침: 웨이브 시작 후 일정 시간만)
// 타워 연결 필요
float AT10GameStateBase::GetTowerAttackSpeedMultiplier() const
{
	return 1.0f + GetCurrentTowerAttackSpeedBonus();
}

// 적 체력 배율 (날씨 - 오후)
// 적 연결 필요
float AT10GameStateBase::GetEnemyHPMultiplier() const
{
	return 1.0f + TimeOfDayData.EnemyHPBonus;
}

// 적 이동 속도 배율 (새벽)
// 적 연결 필요
float AT10GameStateBase::GetEnemyMoveSpeedMultiplier() const
{
	return 1.0f + TimeOfDayData.EnemyMoveSpeedBonus;
}

// 적 처치 마력 배율 (새벽)
float AT10GameStateBase::GetKillManaMultiplier() const
{
	return 1.0f + TimeOfDayData.KillManaBonus;
}