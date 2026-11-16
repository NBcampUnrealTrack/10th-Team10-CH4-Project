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

	// 웨이브와 상관없이 선택 화면 테스트
	FAutoConsoleCommandWithWorld GT10AugmentTestCommand(
		TEXT("T10.Augment.Test"),
		TEXT("Open the augment select screen for testing."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UT10AugmentSubsystem* AugmentSubsystem = World ? World->GetSubsystem<UT10AugmentSubsystem>() : nullptr)
			{
				AugmentSubsystem->OpenSelection();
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

void UT10AugmentSubsystem::SelectAugment(int32 OptionIndex)
{
	if (!CurrentOptions.IsValidIndex(OptionIndex))
	{
		return;
	}

	const FT10AugmentData Picked = CurrentOptions[OptionIndex];
	OwnedAugments.Add(Picked);
	CurrentOptions.Reset();

	const FString Message = FString::Printf(TEXT("증강 획득: %s (효과 합계 %.1f%%)"),
		*Picked.DisplayName.ToString(), GetEffectValue(Picked.Effect) * 100.0f);
	UE_LOG(LogTemp, Log, TEXT("%s"), *Message);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Green, Message);
	}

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

// 임시 증강: 증강 DataTable 연결 전 테스트용
void UT10AugmentSubsystem::BuildTempAugmentPool()
{
	AugmentPool.Reset();
	AugmentPool.Add(MakeAugment(TEXT("SharpStrike"), TEXT("날카로운 일격"),
		TEXT("타워 공격력이 15% 증가합니다."),
		ET10AugmentGroup::Tower, ET10AugmentEffect::TowerDamage, 0.15f));
	AugmentPool.Add(MakeAugment(TEXT("Bounty"), TEXT("현상금"),
		TEXT("적 처치 마력이 15% 증가합니다."),
		ET10AugmentGroup::Mana, ET10AugmentEffect::KillMana, 0.15f));
	AugmentPool.Add(MakeAugment(TEXT("SturdyWall"), TEXT("튼튼한 성벽"),
		TEXT("본진 최대 HP가 20% 증가합니다."),
		ET10AugmentGroup::Base, ET10AugmentEffect::BaseMaxHP, 0.2f));
}

// 보유하지 않은 증강 중에서 무작위로 선택지 생성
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
	for (int32 Index = 0; Index < FMath::Min(T10Augment::OptionCount, Candidates.Num()); ++Index)
	{
		CurrentOptions.Add(Candidates[Index]);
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

float UT10AugmentSubsystem::GetGroupMultiplier(ET10AugmentGroup Group) const
{
	int32 Count = 0;
	for (const FT10AugmentData& Augment : OwnedAugments)
	{
		if (Augment.Group == Group)
		{
			++Count;
		}
	}

	if (Count >= 3)
	{
		return 1.5f;
	}
	if (Count == 2)
	{
		return 1.2f;
	}
	return 1.0f;
}

bool UT10AugmentSubsystem::IsOwned(FName AugmentId) const
{
	return OwnedAugments.ContainsByPredicate([AugmentId](const FT10AugmentData& Augment)
	{
		return Augment.AugmentId == AugmentId;
	});
}
