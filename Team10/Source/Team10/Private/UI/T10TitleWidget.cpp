#include "UI/T10TitleWidget.h"
#include "UI/T10UIFont.h"
#include "UI/T10QuitPrompt.h"
#include "GameInstance/T10GameInstance.h"
#include "Components/Slider.h"
#include "UI/T10DisplaySettingsWidget.h"
#include "Components/Overlay.h"
#include "InputCoreTypes.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Controller/T10MenuPlayerController.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "T10Title"

namespace
{
	const FLinearColor Gold(FColor::FromHex(TEXT("DDB46A")));
	const FLinearColor Ivory(FColor::FromHex(TEXT("FFF1D1")));
	const FLinearColor Navy(FColor::FromHex(TEXT("152231")));
	const FLinearColor Amber(FColor::FromHex(TEXT("715022")));

	UTextBlock* MenuText(UWidgetTree& Tree, const FText& Text, int32 Size)
	{
		UTextBlock* Label = Tree.ConstructWidget<UTextBlock>();
		Label->SetText(Text);
		Label->SetFont(T10UIFont::Make(Size));
		Label->SetColorAndOpacity(FSlateColor(Ivory));
		Label->SetJustification(ETextJustify::Center);
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Label;
	}

	void AddMenuButton(UWidgetTree& Tree, UVerticalBox& Menu, UButton& Button,
		const FText& Text, const FLinearColor& Fill)
	{
		Button.RemoveFromParent();
		Button.ClearChildren();
		FButtonStyle Style;
		Style.SetNormal(FSlateRoundedBoxBrush(Fill, 12.0f, Gold, 1.5f));
		Style.SetHovered(FSlateRoundedBoxBrush(Fill * 1.32f, 12.0f, Ivory, 2.0f));
		Style.SetPressed(FSlateRoundedBoxBrush(Fill * 0.75f, 12.0f, Gold, 2.0f));
		Button.SetStyle(Style);
		Button.SetColorAndOpacity(FLinearColor::White);
		Button.SetBackgroundColor(FLinearColor::White);
		Button.SetVisibility(ESlateVisibility::Visible);
		Button.SetContent(MenuText(Tree, Text, 27));

		USizeBox* Size = Tree.ConstructWidget<USizeBox>();
		Size->SetWidthOverride(382.0f);
		Size->SetHeightOverride(58.0f);
		Size->SetContent(&Button);
		UVerticalBoxSlot* Slot = Menu.AddChildToVerticalBox(Size);
		Slot->SetHorizontalAlignment(HAlign_Center);
		Slot->SetPadding(FMargin(0, 0, 0, 9));
	}
}

UT10TitleWidget::UT10TitleWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Art(
		TEXT("/Game/Team10/UI/CodexMenu/T_CodexTitleBackground.T_CodexTitleBackground"));
	BackgroundArt = Art.Object;
}

void UT10TitleWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);

	if (Start)
	{
		Start->OnClicked.Clear();
		Start->OnClicked.AddDynamic(this, &UT10TitleWidget::OnStartButtonClicked);
	}

	UCanvasPanel* Canvas = Cast<UCanvasPanel>(GetRootWidget());
	if (!Canvas || !WidgetTree || !BackgroundArt || !Start || !Option || !Exit)
	{
		return;
	}

	Canvas->ClearChildren();
	UWidgetTree& Tree = *WidgetTree;
	UImage* Background = Tree.ConstructWidget<UImage>();
	Background->SetBrushFromTexture(BackgroundArt, true);
	Background->SetVisibility(ESlateVisibility::HitTestInvisible);
	UScaleBox* Cover = Tree.ConstructWidget<UScaleBox>();
	Cover->SetStretch(EStretch::ScaleToFill);
	Cover->SetContent(Background);
	Cover->SetVisibility(ESlateVisibility::HitTestInvisible);
	Cover->SetClipping(EWidgetClipping::ClipToBounds);
	UCanvasPanelSlot* ImageSlot = Canvas->AddChildToCanvas(Cover);
	ImageSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	ImageSlot->SetOffsets(FMargin(0.0f));

	UVerticalBox* Menu = Tree.ConstructWidget<UVerticalBox>();
	UTextBlock* Title = MenuText(Tree, LOCTEXT("GameTitle", "계승자의 도감"), 64);
	Title->SetColorAndOpacity(FSlateColor(Gold));
	Title->SetShadowOffset(FVector2D(2.0, 3.0));
	Title->SetShadowColorAndOpacity(FLinearColor::Black);
	Title->SetJustification(ETextJustify::Left);
	FSlateFontInfo TitleFont = Title->GetFont();
	TitleFont.OutlineSettings.OutlineSize = 2;
	Title->SetFont(TitleFont);
	Menu->AddChildToVerticalBox(Title);

	UHorizontalBox* Divider = Tree.ConstructWidget<UHorizontalBox>();
	const auto AddLine = [&]()
	{
		UBorder* Line = Tree.ConstructWidget<UBorder>();
		Line->SetBrush(FSlateRoundedBoxBrush(Gold, 1.0f));
		USizeBox* LineBox = Tree.ConstructWidget<USizeBox>();
		LineBox->SetWidthOverride(85.0f);
		LineBox->SetHeightOverride(2.0f);
		LineBox->SetContent(Line);
		Divider->AddChildToHorizontalBox(LineBox)->SetVerticalAlignment(VAlign_Center);
	};
	AddLine();
	UTextBlock* Diamond = MenuText(Tree, LOCTEXT("DividerDiamond", "◆"), 16);
	Diamond->SetColorAndOpacity(FSlateColor(Gold));
	Divider->AddChildToHorizontalBox(Diamond)->SetPadding(FMargin(9, 0));
	AddLine();
	UVerticalBoxSlot* DividerSlot = Menu->AddChildToVerticalBox(Divider);
	DividerSlot->SetHorizontalAlignment(HAlign_Center);
	DividerSlot->SetPadding(FMargin(0, 0, 0, 6));

	AddMenuButton(Tree, *Menu, *Start, LOCTEXT("Start", "게임 시작"), Amber);
	AddMenuButton(Tree, *Menu, *Option, LOCTEXT("Options", "설정"), Navy);
	AddMenuButton(Tree, *Menu, *Exit, LOCTEXT("Exit", "게임 종료"), Navy);

	Option->OnClicked.AddUniqueDynamic(this, &UT10TitleWidget::OnOptionButtonClicked);
	Exit->OnClicked.Clear();
	Exit->OnClicked.AddDynamic(this, &UT10TitleWidget::OnExitButtonClicked);
	TitleMenu = Menu;
	OptionsMenu = Tree.ConstructWidget<UVerticalBox>();
	OptionsMenu->AddChildToVerticalBox(MenuText(Tree, LOCTEXT("DisplaySettings", "설정"), 40))
		->SetPadding(FMargin(0, 0, 0, 24));
	const auto AddVolumeSlider = [&](const FText& Label)
	{
		OptionsMenu->AddChildToVerticalBox(MenuText(Tree, Label, 23));
		USlider* Slider = Tree.ConstructWidget<USlider>();
		Slider->SetSliderBarColor(Gold);
		Slider->SetSliderHandleColor(Ivory);
		USizeBox* SliderSize = Tree.ConstructWidget<USizeBox>();
		SliderSize->SetWidthOverride(382.0f);
		SliderSize->SetHeightOverride(32.0f);
		SliderSize->SetContent(Slider);
		OptionsMenu->AddChildToVerticalBox(SliderSize)->SetPadding(FMargin(0, 0, 0, 6));
		return Slider;
	};
	TitleMusicVolume = AddVolumeSlider(LOCTEXT("MusicVolume", "배경음"));
	TitleEffectsVolume = AddVolumeSlider(LOCTEXT("EffectsVolume", "효과음"));
	TitleMusicVolume->OnValueChanged.AddDynamic(this, &UT10TitleWidget::SetTitleMusicVolume);
	TitleEffectsVolume->OnValueChanged.AddDynamic(this, &UT10TitleWidget::SetTitleEffectsVolume);
	if (UT10DisplaySettingsWidget* DisplaySettings = CreateWidget<UT10DisplaySettingsWidget>(GetOwningPlayer()))
	{
		OptionsMenu->AddChildToVerticalBox(DisplaySettings)->SetHorizontalAlignment(HAlign_Center);
	}
	UButton* Back = Tree.ConstructWidget<UButton>();
	AddMenuButton(Tree, *OptionsMenu, *Back, LOCTEXT("Back", "뒤로"), Navy);
	Back->OnClicked.AddDynamic(this, &UT10TitleWidget::OnOptionButtonClicked);
	OptionsMenu->SetVisibility(ESlateVisibility::Collapsed);

	UVerticalBox* Content = Tree.ConstructWidget<UVerticalBox>();
	Content->AddChildToVerticalBox(TitleMenu);
	Content->AddChildToVerticalBox(OptionsMenu);
	UScaleBox* Fit = Tree.ConstructWidget<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	Fit->SetContent(Content);
	UCanvasPanelSlot* MenuSlot = Canvas->AddChildToCanvas(Fit);
	MenuSlot->SetAnchors(FAnchors(0.085f, 0.15f, 0.44f, 0.79f));
	MenuSlot->SetOffsets(FMargin(0.0f));
	MenuSlot->SetZOrder(1);

	const FT10QuitPrompt Prompt = BuildT10QuitPrompt(Tree, *Canvas);
	TitleQuitPrompt = Prompt.Panel;
	Prompt.Cancel->OnClicked.AddUniqueDynamic(this, &UT10TitleWidget::OnExitButtonClicked);
	Prompt.Confirm->OnClicked.AddUniqueDynamic(this, &UT10TitleWidget::ConfirmTitleExit);
}

void UT10TitleWidget::OnStartButtonClicked()
{
	if (AT10MenuPlayerController* MenuController = Cast<AT10MenuPlayerController>(GetOwningPlayer()))
	{
		MenuController->ShowStageWidget();
	}
}

void UT10TitleWidget::OnOptionButtonClicked()
{
	if (TitleMenu && OptionsMenu)
	{
		const bool bShowOptions = OptionsMenu->GetVisibility() == ESlateVisibility::Collapsed;
		TitleMenu->SetVisibility(bShowOptions ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
		OptionsMenu->SetVisibility(bShowOptions ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (UT10GameInstance* Instance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
		{
			if (bShowOptions && TitleMusicVolume && TitleEffectsVolume)
			{
				TitleMusicVolume->SetValue(Instance->GetMusicVolume());
				TitleEffectsVolume->SetValue(Instance->GetEffectsVolume());
			}
		}
		SetKeyboardFocus();
	}
}


FReply UT10TitleWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() != EKeys::Escape)
	{
		return Super::NativeOnPreviewKeyDown(Geometry, Event);
	}
	if (!Event.IsRepeat())
	{
		if (OptionsMenu && OptionsMenu->IsVisible())
		{
			OnOptionButtonClicked();
		}
		else
		{
			OnExitButtonClicked();
		}
	}
	return FReply::Handled();
}

void UT10TitleWidget::SetTitleMusicVolume(float Value)
{
	if (UT10GameInstance* Instance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
	{
		Instance->SetMusicVolume(Value);
	}
}

void UT10TitleWidget::SetTitleEffectsVolume(float Value)
{
	if (UT10GameInstance* Instance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
	{
		Instance->SetEffectsVolume(Value);
	}
}

void UT10TitleWidget::OnExitButtonClicked()
{
	if (TitleQuitPrompt)
	{
		const bool bOpening = !TitleQuitPrompt->IsVisible();
		TitleQuitPrompt->SetVisibility(bOpening ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (TitleMenu)
		{
			TitleMenu->SetVisibility(bOpening ? ESlateVisibility::Hidden : ESlateVisibility::Visible);
		}
		SetKeyboardFocus();
	}
}

void UT10TitleWidget::ConfirmTitleExit()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

#undef LOCTEXT_NAMESPACE
