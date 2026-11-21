#include "UI/T10StageWidget.h"

#include "UI/T10UIFont.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Button.h"
#include "GameInstance/T10GameInstance.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "T10Stage"

UT10StageWidget::UT10StageWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Preview(
		TEXT("/Game/Team10/UI/CodexMenu/T_Stage1Preview.T_Stage1Preview"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Star(
		TEXT("/Game/Team10/UI/Asset_Icon/Icon_Resources_Star01_Gold.Icon_Resources_Star01_Gold"));
	StageOnePreview = Preview.Object;
	StarIcon = Star.Object;
}

void UT10StageWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	T10UIFont::ApplyToWidgetTree(WidgetTree);
	SetIsFocusable(true);

	const FLinearColor Gold(FColor::FromHex(TEXT("DDB46A")));
	const FLinearColor Navy(FColor::FromHex(TEXT("152231")));
	const FLinearColor Amber(FColor::FromHex(TEXT("715022")));
	const UT10GameInstance* Instance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this));
	const FName StageNames[] = {TEXT("Stage"), TEXT("Stage2"), TEXT("Stage3"),
		TEXT("Stage4"), TEXT("Stage4_1"), TEXT("Stage4_2")};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(StageNames); ++Index)
	{
		UButton* Button = Cast<UButton>(GetWidgetFromName(StageNames[Index]));
		if (!Button)
		{
			continue;
		}

		const bool bPlayable = Index == 0;
		const FLinearColor Fill = bPlayable ? Amber : Navy;
		FButtonStyle Style = Button->GetStyle();
		Style.SetNormal(FSlateRoundedBoxBrush(Fill, 8.0f, Gold, 1.5f));
		Style.SetHovered(FSlateRoundedBoxBrush(Fill * 1.25f, 8.0f, Gold, 2.0f));
		Style.SetPressed(FSlateRoundedBoxBrush(Fill * 0.75f, 8.0f, Gold, 2.0f));
		Style.SetDisabled(FSlateRoundedBoxBrush(Navy, 8.0f, Gold * 0.5f, 1.0f));
		Button->SetStyle(Style);
		Button->SetIsEnabled(bPlayable);

		UVerticalBox* Card = WidgetTree->ConstructWidget<UVerticalBox>();
		Card->SetVisibility(ESlateVisibility::HitTestInvisible);
		const auto AddLabel = [&](FText Text, int32 Size)
		{
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
			Label->SetText(Text);
			Label->SetFont(T10UIFont::Make(Size));
			Label->SetColorAndOpacity(FSlateColor(Gold));
			Label->SetJustification(ETextJustify::Center);
			return Label;
		};

		USizeBox* PreviewArea = WidgetTree->ConstructWidget<USizeBox>();
		PreviewArea->SetHeightOverride(142.0f);
		if (bPlayable && StageOnePreview)
		{
			UImage* Preview = WidgetTree->ConstructWidget<UImage>();
			Preview->SetBrushFromTexture(StageOnePreview, true);
			UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>();
			Fit->SetStretch(EStretch::ScaleToFit);
			Fit->SetContent(Preview);
			PreviewArea->SetContent(Fit);
		}
		else
		{
			UOverlay* Placeholder = WidgetTree->ConstructWidget<UOverlay>();
			UOverlaySlot* TextSlot = Placeholder->AddChildToOverlay(AddLabel(LOCTEXT("ComingSoon", "준비 중"), 23));
			TextSlot->SetHorizontalAlignment(HAlign_Center);
			TextSlot->SetVerticalAlignment(VAlign_Center);
			PreviewArea->SetContent(Placeholder);
		}
		Card->AddChildToVerticalBox(PreviewArea)->SetPadding(FMargin(12, 0, 12, 8));
		Card->AddChildToVerticalBox(AddLabel(
			FText::Format(LOCTEXT("StageName", "스테이지 {0}"), FText::AsNumber(Index + 1)), 26));

		const FName StageId(*FString::Printf(TEXT("Stage%d"), Index + 1));
		const int32 Stars = Instance ? Instance->GetStageStars(StageId) : INDEX_NONE;
		UHorizontalBox* StarsRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		for (int32 StarIndex = 0; StarIndex < 3; ++StarIndex)
		{
			UImage* Star = WidgetTree->ConstructWidget<UImage>();
			Star->SetBrushFromTexture(StarIcon);
			Star->SetColorAndOpacity(FLinearColor(1, 1, 1, StarIndex < Stars ? 1.0f : 0.24f));
			USizeBox* IconSize = WidgetTree->ConstructWidget<USizeBox>();
			IconSize->SetWidthOverride(26.0f);
			IconSize->SetHeightOverride(26.0f);
			IconSize->SetContent(Star);
			StarsRow->AddChildToHorizontalBox(IconSize)->SetPadding(FMargin(3, 0));
		}
		UVerticalBoxSlot* StarsSlot = Card->AddChildToVerticalBox(StarsRow);
		StarsSlot->SetHorizontalAlignment(HAlign_Center);
		StarsSlot->SetPadding(FMargin(0, 6, 0, 2));
		if (bPlayable)
		{
			Card->AddChildToVerticalBox(AddLabel(Stars == INDEX_NONE ?
				LOCTEXT("NotCleared", "미클리어") : LOCTEXT("Cleared", "클리어"), 16));
		}
		Button->ClearChildren();
		Button->SetContent(Card);

		if (bPlayable)
		{
			Button->OnClicked.AddUniqueDynamic(this, &UT10StageWidget::OnStageOneClicked);
		}
	}
}

void UT10StageWidget::OnStageOneClicked()
{
	if (UT10GameInstance* GameInstance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
	{
		GameInstance->StartStage(TEXT("Stage1"), TEXT("/Game/Team10/Maps/L_Stage1"));
	}
}

#undef LOCTEXT_NAMESPACE
