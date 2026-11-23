#include "UI/T10StageWidget.h"

#include "UI/T10UIFont.h"
#include "Controller/T10MenuPlayerController.h"
#include "InputCoreTypes.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Button.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "GameInstance/T10GameInstance.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "T10Stage"

namespace
{
	constexpr double PreviewWidth = 500.0;
	const FLinearColor StageGold(FColor::FromHex(TEXT("DDB46A")));
	const FLinearColor StageNavy(FColor::FromHex(TEXT("152231")));
	const FLinearColor StageAmber(FColor::FromHex(TEXT("715022")));

	struct FStageEntry
	{
		FName ButtonName;
		FName StageId;
		FName LevelName;
		FName SelectHandler;
	};

	const FStageEntry Stages[] = {
		{TEXT("Stage"), TEXT("Stage1"), TEXT("/Game/Team10/Maps/L_Stage1"), TEXT("OnStageOneClicked")},
		{TEXT("Stage2"), TEXT("Stage2"), NAME_None, TEXT("OnStageTwoClicked")},
		{TEXT("Stage3"), TEXT("Stage3"), NAME_None, TEXT("OnStageThreeClicked")},
		{TEXT("Stage4"), TEXT("Stage4"), NAME_None, TEXT("OnStageFourClicked")},
		{TEXT("Stage4_1"), TEXT("Stage5"), NAME_None, TEXT("OnStageFiveClicked")},
		{TEXT("Stage4_2"), TEXT("Stage6"), NAME_None, TEXT("OnStageSixClicked")}
	};

	FText GetStageTitle(int32 Index)
	{
		return FText::Format(LOCTEXT("StageName", "스테이지 {0}"), FText::AsNumber(Index + 1));
	}

	UTextBlock* MakeStageLabel(UWidgetTree& Tree, FText Text, int32 Size)
	{
		UTextBlock* Label = Tree.ConstructWidget<UTextBlock>();
		Label->SetText(Text);
		Label->SetFont(T10UIFont::Make(Size));
		Label->SetColorAndOpacity(FSlateColor(StageGold));
		Label->SetJustification(ETextJustify::Center);
		return Label;
	}

	void ApplyStageButtonStyle(UButton& Button, const FLinearColor& Fill, bool bSelected)
	{
		FButtonStyle Style = Button.GetStyle();
		Style.SetNormal(FSlateRoundedBoxBrush(Fill, 8.0f, StageGold, bSelected ? 3.0f : 1.5f));
		Style.SetHovered(FSlateRoundedBoxBrush(Fill * FLinearColor(1.25f, 1.25f, 1.25f), 8.0f, StageGold, 2.0f));
		Style.SetPressed(FSlateRoundedBoxBrush(Fill * FLinearColor(0.75f, 0.75f, 0.75f), 8.0f, StageGold, 2.0f));
		Style.SetDisabled(FSlateRoundedBoxBrush(StageNavy, 8.0f, StageGold * 0.5f, 1.0f));
		Button.SetStyle(Style);
	}
}

UT10StageWidget::UT10StageWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Preview(
		TEXT("/Game/Team10/UI/CodexMenu/T_Stage1Preview.T_Stage1Preview"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Star(
		TEXT("/Game/Team10/UI/Asset_Icon/Icon_Resources_Star01_Gold.Icon_Resources_Star01_Gold"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> TimeOfDay(
		TEXT("/Game/Team10/UI/CodexMenu/T_Stage1TimeOfDay.T_Stage1TimeOfDay"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Background(
		TEXT("/Game/Team10/UI/CodexMenu/T_StageSelectionBackground.T_StageSelectionBackground"));
	SelectionBackground = Background.Object;
	StageOnePreview = Preview.Object;
	StageOneTimeOfDay = TimeOfDay.Object;
	StarIcon = Star.Object;
}

void UT10StageWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	T10UIFont::ApplyToWidgetTree(WidgetTree);
	SetIsFocusable(true);

	UCanvasPanel* Canvas = Cast<UCanvasPanel>(GetRootWidget());
	if (!Canvas || !WidgetTree)
	{
		return;
	}

	if (SelectionBackground)
	{
		UImage* Background = WidgetTree->ConstructWidget<UImage>();
		Background->SetBrushFromTexture(SelectionBackground);
		Background->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* BackgroundSlot = Canvas->AddChildToCanvas(Background);
		BackgroundSlot->SetAnchors(FAnchors(0, 0, 1, 1));
		BackgroundSlot->SetOffsets(FMargin(0));
		BackgroundSlot->SetZOrder(-1);
	}

	UBorder* Heading = WidgetTree->ConstructWidget<UBorder>();
	Heading->SetBrush(FSlateRoundedBoxBrush(StageNavy, 8.0f, StageGold, 2.0f));
	Heading->SetVerticalAlignment(VAlign_Center);
	Heading->SetContent(MakeStageLabel(*WidgetTree, LOCTEXT("StageSelectTitle", "스테이지 선택"), 28));
	UCanvasPanelSlot* HeadingSlot = Canvas->AddChildToCanvas(Heading);
	HeadingSlot->SetAnchors(FAnchors(0.056f, 0.024f, 0.25f, 0.087f));
	HeadingSlot->SetOffsets(FMargin(0));
	HeadingSlot->SetZOrder(5);

	UButton* Back = WidgetTree->ConstructWidget<UButton>();
	ApplyStageButtonStyle(*Back, StageNavy, false);
	Back->SetContent(MakeStageLabel(*WidgetTree, LOCTEXT("BackToTitle", "뒤로"), 23));
	Back->OnClicked.AddUniqueDynamic(this, &UT10StageWidget::ReturnToTitle);
	UCanvasPanelSlot* BackSlot = Canvas->AddChildToCanvas(Back);
	BackSlot->SetAnchors(FAnchors(0.056f, 0.935f, 0.16f, 0.984f));
	BackSlot->SetOffsets(FMargin(0));
	BackSlot->SetZOrder(5);

	const UT10GameInstance* Instance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this));
	StageButtons.SetNum(UE_ARRAY_COUNT(Stages));
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Stages); ++Index)
	{
		UButton* Button = Cast<UButton>(GetWidgetFromName(Stages[Index].ButtonName));
		if (!Button)
		{
			continue;
		}

		StageButtons[Index] = Button;
		Button->SetIsEnabled(true);
		FScriptDelegate Select;
		Select.BindUFunction(this, Stages[Index].SelectHandler);
		Button->OnClicked.AddUnique(Select);

		const bool bPlayable = !Stages[Index].LevelName.IsNone();
		UVerticalBox* Card = WidgetTree->ConstructWidget<UVerticalBox>();
		Card->SetVisibility(ESlateVisibility::HitTestInvisible);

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
			UOverlaySlot* TextSlot = Placeholder->AddChildToOverlay(MakeStageLabel(*WidgetTree, LOCTEXT("ComingSoon", "준비 중"), 23));
			TextSlot->SetHorizontalAlignment(HAlign_Center);
			TextSlot->SetVerticalAlignment(VAlign_Center);
			PreviewArea->SetContent(Placeholder);
		}
		Card->AddChildToVerticalBox(PreviewArea)->SetPadding(FMargin(12, 0, 12, 8));
		Card->AddChildToVerticalBox(MakeStageLabel(*WidgetTree, GetStageTitle(Index), 26));

		const int32 Stars = Instance ? Instance->GetStageStars(Stages[Index].StageId) : INDEX_NONE;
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
		Button->ClearChildren();
		Button->SetContent(Card);

	}

	UBorder* Detail = WidgetTree->ConstructWidget<UBorder>();
	Detail->SetBrush(FSlateRoundedBoxBrush(StageNavy, 10.0f, StageGold, 2.0f));
	Detail->SetPadding(FMargin(18, 25));
	UCanvasPanelSlot* DetailSlot = Canvas->AddChildToCanvas(Detail);
	DetailSlot->SetAnchors(FAnchors(0.685f, 0.18f, 0.965f, 0.84f));
	DetailSlot->SetOffsets(FMargin(0));
	DetailSlot->SetZOrder(5);

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	Detail->SetContent(Content);
	DetailTitle = MakeStageLabel(*WidgetTree, FText::GetEmpty(), 32);
	Content->AddChildToVerticalBox(DetailTitle)->SetPadding(FMargin(0, 8, 0, 14));

	const auto AddDivider = [&](UVerticalBox& Section)
	{
		UHorizontalBox* Divider = WidgetTree->ConstructWidget<UHorizontalBox>();
		const auto AddLine = [&]()
		{
			UBorder* Line = WidgetTree->ConstructWidget<UBorder>();
			Line->SetBrush(FSlateRoundedBoxBrush(StageGold, 1.0f));
			USizeBox* LineSize = WidgetTree->ConstructWidget<USizeBox>();
			LineSize->SetHeightOverride(2.0f);
			LineSize->SetContent(Line);
			UHorizontalBoxSlot* LineSlot = Divider->AddChildToHorizontalBox(LineSize);
			LineSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			LineSlot->SetVerticalAlignment(VAlign_Center);
		};
		AddLine();
		Divider->AddChildToHorizontalBox(MakeStageLabel(*WidgetTree, LOCTEXT("DividerDiamond", "◆"), 14))
			->SetPadding(FMargin(8, 0));
		AddLine();
		Section.AddChildToVerticalBox(Divider)->SetPadding(FMargin(0, 7));
	};
	UScaleBox* PreviewFit = WidgetTree->ConstructWidget<UScaleBox>();
	PreviewFit->SetStretch(EStretch::ScaleToFit);
	Content->AddChildToVerticalBox(PreviewFit)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UVerticalBox* Artwork = WidgetTree->ConstructWidget<UVerticalBox>();
	AddDivider(*Artwork);
	UOverlay* Preview = WidgetTree->ConstructWidget<UOverlay>();
	Artwork->AddChildToVerticalBox(Preview);
	DetailImage = WidgetTree->ConstructWidget<UImage>();
	UOverlaySlot* ImageSlot = Preview->AddChildToOverlay(DetailImage);
	ImageSlot->SetHorizontalAlignment(HAlign_Fill);
	ImageSlot->SetVerticalAlignment(VAlign_Fill);

	USizeBox* PlaceholderSize = WidgetTree->ConstructWidget<USizeBox>();
	PlaceholderSize->SetWidthOverride(PreviewWidth);
	PlaceholderSize->SetHeightOverride(PreviewWidth * 806.0 / 1080.0);
	UOverlay* Placeholder = WidgetTree->ConstructWidget<UOverlay>();
	PlaceholderSize->SetContent(Placeholder);
	DetailPlaceholder = MakeStageLabel(*WidgetTree, LOCTEXT("ComingSoon", "준비 중"), 24);
	UOverlaySlot* PlaceholderSlot = Placeholder->AddChildToOverlay(DetailPlaceholder);
	PlaceholderSlot->SetHorizontalAlignment(HAlign_Center);
	PlaceholderSlot->SetVerticalAlignment(VAlign_Center);
	Preview->AddChildToOverlay(PlaceholderSize)->SetHorizontalAlignment(HAlign_Fill);
	AddDivider(*Artwork);
	CastChecked<UScaleBoxSlot>(PreviewFit->SetContent(Artwork))->SetVerticalAlignment(VAlign_Top);

	ConfirmButton = WidgetTree->ConstructWidget<UButton>();
	ApplyStageButtonStyle(*ConfirmButton, StageAmber, false);
	ConfirmButton->SetContent(MakeStageLabel(*WidgetTree, LOCTEXT("ConfirmStage", "선택"), 27));
	ConfirmButton->OnClicked.AddUniqueDynamic(this, &UT10StageWidget::ConfirmStage);
	USizeBox* ConfirmSize = WidgetTree->ConstructWidget<USizeBox>();
	ConfirmSize->SetHeightOverride(62.0f);
	ConfirmSize->SetWidthOverride(190.0f);
	ConfirmSize->SetContent(ConfirmButton);
	UVerticalBoxSlot* ConfirmSlot = Content->AddChildToVerticalBox(ConfirmSize);
	ConfirmSlot->SetHorizontalAlignment(HAlign_Center);
	ConfirmSlot->SetPadding(FMargin(0, 10, 0, 4));

	SelectStage(0);
}

void UT10StageWidget::SelectStage(int32 Index)
{
	if (!StageButtons.IsValidIndex(Index) || !StageButtons[Index] || !ConfirmButton)
	{
		return;
	}

	SelectedIndex = Index;
	for (int32 ButtonIndex = 0; ButtonIndex < StageButtons.Num(); ++ButtonIndex)
	{
		if (UButton* Button = StageButtons[ButtonIndex])
		{
			const bool bSelected = ButtonIndex == SelectedIndex;
			ApplyStageButtonStyle(*Button, bSelected ? StageAmber : StageNavy, bSelected);
		}
	}

	const bool bPlayable = !Stages[Index].LevelName.IsNone();
	UTexture2D* Art = Index == 0 ? (StageOneTimeOfDay ? StageOneTimeOfDay.Get() : StageOnePreview.Get()) : nullptr;
	DetailTitle->SetText(GetStageTitle(Index));
	FSlateBrush PreviewBrush;
	PreviewBrush.SetResourceObject(Art);
	if (Art)
	{
		constexpr float HeaderFraction = 84.0f / 890.0f;
		const float Top = Art == StageOneTimeOfDay.Get() ? HeaderFraction : 0.0f;
		PreviewBrush.SetUVRegion(FBox2f(FVector2f(0, Top), FVector2f(1, 1)));
		PreviewBrush.SetImageSize(FVector2D(PreviewWidth, PreviewWidth * Art->GetSizeY() * (1.0f - Top) / Art->GetSizeX()));
	}
	DetailImage->SetBrush(PreviewBrush);
	DetailImage->SetVisibility(Art ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	DetailPlaceholder->GetParent()->GetParent()->SetVisibility(Art ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	ConfirmButton->SetIsEnabled(bPlayable);
}

void UT10StageWidget::OnStageOneClicked() { SelectStage(0); }
void UT10StageWidget::OnStageTwoClicked() { SelectStage(1); }
void UT10StageWidget::OnStageThreeClicked() { SelectStage(2); }
void UT10StageWidget::OnStageFourClicked() { SelectStage(3); }
void UT10StageWidget::OnStageFiveClicked() { SelectStage(4); }
void UT10StageWidget::OnStageSixClicked() { SelectStage(5); }

void UT10StageWidget::ConfirmStage()
{
	if (!StageButtons.IsValidIndex(SelectedIndex) || Stages[SelectedIndex].LevelName.IsNone())
	{
		return;
	}

	if (UT10GameInstance* GameInstance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
	{
		const FStageEntry& Stage = Stages[SelectedIndex];
		GameInstance->StartStage(Stage.StageId, Stage.LevelName);
	}
}

FReply UT10StageWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() != EKeys::Escape)
	{
		return Super::NativeOnPreviewKeyDown(Geometry, Event);
	}
	if (!Event.IsRepeat())
	{
		ReturnToTitle();
	}
	return FReply::Handled();
}

void UT10StageWidget::ReturnToTitle()
{
	if (AT10MenuPlayerController* Controller = Cast<AT10MenuPlayerController>(GetOwningPlayer()))
	{
		Controller->ReturnToTitleScreen();
		return;
	}
	if (UT10GameInstance* Instance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
	{
		Instance->ReturnToMainMenu();
	}
}

#undef LOCTEXT_NAMESPACE
