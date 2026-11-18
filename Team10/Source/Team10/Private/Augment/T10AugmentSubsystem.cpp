#include "Augment/T10AugmentSubsystem.h"
#include "Augment/T10AugmentSelectWidget.h"
#include "GameMode/T10GameModeBase.h"
#include "GameState/T10GameStateBase.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
	FT10AugmentData MakeAugment(FName AugmentId, const TCHAR* DisplayName, const TCHAR* Description,
		ET10AugmentGroup Group, ET10AugmentEffect Effect, float Value)
	{
		FT10AugmentData Data;
		Data.AugmentId = AugmentId;
		Data.DisplayName = FText::FromString(DisplayName);
		Data.Description = FText::FromString(Description);
		Data.Group = Group;
		Data.Effect = Effect;
		Data.Value = Value;
		return Data;
	}

	UT10AugmentSubsystem* FindAugmentSubsystem(UWorld* World)
	{
		return World ? World->GetSubsystem<UT10AugmentSubsystem>() : nullptr;
	}

	// 웨이브와 상관없이 선택 화면 테스트
	FAutoConsoleCommandWithWorld GT10AugmentTestCommand(
		TEXT("T10.Augment.Test"),
		TEXT("Open the augment select screen for testing."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UT10AugmentSubsystem* AugmentSubsystem = FindAugmentSubsystem(World))
			{
				AugmentSubsystem->OpenSelection();
			}
		}));

	// 보유 증강과 효과 합계 확인
	FAutoConsoleCommandWithWorld GT10AugmentStatusCommand(
		TEXT("T10.Augment.Status"),
		TEXT("Print owned augments and effect totals."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UT10AugmentSubsystem* AugmentSubsystem = FindAugmentSubsystem(World))
			{
				AugmentSubsystem->PrintStatus();
			}
		}));
}

void UT10AugmentSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	BuildTempAugmentPool();
}

void UT10AugmentSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	AT10GameStateBase* GS = InWorld.GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	GS->OnPhaseChanged.AddDynamic(this, &UT10AugmentSubsystem::HandlePhaseChanged);
}

void UT10AugmentSubsystem::Deinitialize()
{
	CloseSelection();

	Super::Deinitialize();
}

bool UT10AugmentSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

// 게임모드 단계 변경 시
void UT10AugmentSubsystem::HandlePhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase)
{
	// 웨이브 클리어: 웨이브 중이었다가 패배·승리가 아닌 단계로 넘어감
	const bool bWaveCleared = OldPhase == ET10GamePhase::InWave
		&& NewPhase != ET10GamePhase::Defeat
		&& NewPhase != ET10GamePhase::Victory;

	if (bWaveCleared)
	{
		GrantManaInterest();
	}

	if (NewPhase == ET10GamePhase::AugmentSelect)
	{
		OpenSelection();
	}
	else if (OldPhase == ET10GamePhase::AugmentSelect)
	{
		CloseSelection();
	}
}

void UT10AugmentSubsystem::OpenSelection()
{
	if (SelectWidget)
	{
		return;
	}

	RollOptions();

	// 남은 증강이 없으면 바로 다음 단계로
	if (CurrentOptions.IsEmpty())
	{
		NotifySelectionComplete();
		return;
	}

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}

	SelectWidget = CreateWidget<UT10AugmentSelectWidget>(PC, UT10AugmentSelectWidget::StaticClass());
	if (!SelectWidget)
	{
		return;
	}

	SelectWidget->SetupOptions(CurrentOptions);
	SelectWidget->AddToViewport(10);
}

void UT10AugmentSubsystem::PrintStatus() const
{
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("보유 증강 %d개"), OwnedAugments.Num()));

	for (const FT10AugmentData& Augment : OwnedAugments)
	{
		Lines.Add(FString::Printf(TEXT("- [%s] %s (그룹 %d개, x%.1f)"),
			*T10Augment::GetGroupDisplayName(Augment.Group).ToString(), *Augment.DisplayName.ToString(),
			GetOwnedCountInGroup(Augment.Group), GetGroupMultiplier(Augment.Group)));
	}

	const UEnum* EffectEnum = StaticEnum<ET10AugmentEffect>();
	for (int32 Index = 0; Index < EffectEnum->NumEnums() - 1; ++Index)
	{
		const ET10AugmentEffect Effect = static_cast<ET10AugmentEffect>(EffectEnum->GetValueByIndex(Index));
		const float Value = GetEffectValue(Effect);
		if (Effect != ET10AugmentEffect::None && !FMath::IsNearlyZero(Value))
		{
			Lines.Add(FString::Printf(TEXT("  %s: %.3f"), *EffectEnum->GetNameStringByIndex(Index), Value));
		}
	}

	for (const FString& Line : Lines)
	{
		UE_LOG(LogTemp, Log, TEXT("%s"), *Line);
	}

	// 화면 메시지는 새 메시지가 위에 쌓이므로 역순으로 출력
	if (GEngine)
	{
		for (int32 Index = Lines.Num() - 1; Index >= 0; --Index)
		{
			GEngine->AddOnScreenDebugMessage(-1, 8.0f, FColor::Cyan, Lines[Index]);
		}
	}
}

void UT10AugmentSubsystem::SelectAugment(int32 OptionIndex)
{
	if (!CurrentOptions.IsValidIndex(OptionIndex))
	{
		return;
	}

	const FT10AugmentData Picked = CurrentOptions[OptionIndex];
	OwnedAugments.Add(Picked);
	CurrentOptions.Reset();

	const int32 GroupCount = GetOwnedCountInGroup(Picked.Group);
	const FString Message = FString::Printf(TEXT("증강 획득: [%s] %s (그룹 %d개, 효과 합계 %.1f%%)"),
		*T10Augment::GetGroupDisplayName(Picked.Group).ToString(), *Picked.DisplayName.ToString(),
		GroupCount, GetEffectValue(Picked.Effect) * 100.0f);
	UE_LOG(LogTemp, Log, TEXT("%s"), *Message);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, Message);
	}

	OnAugmentAcquired.Broadcast(Picked, GroupCount);

	CloseSelection();
	NotifySelectionComplete();
}

float UT10AugmentSubsystem::GetEffectValue(ET10AugmentEffect Effect) const
{
	float Total = 0.0f;
	for (const FT10AugmentData& Augment : OwnedAugments)
	{
		if (Augment.Effect == Effect)
		{
			Total += Augment.Value * GetGroupMultiplier(Augment.Group);
		}
	}
	return Total;
}

int32 UT10AugmentSubsystem::RollSummonStar() const
{
	// Higher-star bonuses use the remaining 1-star probability.
	const float Star4Chance = 0.02f + GetEffectValue(ET10AugmentEffect::SummonStar4Chance);
	const float Star3Chance = 0.10f + GetEffectValue(ET10AugmentEffect::SummonStar3Chance);
	const float Star2Chance = 0.28f + GetEffectValue(ET10AugmentEffect::SummonStar2Chance);
	const float Roll = FMath::FRand();
	if (Roll < Star4Chance)
	{
		return 4;
	}
	if (Roll < Star4Chance + Star3Chance)
	{
		return 3;
	}
	if (Roll < Star4Chance + Star3Chance + Star2Chance)
	{
		return 2;
	}
	return 1;
}

int32 UT10AugmentSubsystem::GetOwnedCountInGroup(ET10AugmentGroup Group) const
{
	int32 Count = 0;
	for (const FT10AugmentData& Augment : OwnedAugments)
	{
		if (Augment.Group == Group)
		{
			++Count;
		}
	}
	return Count;
}

// 임시 증강 18종: 증강 DataTable 연결 전 테스트용
void UT10AugmentSubsystem::BuildTempAugmentPool()
{
	AugmentPool.Reset();

	// 날씨
	AugmentPool.Add(MakeAugment(TEXT("Shower"), TEXT("소나기"),
		TEXT("일반 적의 이동 속도가 10% 감소합니다."),
		ET10AugmentGroup::Weather, ET10AugmentEffect::EnemySlow, 0.1f));
	AugmentPool.Add(MakeAugment(TEXT("Lightning"), TEXT("낙뢰"),
		TEXT("10초마다 무작위 적 1기에게 타워 평균 공격력의 300% 피해를 줍니다."),
		ET10AugmentGroup::Weather, ET10AugmentEffect::Lightning, 3.0f));
	AugmentPool.Add(MakeAugment(TEXT("HeatWave"), TEXT("폭염"),
		TEXT("일반 적이 매초 최대 체력의 0.3% 피해를 받습니다."),
		ET10AugmentGroup::Weather, ET10AugmentEffect::HeatWave, 0.003f));

	// 마력 획득
	AugmentPool.Add(MakeAugment(TEXT("Bounty"), TEXT("현상금"),
		TEXT("적 처치 마력이 15% 증가합니다."),
		ET10AugmentGroup::Mana, ET10AugmentEffect::KillMana, 0.15f));
	AugmentPool.Add(MakeAugment(TEXT("WaveBonus"), TEXT("웨이브 수당"),
		TEXT("웨이브 클리어 보상이 20% 증가합니다."),
		ET10AugmentGroup::Mana, ET10AugmentEffect::WaveReward, 0.2f));
	AugmentPool.Add(MakeAugment(TEXT("ManaInterest"), TEXT("마력 이자"),
		TEXT("웨이브 클리어 시 보유 마력의 5%를 얻습니다. (최대 50)"),
		ET10AugmentGroup::Mana, ET10AugmentEffect::ManaInterest, 0.05f));

	// 타워
	AugmentPool.Add(MakeAugment(TEXT("SharpStrike"), TEXT("날카로운 일격"),
		TEXT("타워 공격력이 15% 증가합니다."),
		ET10AugmentGroup::Tower, ET10AugmentEffect::TowerDamage, 0.15f));
	AugmentPool.Add(MakeAugment(TEXT("RapidFire"), TEXT("속사"),
		TEXT("타워 공격 속도가 10% 증가합니다."),
		ET10AugmentGroup::Tower, ET10AugmentEffect::TowerAttackSpeed, 0.1f));
	AugmentPool.Add(MakeAugment(TEXT("WideSight"), TEXT("넓은 시야"),
		TEXT("타워 사거리가 10% 증가합니다."),
		ET10AugmentGroup::Tower, ET10AugmentEffect::TowerRange, 0.1f));

	// 뽑기 확률 (★1 확률에서 차감)
	AugmentPool.Add(MakeAugment(TEXT("LuckyScroll"), TEXT("행운의 소환서"),
		TEXT("소환 시 ★2 확률이 5%p 증가합니다."),
		ET10AugmentGroup::Summon, ET10AugmentEffect::SummonStar2Chance, 0.05f));
	AugmentPool.Add(MakeAugment(TEXT("RareScroll"), TEXT("희귀한 소환서"),
		TEXT("소환 시 ★3 확률이 3%p 증가합니다."),
		ET10AugmentGroup::Summon, ET10AugmentEffect::SummonStar3Chance, 0.03f));
	AugmentPool.Add(MakeAugment(TEXT("LegendScroll"), TEXT("전설의 소환서"),
		TEXT("소환 시 ★4 확률이 1%p 증가합니다."),
		ET10AugmentGroup::Summon, ET10AugmentEffect::SummonStar4Chance, 0.01f));

	// 재소환
	AugmentPool.Add(MakeAugment(TEXT("SafetyLock"), TEXT("안전장치"),
		TEXT("재소환 하락 확률이 5%p 줄고 유지 확률이 그만큼 증가합니다."),
		ET10AugmentGroup::Resummon, ET10AugmentEffect::ResummonSafety, 0.05f));
	AugmentPool.Add(MakeAugment(TEXT("ManaSaver"), TEXT("마력 절약"),
		TEXT("재소환 비용이 10% 감소합니다."),
		ET10AugmentGroup::Resummon, ET10AugmentEffect::ResummonCost, 0.1f));
	AugmentPool.Add(MakeAugment(TEXT("Jackpot"), TEXT("대박의 기운"),
		TEXT("재소환 성공 확률이 3%p 줄고 대성공 확률이 그만큼 증가합니다."),
		ET10AugmentGroup::Resummon, ET10AugmentEffect::ResummonJackpot, 0.03f));

	// 본진 수호
	AugmentPool.Add(MakeAugment(TEXT("SturdyWall"), TEXT("튼튼한 성벽"),
		TEXT("본진 최대 HP가 20% 증가합니다."),
		ET10AugmentGroup::Base, ET10AugmentEffect::BaseMaxHP, 0.2f));
	AugmentPool.Add(MakeAugment(TEXT("FieldRepair"), TEXT("응급 수리"),
		TEXT("웨이브 클리어 시 본진 최대 HP의 1%를 회복합니다."),
		ET10AugmentGroup::Base, ET10AugmentEffect::BaseRepair, 0.01f));
	AugmentPool.Add(MakeAugment(TEXT("IronWall"), TEXT("철벽 방어"),
		TEXT("본진이 받는 피해가 10% 감소합니다."),
		ET10AugmentGroup::Base, ET10AugmentEffect::BaseDamageReduction, 0.1f));
}

// 보유하지 않은 증강 중에서 무작위로 선택지 생성
// 보유 그룹이 있으면 일정 확률로 1칸은 보유 그룹 증강으로 채움
void UT10AugmentSubsystem::RollOptions()
{
	TArray<FT10AugmentData> Candidates;
	for (const FT10AugmentData& Augment : AugmentPool)
	{
		if (!IsOwned(Augment.AugmentId))
		{
			Candidates.Add(Augment);
		}
	}

	for (int32 Index = Candidates.Num() - 1; Index > 0; --Index)
	{
		Candidates.Swap(Index, FMath::RandRange(0, Index));
	}

	CurrentOptions.Reset();

	if (!OwnedAugments.IsEmpty() && FMath::FRand() < T10Augment::OwnedGroupOptionChance)
	{
		const int32 OwnedGroupIndex = Candidates.IndexOfByPredicate([this](const FT10AugmentData& Augment)
		{
			return GetOwnedCountInGroup(Augment.Group) > 0;
		});

		if (OwnedGroupIndex != INDEX_NONE)
		{
			CurrentOptions.Add(Candidates[OwnedGroupIndex]);
			Candidates.RemoveAt(OwnedGroupIndex);
		}
	}

	for (const FT10AugmentData& Augment : Candidates)
	{
		if (CurrentOptions.Num() >= T10Augment::OptionCount)
		{
			break;
		}
		CurrentOptions.Add(Augment);
	}

	// 보유 그룹 증강이 항상 첫 칸에 오지 않도록 섞기
	for (int32 Index = CurrentOptions.Num() - 1; Index > 0; --Index)
	{
		CurrentOptions.Swap(Index, FMath::RandRange(0, Index));
	}
}

void UT10AugmentSubsystem::CloseSelection()
{
	if (SelectWidget)
	{
		SelectWidget->RemoveFromParent();
		SelectWidget = nullptr;
	}
}

void UT10AugmentSubsystem::NotifySelectionComplete()
{
	if (AT10GameModeBase* GM = GetWorld()->GetAuthGameMode<AT10GameModeBase>())
	{
		GM->CompleteAugmentSelect();
	}
}

// 마력 이자: 웨이브 클리어 시 보유 마력 비례 지급
void UT10AugmentSubsystem::GrantManaInterest()
{
	const float Rate = GetEffectValue(ET10AugmentEffect::ManaInterest);
	if (Rate <= 0.0f)
	{
		return;
	}

	AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	const int32 Interest = FMath::Min(FMath::FloorToInt(GS->GetMana() * Rate), T10Augment::ManaInterestMax);
	if (Interest <= 0)
	{
		return;
	}

	GS->AddMana(Interest);

	const FString Message = FString::Printf(TEXT("마력 이자: +%d"), Interest);
	UE_LOG(LogTemp, Log, TEXT("%s"), *Message);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, Message);
	}
}

float UT10AugmentSubsystem::GetGroupMultiplier(ET10AugmentGroup Group) const
{
	return T10Augment::GetSetMultiplier(GetOwnedCountInGroup(Group));
}

bool UT10AugmentSubsystem::IsOwned(FName AugmentId) const
{
	return OwnedAugments.ContainsByPredicate([AugmentId](const FT10AugmentData& Augment)
	{
		return Augment.AugmentId == AugmentId;
	});
}
