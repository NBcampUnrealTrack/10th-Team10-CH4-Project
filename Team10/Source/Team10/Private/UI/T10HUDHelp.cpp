#include "UI/T10HUDWidget.h"
#include "UI/T10UIFont.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/NativeWidgetHost.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "GameInstance/T10GameInstance.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "GameMode/T10GameModeBase.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

#define LOCTEXT_NAMESPACE "T10HUDHelp"

namespace
{
	const FLinearColor PaperInk(FColor::FromHex(TEXT("4C3428")));
	const FLinearColor PaperRed(FColor::FromHex(TEXT("A9212E")));

	class SHUDPaperSketch final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SHUDPaperSketch) {}
		SLATE_END_ARGS()
		void Construct(const FArguments&) {}
		FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

		int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Elements,
			int32 Layer, const FWidgetStyle&, bool) const override
		{
			const FVector2f Size(Geometry.GetLocalSize());
			const auto Stroke = [&](TArray<FVector2f> Points, FLinearColor Color, float Weight)
			{
				for (FVector2f& Point : Points)
				{
					Point *= Size;
				}
				FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points),
					ESlateDrawEffect::None, Color, true, Weight);
			};

			const auto Arrow = [&](FVector2f From, FVector2f Bend, FVector2f Target)
			{
				const FVector2f Direction = ((Target - Bend) * Size).GetSafeNormal();
				const FVector2f Across(-Direction.Y, Direction.X);
				const FVector2f HeadLeft = Target + (-Direction * 12.0f + Across * 5.0f) / Size;
				const FVector2f HeadRight = Target + (-Direction * 12.0f - Across * 5.0f) / Size;
				const TArray<FVector2f> Shaft = {From, Bend, Target};
				const TArray<FVector2f> Head = {HeadLeft, Target, HeadRight};
				const FLinearColor Outline(1.0f, 0.88f, 0.69f, 0.85f);
				Stroke(Shaft, Outline, 6.0f);
				Stroke(Head, Outline, 6.0f);
				Stroke(Shaft, PaperRed, 3.6f);
				Stroke(Head, PaperRed, 3.6f);
			};
			Arrow({.128f,.080f}, {.106f,.066f}, {.077f,.074f});
			Arrow({.100f,.248f}, {.071f,.212f}, {.059f,.188f});
			Arrow({.333f,.118f}, {.341f,.090f}, {.357f,.064f});
			Arrow({.69f,.115f}, {.672f,.080f}, {.650f,.061f});
			Arrow({.843f,.800f}, {.826f,.829f}, {.819f,.860f});
			Arrow({.779f,.517f}, {.739f,.551f}, {.698f,.585f});
			return Layer;
		}
	};
}

void UT10HUDWidget::BuildHUDHelp(UCanvasPanel& Canvas)
{
	UWidgetTree& Tree = *WidgetTree;
	UOverlay* Screen = Tree.ConstructWidget<UOverlay>();
	UBorder* Black = Tree.ConstructWidget<UBorder>();
	Black->SetBrush(FSlateRoundedBoxBrush(FLinearColor::Black, 0.0f));
	UOverlaySlot* BlackSlot = Screen->AddChildToOverlay(Black);
	BlackSlot->SetHorizontalAlignment(HAlign_Fill);
	BlackSlot->SetVerticalAlignment(VAlign_Fill);

	UCanvasPanel* Page = Tree.ConstructWidget<UCanvasPanel>();
	USizeBox* PageSize = Tree.ConstructWidget<USizeBox>();
	PageSize->SetWidthOverride(1672.0f);
	PageSize->SetHeightOverride(941.0f);
	PageSize->SetContent(Page);
	UScaleBox* Fit = Tree.ConstructWidget<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	Fit->SetContent(PageSize);
	UOverlaySlot* FitSlot = Screen->AddChildToOverlay(Fit);
	FitSlot->SetHorizontalAlignment(HAlign_Fill);
	FitSlot->SetVerticalAlignment(VAlign_Fill);
	const auto Place = [&](UWidget* Widget, const FAnchors& Anchors, int32 Z)
	{
		UCanvasPanelSlot* Slot = Page->AddChildToCanvas(Widget);
		Slot->SetAnchors(Anchors);
		Slot->SetOffsets(FMargin(0));
		Slot->SetZOrder(Z);
	};
	UBorder* Paper = Tree.ConstructWidget<UBorder>();
	Paper->SetBrush(FSlateRoundedBoxBrush(FLinearColor(FColor::FromHex(TEXT("F9EBC7"))), 0.0f));
	Place(Paper, FAnchors(0, 0, 1, 1), 0);
	if (HelpIllustration)
	{
		UImage* Illustration = Tree.ConstructWidget<UImage>();
		Illustration->SetBrushFromTexture(HelpIllustration);
		Illustration->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(Illustration, FAnchors(0, 0, 1, 1), 1);
	}
	UNativeWidgetHost* Sketch = Tree.ConstructWidget<UNativeWidgetHost>();
	Sketch->SetContent(SNew(SHUDPaperSketch));
	Sketch->SetVisibility(ESlateVisibility::HitTestInvisible);
	Place(Sketch, FAnchors(0, 0, 1, 1), 2);
	const auto MakeInkLabel = [&](const FText& Text, int32 FontSize, FLinearColor Color)
	{
		UTextBlock* Label = Tree.ConstructWidget<UTextBlock>();
		Label->SetText(Text);
		Label->SetFont(T10UIFont::Make(FontSize));
		Label->SetColorAndOpacity(FSlateColor(Color));
		Label->SetJustification(ETextJustify::Center);
		Label->SetAutoWrapText(true);
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Label;
	};
	const auto Note = [&](const FText& Title, const FText& Description, const FAnchors& Area, float Tilt)
	{
		UBorder* Slip = Tree.ConstructWidget<UBorder>();
		Slip->SetBrush(FSlateRoundedBoxBrush(FLinearColor(FColor::FromHex(TEXT("F7EBCE"))), 8.0f, PaperRed, 1.6f));
		Slip->SetPadding(FMargin(10.0f, 5.0f));
		Slip->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* Content = Tree.ConstructWidget<UVerticalBox>();
		UTextBlock* Heading = MakeInkLabel(Title, 28, PaperInk);
		Heading->SetAutoWrapText(false);
		Content->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0, 0, 0, 4));
		UTextBlock* Body = MakeInkLabel(Description, 19, PaperInk);
		Body->SetAutoWrapText(false);
		Content->AddChildToVerticalBox(Body);

		UScaleBox* TextFit = Tree.ConstructWidget<UScaleBox>();
		TextFit->SetStretch(EStretch::ScaleToFit);
		TextFit->SetStretchDirection(EStretchDirection::DownOnly);
		TextFit->SetContent(Content);
		Slip->SetContent(TextFit);
		Slip->SetRenderTransformAngle(Tilt);
		Slip->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(Slip, Area, 3);
	};
	Note(LOCTEXT("TimeTitle", "시간"), LOCTEXT("TimeBody", "시간대마다 전투 효과가 달라.\n아이콘에 마우스를 올려 확인해."),
		FAnchors(.126f,.047f,.270f,.159f), -2.0f);
	Note(LOCTEXT("AugmentTitle", "증강"), LOCTEXT("AugmentBody", "선택한 효과를\n여기서 확인해."),
		FAnchors(.034f,.245f,.190f,.345f), -2.0f);
	Note(LOCTEXT("HealthTitle", "거점 체력"), LOCTEXT("HealthBody", "적이 닿으면 체력이 줄어.\n0이면 게임 오버!"),
		FAnchors(.295f,.114f,.455f,.218f), 1.5f);
	Note(LOCTEXT("ManaTitle", "마나"), LOCTEXT("ManaBody", "모아서 타워를\n소환하는 데 써."),
		FAnchors(.63f,.111f,.795f,.210f), -1.5f);
	Note(LOCTEXT("SummonTitle", "소환"), LOCTEXT("SummonBody", "마나를 써서 타워를\n대기 칸에 불러와."),
		FAnchors(.76f,.704f,.957f,.802f), 1.5f);
	Note(LOCTEXT("PlacementTitle", "설치 가능 공간"), LOCTEXT("PlacementBody", "빈 칸에 타워를 끌어 놓아.\n옮긴 뒤 4웨이브가 지나면\n다시 옮길 수 있어."),
		FAnchors(.774f,.415f,.982f,.54f), -2.0f);

	UButton* Close = Tree.ConstructWidget<UButton>();
	FButtonStyle Style;
	Style.SetNormal(FSlateRoundedBoxBrush(FLinearColor(FColor::FromHex(TEXT("E9D09B"))), 8.0f, PaperInk, 2.0f));
	Style.SetHovered(FSlateRoundedBoxBrush(FLinearColor(FColor::FromHex(TEXT("FFF3CB"))), 8.0f, PaperRed, 2.0f));
	Style.SetPressed(Style.Hovered);
	Close->SetStyle(Style);
	UTextBlock* CloseLabel = MakeInkLabel(LOCTEXT("CloseHelp", "노트 닫기"), 25, PaperInk);
	CloseLabel->SetAutoWrapText(false);
	Close->SetContent(CloseLabel);
	Close->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::ToggleHUDHelp);
	Place(Close, FAnchors(.43f,.922f,.57f,.974f), 3);

	UCanvasPanelSlot* PageSlot = Canvas.AddChildToCanvas(Screen);
	PageSlot->SetAnchors(FAnchors(0, 0, 1, 1));
	PageSlot->SetOffsets(FMargin(0));
	PageSlot->SetZOrder(45);
	Screen->SetVisibility(ESlateVisibility::Collapsed);
	HelpPanel = Screen;
}

void UT10HUDWidget::ToggleHUDHelp()
{
	if (!HelpPanel || ResultPanel || (SettingsPanel && SettingsPanel->IsVisible()))
	{
		return;
	}

	UWorld* World = GetWorld();
	AT10GameModeBase* Mode = World ? World->GetAuthGameMode<AT10GameModeBase>() : nullptr;
	if (!Mode)
	{
		return;
	}

	const bool bClosing = HelpPanel->IsVisible();
	const bool bWasPaused = World->IsPaused();
	if (!bClosing && !bWasPaused)
	{
		Mode->RequestTogglePause();
		bHelpPausedGame = World->IsPaused();
	}

	const auto SwapPage = [HUD = TWeakObjectPtr<UT10HUDWidget>(this),
		GameMode = TWeakObjectPtr<AT10GameModeBase>(Mode), bClosing]()
	{
		if (UT10HUDWidget* Widget = HUD.Get(); Widget && Widget->HelpPanel && !Widget->ResultPanel)
		{
			Widget->HelpPanel->SetVisibility(bClosing ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
			Widget->SetKeyboardFocus();
			if (bClosing && Widget->bHelpPausedGame)
			{
				if (AT10GameModeBase* ActiveMode = GameMode.Get(); ActiveMode && ActiveMode->GetWorld()->IsPaused())
				{
					ActiveMode->RequestTogglePause();
				}
				Widget->bHelpPausedGame = false;
			}
		}
	};
	if (UT10GameInstance* Instance = World->GetGameInstance<UT10GameInstance>())
	{
		Instance->FadeBetweenMenus(SwapPage);
	}
	else
	{
		SwapPage();
	}
}

#undef LOCTEXT_NAMESPACE
