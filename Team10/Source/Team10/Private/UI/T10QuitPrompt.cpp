#include "UI/T10QuitPrompt.h"
#include "UI/T10UIFont.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "T10QuitPrompt"

FT10QuitPrompt BuildT10QuitPrompt(UWidgetTree& Tree, UCanvasPanel& Canvas)
{
	const FLinearColor Gold(FColor::FromHex(TEXT("DDB46A")));
	const FLinearColor Ivory(FColor::FromHex(TEXT("F1E1C3")));
	const auto Label = [&](const FText& Text, int32 Size)
	{
		UTextBlock* TextBlock = Tree.ConstructWidget<UTextBlock>();
		TextBlock->SetText(Text);
		TextBlock->SetFont(T10UIFont::Make(Size));
		TextBlock->SetColorAndOpacity(Ivory);
		TextBlock->SetJustification(ETextJustify::Center);
		TextBlock->SetVisibility(ESlateVisibility::HitTestInvisible);
		return TextBlock;
	};
	UOverlay* Root = Tree.ConstructWidget<UOverlay>();
	UBorder* Shade = Tree.ConstructWidget<UBorder>();
	Shade->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0, 0, 0, 0.72f), 0.0f));
	UOverlaySlot* ShadeSlot = Root->AddChildToOverlay(Shade);
	ShadeSlot->SetHorizontalAlignment(HAlign_Fill);
	ShadeSlot->SetVerticalAlignment(VAlign_Fill);
	UBorder* Card = Tree.ConstructWidget<UBorder>();
	Card->SetBrush(FSlateRoundedBoxBrush(FLinearColor(FColor::FromHex(TEXT("181511"))), 12.0f, Gold, 2.0f));
	Card->SetPadding(FMargin(28, 24));
	UOverlaySlot* CardSlot = Root->AddChildToOverlay(Card);
	CardSlot->SetHorizontalAlignment(HAlign_Center);
	CardSlot->SetVerticalAlignment(VAlign_Center);
	UVerticalBox* Content = Tree.ConstructWidget<UVerticalBox>();
	Card->SetContent(Content);
	Content->AddChildToVerticalBox(Label(LOCTEXT("Question", "정말 게임을 종료할까요?"), 28))
		->SetPadding(FMargin(0, 2, 0, 22));

	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
	Content->AddChildToVerticalBox(Row)->SetHorizontalAlignment(HAlign_Center);
	const auto Choice = [&](const FText& Text, const FLinearColor& Fill)
	{
		UButton* Button = Tree.ConstructWidget<UButton>();
		FButtonStyle Style;
		Style.SetNormal(FSlateRoundedBoxBrush(Fill, 8.0f, Gold, 1.5f));
		Style.SetHovered(FSlateRoundedBoxBrush(Fill, 8.0f, Ivory, 2.3f));
		Style.SetPressed(Style.Hovered);
		Button->SetStyle(Style);
		Button->SetContent(Label(Text, 21));
		USizeBox* Size = Tree.ConstructWidget<USizeBox>();
		Size->SetWidthOverride(170.0f);
		Size->SetHeightOverride(53.0f);
		Size->SetContent(Button);
		Row->AddChildToHorizontalBox(Size)->SetPadding(FMargin(6, 0));
		return Button;
	};
	UButton* Cancel = Choice(LOCTEXT("Cancel", "계속하기"), FLinearColor(FColor::FromHex(TEXT("171D25"))));
	UButton* Confirm = Choice(LOCTEXT("Confirm", "게임 종료"), FLinearColor(FColor::FromHex(TEXT("4B2A1A"))));
	UCanvasPanelSlot* Slot = Canvas.AddChildToCanvas(Root);
	Slot->SetAnchors(FAnchors(0, 0, 1, 1));
	Slot->SetOffsets(FMargin(0));
	Slot->SetZOrder(180);
	Root->SetVisibility(ESlateVisibility::Collapsed);
	return {Root, Cancel, Confirm};
}

#undef LOCTEXT_NAMESPACE
