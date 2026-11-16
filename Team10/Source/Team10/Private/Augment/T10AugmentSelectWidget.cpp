#include "Augment/T10AugmentSelectWidget.h"
#include "Augment/T10AugmentSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UT10AugmentSelectWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// WBP로 디자인한 경우에는 그 레이아웃을 그대로 사용
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTempLayout();
	}
}

void UT10AugmentSelectWidget::SetupOptions(const TArray<FT10AugmentData>& InOptions)
{
	for (int32 Index = 0; Index < OptionButtons.Num(); ++Index)
	{
		const bool bHasOption = InOptions.IsValidIndex(Index);

		// 버튼을 감싼 카드까지 숨겨야 빈 자리가 남지 않음
		if (UWidget* Card = OptionButtons[Index]->GetParent())
		{
			Card->SetVisibility(bHasOption ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		}

		if (bHasOption)
		{
			NameTexts[Index]->SetText(InOptions[Index].DisplayName);
			DescriptionTexts[Index]->SetText(InOptions[Index].Description);
		}
	}

	OnOptionsUpdated(InOptions);
}

void UT10AugmentSelectWidget::SelectOption(int32 OptionIndex)
{
	UWorld* World = GetWorld();
	if (UT10AugmentSubsystem* AugmentSubsystem = World ? World->GetSubsystem<UT10AugmentSubsystem>() : nullptr)
	{
		AugmentSubsystem->SelectAugment(OptionIndex);
	}
}

// 임시 레이아웃: 반투명 배경 + 제목 + 선택지 카드 3개
void UT10AugmentSelectWidget::BuildTempLayout()
{
	UBorder* Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Background->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f));
	Background->SetHorizontalAlignment(HAlign_Center);
	Background->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Background;

	UVerticalBox* Layout = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Background->SetContent(Layout);

	UTextBlock* TitleText = CreateText(FText::FromString(TEXT("증강 선택")), 32, FLinearColor::White);
	UVerticalBoxSlot* TitleSlot = Layout->AddChildToVerticalBox(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
	TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 24.0f));

	UHorizontalBox* OptionRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Layout->AddChildToVerticalBox(OptionRow);

	for (int32 Index = 0; Index < T10Augment::OptionCount; ++Index)
	{
		USizeBox* Card = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Card->SetWidthOverride(260.0f);
		Card->SetHeightOverride(180.0f);
		UHorizontalBoxSlot* CardSlot = OptionRow->AddChildToHorizontalBox(Card);
		CardSlot->SetPadding(FMargin(12.0f));

		UButton* OptionButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Card->AddChild(OptionButton);

		UVerticalBox* CardContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		OptionButton->AddChild(CardContent);

		UTextBlock* NameText = CreateText(FText::GetEmpty(), 22, FLinearColor::Black);
		CardContent->AddChildToVerticalBox(NameText)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));

		UTextBlock* DescriptionText = CreateText(FText::GetEmpty(), 14, FLinearColor::Black);
		DescriptionText->SetAutoWrapText(true);
		CardContent->AddChildToVerticalBox(DescriptionText);

		OptionButtons.Add(OptionButton);
		NameTexts.Add(NameText);
		DescriptionTexts.Add(DescriptionText);
	}

	OptionButtons[0]->OnClicked.AddDynamic(this, &UT10AugmentSelectWidget::HandleOption0Clicked);
	OptionButtons[1]->OnClicked.AddDynamic(this, &UT10AugmentSelectWidget::HandleOption1Clicked);
	OptionButtons[2]->OnClicked.AddDynamic(this, &UT10AugmentSelectWidget::HandleOption2Clicked);
}

UTextBlock* UT10AugmentSelectWidget::CreateText(const FText& InText, int32 FontSize, const FLinearColor& Color)
{
	UTextBlock* TextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	TextBlock->SetText(InText);
	TextBlock->SetColorAndOpacity(FSlateColor(Color));

	FSlateFontInfo Font = TextBlock->GetFont();
	Font.Size = FontSize;
	TextBlock->SetFont(Font);

	return TextBlock;
}

void UT10AugmentSelectWidget::HandleOption0Clicked()
{
	SelectOption(0);
}

void UT10AugmentSelectWidget::HandleOption1Clicked()
{
	SelectOption(1);
}

void UT10AugmentSelectWidget::HandleOption2Clicked()
{
	SelectOption(2);
}
