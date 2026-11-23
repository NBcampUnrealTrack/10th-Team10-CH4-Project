#include "Augment/T10AugmentSubsystem.h"
#include "Augment/T10AugmentSelectWidget.h"
#include "GameMode/T10GameModeBase.h"
#include "GameState/T10GameStateBase.h"
#include "../../Enemy/Enemy.h"
#include "../../TowerBase.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"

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

	// 살아 있는 적 목록 (피해로 적이 사라져도 안전하도록 먼저 모아 둠)
	TArray<AEnemy*> CollectAliveEnemies(UWorld* World, bool bIncludeBoss)
	{
		TArray<AEnemy*> Enemies;
		for (TActorIterator<AEnemy> It(World); It; ++It)
		{
			AEnemy* Enemy = *It;
			if (IsValid(Enemy) && Enemy->IsAlive() && (bIncludeBoss || !Enemy->IsBoss()))
			{
				Enemies.Add(Enemy);
			}
		}
		return Enemies;
	}

	// 팀원 클래스의 protected, private 설정값을 고치지 않고 읽기 위한 함수
	int32 ReadIntProperty(const UObject* Object, FName PropertyName)
	{
		if (!IsValid(Object))
		{
			return 0;
		}

		const FIntProperty* Property = FindFProperty<FIntProperty>(Object->GetClass(), PropertyName);
		if (!Property)
		{
			UE_LOG(LogTemp, Warning, TEXT("증강: %s에 %s 값이 없습니다."), *Object->GetClass()->GetName(), *PropertyName.ToString());
			return 0;
		}
		return Property->GetPropertyValue_InContainer(Object);
	}

	float ReadFloatProperty(const UObject* Object, FName PropertyName)
	{
		if (!IsValid(Object))
		{
			return 0.0f;
		}

		const FFloatProperty* Property = FindFProperty<FFloatProperty>(Object->GetClass(), PropertyName);
		if (!Property)
		{
			UE_LOG(LogTemp, Warning, TEXT("증강: %s에 %s 값이 없습니다."), *Object->GetClass()->GetName(), *PropertyName.ToString());
			return 0.0f;
		}
		return Property->GetPropertyValue_InContainer(Object);
	}

	// UI 담당이 만든 WBP가 있으면 그걸 쓰고, 없으면 코드로 만든 임시 화면을 씀
	UClass* GetSelectWidgetClass()
	{
		static TWeakObjectPtr<UClass> CachedClass;
		if (CachedClass.IsValid())
		{
			return CachedClass.Get();
		}

		UClass* DesignedClass = StaticLoadClass(UT10AugmentSelectWidget::StaticClass(), nullptr,
			T10Augment::SelectWidgetClassPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (DesignedClass)
		{
			UE_LOG(LogTemp, Log, TEXT("증강 선택 화면: %s 사용"), *DesignedClass->GetName());
			CachedClass = DesignedClass;
			return DesignedClass;
		}

		return UT10AugmentSelectWidget::StaticClass();
	}

	void ShowAugmentMessage(const FString& Message)
	{
		UE_LOG(LogTemp, Log, TEXT("%s"), *Message);

		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::Yellow, Message);
		}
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

	// 테스트용: 소환 등급 고정 (0이면 원래 확률)
	TAutoConsoleVariable<int32> CVarForceSummonStar(
		TEXT("T10.Summon.ForceStar"),
		0,
		TEXT("Force every summon to this star (1-4). 0 uses normal rates."));
}

UT10AugmentSubsystem::UT10AugmentSubsystem()
{
	static ConstructorHelpers::FObjectFinder<USoundWave> Sound(
		TEXT("/Game/Team10/Audio/SFX_AugmentConfirm.SFX_AugmentConfirm"));
	AugmentConfirmSound = Sound.Object;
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
	GS->OnBaseHPChanged.AddDynamic(this, &UT10AugmentSubsystem::HandleBaseHPChanged);

	// 적 처치 감지 (현상금)
	ActorSpawnedHandle = InWorld.AddOnActorSpawnedHandler(
		FOnActorSpawned::FDelegate::CreateUObject(this, &UT10AugmentSubsystem::HandleActorSpawned));
}

void UT10AugmentSubsystem::Deinitialize()
{
	StopWeatherTimers();
	CloseSelection();

	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
		World->GetTimerManager().ClearAllTimersForObject(this);
	}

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
		GrantWaveReward();
		GrantManaInterest();
		RepairBase();
	}

	if (NewPhase == ET10GamePhase::InWave)
	{
		StartWeatherTimers();
	}
	else if (OldPhase == ET10GamePhase::InWave)
	{
		StopWeatherTimers();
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

	SelectWidget = CreateWidget<UT10AugmentSelectWidget>(PC, GetSelectWidgetClass());
	if (!SelectWidget)
	{
		return;
	}

	SelectWidget->SetupOptions(CurrentOptions);
	SelectWidget->FadeIn();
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

bool UT10AugmentSubsystem::IsRefreshCandidate(FName AugmentId) const
{
	return !IsOwned(AugmentId)
		&& !CurrentOptions.ContainsByPredicate([AugmentId](const FT10AugmentData& Option) { return Option.AugmentId == AugmentId; })
		&& !RefreshedOptions.FindKey(AugmentId);
}

bool UT10AugmentSubsystem::CanRefreshOption(int32 OptionIndex) const
{
	return CurrentOptions.IsValidIndex(OptionIndex) && !RefreshedOptions.Contains(OptionIndex)
		&& AugmentPool.ContainsByPredicate([this](const FT10AugmentData& Option) { return IsRefreshCandidate(Option.AugmentId); });
}

void UT10AugmentSubsystem::RefreshOption(int32 OptionIndex)
{
	if (!SelectWidget || !CanRefreshOption(OptionIndex))
	{
		return;
	}

	TArray<const FT10AugmentData*> Candidates;
	for (const FT10AugmentData& Option : AugmentPool)
	{
		if (IsRefreshCandidate(Option.AugmentId))
		{
			Candidates.Add(&Option);
		}
	}

	const FName PreviousId = CurrentOptions[OptionIndex].AugmentId;
	RefreshedOptions.Add(OptionIndex, PreviousId);
	CurrentOptions[OptionIndex] = *Candidates[FMath::RandHelper(Candidates.Num())];
	UE_LOG(LogTemp, Log, TEXT("Refreshed augment slot %d: %s -> %s"), OptionIndex + 1,
		*PreviousId.ToString(), *CurrentOptions[OptionIndex].AugmentId.ToString());
	SelectWidget->SetupOptions(CurrentOptions);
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
	if (AugmentConfirmSound)
	{
		UGameplayStatics::PlaySound2D(this, AugmentConfirmSound, 0.55f, 1.0f, 0.0f, nullptr, nullptr, true);
	}

	const int32 GroupCount = GetOwnedCountInGroup(Picked.Group);
	const FString Message = FString::Printf(TEXT("증강 획득: [%s] %s (그룹 %d개, 효과 합계 %.1f%%)"),
		*T10Augment::GetGroupDisplayName(Picked.Group).ToString(), *Picked.DisplayName.ToString(),
		GroupCount, GetEffectValue(Picked.Effect) * 100.0f);
	UE_LOG(LogTemp, Log, TEXT("%s"), *Message);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, Message);
	}

	// 같은 그룹 배율이 바뀌므로 매번 다시 계산
	ApplyBaseMaxHP();

	OnAugmentAcquired.Broadcast(Picked, GroupCount);

	if (SelectWidget)
	{
		SelectWidget->FadeOut(FSimpleDelegate::CreateUObject(this, &UT10AugmentSubsystem::NotifySelectionComplete));
		return;
	}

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

FT10SummonRates UT10AugmentSubsystem::GetSummonRates() const
{
	FT10SummonRates Rates;
	Rates.Star2 += GetEffectValue(ET10AugmentEffect::SummonStar2Chance) * 100.0f;
	Rates.Star3 += GetEffectValue(ET10AugmentEffect::SummonStar3Chance) * 100.0f;
	Rates.Star4 += GetEffectValue(ET10AugmentEffect::SummonStar4Chance) * 100.0f;
	Rates.Star1 = FMath::Max(0.0f, 100.0f - Rates.Star2 - Rates.Star3 - Rates.Star4);
	return Rates;
}

int32 UT10AugmentSubsystem::RollSummonStar() const
{
	const int32 ForcedStar = CVarForceSummonStar.GetValueOnGameThread();
	if (ForcedStar >= 1 && ForcedStar <= 4)
	{
		return ForcedStar;
	}

	const FT10SummonRates Rates = GetSummonRates();
	const float Total = Rates.Star1 + Rates.Star2 + Rates.Star3 + Rates.Star4;
	float Roll = FMath::FRandRange(0.0f, Total);

	if (Roll < Rates.Star1)
	{
		return 1;
	}
	Roll -= Rates.Star1;

	if (Roll < Rates.Star2)
	{
		return 2;
	}
	Roll -= Rates.Star2;

	if (Roll < Rates.Star3)
	{
		return 3;
	}
	return 4;
}

FT10ResummonRates UT10AugmentSubsystem::GetResummonRates(const FT10ResummonRates& BaseRates) const
{
	FT10ResummonRates Rates = BaseRates;

	// 안전장치: 하락 -> 유지
	const float SafetyShift = FMath::Min(Rates.Down, GetEffectValue(ET10AugmentEffect::ResummonSafety) * 100.0f);
	Rates.Down -= SafetyShift;
	Rates.Keep += SafetyShift;

	// 대박의 기운: 성공 -> 대성공
	const float JackpotShift = FMath::Min(Rates.Success, GetEffectValue(ET10AugmentEffect::ResummonJackpot) * 100.0f);
	Rates.Success -= JackpotShift;
	Rates.Jackpot += JackpotShift;

	return Rates;
}

int32 UT10AugmentSubsystem::GetResummonCost(int32 BaseCost) const
{
	const float Discount = FMath::Clamp(GetEffectValue(ET10AugmentEffect::ResummonCost), 0.0f, 1.0f);
	return FMath::Max(0, FMath::RoundToInt(BaseCost * (1.0f - Discount)));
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
	RefreshedOptions.Reset();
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
	CloseSelection();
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

	ShowAugmentMessage(FString::Printf(TEXT("마력 이자: +%d"), Interest));
}

// 웨이브 수당: 게임모드의 웨이브 클리어 보상에 비례해 추가 지급
void UT10AugmentSubsystem::GrantWaveReward()
{
	const float Rate = GetEffectValue(ET10AugmentEffect::WaveReward);
	if (Rate <= 0.0f)
	{
		return;
	}

	const int32 WaveClearMana = ReadIntProperty(GetWorld()->GetAuthGameMode(), TEXT("WaveClearMana"));
	const int32 Granted = GrantMana(WaveClearMana * Rate, WaveRewardCarry);
	if (Granted > 0)
	{
		ShowAugmentMessage(FString::Printf(TEXT("웨이브 수당: +%d"), Granted));
	}
}

// 소수점 보상은 모아 두었다가 1 이상이 되면 지급
int32 UT10AugmentSubsystem::GrantMana(float Amount, float& Carry)
{
	AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>();
	if (!GS || Amount <= 0.0f)
	{
		return 0;
	}

	Carry += Amount;
	const int32 Whole = FMath::FloorToInt(Carry);
	if (Whole <= 0)
	{
		return 0;
	}

	Carry -= Whole;
	GS->AddMana(Whole);
	return Whole;
}

void UT10AugmentSubsystem::HandleActorSpawned(AActor* SpawnedActor)
{
	if (AEnemy* Enemy = Cast<AEnemy>(SpawnedActor))
	{
		Enemy->OnDestroyed.AddUniqueDynamic(this, &UT10AugmentSubsystem::HandleEnemyDestroyed);
	}
}

// 현상금: 체력이 0이 되어 사라진 적만 처치로 계산 (본진 도달은 제외)
void UT10AugmentSubsystem::HandleEnemyDestroyed(AActor* DestroyedActor)
{
	const float Rate = GetEffectValue(ET10AugmentEffect::KillMana);
	if (Rate <= 0.0f || ReadFloatProperty(DestroyedActor, TEXT("CurrentHp")) > 0.0f)
	{
		return;
	}

	const AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	// 게임모드 처치 보상과 같은 계산에 증강 비율만 곱함
	const int32 ManaReward = ReadIntProperty(DestroyedActor, TEXT("ManaReward"));
	GrantMana(ManaReward * GS->GetKillManaMultiplier() * Rate, KillManaCarry);
}

// 철벽 방어: 본진 HP가 줄어든 직후 줄어든 양의 일부를 되돌림
// 게임모드의 패배 판정보다 먼저 실행되므로 되돌린 HP로 판정됨
void UT10AugmentSubsystem::HandleBaseHPChanged(int32 CurrentHP, int32 MaxHP)
{
	// 첫 호출은 게임모드의 본진 HP 초기화
	if (BaseMaxHPOriginal <= 0)
	{
		BaseMaxHPOriginal = MaxHP;
		LastBaseHP = CurrentHP;
		return;
	}

	const int32 Damage = LastBaseHP - CurrentHP;
	LastBaseHP = CurrentHP;

	const float Reduction = FMath::Clamp(GetEffectValue(ET10AugmentEffect::BaseDamageReduction), 0.0f, 1.0f);
	if (Damage <= 0 || Reduction <= 0.0f)
	{
		return;
	}

	DamageReductionCarry += Damage * Reduction;
	const int32 Refund = FMath::FloorToInt(DamageReductionCarry);
	if (Refund <= 0)
	{
		return;
	}

	DamageReductionCarry -= Refund;
	AddBaseHP(Refund, 0);
}

// 튼튼한 성벽: 원래 최대 HP 기준으로 다시 계산해 늘어난 만큼 최대 HP와 현재 HP 증가
void UT10AugmentSubsystem::ApplyBaseMaxHP()
{
	const AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>();
	if (!GS || BaseMaxHPOriginal <= 0)
	{
		return;
	}

	const float Rate = GetEffectValue(ET10AugmentEffect::BaseMaxHP);
	const int32 TargetMaxHP = FMath::RoundToInt(BaseMaxHPOriginal * (1.0f + Rate));
	const int32 Increase = TargetMaxHP - GS->GetMaxBaseHP();
	if (Increase > 0)
	{
		AddBaseHP(Increase, Increase);
		ShowAugmentMessage(FString::Printf(TEXT("본진 최대 HP: %d"), TargetMaxHP));
	}
}

// 응급 수리: 웨이브 클리어 시 최대 HP 비례 회복
void UT10AugmentSubsystem::RepairBase()
{
	const AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>();
	const float Rate = GetEffectValue(ET10AugmentEffect::BaseRepair);
	if (!GS || Rate <= 0.0f || GS->GetBaseHP() <= 0)
	{
		return;
	}

	RepairCarry += GS->GetMaxBaseHP() * Rate;
	const int32 Heal = FMath::FloorToInt(RepairCarry);
	if (Heal <= 0)
	{
		return;
	}

	RepairCarry -= Heal;
	AddBaseHP(Heal, 0);
	ShowAugmentMessage(FString::Printf(TEXT("응급 수리: +%d"), Heal));
}

// 게임스테이트 Setter는 게임모드 전용이라 공개된 값을 직접 바꾸고 이벤트만 다시 알림
void UT10AugmentSubsystem::AddBaseHP(int32 HealAmount, int32 MaxIncrease)
{
	AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	GS->MaxBaseHP += FMath::Max(0, MaxIncrease);
	GS->BaseHP = FMath::Clamp(GS->BaseHP + HealAmount, 0, GS->MaxBaseHP);
	LastBaseHP = GS->BaseHP;

	// 피해 이벤트 처리 중일 수 있으므로 UI 갱신은 다음 프레임에
	GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UT10AugmentSubsystem::BroadcastBaseHP);
}

void UT10AugmentSubsystem::BroadcastBaseHP()
{
	if (AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>())
	{
		GS->OnBaseHPChanged.Broadcast(GS->BaseHP, GS->MaxBaseHP);
	}
}

// 효과가 없을 때도 타이머는 돌리고, 매 주기마다 보유 여부를 확인
void UT10AugmentSubsystem::StartWeatherTimers()
{
	FTimerManager& TimerManager = GetWorld()->GetTimerManager();
	TimerManager.SetTimer(ShowerTimerHandle, this, &UT10AugmentSubsystem::TickShower,
		T10Augment::ShowerTickInterval, true);
	TimerManager.SetTimer(LightningTimerHandle, this, &UT10AugmentSubsystem::TickLightning,
		T10Augment::LightningInterval, true);
	TimerManager.SetTimer(HeatWaveTimerHandle, this, &UT10AugmentSubsystem::TickHeatWave,
		T10Augment::HeatWaveInterval, true);
}

void UT10AugmentSubsystem::StopWeatherTimers()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FTimerManager& TimerManager = World->GetTimerManager();
	TimerManager.ClearTimer(ShowerTimerHandle);
	TimerManager.ClearTimer(LightningTimerHandle);
	TimerManager.ClearTimer(HeatWaveTimerHandle);
}

// 소나기: 일반 적에게 짧은 감속을 계속 갱신
// 적은 가장 강한 감속 하나만 적용하므로 타워 감속이 더 강하면 겹치지 않음
void UT10AugmentSubsystem::TickShower()
{
	const float SlowRatio = GetEffectValue(ET10AugmentEffect::EnemySlow);
	if (SlowRatio <= 0.0f)
	{
		return;
	}

	for (AEnemy* Enemy : CollectAliveEnemies(GetWorld(), false))
	{
		Enemy->ApplySlow(SlowRatio, T10Augment::ShowerSlowDuration);
	}
}

// 낙뢰: 무작위 적 1기에게 배치된 타워 평균 공격력 비례 피해
void UT10AugmentSubsystem::TickLightning()
{
	const float DamageRatio = GetEffectValue(ET10AugmentEffect::Lightning);
	if (DamageRatio <= 0.0f)
	{
		return;
	}

	float TotalTowerDamage = 0.0f;
	int32 TowerCount = 0;
	for (TActorIterator<ATowerBase> It(GetWorld()); It; ++It)
	{
		if (IsValid(*It) && It->IsPlaced())
		{
			TotalTowerDamage += It->GetEffectiveAttackDamage();
			++TowerCount;
		}
	}

	const TArray<AEnemy*> Enemies = CollectAliveEnemies(GetWorld(), true);
	if (TowerCount == 0 || Enemies.IsEmpty())
	{
		return;
	}

	AEnemy* Target = Enemies[FMath::RandRange(0, Enemies.Num() - 1)];
	const float Damage = TotalTowerDamage / TowerCount * DamageRatio;
	UGameplayStatics::ApplyDamage(Target, Damage, nullptr, nullptr, UDamageType::StaticClass());

	UE_LOG(LogTemp, Log, TEXT("낙뢰: %s에게 %.1f 피해"), *Target->GetName(), Damage);
}

// 폭염: 일반 적에게 최대 체력 비례 피해
void UT10AugmentSubsystem::TickHeatWave()
{
	const float RatePerSecond = GetEffectValue(ET10AugmentEffect::HeatWave);
	if (RatePerSecond <= 0.0f)
	{
		return;
	}

	for (AEnemy* Enemy : CollectAliveEnemies(GetWorld(), false))
	{
		const float Damage = Enemy->GetMaxHp() * RatePerSecond * T10Augment::HeatWaveInterval;
		UGameplayStatics::ApplyDamage(Enemy, Damage, nullptr, nullptr, UDamageType::StaticClass());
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
