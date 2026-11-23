#include "Augment/T10AugmentPanelWidget.h"
#include "UI/T10UIFont.h"
#include "Augment/T10AugmentSubsystem.h"
#include "GameState/T10GameStateBase.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

void UT10AugmentPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	T10UIFont::ApplyToWidgetTree(WidgetTree);

	if (UT10AugmentSubsystem* Augments = GetWorld()->GetSubsystem<UT10AugmentSubsystem>())
	{
		Augments->OnAugmentAcquired.AddUniqueDynamic(this, &UT10AugmentPanelWidget::HandleAugmentAcquired);
	}

	RefreshTimeOfDay();
	RefreshAugmentSlots();
}

void UT10AugmentPanelWidget::NativeDestruct()
{
	if (UT10AugmentSubsystem* Augments = GetWorld()->GetSubsystem<UT10AugmentSubsystem>())
	{
		Augments->OnAugmentAcquired.RemoveDynamic(this, &UT10AugmentPanelWidget::HandleAugmentAcquired);
	}
}

void UT10AugmentPanelWidget::HandleAugmentAcquired(const FT10AugmentData& Augment, int32 GroupCount)
{
	RefreshAugmentSlots();
}

// 시간대 이름과 효과
void UT10AugmentPanelWidget::RefreshTimeOfDay()
{
	const AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	const FT10TimeOfDayData Data = GS->GetTimeOfDayData();
	if (TimeOfDayName)
	{
		TimeOfDayName->SetText(Data.DisplayName);
	}
	if (TimeOfDayDescription)
	{
		TimeOfDayDescription->SetText(Data.Description);
	}
}

// 획득한 그룹 순서대로 슬롯을 채우고, 보유 수에 따라 색을 채움
void UT10AugmentPanelWidget::RefreshAugmentSlots()
{
	const TArray<UImage*> Slots = { AugmentSlot0, AugmentSlot1, AugmentSlot2 };
	const TArray<UTextBlock*> Labels = { AugmentLabel0, AugmentLabel1, AugmentLabel2 };

	const UT10AugmentSubsystem* Augments = GetWorld()->GetSubsystem<UT10AugmentSubsystem>();
	const TArray<FT10AugmentData> Owned = Augments ? Augments->GetOwnedAugments() : TArray<FT10AugmentData>();

	//처음 획득한 순서대로 그룹 목록 만들기
	TArray<ET10AugmentGroup> Groups;
	for (const FT10AugmentData& Augment : Owned)
	{
		Groups.AddUnique(Augment.Group);
	}

	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		UImage* SlotImage = Slots[Index];
		UTextBlock* Label = Labels[Index];
		if (!SlotImage || !Label)
		{
			continue;
		}

		// 빈 슬롯
		if (!Groups.IsValidIndex(Index))
		{
			SlotImage->SetVisibility(ESlateVisibility::Collapsed);
			Label->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}

		const ET10AugmentGroup Group = Groups[Index];
		const int32 Count = Augments->GetOwnedCountInGroup(Group);

		// 보이게 전환
		SlotImage->SetVisibility(ESlateVisibility::Visible);
		Label->SetVisibility(ESlateVisibility::Visible);

		SlotImage->SetColorAndOpacity(GetTierColor(Count));
		Label->SetText(T10Augment::GetGroupDisplayName(Group));

		// 이 그룹에서 얻은 증강 목록
		TArray<FString> Lines;
		for (const FT10AugmentData& Augment : Owned)
		{
			if (Augment.Group == Group)
			{
				Lines.Add(FString::Printf(TEXT("%s\n%s"), *Augment.DisplayName.ToString(), *Augment.Description.ToString()));
			}
		}
		SlotImage->SetToolTipText(FText::FromString(FString::Join(Lines, TEXT("\n\n"))));
	}
}

FLinearColor UT10AugmentPanelWidget::GetTierColor(int32 OwnedCount) const
{
	if (OwnedCount >= 3)
	{
		return GoldColor;
	}
	if (OwnedCount == 2)
	{
		return SilverColor;
	}
	return BronzeColor;
}