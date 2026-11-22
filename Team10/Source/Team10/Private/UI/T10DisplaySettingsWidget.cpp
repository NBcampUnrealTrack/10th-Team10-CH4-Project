#include "UI/T10DisplaySettingsWidget.h"
#include "UI/T10UIFont.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "T10DisplaySettings"

namespace
{
	const FLinearColor DisplayGold(FColor::FromHex(TEXT("DDB46A")));
	const FLinearColor DisplayIvory(FColor::FromHex(TEXT("FFF1D1")));
	const FLinearColor DisplayFill(FColor::FromHex(TEXT("1B1A18")));
	const FLinearColor DisplayAmber(FColor::FromHex(TEXT("715022")));

	UTextBlock* DisplaySettingsLabel(UWidgetTree& Tree, const FText& Text, int32 Size)
	{
		UTextBlock* Label = Tree.ConstructWidget<UTextBlock>();
		Label->SetText(Text);
		Label->SetFont(T10UIFont::Make(Size));
		Label->SetColorAndOpacity(DisplayIvory);
		Label->SetJustification(ETextJustify::Center);
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Label;
	}
}

UT10DisplayOptionPicker::UT10DisplayOptionPicker(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InitForegroundColor(FLinearColor::White);
}

void UT10DisplaySettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UWidgetTree& Tree = *WidgetTree;
	UVerticalBox* Layout = Tree.ConstructWidget<UVerticalBox>();
	Tree.RootWidget = Layout;
	const auto DisplayPicker = [&](const FText& Label)
	{
		Layout->AddChildToVerticalBox(DisplaySettingsLabel(Tree, Label, 20));
		UComboBoxString* Picker = Tree.ConstructWidget<UT10DisplayOptionPicker>();
		FComboBoxStyle PickerStyle = Picker->GetWidgetStyle();
		FComboButtonStyle ComboStyle = PickerStyle.ComboButtonStyle;
		FButtonStyle ButtonStyle = ComboStyle.ButtonStyle;
		ButtonStyle.SetNormal(FSlateRoundedBoxBrush(DisplayFill, 8.0f, DisplayGold, 1.5f));
		ButtonStyle.SetHovered(FSlateRoundedBoxBrush(DisplayFill * 1.3f, 8.0f, DisplayIvory, 2.0f));
		ButtonStyle.SetPressed(ButtonStyle.Hovered);
		ButtonStyle.SetDisabled(FSlateRoundedBoxBrush(DisplayFill, 8.0f, DisplayGold * 0.5f, 1.0f));
		ButtonStyle.SetNormalForeground(DisplayIvory).SetHoveredForeground(DisplayIvory).SetPressedForeground(DisplayIvory);
		FSlateBrush Arrow = ComboStyle.DownArrowImage;
		Arrow.TintColor = FSlateColor(FLinearColor::White);
		ComboStyle.SetDownArrowImage(Arrow);
		ComboStyle.SetButtonStyle(ButtonStyle);
		ComboStyle.SetMenuBorderBrush(FSlateRoundedBoxBrush(DisplayFill, 6.0f, DisplayGold, 1.0f));
		PickerStyle.SetComboButtonStyle(ComboStyle);
		Picker->SetWidgetStyle(PickerStyle);
		FTableRowStyle ItemStyle = Picker->GetItemStyle();
		const FSlateRoundedBoxBrush RowBrush(DisplayFill, 0.0f);
		ItemStyle.SetEvenRowBackgroundBrush(RowBrush).SetOddRowBackgroundBrush(RowBrush).SetTextColor(DisplayIvory);
		Picker->SetItemStyle(ItemStyle);
		Picker->OnGenerateWidgetEvent.BindDynamic(this, &UT10DisplaySettingsWidget::MakeDisplayOption);
		USizeBox* Size = Tree.ConstructWidget<USizeBox>();
		Size->SetWidthOverride(382.0f);
		Size->SetHeightOverride(46.0f);
		Size->SetContent(Picker);
		Layout->AddChildToVerticalBox(Size)->SetPadding(FMargin(0, 4, 0, 10));
		return Picker;
	};
	DisplayModeSelect = DisplayPicker(LOCTEXT("ScreenMode", "화면 모드"));
	DisplayModeSelect->AddOption(LOCTEXT("Fullscreen", "전체 화면").ToString());
	DisplayModeSelect->AddOption(LOCTEXT("Borderless", "테두리 없는 전체 화면").ToString());
	DisplayModeSelect->AddOption(LOCTEXT("Windowed", "창 모드").ToString());

	ResolutionSelect = DisplayPicker(LOCTEXT("Resolution", "해상도"));
	ResolutionSelect->SetToolTipText(LOCTEXT("DesktopResolution", "테두리 없는 전체 화면은 모니터 해상도를 사용해요."));
	const UGameUserSettings* Video = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	const FIntPoint CurrentResolution = Video ? Video->GetScreenResolution() : FIntPoint(1280, 720);
	TArray<FIntPoint> Supported;
	if (!UKismetSystemLibrary::GetSupportedFullscreenResolutions(Supported) || Supported.IsEmpty())
	{
		UKismetSystemLibrary::GetConvenientWindowedResolutions(Supported);
	}
	for (const FIntPoint& Resolution : Supported)
	{
		if (Resolution.X >= 800 && Resolution.Y >= 450)
		{
			DisplayResolutions.AddUnique(Resolution);
		}
	}
	if (CurrentResolution.X > 0 && CurrentResolution.Y > 0)
	{
		DisplayResolutions.AddUnique(CurrentResolution);
	}
	if (DisplayResolutions.IsEmpty())
	{
		DisplayResolutions.Add(FIntPoint(1280, 720));
	}
	DisplayResolutions.Sort([](const FIntPoint& A, const FIntPoint& B)
	{
		return A.X == B.X ? A.Y < B.Y : A.X < B.X;
	});
	for (const FIntPoint& Resolution : DisplayResolutions)
	{
		ResolutionSelect->AddOption(FString::Printf(TEXT("%d × %d"), Resolution.X, Resolution.Y));
	}
	ResolutionSelect->SetSelectedIndex(FMath::Max(0, DisplayResolutions.IndexOfByKey(CurrentResolution)));
	DisplayModeSelect->SetSelectedIndex(Video ? static_cast<int32>(Video->GetFullscreenMode()) : 2);
	DisplayModeSelect->OnSelectionChanged.AddDynamic(this, &UT10DisplaySettingsWidget::OnDisplayModeChanged);
	OnDisplayModeChanged(FString(), ESelectInfo::Direct);

	UButton* Apply = Tree.ConstructWidget<UButton>();
	FButtonStyle ApplyStyle;
	ApplyStyle.SetNormal(FSlateRoundedBoxBrush(DisplayAmber, 10.0f, DisplayGold, 1.5f));
	ApplyStyle.SetHovered(FSlateRoundedBoxBrush(DisplayAmber * 1.23f, 10.0f, DisplayIvory, 2.0f));
	ApplyStyle.SetPressed(ApplyStyle.Normal);
	Apply->SetStyle(ApplyStyle);
	Apply->SetContent(DisplaySettingsLabel(Tree, LOCTEXT("ApplyDisplay", "화면 설정 적용"), 25));
	USizeBox* ApplySize = Tree.ConstructWidget<USizeBox>();
	ApplySize->SetWidthOverride(382.0f);
	ApplySize->SetHeightOverride(52.0f);
	ApplySize->SetContent(Apply);
	Layout->AddChildToVerticalBox(ApplySize)->SetPadding(FMargin(0, 0, 0, 9));
	Apply->OnClicked.AddDynamic(this, &UT10DisplaySettingsWidget::ApplyDisplaySettings);
}

UWidget* UT10DisplaySettingsWidget::MakeDisplayOption(FString Item)
{
	UTextBlock* Label = DisplaySettingsLabel(*WidgetTree, FText::FromString(Item), 21);
	Label->SetColorAndOpacity(DisplayIvory);
	return Label;
}

void UT10DisplaySettingsWidget::OnDisplayModeChanged(FString Item, ESelectInfo::Type SelectionType)
{
	ResolutionSelect->SetIsEnabled(DisplayModeSelect->GetSelectedIndex() != 1);
}

void UT10DisplaySettingsWidget::ApplyDisplaySettings()
{
	UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	const int32 ModeIndex = DisplayModeSelect->GetSelectedIndex();
	if (!Settings || ModeIndex < 0 || ModeIndex > 2)
	{
		return;
	}
	const EWindowMode::Type Mode = static_cast<EWindowMode::Type>(ModeIndex);
	const int32 ResolutionIndex = ResolutionSelect->GetSelectedIndex();
	Settings->SetFullscreenMode(Mode);
	if (Mode != EWindowMode::WindowedFullscreen && DisplayResolutions.IsValidIndex(ResolutionIndex))
	{
		Settings->SetScreenResolution(DisplayResolutions[ResolutionIndex]);
	}
	Settings->ApplySettings(false);
	Settings->ConfirmVideoMode();
	Settings->SaveSettings();
}

#undef LOCTEXT_NAMESPACE
