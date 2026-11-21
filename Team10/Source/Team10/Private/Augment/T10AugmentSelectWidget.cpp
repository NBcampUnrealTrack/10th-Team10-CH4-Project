#include "Augment/T10AugmentSelectWidget.h"
#include "UI/T10UIFont.h"
#include "Augment/T10AugmentSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UT10AugmentSelectWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	T10UIFont::ApplyToWidgetTree(WidgetTree);

	// WBP로 디자인한 경우에는 그 레이아웃을 그대로 사용
	if (!WidgetTree)
	{
		return;
	}
	if (!WidgetTree->RootWidget)
	{
		BuildTempLayout();
	}

	UWidget* Cards = WidgetTree->RootWidget;
	UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>();
	UBorder* Dimmer = WidgetTree->ConstructWidget<UBorder>();
	Dimmer->SetBrush(FSlateColorBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.62f)));
	UOverlaySlot* DimmerSlot = Overlay->AddChildToOverlay(Dimmer);
	DimmerSlot->SetHorizontalAlignment(HAlign_Fill);
	DimmerSlot->SetVerticalAlignment(VAlign_Fill);

	UOverlaySlot* CardSlot = Overlay->AddChildToOverlay(Cards);
	CardSlot->SetHorizontalAlignment(HAlign_Fill);
	CardSlot->SetVerticalAlignment(VAlign_Fill);
	WidgetTree->RootWidget = Overlay;
}

void UT10AugmentSelectWidget::NativeDestruct()
{
	FTSTicker::RemoveTicker(FadeTicker);
	FadeTicker.Reset();
	Super::NativeDestruct();
}

void UT10AugmentSelectWidget::FadeIn()
{
	SetRenderOpacity(0.0f);
	FadeTo(1.0f, 0.55f, FSimpleDelegate());
}

void UT10AugmentSelectWidget::FadeOut(FSimpleDelegate OnFinished)
{
	FadeTo(0.0f, 0.4f, MoveTemp(OnFinished));
}

void UT10AugmentSelectWidget::FadeTo(float TargetOpacity, float Duration, FSimpleDelegate OnFinished)
{
	FTSTicker::RemoveTicker(FadeTicker);
	FadeTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
		[this, InitialOpacity = GetRenderOpacity(), TargetOpacity, Duration, Elapsed = 0.0f,
			OnFinished = MoveTemp(OnFinished)](float DeltaSeconds) mutable
		{
			Elapsed += DeltaSeconds;
			const float Alpha = FMath::Clamp(Elapsed / Duration, 0.0f, 1.0f);
			SetRenderOpacity(FMath::InterpEaseInOut(InitialOpacity, TargetOpacity, Alpha, 2.0f));
			if (Alpha < 1.0f)
			{
				return true;
			}

			FadeTicker.Reset();
			OnFinished.ExecuteIfBound();
			return false;
		}));
}

void UT10AugmentSelectWidget::SetupOptions(const TArray<FT10AugmentData>& InOptions)
{
	// WBP로 디자인한 경우 OptionButtons가 비어 있으므로 아래는 건너뛰고 OnOptionsUpdated만 호출됨
	for (int32 Index = 0; Index < OptionButtons.Num(); ++Index)
	{
		const bool bHasOption = InOptions.IsValidIndex(Index);

		// 버튼을 감싼 카드까지 숨겨야 빈 자리가 남지 않음
		if (UWidget* Card = OptionButtons[Index]->GetParent())
		{
			Card->SetVisibility(bHasOption ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		}

		if (!bHasOption)
		{
			continue;
		}

		const FT10AugmentData& Option = InOptions[Index];
		OptionButtons[Index]->SetBackgroundColor(T10Augment::GetGroupColor(Option.Group));
		NameTexts[Index]->SetText(Option.DisplayName);
		DescriptionTexts[Index]->SetText(Option.Description);
		GroupTexts[Index]->SetText(GetOptionGroupInfo(Option));
	}

	OnOptionsUpdated(InOptions);
}

// 그룹 이름과 세트 진행 상황: 선택 시 2개 이상이 되면 세트 배율 표시
FText UT10AugmentSelectWidget::GetOptionGroupInfo(const FT10AugmentData& Option) const
{
	UWorld* World = GetWorld();
	const UT10AugmentSubsystem* AugmentSubsystem = World ? World->GetSubsystem<UT10AugmentSubsystem>() : nullptr;

	const int32 OwnedCount = AugmentSubsystem ? AugmentSubsystem->GetOwnedCountInGroup(Option.Group) : 0;
	const int32 NextCount = OwnedCount + 1;
	const FString GroupName = T10Augment::GetGroupDisplayName(Option.Group).ToString();
	const FString GroupInfo = NextCount >= 2
		? FString::Printf(TEXT("[%s] 보유 %d/3 · 선택 시 x%.1f"), *GroupName, OwnedCount, T10Augment::GetSetMultiplier(NextCount))
		: FString::Printf(TEXT("[%s] 보유 %d/3"), *GroupName, OwnedCount);
	return FText::FromString(GroupInfo);
}

FText UT10AugmentSelectWidget::GetGroupName(ET10AugmentGroup Group)
{
	return T10Augment::GetGroupDisplayName(Group);
}

FLinearColor UT10AugmentSelectWidget::GetGroupColor(ET10AugmentGroup Group)
{
	return T10Augment::GetGroupColor(Group);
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
	Background->SetBrushColor(FLinearColor::Transparent);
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
		Card->SetHeightOverride(210.0f);
		UHorizontalBoxSlot* CardSlot = OptionRow->AddChildToHorizontalBox(Card);
		CardSlot->SetPadding(FMargin(12.0f));

		UButton* OptionButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Card->AddChild(OptionButton);

		UVerticalBox* CardContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		OptionButton->AddChild(CardContent);

		UTextBlock* GroupText = CreateText(FText::GetEmpty(), 12, FLinearColor(0.15f, 0.15f, 0.15f));
		CardContent->AddChildToVerticalBox(GroupText)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));

		UTextBlock* NameText = CreateText(FText::GetEmpty(), 22, FLinearColor::Black);
		CardContent->AddChildToVerticalBox(NameText)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));

		UTextBlock* DescriptionText = CreateText(FText::GetEmpty(), 14, FLinearColor::Black);
		DescriptionText->SetAutoWrapText(true);
		CardContent->AddChildToVerticalBox(DescriptionText);

		OptionButtons.Add(OptionButton);
		GroupTexts.Add(GroupText);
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
	TextBlock->SetFont(T10UIFont::Apply(Font));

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
