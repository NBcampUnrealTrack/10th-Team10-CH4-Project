#include "UI/T10HUDWidget.h"
#include "UI/T10UIFont.h"
#include "UI/T10DisplaySettingsWidget.h"
#include "UI/T10QuitPrompt.h"
#include "InputCoreTypes.h"

#include "Augment/T10AugmentSubsystem.h"
#include "Stats/T10StageStatsSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/NativeWidgetHost.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "GameMode/T10GameModeBase.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Containers/Ticker.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameState/T10GameStateBase.h"
#include "GameInstance/T10GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "../../TowerSummoner.h"

#define LOCTEXT_NAMESPACE "T10CombatHUD"

namespace
{
	const FLinearColor TextColor(FColor::FromHex(TEXT("F0E0C5")));
	const FLinearColor PanelColor(FColor::FromHex(TEXT("1B1A18")));
	const FLinearColor PanelEdge(FColor::FromHex(TEXT("B68E55")));
	const FLinearColor DividerColor(FColor::FromHex(TEXT("5D442B")));
	constexpr double TopHUDScale = 0.70;
	constexpr double StatusRailScale = TopHUDScale * 1.30;
	constexpr double SummonHUDScale = 0.80;

	constexpr int32 TopTextSize(int32 Size)
	{
		return (Size * 4 + 2) / 5;
	}

	enum class EStatPlateSide { Center, Left, Right };

	class SStatPlate final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SStatPlate) : _Side(EStatPlateSide::Center) {}
			SLATE_ARGUMENT(EStatPlateSide, Side)
		SLATE_END_ARGS()
		void Construct(const FArguments& Args) { Side = Args._Side; }

		FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

		int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const FVector2f Size(Geometry.GetLocalSize());
			const float Inset = FMath::Min(48.0f, Size.X * 0.16f);
			const bool bLeft = Side == EStatPlateSide::Left;
			const bool bRight = Side == EStatPlateSide::Right;
			const FVector2f Start(bRight ? 0.0f : 2.0f, 2);
			TArray<FVector2f> Outline = {Start, {bLeft ? Size.X : Size.X - 2, 2},
				{bLeft ? Size.X : Size.X - Inset, Size.Y - 2},
				{bRight ? 0.0f : Inset, Size.Y - 2}};
			TArray<FSlateVertex> Vertices;
			const FColor Top = FColor::FromHex(TEXT("242321"));
			const FColor Bottom = FColor::FromHex(TEXT("100F0E"));
			for (int32 Index = 0; Index < Outline.Num(); ++Index)
			{
				Vertices.Add(FSlateVertex::Make(Geometry.GetAccumulatedRenderTransform(), Outline[Index],
					FVector2f::ZeroVector, Index < 2 ? Top : Bottom));
			}
			const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
			const FSlateResourceHandle Resource = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
			FSlateDrawElement::MakeCustomVerts(Elements, Layer, Resource, Vertices, {0, 1, 2, 0, 2, 3}, nullptr, 0, 0);
			// The center plate covers the wings' open inner edge.
			if (bLeft)
			{
				Outline = {Outline[2], Outline[3], Outline[0], Outline[1]};
			}
			else if (!bRight)
			{
				Outline.Add(Start);
			}
			FSlateDrawElement::MakeLines(Elements, Layer + 1, Geometry.ToPaintGeometry(), Outline, ESlateDrawEffect::None, DividerColor, true, 4.0f);
			FSlateDrawElement::MakeLines(Elements, Layer + 2, Geometry.ToPaintGeometry(), MoveTemp(Outline), ESlateDrawEffect::None, PanelEdge, true, 1.5f);
			return Layer + 2;
		}

	private:
		EStatPlateSide Side = EStatPlateSide::Center;
	};

	class SHUDManaDrop final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SHUDManaDrop) {}
		SLATE_END_ARGS()
		void Construct(const FArguments&) {}
		FVector2D ComputeDesiredSize(float) const override { return FVector2D(29, 30); }

		int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const FVector2f Center = FVector2f(Geometry.GetLocalSize()) * 0.5f;
			const FVector2f Rim[] = {{0,-13}, {8,-3}, {10,4}, {5,11}, {-5,11}, {-10,4}, {-8,-3}};
			const FColor Colors[] = {FColor(159,238,255), FColor(59,193,241), FColor(24,122,200),
				FColor(45,154,224), FColor(36,149,217), FColor(47,175,231), FColor(130,222,250)};
			TArray<FSlateVertex> Verts;
			const auto Transform = Geometry.GetAccumulatedRenderTransform();
			Verts.Add(FSlateVertex::Make(Transform, Center, FVector2f::ZeroVector, FColor(64,185,246)));
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Rim); ++Index)
			{
				Verts.Add(FSlateVertex::Make(Transform, Center + Rim[Index], FVector2f::ZeroVector, Colors[Index]));
			}
			TArray<SlateIndex> Triangles;
			for (int32 Index = 1; Index <= UE_ARRAY_COUNT(Rim); ++Index)
			{
				Triangles.Append({0, static_cast<SlateIndex>(Index), static_cast<SlateIndex>(Index % UE_ARRAY_COUNT(Rim) + 1)});
			}
			const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
			const FSlateResourceHandle Resource = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
			FSlateDrawElement::MakeCustomVerts(Elements, Layer, Resource, Verts, Triangles, nullptr, 0, 0);
			FSlateDrawElement::MakeLines(Elements, Layer + 1, Geometry.ToPaintGeometry(),
				TArray<FVector2f>{Center + FVector2f(-6,2), Center + FVector2f(-5,-2), Center + FVector2f(-2,-6)},
				ESlateDrawEffect::None, FLinearColor(0.72f, 0.95f, 1.0f), true, 2.0f);
			return Layer + 1;
		}
	};

	UWidget* MakeHUDManaDrop(UWidgetTree& Tree)
	{
		UNativeWidgetHost* Icon = Tree.ConstructWidget<UNativeWidgetHost>();
		Icon->SetContent(SNew(SHUDManaDrop));
		Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Icon;
	}

	class SHUDGearIcon final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SHUDGearIcon) {}
		SLATE_END_ARGS()
		void Construct(const FArguments&) {}
		FVector2D ComputeDesiredSize(float) const override { return FVector2D(36, 36); }

		int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const FVector2f Center = FVector2f(Geometry.GetLocalSize()) * 0.5f;
			TArray<FVector2f> Cog;
			TArray<FVector2f> Hole;
			for (int32 Index = 0; Index <= 32; ++Index)
			{
				const float Angle = Index * (2.0f * PI / 32.0f);
				const FVector2f Direction(FMath::Cos(Angle), FMath::Sin(Angle));
				const float Radius = Index % 4 == 1 || Index % 4 == 2 ? 15.0f : 11.5f;
				Cog.Add(Center + Direction * Radius);
				Hole.Add(Center + Direction * 5.0f);
			}
			FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Cog),
				ESlateDrawEffect::None, TextColor, true, 3.0f);
			FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Hole),
				ESlateDrawEffect::None, TextColor, true, 2.5f);
			return Layer;
		}
	};

	class SSummonSeal final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SSummonSeal) {}
		SLATE_END_ARGS()
		void Construct(const FArguments&) {}

		FVector2D ComputeDesiredSize(float) const override { return FVector2D(72, 72); }

		int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const FVector2f Center = FVector2f(Geometry.GetLocalSize()) * 0.5f;
			const float Radius = FMath::Min(Center.X, Center.Y) - 3.0f;
			if (Radius <= 0.0f)
			{
				return Layer;
			}
			const auto DrawRing = [&](float RingRadius, int32 Sides, float Offset)
			{
				TArray<FVector2f> Points;
				for (int32 Index = 0; Index <= Sides; ++Index)
				{
					const float Angle = Offset + (2.0f * PI * Index / Sides);
					Points.Add(Center + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * RingRadius);
				}
				FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points),
					ESlateDrawEffect::None, TextColor, true, 1.3f);
			};
			DrawRing(Radius, 48, 0.0f);
			DrawRing(Radius * 0.57f, 36, 0.0f);
			DrawRing(Radius, 3, -PI / 2.0f);
			DrawRing(Radius, 3, PI / 2.0f);
			return Layer;
		}
	};

	UTextBlock* MakeLabel(UWidgetTree& Tree, const FText& Text, int32 Size,
		const FLinearColor& Color = TextColor, FName Name = NAME_None)
	{
		UTextBlock* Label = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Label->SetText(Text);
		Label->SetFont(T10UIFont::Make(Size));
		Label->SetColorAndOpacity(FSlateColor(Color));
		Label->SetJustification(ETextJustify::Center);
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Label;
	}

	USizeBox* Sized(UWidgetTree& Tree, UWidget* Content, float Width, float Height)
	{
		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(Height);
		Box->SetContent(Content);
		return Box;
	}

	UBorder* Frame(UWidgetTree& Tree, UWidget* Content, const FMargin& Padding)
	{
		UBorder* Border = Tree.ConstructWidget<UBorder>();
		Border->SetBrush(FSlateRoundedBoxBrush(PanelColor, 9.0f, PanelEdge, 1.3f));
		Border->SetPadding(Padding);
		Border->SetContent(Content);
		UBorder* Outer = Tree.ConstructWidget<UBorder>();
		Outer->SetBrush(FSlateRoundedBoxBrush(PanelColor, 12.0f, DividerColor, 2.0f));
		Outer->SetPadding(FMargin(3.0f));
		Outer->SetContent(Border);
		return Outer;
	}

	void AddStatPlate(UWidgetTree& Tree, UCanvasPanel& Board, UWidget* Content,
		const FVector2D& Position, const FVector2D& Size, int32 ZOrder,
		EStatPlateSide Side = EStatPlateSide::Center)
	{
		UOverlay* Overlay = Tree.ConstructWidget<UOverlay>();
		UNativeWidgetHost* Backdrop = Tree.ConstructWidget<UNativeWidgetHost>();
		Backdrop->SetContent(SNew(SStatPlate).Side(Side));
		Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlaySlot* BackgroundSlot = Overlay->AddChildToOverlay(Backdrop);
		BackgroundSlot->SetHorizontalAlignment(HAlign_Fill);
		BackgroundSlot->SetVerticalAlignment(VAlign_Fill);
		UOverlaySlot* TextSlot = Overlay->AddChildToOverlay(Content);
		TextSlot->SetHorizontalAlignment(HAlign_Center);
		TextSlot->SetVerticalAlignment(VAlign_Center);
		UCanvasPanelSlot* PanelSlot = Board.AddChildToCanvas(Sized(Tree, Overlay, Size.X, Size.Y));
		PanelSlot->SetPosition(Position);
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetZOrder(ZOrder);
	}

	void Dock(UCanvasPanel& Canvas, UWidget* Content, const FVector2D& Anchor, const FVector2D& Offset, double Scale = 1.0)
	{
		UCanvasPanelSlot* PanelSlot = Canvas.AddChildToCanvas(Content);
		PanelSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		PanelSlot->SetAlignment(Anchor);
		PanelSlot->SetPosition(Offset);
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetZOrder(5);
		Content->SetRenderTransformPivot(Anchor);
		Content->SetRenderScale(FVector2D(Scale));
	}

	void AddCell(UHorizontalBox& Row, UWidget* Widget, float Left = 0.0f)
	{
		UHorizontalBoxSlot* Cell = Row.AddChildToHorizontalBox(Widget);
		Cell->SetVerticalAlignment(VAlign_Center);
		Cell->SetPadding(FMargin(Left, 0.0f, 0.0f, 0.0f));
	}

	void AddDivider(UWidgetTree& Tree, UHorizontalBox& Row, float Height)
	{
		UBorder* Divider = Tree.ConstructWidget<UBorder>();
		Divider->SetBrush(FSlateRoundedBoxBrush(DividerColor, 0.0f));
		UHorizontalBoxSlot* Cell = Row.AddChildToHorizontalBox(Sized(Tree, Divider, 2, Height));
		Cell->SetVerticalAlignment(VAlign_Center);
		Cell->SetPadding(FMargin(22.0f, 0.0f));
	}

	FButtonStyle MakeButtonStyle(const FLinearColor& Fill, const FLinearColor& Outline)
	{
		FButtonStyle Style;
		Style.SetNormal(FSlateRoundedBoxBrush(Fill, 8.0f, Outline, 2.0f));
		Style.SetHovered(FSlateRoundedBoxBrush(Fill * FLinearColor(1.5f, 1.5f, 1.5f), 8.0f, TextColor, 2.0f));
		Style.SetPressed(FSlateRoundedBoxBrush(Fill * FLinearColor(0.65f, 0.65f, 0.65f), 8.0f, Outline, 2.0f));
		Style.SetNormalPadding(FMargin(4.0f));
		Style.SetPressedPadding(FMargin(4.0f, 5.0f, 4.0f, 3.0f));
		return Style;
	}

	void StyleButton(UButton& Button, const FLinearColor& Fill, const FLinearColor& Outline)
	{
		Button.SetStyle(MakeButtonStyle(Fill, Outline));
		Button.SetColorAndOpacity(FLinearColor::White);
		Button.SetBackgroundColor(FLinearColor::White);
		Button.SetVisibility(ESlateVisibility::Visible);
	}
}

void UT10HUDWidget::BuildCombatLayout()
{
	UCanvasPanel* Canvas = Cast<UCanvasPanel>(GetRootWidget());
	if (HealthLabel || !Canvas || !WidgetTree || !Pause || !DoubleSpeed || !Retry || !Build_Button || !TowerSlot)
	{
		return;
	}

	for (UWidget* Child : Canvas->GetAllChildren())
	{
		Child->SetVisibility(ESlateVisibility::Collapsed);
	}

	UWidgetTree& Tree = *WidgetTree;
	BuildStatusRail(*Canvas);
	UCanvasPanel* StatsBoard = Tree.ConstructWidget<UCanvasPanel>();
	constexpr float IconGap = 14.0f;
	constexpr float ValueGap = 14.0f;
	UHorizontalBox* HealthRow = Tree.ConstructWidget<UHorizontalBox>();
	AddCell(*HealthRow, MakeLabel(Tree, LOCTEXT("Heart", "♥"), 26,
		FLinearColor(FColor::FromHex(TEXT("D94136"))), TEXT("HUD_HeartIcon")));
	AddCell(*HealthRow, MakeLabel(Tree, LOCTEXT("Health", "체력"), TopTextSize(24)), IconGap);
	HealthLabel = MakeLabel(Tree, FText::GetEmpty(), TopTextSize(28), TextColor, TEXT("HUD_HealthValue"));
	AddCell(*HealthRow, HealthLabel, ValueGap);
	AddStatPlate(Tree, *StatsBoard, HealthRow, FVector2D(0, 15), FVector2D(415, 76), 0, EStatPlateSide::Left);

	UHorizontalBox* RoundRow = Tree.ConstructWidget<UHorizontalBox>();
	AddCell(*RoundRow, MakeLabel(Tree, LOCTEXT("Wave", "웨이브"), TopTextSize(29)));
	RoundLabel = MakeLabel(Tree, FText::GetEmpty(), TopTextSize(36), TextColor, TEXT("HUD_RoundValue"));
	AddCell(*RoundRow, RoundLabel, 16);
	AddStatPlate(Tree, *StatsBoard, RoundRow, FVector2D(342, 5), FVector2D(356, 86), 2);

	UHorizontalBox* ManaHeading = Tree.ConstructWidget<UHorizontalBox>();
	AddCell(*ManaHeading, MakeHUDManaDrop(Tree));
	AddCell(*ManaHeading, MakeLabel(Tree, LOCTEXT("Mana", "마나"), TopTextSize(24)), IconGap);
	ManaLabel = MakeLabel(Tree, FText::GetEmpty(), TopTextSize(28), TextColor, TEXT("HUD_ManaValue"));
	AddCell(*ManaHeading, ManaLabel, ValueGap);
	AddStatPlate(Tree, *StatsBoard, ManaHeading, FVector2D(625, 15), FVector2D(415, 76), 0, EStatPlateSide::Right);

	UHorizontalBox* EnemyRow = Tree.ConstructWidget<UHorizontalBox>();
	AddCell(*EnemyRow, MakeLabel(Tree, LOCTEXT("Enemies", "남은 몬스터"), TopTextSize(24)));
	EnemyCountLabel = MakeLabel(Tree, FText::GetEmpty(), TopTextSize(29), TextColor, TEXT("HUD_EnemyValue"));
	AddCell(*EnemyRow, EnemyCountLabel, 15);
	AddStatPlate(Tree, *StatsBoard, EnemyRow, FVector2D(338, 88), FVector2D(364, 60), 1);
	Dock(*Canvas, Sized(Tree, StatsBoard, 1040, 148), FVector2D(0.5, 0), FVector2D::ZeroVector, TopHUDScale);

	UHorizontalBox* Controls = Tree.ConstructWidget<UHorizontalBox>();
	Pause->RemoveFromParent();
	StyleButton(*Pause, PanelColor, PanelEdge);
	UHorizontalBox* PauseBars = Tree.ConstructWidget<UHorizontalBox>();
	for (const float LeftPadding : {0.0f, 8.0f})
	{
		UBorder* Bar = Tree.ConstructWidget<UBorder>();
		Bar->SetBrush(FSlateRoundedBoxBrush(TextColor, 1.0f));
		AddCell(*PauseBars, Sized(Tree, Bar, 7, 25), LeftPadding);
	}
	PauseIcon = Tree.ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("HUD_PauseIcon"));
	PauseIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
	PauseIcon->AddChild(PauseBars);
	PauseIcon->AddChild(MakeLabel(Tree, LOCTEXT("ResumeIcon", "▶"), 27));
	UButtonSlot* PauseIconSlot = CastChecked<UButtonSlot>(Pause->SetContent(PauseIcon));
	PauseIconSlot->SetHorizontalAlignment(HAlign_Center);
	PauseIconSlot->SetVerticalAlignment(VAlign_Center);
	Pause->SetToolTipText(LOCTEXT("PauseTip", "일시정지 / 계속"));
	AddCell(*Controls, Sized(Tree, Pause, 72, 70));

	DoubleSpeed->RemoveFromParent();
	StyleButton(*DoubleSpeed, PanelColor, PanelEdge);
	GameSpeedLabel = MakeLabel(Tree, FText::GetEmpty(), TopTextSize(25), TextColor, TEXT("HUD_SpeedValue"));
	DoubleSpeed->SetContent(GameSpeedLabel);
	DoubleSpeed->SetToolTipText(LOCTEXT("SpeedTip", "게임 속도 변경"));
	AddCell(*Controls, Sized(Tree, DoubleSpeed, 104, 70), 8);

	SettingsButton = Tree.ConstructWidget<UButton>(UButton::StaticClass(), TEXT("HUD_Settings"));
	StyleButton(*SettingsButton, PanelColor, PanelEdge);
	UNativeWidgetHost* Gear = Tree.ConstructWidget<UNativeWidgetHost>();
	Gear->SetContent(SNew(SHUDGearIcon));
	Gear->SetVisibility(ESlateVisibility::HitTestInvisible);
	SettingsButton->SetContent(Gear);
	SettingsButton->SetToolTipText(LOCTEXT("SettingsTip", "게임 메뉴"));
	SettingsButton->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::ToggleHUDSettings);
	AddCell(*Controls, Sized(Tree, SettingsButton, 72, 70), 8);
	UButton* HelpButton = Tree.ConstructWidget<UButton>();
	StyleButton(*HelpButton, PanelColor, PanelEdge);
	HelpButton->SetContent(MakeLabel(Tree, LOCTEXT("HelpIcon", "?"), 33));
	HelpButton->SetToolTipText(LOCTEXT("HelpTip", "게임 도움말"));
	HelpButton->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::ToggleHUDHelp);
	AddCell(*Controls, Sized(Tree, HelpButton, 72, 70), 8);
	Dock(*Canvas, Controls, FVector2D(1, 0), FVector2D(-23, 13), TopHUDScale);
	BuildHUDHelp(*Canvas);

	Retry->RemoveFromParent();
	StyleButton(*Retry, PanelColor, PanelEdge);
	UOverlay* SettingsOverlay = Tree.ConstructWidget<UOverlay>();
	UBorder* Shade = Tree.ConstructWidget<UBorder>();
	Shade->SetBrush(FSlateColorBrush(FLinearColor(0, 0, 0, 0.65f)));
	UOverlaySlot* ShadeSlot = SettingsOverlay->AddChildToOverlay(Shade);
	ShadeSlot->SetHorizontalAlignment(HAlign_Fill);
	ShadeSlot->SetVerticalAlignment(VAlign_Fill);

	UVerticalBox* Settings = Tree.ConstructWidget<UVerticalBox>();
	Settings->AddChildToVerticalBox(MakeLabel(Tree, LOCTEXT("SettingsTitle", "게임 설정"), 34))
		->SetPadding(FMargin(0, 0, 0, 18));
	const auto AddVolumeSlider = [&](const FText& Label)
	{
		Settings->AddChildToVerticalBox(MakeLabel(Tree, Label, 21))
			->SetPadding(FMargin(0, 0, 0, 3));
		USlider* Slider = Tree.ConstructWidget<USlider>();
		Slider->SetSliderBarColor(PanelEdge);
		Slider->SetSliderHandleColor(TextColor);
		Settings->AddChildToVerticalBox(Sized(Tree, Slider, 360, 28))->SetPadding(FMargin(0, 0, 0, 6));
		return Slider;
	};
	HUDMusicVolume = AddVolumeSlider(LOCTEXT("MusicVolume", "배경음"));
	HUDEffectsVolume = AddVolumeSlider(LOCTEXT("EffectsVolume", "효과음"));
	HUDMusicVolume->OnValueChanged.AddDynamic(this, &UT10HUDWidget::SetHUDMusicVolume);
	HUDEffectsVolume->OnValueChanged.AddDynamic(this, &UT10HUDWidget::SetHUDEffectsVolume);

	if (UT10DisplaySettingsWidget* DisplaySettings = CreateWidget<UT10DisplaySettingsWidget>(GetOwningPlayer()))
	{
		Settings->AddChildToVerticalBox(DisplaySettings)->SetHorizontalAlignment(HAlign_Center);
	}

	const auto AddSettingsButton = [&](UButton* Button, const FText& Caption)
	{
		StyleButton(*Button, PanelColor, PanelEdge);
		Button->SetContent(MakeLabel(Tree, Caption, 22));
		Settings->AddChildToVerticalBox(Sized(Tree, Button, 360, 49))->SetPadding(FMargin(0, 4));
	};
	UButton* Continue = Tree.ConstructWidget<UButton>();
	Continue->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::ToggleHUDSettings);
	AddSettingsButton(Continue, LOCTEXT("ContinueGame", "계속하기"));
	AddSettingsButton(Retry, LOCTEXT("Restart", "다시하기"));
	UButton* Menu = Tree.ConstructWidget<UButton>();
	Menu->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::ReturnFromHUDSettings);
	AddSettingsButton(Menu, LOCTEXT("SettingsMainMenu", "메인 화면"));
	UButton* Quit = Tree.ConstructWidget<UButton>();
	Quit->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::QuitFromHUDSettings);
	AddSettingsButton(Quit, LOCTEXT("SettingsQuit", "종료"));

	UScaleBox* SettingsFit = Tree.ConstructWidget<UScaleBox>();
	SettingsFit->SetStretch(EStretch::ScaleToFit);
	SettingsFit->SetStretchDirection(EStretchDirection::DownOnly);
	SettingsFit->SetContent(Frame(Tree, Settings, FMargin(24)));
	UOverlaySlot* ModalSlot = SettingsOverlay->AddChildToOverlay(SettingsFit);
	ModalSlot->SetHorizontalAlignment(HAlign_Fill);
	ModalSlot->SetVerticalAlignment(VAlign_Fill);
	ModalSlot->SetPadding(FMargin(20));
	SettingsPanel = SettingsOverlay;
	UCanvasPanelSlot* SettingsSlot = Canvas->AddChildToCanvas(SettingsPanel);
	SettingsSlot->SetAnchors(FAnchors(0, 0, 1, 1));
	SettingsSlot->SetOffsets(FMargin(0));
	SettingsSlot->SetZOrder(40);
	const FT10QuitPrompt ExitPrompt = BuildT10QuitPrompt(Tree, *Canvas);
	HUDQuitPrompt = ExitPrompt.Panel;
	ExitPrompt.Cancel->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::CancelHUDQuit);
	ExitPrompt.Confirm->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::ConfirmHUDQuit);
	SettingsPanel->SetVisibility(ESlateVisibility::Collapsed);

	UHorizontalBox* BottomRow = Tree.ConstructWidget<UHorizontalBox>();
	Build_Button->RemoveFromParent();
	StyleButton(*Build_Button, PanelColor, PanelEdge);
	UHorizontalBox* SummonCaption = Tree.ConstructWidget<UHorizontalBox>();
	UNativeWidgetHost* Seal = Tree.ConstructWidget<UNativeWidgetHost>();
	Seal->SetContent(SNew(SSummonSeal));
	Seal->SetVisibility(ESlateVisibility::HitTestInvisible);
	AddCell(*SummonCaption, Sized(Tree, Seal, 76, 76));
	AddDivider(Tree, *SummonCaption, 79);
	UVerticalBox* CaptionText = Tree.ConstructWidget<UVerticalBox>();
	CaptionText->AddChildToVerticalBox(MakeLabel(Tree, LOCTEXT("Summon", "소환"), 34));
	UHorizontalBox* CostRow = Tree.ConstructWidget<UHorizontalBox>();
	AddCell(*CostRow, MakeHUDManaDrop(Tree));
	AddCell(*CostRow, MakeLabel(Tree, FText::AsNumber(ATowerSummoner::SummonManaCost), 30), 9);
	CaptionText->AddChildToVerticalBox(CostRow)->SetHorizontalAlignment(HAlign_Center);
	AddCell(*SummonCaption, CaptionText);
	Build_Button->SetContent(SummonCaption);
	UHorizontalBoxSlot* SummonCell = BottomRow->AddChildToHorizontalBox(Sized(Tree, Build_Button, 316, 130));
	SummonCell->SetVerticalAlignment(VAlign_Bottom);
	SummonCell->SetPadding(FMargin(0, 0, 12, 4));

	UVerticalBox* Queue = Tree.ConstructWidget<UVerticalBox>();
	PendingCountLabel = MakeLabel(Tree, FText::GetEmpty(), 20, TextColor, TEXT("HUD_PendingCount"));
	Queue->AddChildToVerticalBox(PendingCountLabel)->SetHorizontalAlignment(HAlign_Center);
	TowerSlot->RemoveFromParent();
	StyleButton(*TowerSlot, PanelColor, PanelEdge);
	UScaleBox* IconScale = Tree.ConstructWidget<UScaleBox>();
	IconScale->SetStretch(EStretch::ScaleToFit);
	IconScale->SetVisibility(ESlateVisibility::HitTestInvisible);
	TowerIcon = Tree.ConstructWidget<UImage>(UImage::StaticClass(), TEXT("HUD_PendingPortrait"));
	IconScale->SetContent(TowerIcon);
	TowerSlot->SetContent(IconScale);
	UVerticalBoxSlot* IconCell = Queue->AddChildToVerticalBox(Sized(Tree, TowerSlot, 119, 93));
	IconCell->SetHorizontalAlignment(HAlign_Center);
	IconCell->SetPadding(FMargin(0, 4));
	Queue->AddChildToVerticalBox(MakeLabel(Tree, LOCTEXT("DragPlacement", "드래그 배치"), 19));
	AddCell(*BottomRow, Frame(Tree, Queue, FMargin(14, 9)));
	SetPendingTowerIndicator(false);
	Dock(*Canvas, BottomRow, FVector2D(1, 1), FVector2D(-23, -23), SummonHUDScale);
}

void UT10HUDWidget::SetPendingTowerIndicator(bool bOccupied)
{
	if (TowerIcon)
	{
		TowerIcon->SetVisibility(bOccupied ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (PendingCountLabel)
	{
		PendingCountLabel->SetText(bOccupied ? LOCTEXT("Occupied", "배치 대기 1/1") : LOCTEXT("Empty", "배치 대기 0/1"));
	}
}

void UT10HUDWidget::ToggleHUDSettings()
{
	if (!SettingsPanel || ResultPanel)
	{
		return;
	}
	AT10GameModeBase* Mode = GetWorld()->GetAuthGameMode<AT10GameModeBase>();
	if (SettingsPanel->IsVisible())
	{
		SettingsPanel->SetVisibility(ESlateVisibility::Collapsed);
		if (bSettingsPausedGame && Mode && GetWorld()->IsPaused())
		{
			Mode->RequestTogglePause();
		}
		bSettingsPausedGame = false;
		return;
	}

	bSettingsPausedGame = Mode && !GetWorld()->IsPaused();
	if (bSettingsPausedGame)
	{
		Mode->RequestTogglePause();
	}
	if (HUDMusicVolume && HUDEffectsVolume)
	{
		if (const UT10GameInstance* Instance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
		{
			HUDMusicVolume->SetValue(Instance->GetMusicVolume());
			HUDEffectsVolume->SetValue(Instance->GetEffectsVolume());
		}
	}
	SettingsPanel->SetVisibility(ESlateVisibility::Visible);
	SetKeyboardFocus();
}

void UT10HUDWidget::SetHUDMusicVolume(float Value)
{
	if (UT10GameInstance* Instance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
	{
		Instance->SetMusicVolume(Value);
	}
}

void UT10HUDWidget::SetHUDEffectsVolume(float Value)
{
	if (UT10GameInstance* Instance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
	{
		Instance->SetEffectsVolume(Value);
	}
}

void UT10HUDWidget::ReturnFromHUDSettings()
{
	if (UT10GameInstance* Instance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
	{
		Instance->ReturnToMainMenu();
	}
}

void UT10HUDWidget::QuitFromHUDSettings()
{
	if (HUDQuitPrompt)
	{
		HUDQuitPrompt->SetVisibility(ESlateVisibility::Visible);
		SetKeyboardFocus();
	}
}

void UT10HUDWidget::CancelHUDQuit()
{
	if (HUDQuitPrompt)
	{
		HUDQuitPrompt->SetVisibility(ESlateVisibility::Collapsed);
		SetKeyboardFocus();
	}
}

void UT10HUDWidget::ConfirmHUDQuit()
{
	if (HUDQuitPrompt && HUDQuitPrompt->IsVisible())
	{
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	}
}

FReply UT10HUDWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() != EKeys::Escape)
	{
		return Super::NativeOnPreviewKeyDown(Geometry, Event);
	}
	if (!Event.IsRepeat())
	{
		HandleHUDBack();
	}
	return FReply::Handled();
}

void UT10HUDWidget::HandleHUDBack()
{
	if (HUDQuitPrompt && HUDQuitPrompt->IsVisible())
	{
		CancelHUDQuit();
	}
	else if (ResultPanel && ResultPanel->IsVisible())
	{
		HandleResultMainMenu();
	}
	else if (HelpPanel && HelpPanel->IsVisible())
	{
		ToggleHUDHelp();
	}
	else
	{
		ToggleHUDSettings();
	}
}

void UT10HUDWidget::BuildStatusRail(UCanvasPanel& Canvas)
{
	UWidgetTree& Tree = *WidgetTree;
	UVerticalBox* Rail = Tree.ConstructWidget<UVerticalBox>();
	StatusRail = Rail;
	WeatherIcon = Tree.ConstructWidget<UImage>(UImage::StaticClass(), TEXT("HUD_WeatherIcon"));
	Rail->AddChildToVerticalBox(Sized(Tree, WeatherIcon, 86, 86))->SetHorizontalAlignment(HAlign_Center);

	UButton* CardButton = Tree.ConstructWidget<UButton>(UButton::StaticClass(), TEXT("HUD_AugmentCard"));
	StyleButton(*CardButton, PanelColor, PanelEdge);
	CardButton->SetToolTipText(LOCTEXT("OwnedAugmentTip", "획득한 증강 보기"));
	CardButton->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::ToggleOwnedAugments);
	UImage* CardArt = Tree.ConstructWidget<UImage>();
	CardArt->SetBrushFromTexture(AugmentCardTexture, true);
	CardArt->SetVisibility(ESlateVisibility::HitTestInvisible);
	UScaleBox* CardScale = Tree.ConstructWidget<UScaleBox>();
	CardScale->SetStretch(EStretch::ScaleToFit);
	CardScale->SetVisibility(ESlateVisibility::HitTestInvisible);
	CardScale->SetContent(CardArt);
	UButtonSlot* ArtSlot = CastChecked<UButtonSlot>(CardButton->SetContent(CardScale));
	ArtSlot->SetHorizontalAlignment(HAlign_Fill);
	ArtSlot->SetVerticalAlignment(VAlign_Fill);
	UVerticalBoxSlot* CardSlot = Rail->AddChildToVerticalBox(Sized(Tree, CardButton, 59, 83));
	CardSlot->SetHorizontalAlignment(HAlign_Center);
	CardSlot->SetPadding(FMargin(0, 8, 0, 0));
	Dock(Canvas, Rail, FVector2D::ZeroVector, FVector2D(22, 15), StatusRailScale);

	UVerticalBox* PopupContent = Tree.ConstructWidget<UVerticalBox>();
	PopupContent->AddChildToVerticalBox(MakeLabel(Tree, LOCTEXT("OwnedAugments", "획득한 증강"), 24))
		->SetPadding(FMargin(0, 0, 0, 10));
	OwnedAugmentList = Tree.ConstructWidget<UVerticalBox>();
	UScrollBox* ScrollBox = Tree.ConstructWidget<UScrollBox>();
	ScrollBox->AddChild(OwnedAugmentList);
	USizeBox* ListSize = Tree.ConstructWidget<USizeBox>();
	ListSize->SetWidthOverride(330.0f);
	ListSize->SetMaxDesiredHeight(240.0f);
	ListSize->SetContent(ScrollBox);
	PopupContent->AddChildToVerticalBox(ListSize);

	OwnedAugmentDetail = MakeLabel(Tree, FText::GetEmpty(), 20, TextColor, TEXT("HUD_AugmentDetail"));
	OwnedAugmentDetail->SetAutoWrapText(true);
	OwnedAugmentDetail->SetJustification(ETextJustify::Left);
	OwnedAugmentDetail->SetVisibility(ESlateVisibility::Collapsed);
	PopupContent->AddChildToVerticalBox(OwnedAugmentDetail)->SetPadding(FMargin(3, 12, 3, 3));
	AugmentPopup = Frame(Tree, PopupContent, FMargin(13));
	AugmentPopup->SetVisibility(ESlateVisibility::Collapsed);
	Dock(Canvas, AugmentPopup, FVector2D::ZeroVector, FVector2D(114, 100));
}

void UT10HUDWidget::OnHUDWeatherChanged(ET10TimeOfDay TimeOfDay)
{
	const UWorld* World = GetWorld();
	const AT10GameStateBase* State = World ? World->GetGameState<AT10GameStateBase>() : nullptr;
	if (WeatherIcon && State)
	{
		UTexture2D* Texture = WeatherTextures.FindRef(TimeOfDay).Get();
		FSlateBrush IconBrush;
		IconBrush.DrawAs = ESlateBrushDrawType::Image;
		IconBrush.SetResourceObject(Texture);
		IconBrush.SetUVRegion(FBox2d(FVector2D(0.14, 0.14), FVector2D(0.86, 0.86)));
		WeatherIcon->SetBrush(IconBrush);
		WeatherIcon->SetVisibility(Texture ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
		const FT10TimeOfDayData Data = State->GetTimeOfDayData();
		WeatherIcon->SetToolTipText(FText::Format(LOCTEXT("WeatherTooltip", "{0}\n{1}"), Data.DisplayName, Data.Description));
	}
}

void UT10HUDWidget::ToggleOwnedAugments()
{
	if (!AugmentPopup)
	{
		return;
	}
	const bool bOpen = !AugmentPopup->IsVisible();
	if (bOpen)
	{
		RefreshOwnedAugments();
	}
	AugmentPopup->SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UT10HUDWidget::OnHUDAugmentAcquired(const FT10AugmentData&, int32)
{
	if (AugmentPopup && AugmentPopup->IsVisible())
	{
		RefreshOwnedAugments();
	}
}

void UT10HUDWidget::RefreshOwnedAugments()
{
	const UWorld* World = GetWorld();
	const UT10AugmentSubsystem* Subsystem = World ? World->GetSubsystem<UT10AugmentSubsystem>() : nullptr;
	const TArray<FT10AugmentData> Owned = Subsystem ? Subsystem->GetOwnedAugments() : TArray<FT10AugmentData>();
	OwnedAugmentList->ClearChildren();
	OwnedAugmentDetail->SetVisibility(ESlateVisibility::Collapsed);
	if (Owned.IsEmpty())
	{
		OwnedAugmentList->AddChildToVerticalBox(MakeLabel(*WidgetTree, LOCTEXT("NoAugments", "획득한 증강이 없습니다."), 20));
		return;
	}

	static const FButtonStyle EntryStyle = MakeButtonStyle(PanelColor, DividerColor);
	for (int32 Index = 0; Index < Owned.Num(); ++Index)
	{
		UNativeWidgetHost* Entry = WidgetTree->ConstructWidget<UNativeWidgetHost>();
		Entry->SetContent(SNew(SButton)
			.ButtonStyle(&EntryStyle)
			.ContentPadding(FMargin(12, 8))
			.OnClicked(FOnClicked::CreateWeakLambda(this, [this, Index]()
			{
				ShowOwnedAugment(Index);
				return FReply::Handled();
			}))
			[
				SNew(STextBlock).Text(Owned[Index].DisplayName).ColorAndOpacity(TextColor)
					.Font(T10UIFont::Make(20)).AutoWrapText(true)
			]);
		OwnedAugmentList->AddChildToVerticalBox(Entry)->SetPadding(FMargin(0, 0, 0, 5));
	}
}

void UT10HUDWidget::ShowOwnedAugment(int32 Index)
{
	const UWorld* World = GetWorld();
	const UT10AugmentSubsystem* Subsystem = World ? World->GetSubsystem<UT10AugmentSubsystem>() : nullptr;
	const TArray<FT10AugmentData> Owned = Subsystem ? Subsystem->GetOwnedAugments() : TArray<FT10AugmentData>();
	if (OwnedAugmentDetail && Owned.IsValidIndex(Index))
	{
		const FT10AugmentData& Augment = Owned[Index];
		OwnedAugmentDetail->SetText(FText::Format(LOCTEXT("OwnedAugmentDescription", "{0}\n{1}"),
			Augment.DisplayName, Augment.Description));
		OwnedAugmentDetail->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UT10HUDWidget::ShowResultPanel(ET10GamePhase Phase)
{
	UCanvasPanel* Canvas = Cast<UCanvasPanel>(GetRootWidget());
	const AT10GameStateBase* State = GetWorld()->GetGameState<AT10GameStateBase>();
	APlayerController* Player = GetOwningPlayer();
	if (ResultPanel || !Canvas || !State || !Player)
	{
		return;
	}

	UWidgetTree& Tree = *WidgetTree;
	const int32 HP = State->GetBaseHP();
	const bool bVictory = Phase == ET10GamePhase::Victory && HP > 0;
	ResultPanel = Tree.ConstructWidget<UOverlay>();
	UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(ResultPanel);
	CanvasSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	CanvasSlot->SetOffsets(FMargin(0.0f));
	CanvasSlot->SetZOrder(100);

	UBorder* Dimmer = Tree.ConstructWidget<UBorder>();
	Dimmer->SetBrush(FSlateRoundedBoxBrush(bVictory ? FLinearColor(FColor::FromHex(TEXT("221B18"))) : FLinearColor(FColor::FromHex(TEXT("191821"))), 0.0f));
	UOverlaySlot* DimmerSlot = ResultPanel->AddChildToOverlay(Dimmer);
	DimmerSlot->SetHorizontalAlignment(HAlign_Fill);
	DimmerSlot->SetVerticalAlignment(VAlign_Fill);

	UVerticalBox* Content = Tree.ConstructWidget<UVerticalBox>();
	Content->AddChildToVerticalBox(MakeLabel(Tree, bVictory ? LOCTEXT("ClearTitle", "Stage Clear")
		: LOCTEXT("GameOverTitle", "Game Over.."), 71))->SetPadding(FMargin(0, 0, 0, bVictory ? 18.0f : 34.0f));

	if (bVictory)
	{
		constexpr int32 StarMilestones[] = {0, 25, 50, 100};
		const FLinearColor HeartColor(FColor::FromHex(TEXT("D94156")));
		const FLinearColor BarColor(FColor::FromHex(TEXT("B73148")));
		const FLinearColor BarTrack(FColor::FromHex(TEXT("49242A")));
		const int32 EarnedStars = UT10GameInstance::CalculateStageStars(HP);
		UHorizontalBox* Stars = Tree.ConstructWidget<UHorizontalBox>();
		UHorizontalBox* ProgressRow = Tree.ConstructWidget<UHorizontalBox>();
		AddCell(*ProgressRow, MakeLabel(Tree, LOCTEXT("ResultHeart", "♥"), 31, HeartColor));
		UTexture2D* StarTexture = LoadObject<UTexture2D>(nullptr,
			TEXT("/Game/Team10/UI/Asset_Icon/Icon_Resources_Star01_Gold.Icon_Resources_Star01_Gold"));

		for (int32 Index = 0; Index < 3; ++Index)
		{
			const bool bEarned = Index < EarnedStars;
			UWidget* Star = nullptr;
			if (StarTexture)
			{
				UImage* Icon = Tree.ConstructWidget<UImage>();
				Icon->SetBrushFromTexture(StarTexture);
				Icon->SetColorAndOpacity(bEarned ? FLinearColor::White : FLinearColor(0.29f, 0.24f, 0.17f, 0.55f));
				Star = Icon;
			}
			else
			{
				Star = MakeLabel(Tree, bEarned ? LOCTEXT("StarFilled", "★") : LOCTEXT("StarEmpty", "☆"), 42, PanelEdge);
			}
			Stars->AddChildToHorizontalBox(Sized(Tree, Star, 100.0f, 100.0f))->SetPadding(FMargin(17, 0));

			UVerticalBox* Milestone = Tree.ConstructWidget<UVerticalBox>();

			UProgressBar* Segment = Tree.ConstructWidget<UProgressBar>();
			FProgressBarStyle Style;
			Style.SetBackgroundImage(FSlateRoundedBoxBrush(BarTrack, 4.0f));
			Style.SetFillImage(FSlateRoundedBoxBrush(BarColor, 4.0f));
			Segment->SetWidgetStyle(Style);
			Segment->SetFillColorAndOpacity(FLinearColor::White);
			const float Progress = static_cast<float>(HP - StarMilestones[Index]) /
				(StarMilestones[Index + 1] - StarMilestones[Index]);
			Segment->SetPercent(FMath::Clamp(Progress, 0.0f, 1.0f));
			Milestone->AddChildToVerticalBox(Sized(Tree, Segment, 150.0f, 12.0f));
			AddCell(*ProgressRow, Milestone, 9.0f);
		}

		UVerticalBoxSlot* StarRow = Content->AddChildToVerticalBox(Stars);
		StarRow->SetHorizontalAlignment(HAlign_Center);
		StarRow->SetPadding(FMargin(0, 0, 0, 12));
		UVerticalBoxSlot* BarRow = Content->AddChildToVerticalBox(ProgressRow);
		BarRow->SetHorizontalAlignment(HAlign_Center);
		BarRow->SetPadding(FMargin(0, 0, 0, 23));
	}

	// Stage stats: enemies killed and mana earned
	if (const UT10StageStatsSubsystem* Stats = GetWorld()->GetSubsystem<UT10StageStatsSubsystem>())
	{
		// Show numbers without thousands separators (1068 instead of 1,068)
		FNumberFormattingOptions NoGrouping;
		NoGrouping.SetUseGrouping(false);

		auto MakeStat = [&Tree, &NoGrouping](const FText& Label, int32 Value)
		{
			UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
			Column->AddChildToVerticalBox(MakeLabel(Tree, Label, 18, PanelEdge))
				->SetHorizontalAlignment(HAlign_Center);
			Column->AddChildToVerticalBox(MakeLabel(Tree, FText::AsNumber(Value, &NoGrouping), 28))
				->SetHorizontalAlignment(HAlign_Center);
			return Sized(Tree, Column, 170.0f, 74.0f);
		};

		UHorizontalBox* StatRow = Tree.ConstructWidget<UHorizontalBox>();
		AddCell(*StatRow, MakeStat(LOCTEXT("ResultKills", "처치한 몬스터"), Stats->GetEnemiesKilled()));
		AddDivider(Tree, *StatRow, 46.0f);
		AddCell(*StatRow, MakeStat(LOCTEXT("ResultMana", "얻은 마력"), Stats->GetManaEarned()));

		UVerticalBoxSlot* StatSlot = Content->AddChildToVerticalBox(Frame(Tree, StatRow, FMargin(18.0f, 10.0f)));
		StatSlot->SetHorizontalAlignment(HAlign_Center);
		StatSlot->SetPadding(FMargin(0, 0, 0, 26));
	}

	UHorizontalBox* Buttons = Tree.ConstructWidget<UHorizontalBox>();
	UButton* RetryResult = Tree.ConstructWidget<UButton>();
	StyleButton(*RetryResult, FLinearColor(FColor::FromHex(TEXT("35291B"))), PanelEdge);
	RetryResult->SetContent(MakeLabel(Tree, LOCTEXT("ResultRetry", "다시하기"), 22));
	RetryResult->OnClicked.AddDynamic(this, &UT10HUDWidget::HandleResultRetry);
	Buttons->AddChildToHorizontalBox(Sized(Tree, RetryResult, 160.0f, 62.0f))->SetPadding(FMargin(0, 0, 12, 0));

	UButton* Menu = Tree.ConstructWidget<UButton>();
	StyleButton(*Menu, FLinearColor(FColor::FromHex(TEXT("35291B"))), PanelEdge);
	Menu->SetContent(MakeLabel(Tree, LOCTEXT("ResultMainMenu", "메인 화면"), 22));
	Menu->OnClicked.AddDynamic(this, &UT10HUDWidget::HandleResultMainMenu);
	Buttons->AddChildToHorizontalBox(Sized(Tree, Menu, 160.0f, 62.0f))->SetPadding(FMargin(0, 0, 12, 0));

	UButton* Quit = Tree.ConstructWidget<UButton>();
	StyleButton(*Quit, PanelColor, PanelEdge);
	Quit->SetContent(MakeLabel(Tree, LOCTEXT("ResultQuit", "종료"), 22));
	Quit->OnClicked.AddDynamic(this, &UT10HUDWidget::HandleResultQuit);
	Buttons->AddChildToHorizontalBox(Sized(Tree, Quit, 160.0f, 62.0f));
	Content->AddChildToVerticalBox(Buttons)->SetHorizontalAlignment(HAlign_Center);

	UScaleBox* Fit = Tree.ConstructWidget<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	UOverlay* CardBody = Tree.ConstructWidget<UOverlay>();
	UOverlaySlot* ContentSlot = CardBody->AddChildToOverlay(Content);
	ContentSlot->SetHorizontalAlignment(HAlign_Center);
	ContentSlot->SetVerticalAlignment(VAlign_Center);
	UHorizontalBox* ResultComposition = Tree.ConstructWidget<UHorizontalBox>();
	ResultComposition->AddChildToHorizontalBox(Sized(Tree, CardBody, 640.0f, 720.0f))
		->SetVerticalAlignment(VAlign_Center);
	if (UTexture2D* Art = bVictory ? ResultVictoryArt.Get() : ResultDefeatArt.Get())
	{
		UImage* Portrait = Tree.ConstructWidget<UImage>();
		Portrait->SetBrushFromTexture(Art, true);
		Portrait->SetVisibility(ESlateVisibility::HitTestInvisible);
		UScaleBox* PortraitFit = Tree.ConstructWidget<UScaleBox>();
		PortraitFit->SetStretch(EStretch::ScaleToFit);
		PortraitFit->SetContent(Portrait);
		UHorizontalBoxSlot* PortraitSlot = ResultComposition->AddChildToHorizontalBox(
			Sized(Tree, PortraitFit, 535.0f, 680.0f));
		PortraitSlot->SetVerticalAlignment(VAlign_Center);
		PortraitSlot->SetPadding(FMargin(0, 0, 18, 0));
	}
	Fit->SetContent(ResultComposition);
	UOverlaySlot* CardSlot = ResultPanel->AddChildToOverlay(Fit);
	CardSlot->SetHorizontalAlignment(HAlign_Fill);
	CardSlot->SetVerticalAlignment(VAlign_Fill);
	CardSlot->SetPadding(FMargin(20));

	ResultPanel->SetVisibility(ESlateVisibility::Collapsed);
	const auto Reveal = [HUD = TWeakObjectPtr<UT10HUDWidget>(this),
		Button = TWeakObjectPtr<UButton>(RetryResult)]()
	{
		if (UT10HUDWidget* Widget = HUD.Get(); Widget && Widget->ResultPanel)
		{
			Widget->ResultPanel->SetVisibility(ESlateVisibility::Visible);
			if (APlayerController* PC = Widget->GetOwningPlayer(); PC && Button.IsValid())
			{
				FInputModeUIOnly InputMode;
				InputMode.SetWidgetToFocus(Button->TakeWidget());
				PC->SetInputMode(InputMode);
				PC->SetShowMouseCursor(true);
			}
		}
	};
	if (UT10GameInstance* Instance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
	{
		Instance->FadeBetweenMenus(Reveal);
	}
	else
	{
		Reveal();
	}
}

void UT10HUDWidget::FadeResultToBlack(TFunction<void()> OnFinished)
{
	UCanvasPanel* Canvas = Cast<UCanvasPanel>(GetRootWidget());
	if (!Canvas || !ResultPanel || bResultLeaving || ResultPanel->GetVisibility() != ESlateVisibility::Visible)
	{
		return;
	}

	bResultLeaving = true;
	if (AT10GameModeBase* Mode = GetWorld()->GetAuthGameMode<AT10GameModeBase>())
	{
		Mode->FadeOutResultMusic(0.4f);
	}
	UBorder* Black = WidgetTree->ConstructWidget<UBorder>();
	Black->SetBrush(FSlateColorBrush(FLinearColor::Black));
	Black->SetRenderOpacity(0.0f);
	UCanvasPanelSlot* FadeSlot = Canvas->AddChildToCanvas(Black);
	FadeSlot->SetAnchors(FAnchors(0, 0, 1, 1));
	FadeSlot->SetOffsets(FMargin(0));
	FadeSlot->SetZOrder(1000);

	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
		[Overlay = TWeakObjectPtr<UBorder>(Black), Elapsed = 0.0f,
			OnFinished = MoveTemp(OnFinished)](float Delta) mutable
		{
			if (!Overlay.IsValid())
			{
				return false;
			}
			if (Elapsed >= 0.4f)
			{
				OnFinished();
				return false;
			}
			Elapsed += Delta;
			Overlay->SetRenderOpacity(FMath::Clamp(Elapsed / 0.4f, 0.0f, 1.0f));
			return true;
		}));
}

void UT10HUDWidget::HandleResultRetry()
{
	const TWeakObjectPtr<UT10HUDWidget> HUD(this);
	FadeResultToBlack([HUD]()
	{
		if (UT10HUDWidget* Widget = HUD.Get())
		{
			Widget->OnClickedRetryButton();
		}
	});
}

void UT10HUDWidget::HandleResultMainMenu()
{
	if (UT10GameInstance* GameInstance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
	{
		const TWeakObjectPtr<UT10GameInstance> Instance(GameInstance);
		FadeResultToBlack([Instance]()
		{
			if (UT10GameInstance* Game = Instance.Get())
			{
				Game->ReturnToMainMenu();
			}
		});
	}
}

void UT10HUDWidget::HandleResultQuit()
{
	if (ResultPanel && ResultPanel->IsVisible() && !bResultLeaving)
	{
		QuitFromHUDSettings();
	}
}

#undef LOCTEXT_NAMESPACE
