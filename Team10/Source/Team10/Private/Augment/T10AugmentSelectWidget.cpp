#include "Augment/T10AugmentSelectWidget.h"
#include "UI/T10UIFont.h"
#include "Augment/T10AugmentSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/ScaleBox.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/NativeWidgetHost.h"
#include "Rendering/DrawElements.h"
#include "Layout/Clipping.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

namespace
{
	const FLinearColor AugmentGold(FColor::FromHex(TEXT("DDB46A")));
	const FLinearColor AugmentIvory(FColor::FromHex(TEXT("F1E1C3")));
	const FLinearColor CardBlack(FColor::FromHex(TEXT("11100E")));
	const FLinearColor InnerGold(FColor::FromHex(TEXT("795A31")));
	class SAugmentCardPaper final : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SAugmentCardPaper) {}
			SLATE_DEFAULT_SLOT(FArguments, Content)
			SLATE_ATTRIBUTE(float, Burn)
			SLATE_ATTRIBUTE(float, Issue)
		SLATE_END_ARGS()

		void Construct(const FArguments& Args)
		{
			Burn = Args._Burn;
			Issue = Args._Issue;
			ChildSlot[Args._Content.Widget];
		}

		int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
			FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
		{
			const float BurnProgress = Burn.Get(-1.0f);
			const float IssueProgress = Issue.Get(-1.0f);
			if (BurnProgress < 0.0f && IssueProgress < 0.0f)
			{
				return SCompoundWidget::OnPaint(Args, Geometry, Culling, Elements, Layer, Style, bEnabled);
			}
			FVector2D Visible = Geometry.GetLocalSize();
			if (BurnProgress >= 0.0f)
			{
				Visible.Y *= 1.0f - BurnProgress;
			}
			else
			{
				Visible.X *= IssueProgress;
			}
			Elements.PushClip(FSlateClippingZone(Geometry.ToPaintGeometry(Visible, FSlateLayoutTransform())));
			const int32 Painted = SCompoundWidget::OnPaint(Args, Geometry, Culling, Elements, Layer, Style, bEnabled);
			Elements.PopClip();
			return Painted;
		}

	private:
		TAttribute<float> Burn;
		TAttribute<float> Issue;
	};

	class SAugmentCardInkEffect final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SAugmentCardInkEffect) {}
			SLATE_ATTRIBUTE(float, Burn)
			SLATE_ATTRIBUTE(float, Flip)
		SLATE_END_ARGS()
		void Construct(const FArguments& Args) { Burn = Args._Burn; Flip = Args._Flip; }

		FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

		int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const FVector2f Size(Geometry.GetLocalSize());
			const auto Draw = [&](TArray<FVector2f> Points, const FLinearColor& Color, float Width)
			{
				FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points),
					ESlateDrawEffect::None, Color, true, Width);
			};
			const float BurnProgress = Burn.Get(-1.0f);
			const float FlipProgress = Flip.Get(-1.0f);
			if (BurnProgress >= 0.0f)
			{
				const float EdgeY = Size.Y * (1.0f - BurnProgress);
				TArray<FVector2f> EmberEdge;
				for (int32 Index = 0; Index <= 22; ++Index)
				{
					const float X = Size.X * Index / 22.0f;
					const float Y = FMath::Clamp(EdgeY + 7.0f * FMath::Sin(Index * 4.17f + BurnProgress * 27.0f), 0.0f, Size.Y);
					EmberEdge.Add({X, Y});
					if (Index % 2 == 0)
					{
						const float Rise = 8.0f + 25.0f * FMath::Frac(BurnProgress * 3.0f + Index * 0.219f);
						const FVector2f Spark(X + 5.0f * FMath::Sin(static_cast<float>(Index)), Y - Rise);
						Draw({Spark, Spark + FVector2f(2, -4)}, FLinearColor(1.0f, 0.46f, 0.09f, 0.85f), 2.2f);
					}
				}
				Draw(EmberEdge, FLinearColor(1.0f, 0.21f, 0.015f, 0.36f), 7.0f);
				Draw(MoveTemp(EmberEdge), FLinearColor(1.0f, 0.67f, 0.18f, 0.95f), 2.2f);
			}
			else if (FlipProgress >= 0.0f && FlipProgress < 1.0f)
			{
				const float X = Size.X * FlipProgress;
				const float Sheen = FMath::Sin(PI * FlipProgress);
				Draw({{X, 8.0f}, {X, Size.Y - 8.0f}}, FLinearColor(1.0f, 0.74f, 0.36f, 0.32f * Sheen), 13.0f);
				Draw({{X, 8.0f}, {X, Size.Y - 8.0f}}, FLinearColor(1.0f, 0.90f, 0.62f, 0.85f * Sheen), 2.5f);
			}
			return Layer;
		}

	private:
		TAttribute<float> Burn;
		TAttribute<float> Flip;
	};

	class SAugmentRefreshIcon final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SAugmentRefreshIcon) {}
		SLATE_END_ARGS()
		void Construct(const FArguments&) {}

		FVector2D ComputeDesiredSize(float) const override { return FVector2D(24, 24); }

		int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool bParentEnabled) const override
		{
			const FVector2f Center = FVector2f(Geometry.GetLocalSize()) * 0.5f;
			TArray<FVector2f> Arc;
			for (int32 Index = 0; Index <= 24; ++Index)
			{
				const float Angle = FMath::DegreesToRadians(20.0f + Index * (300.0f / 24.0f));
				Arc.Add(Center + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * 8.0f);
			}
			const FVector2f Tip = Arc.Last();
			const TArray<FVector2f> Arrow = {Tip + FVector2f(-6, 1), Tip, Tip + FVector2f(-1, -6)};
			const ESlateDrawEffect Effect = bParentEnabled ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect;
			const FLinearColor Tint = bParentEnabled ? AugmentGold : InnerGold;
			FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), Arc, Effect, Tint, true, 2.4f);
			FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), Arrow, Effect, Tint, true, 2.4f);
			return Layer;
		}
	};

}

void UT10AugmentSelectWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!WidgetTree)
	{
		return;
	}
	BuildSelectionLayout();

	UScaleBox* Cards = WidgetTree->ConstructWidget<UScaleBox>();
	Cards->SetStretch(EStretch::ScaleToFit);
	Cards->SetStretchDirection(EStretchDirection::DownOnly);
	Cards->SetContent(WidgetTree->RootWidget);
	UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>();
	UBorder* Dimmer = WidgetTree->ConstructWidget<UBorder>();
	Dimmer->SetBrush(FSlateColorBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.62f)));
	UOverlaySlot* DimmerSlot = Overlay->AddChildToOverlay(Dimmer);
	DimmerSlot->SetHorizontalAlignment(HAlign_Fill);
	DimmerSlot->SetVerticalAlignment(VAlign_Fill);

	UOverlaySlot* CardSlot = Overlay->AddChildToOverlay(Cards);
	CardSlot->SetHorizontalAlignment(HAlign_Fill);
	CardSlot->SetVerticalAlignment(VAlign_Fill);
	CardSlot->SetPadding(FMargin(32.0f));
	WidgetTree->RootWidget = Overlay;
}

void UT10AugmentSelectWidget::NativeDestruct()
{
	FTSTicker::RemoveTicker(FadeTicker);
	FadeTicker.Reset();
	Super::NativeDestruct();
}

void UT10AugmentSelectWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (int32 Index = 0; Index < OptionButtons.Num(); ++Index)
	{
		FCardAnimation& Animation = CardAnimations[Index];
		UOverlay* Visual = CardVisuals[Index];
		UBorder* Transition = CardTransitions[Index];
		if (Animation.BurnTime >= 0.0f)
		{
			Animation.BurnTime += InDeltaTime;
			const float Burn = FMath::Clamp(Animation.BurnTime / 0.28f, 0.0f, 1.0f);
			Visual->SetRenderScale(FVector2D(1.0));
			OptionButtons[Index]->SetRenderOpacity(1.0f);
			CardGlows[Index]->SetRenderOpacity(0.0f);
			Transition->SetRenderOpacity(0.0f);
			if (Burn >= 1.0f)
			{
				Animation.BurnTime = -1.0f;
				Animation.RevealTime = 0.0f;
				Animation.bReissue = true;
				if (UWorld* World = GetWorld())
				{
					if (UT10AugmentSubsystem* Subsystem = World->GetSubsystem<UT10AugmentSubsystem>())
					{
						Subsystem->RefreshOption(Index);
						RefreshButtons[Index]->SetIsEnabled(SelectedOption == INDEX_NONE && Subsystem->CanRefreshOption(Index));
					}
				}
			}
			continue;
		}
		if (Animation.RevealTime < 0.38f)
		{
			Animation.RevealTime = FMath::Min(0.38f, Animation.RevealTime + InDeltaTime);
			const float Progress = FMath::Clamp(Animation.RevealTime / 0.38f, 0.0f, 1.0f);
			OptionButtons[Index]->SetRenderOpacity(1.0f);
			Visual->SetRenderTransformPivot(FVector2D(0.5, 0.5));
			Visual->SetRenderScale(FVector2D(1.0));
			Visual->SetRenderOpacity(Animation.RevealTime <= 0.0f ? 0.0f : 1.0f);
			Transition->SetBrush(FSlateRoundedBoxBrush(CardBlack, 14.0f, AugmentGold, 3.0f));
			Transition->SetRenderOpacity(Animation.bReissue ? 0.0f : 1.0f - FMath::SmoothStep(0.35f, 0.66f, Progress));
			continue;
		}

		const bool bSelected = SelectedOption == Index;
		const bool bHovered = SelectedOption == INDEX_NONE && OptionButtons[Index]->IsHovered();
		const float Scale = Visual->GetRenderTransform().Scale.X;
		const float Target = bSelected ? 1.12f : (bHovered ? 1.07f : 1.0f);
		const float Next = FMath::FInterpTo(Scale, Target, InDeltaTime, 14.0f);
		if (Next != Scale)
		{
			Visual->SetRenderScale(FVector2D(Next));
		}
		UOverlay* Glow = CardGlows[Index];
		const float GlowTarget = bSelected ? 1.0f : (bHovered ? 0.65f : 0.28f);
		Glow->SetRenderOpacity(FMath::FInterpTo(Glow->GetRenderOpacity(), GlowTarget, InDeltaTime, 14.0f));
	}
}

void UT10AugmentSelectWidget::FadeIn()
{
	for (int32 Index = 0; Index < CardAnimations.Num(); ++Index)
	{
		CardAnimations[Index].RevealTime = -0.07f * Index;
		CardVisuals[Index]->SetRenderOpacity(0.0f);
	}
	SetRenderOpacity(0.0f);
	FadeTo(1.0f, 0.55f, FSimpleDelegate());
}

void UT10AugmentSelectWidget::FadeOut(FSimpleDelegate OnFinished)
{
	FadeTo(0.0f, 0.4f, MoveTemp(OnFinished), SelectedOption == INDEX_NONE ? 0.0f : 0.16f);
}

void UT10AugmentSelectWidget::FadeTo(float TargetOpacity, float Duration, FSimpleDelegate OnFinished, float Delay)
{
	FTSTicker::RemoveTicker(FadeTicker);
	FadeTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,
		[this, InitialOpacity = GetRenderOpacity(), TargetOpacity, Duration, Elapsed = -Delay,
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
	UWorld* World = GetWorld();
	const UT10AugmentSubsystem* Subsystem = World ? World->GetSubsystem<UT10AugmentSubsystem>() : nullptr;
	for (int32 Index = 0; Index < OptionButtons.Num(); ++Index)
	{
		const bool bHasOption = InOptions.IsValidIndex(Index);

		// 버튼을 감싼 카드까지 숨겨야 빈 자리가 남지 않음
		OptionColumns[Index]->SetVisibility(bHasOption ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		RefreshButtons[Index]->SetIsEnabled(SelectedOption == INDEX_NONE && CardAnimations[Index].BurnTime < 0.0f &&
			Subsystem && Subsystem->CanRefreshOption(Index));

		if (!bHasOption)
		{
			continue;
		}

		const FT10AugmentData& Option = InOptions[Index];
		NameTexts[Index]->SetText(Option.DisplayName);
		DescriptionTexts[Index]->SetText(Option.Description);
		GroupTexts[Index]->SetText(GetGroupName(Option.Group));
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
	if (SelectedOption != INDEX_NONE || !OptionButtons.IsValidIndex(OptionIndex) ||
		OptionColumns[OptionIndex]->GetVisibility() == ESlateVisibility::Collapsed ||
		CardAnimations[OptionIndex].BurnTime >= 0.0f || CardAnimations[OptionIndex].RevealTime < 0.38f)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (UT10AugmentSubsystem* AugmentSubsystem = World ? World->GetSubsystem<UT10AugmentSubsystem>() : nullptr)
	{
		SelectedOption = OptionIndex;
		for (UButton* RefreshButton : RefreshButtons)
		{
			RefreshButton->SetIsEnabled(false);
		}
		UButton* Button = OptionButtons[OptionIndex];
		FButtonStyle Style = Button->GetStyle();
		const FSlateRoundedBoxBrush Highlight(
			FLinearColor(FColor::FromHex(TEXT("493019"))), 14.0f, AugmentIvory, 3.5f);
		Style.SetNormal(Highlight).SetHovered(Highlight).SetPressed(Highlight);
		Button->SetStyle(Style);
		AugmentSubsystem->SelectAugment(OptionIndex);
	}
}

void UT10AugmentSelectWidget::BuildSelectionLayout()
{
	UVerticalBox* Layout = WidgetTree->ConstructWidget<UVerticalBox>();
	WidgetTree->RootWidget = Layout;

	UTextBlock* TitleText = CreateText(FText::FromString(TEXT("증강 선택")), 38, AugmentGold);
	UVerticalBoxSlot* TitleSlot = Layout->AddChildToVerticalBox(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
	TitleSlot->SetPadding(FMargin(0, 0, 0, 8));

	UHorizontalBox* Divider = WidgetTree->ConstructWidget<UHorizontalBox>();
	const auto AddRule = [&]()
	{
		UBorder* Line = WidgetTree->ConstructWidget<UBorder>();
		Line->SetBrush(FSlateRoundedBoxBrush(AugmentGold, 1.0f));
		USizeBox* RuleSize = WidgetTree->ConstructWidget<USizeBox>();
		RuleSize->SetWidthOverride(84.0f);
		RuleSize->SetHeightOverride(2.0f);
		RuleSize->SetContent(Line);
		Divider->AddChildToHorizontalBox(RuleSize)->SetVerticalAlignment(VAlign_Center);
	};
	AddRule();
	Divider->AddChildToHorizontalBox(CreateText(FText::FromString(TEXT("◆")), 14, AugmentGold))
		->SetPadding(FMargin(9, 0));
	AddRule();
	UVerticalBoxSlot* DividerSlot = Layout->AddChildToVerticalBox(Divider);
	DividerSlot->SetHorizontalAlignment(HAlign_Center);
	DividerSlot->SetPadding(FMargin(0, 0, 0, 18));

	UHorizontalBox* OptionRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Layout->AddChildToVerticalBox(OptionRow);

	FButtonStyle CardStyle;
	CardStyle.SetNormal(FSlateRoundedBoxBrush(CardBlack, 14.0f, AugmentGold, 2.0f));
	CardStyle.SetHovered(FSlateRoundedBoxBrush(FLinearColor(FColor::FromHex(TEXT("261C11"))), 14.0f, AugmentIvory, 3.0f));
	CardStyle.SetPressed(FSlateRoundedBoxBrush(FLinearColor(FColor::FromHex(TEXT("382818"))), 14.0f, AugmentGold, 3.0f));
	CardStyle.SetNormalPadding(FMargin(7));
	CardStyle.SetPressedPadding(FMargin(7));

	for (int32 Index = 0; Index < T10Augment::OptionCount; ++Index)
	{
		USizeBox* Card = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Card->SetWidthOverride(300.0f);
		Card->SetMinDesiredHeight(380.0f);
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		UHorizontalBoxSlot* CardSlot = OptionRow->AddChildToHorizontalBox(Column);
		Column->AddChildToVerticalBox(Card)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		OptionColumns.Add(Column);
		CardSlot->SetPadding(FMargin(20.0f, 12.0f));

		UButton* OptionButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		OptionButton->SetStyle(CardStyle);
		UOverlay* Visual = WidgetTree->ConstructWidget<UOverlay>();
		Visual->SetRenderTransformPivot(FVector2D(0.5, 0.5));
		Card->SetContent(Visual);

		UOverlay* Glow = WidgetTree->ConstructWidget<UOverlay>();
		Glow->SetVisibility(ESlateVisibility::HitTestInvisible);
		Glow->SetRenderOpacity(0.28f);
		const auto AddHalo = [&](float Spread, float Opacity)
		{
			UBorder* Halo = WidgetTree->ConstructWidget<UBorder>();
			FLinearColor Tint = AugmentGold;
			Tint.A = Opacity;
			Halo->SetBrush(FSlateRoundedBoxBrush(FLinearColor::Transparent, 14.0f + Spread, Tint, 3.0f));
			UOverlaySlot* HaloSlot = Glow->AddChildToOverlay(Halo);
			HaloSlot->SetHorizontalAlignment(HAlign_Fill);
			HaloSlot->SetVerticalAlignment(VAlign_Fill);
			HaloSlot->SetPadding(FMargin(-Spread));
		};
		AddHalo(7.0f, 0.13f);
		AddHalo(4.5f, 0.27f);
		AddHalo(2.0f, 0.56f);
		UOverlaySlot* GlowSlot = Visual->AddChildToOverlay(Glow);
		GlowSlot->SetHorizontalAlignment(HAlign_Fill);
		GlowSlot->SetVerticalAlignment(VAlign_Fill);
		const TWeakObjectPtr<UT10AugmentSelectWidget> Widget(this);
		const auto BurnProgress = [Widget, Index]()
		{
			if (const UT10AugmentSelectWidget* View = Widget.Get(); View && View->CardAnimations.IsValidIndex(Index))
			{
				const float Time = View->CardAnimations[Index].BurnTime;
				return Time >= 0.0f ? FMath::Clamp(Time / 0.28f, 0.0f, 1.0f) : -1.0f;
			}
			return -1.0f;
		};
		UNativeWidgetHost* Paper = WidgetTree->ConstructWidget<UNativeWidgetHost>();
		Paper->SetContent(SNew(SAugmentCardPaper)
			.Burn_Lambda(BurnProgress)
			.Issue_Lambda([Widget, Index]()
			{
				if (const UT10AugmentSelectWidget* View = Widget.Get(); View && View->CardAnimations.IsValidIndex(Index))
				{
					const FCardAnimation& Motion = View->CardAnimations[Index];
					if (Motion.bReissue && Motion.RevealTime < 0.38f)
					{
						return FMath::Clamp(Motion.RevealTime / 0.38f, 0.0f, 1.0f);
					}
				}
				return -1.0f;
			})
			[
				OptionButton->TakeWidget()
			]);
		UOverlaySlot* ButtonSlot = Visual->AddChildToOverlay(Paper);
		ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
		ButtonSlot->SetVerticalAlignment(VAlign_Fill);
		CardVisuals.Add(Visual);
		CardGlows.Add(Glow);
		CardAnimations.AddDefaulted();
		UBorder* Transition = WidgetTree->ConstructWidget<UBorder>();
		Transition->SetVisibility(ESlateVisibility::HitTestInvisible);
		Transition->SetRenderOpacity(0.0f);
		UOverlaySlot* TransitionSlot = Visual->AddChildToOverlay(Transition);
		TransitionSlot->SetHorizontalAlignment(HAlign_Fill);
		TransitionSlot->SetVerticalAlignment(VAlign_Fill);
		CardTransitions.Add(Transition);
		UNativeWidgetHost* InkEffect = WidgetTree->ConstructWidget<UNativeWidgetHost>();
		InkEffect->SetContent(SNew(SAugmentCardInkEffect)
			.Burn_Lambda(BurnProgress)
			.Flip_Lambda([Widget, Index]()
			{
				if (const UT10AugmentSelectWidget* View = Widget.Get(); View && View->CardAnimations.IsValidIndex(Index))
				{
					return View->CardAnimations[Index].RevealTime / 0.38f;
				}
				return -1.0f;
			}));
		InkEffect->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlaySlot* InkSlot = Visual->AddChildToOverlay(InkEffect);
		InkSlot->SetHorizontalAlignment(HAlign_Fill);
		InkSlot->SetVerticalAlignment(VAlign_Fill);

		UVerticalBox* CardContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UBorder* InnerFrame = WidgetTree->ConstructWidget<UBorder>();
		InnerFrame->SetBrush(FSlateRoundedBoxBrush(FLinearColor::Transparent, 8.0f, InnerGold, 1.0f));
		InnerFrame->SetPadding(FMargin(13.0f, 17.0f));
		InnerFrame->SetVerticalAlignment(VAlign_Center);
		InnerFrame->SetVisibility(ESlateVisibility::HitTestInvisible);
		InnerFrame->SetContent(CardContent);
		UButtonSlot* FrameSlot = CastChecked<UButtonSlot>(OptionButton->SetContent(InnerFrame));
		FrameSlot->SetHorizontalAlignment(HAlign_Fill);
		FrameSlot->SetVerticalAlignment(VAlign_Fill);

		UTextBlock* GroupText = CreateText(FText::GetEmpty(), 15, AugmentGold);
		GroupText->SetAutoWrapText(true);
		CardContent->AddChildToVerticalBox(GroupText)->SetPadding(FMargin(0, 0, 0, 12));

		UTextBlock* NameText = CreateText(FText::GetEmpty(), 28, AugmentGold);
		NameText->SetAutoWrapText(true);
		CardContent->AddChildToVerticalBox(NameText)->SetPadding(FMargin(0, 0, 0, 16));

		UBorder* CardRule = WidgetTree->ConstructWidget<UBorder>();
		CardRule->SetBrush(FSlateRoundedBoxBrush(InnerGold, 1.0f));
		USizeBox* RuleSize = WidgetTree->ConstructWidget<USizeBox>();
		RuleSize->SetWidthOverride(72.0f);
		RuleSize->SetHeightOverride(2.0f);
		RuleSize->SetContent(CardRule);
		UVerticalBoxSlot* CardRuleSlot = CardContent->AddChildToVerticalBox(RuleSize);
		CardRuleSlot->SetHorizontalAlignment(HAlign_Center);
		CardRuleSlot->SetPadding(FMargin(0, 0, 0, 16));

		UTextBlock* DescriptionText = CreateText(FText::GetEmpty(), 19, AugmentIvory);
		DescriptionText->SetAutoWrapText(true);
		CardContent->AddChildToVerticalBox(DescriptionText);

		UButton* RefreshButton = WidgetTree->ConstructWidget<UButton>();
		FButtonStyle RefreshStyle = CardStyle;
		RefreshStyle.SetDisabled(FSlateRoundedBoxBrush(CardBlack, 8.0f, InnerGold, 1.0f));
		RefreshButton->SetStyle(RefreshStyle);
		const FText RefreshText = NSLOCTEXT("T10Augment", "RefreshCard", "새로고침");
		RefreshButton->SetToolTipText(RefreshText);
		UNativeWidgetHost* RefreshIcon = WidgetTree->ConstructWidget<UNativeWidgetHost>();
		RefreshIcon->SetContent(SNew(SAugmentRefreshIcon));
		RefreshIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
		RefreshButton->SetContent(RefreshIcon);
		USizeBox* RefreshSize = WidgetTree->ConstructWidget<USizeBox>();
		RefreshSize->SetWidthOverride(56.0f);
		RefreshSize->SetHeightOverride(46.0f);
		RefreshSize->SetContent(RefreshButton);
		UVerticalBoxSlot* RefreshSlot = Column->AddChildToVerticalBox(RefreshSize);
		RefreshSlot->SetHorizontalAlignment(HAlign_Center);
		RefreshSlot->SetPadding(FMargin(0, 36, 0, 0));
		RefreshButtons.Add(RefreshButton);

		OptionButtons.Add(OptionButton);
		GroupTexts.Add(GroupText);
		NameTexts.Add(NameText);
		DescriptionTexts.Add(DescriptionText);
	}

	RefreshButtons[0]->OnClicked.AddDynamic(this, &UT10AugmentSelectWidget::HandleRefresh0Clicked);
	RefreshButtons[1]->OnClicked.AddDynamic(this, &UT10AugmentSelectWidget::HandleRefresh1Clicked);
	RefreshButtons[2]->OnClicked.AddDynamic(this, &UT10AugmentSelectWidget::HandleRefresh2Clicked);

	OptionButtons[0]->OnClicked.AddDynamic(this, &UT10AugmentSelectWidget::HandleOption0Clicked);
	OptionButtons[1]->OnClicked.AddDynamic(this, &UT10AugmentSelectWidget::HandleOption1Clicked);
	OptionButtons[2]->OnClicked.AddDynamic(this, &UT10AugmentSelectWidget::HandleOption2Clicked);
}

UTextBlock* UT10AugmentSelectWidget::CreateText(const FText& InText, int32 FontSize, const FLinearColor& Color)
{
	UTextBlock* TextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	TextBlock->SetText(InText);
	TextBlock->SetJustification(ETextJustify::Center);
	TextBlock->SetColorAndOpacity(FSlateColor(Color));

	FSlateFontInfo Font = TextBlock->GetFont();
	Font.Size = FontSize;
	TextBlock->SetFont(T10UIFont::Apply(Font));

	return TextBlock;
}

void UT10AugmentSelectWidget::RefreshOption(int32 OptionIndex)
{
	if (SelectedOption != INDEX_NONE || !CardAnimations.IsValidIndex(OptionIndex) ||
		CardAnimations[OptionIndex].BurnTime >= 0.0f || CardAnimations[OptionIndex].RevealTime < 0.38f)
	{
		return;
	}

	UWorld* World = GetWorld();
	const UT10AugmentSubsystem* Subsystem = World ? World->GetSubsystem<UT10AugmentSubsystem>() : nullptr;
	if (Subsystem && Subsystem->CanRefreshOption(OptionIndex))
	{
		CardAnimations[OptionIndex].BurnTime = 0.0f;
		RefreshButtons[OptionIndex]->SetIsEnabled(false);
	}
}

void UT10AugmentSelectWidget::HandleRefresh0Clicked() { RefreshOption(0); }
void UT10AugmentSelectWidget::HandleRefresh1Clicked() { RefreshOption(1); }
void UT10AugmentSelectWidget::HandleRefresh2Clicked() { RefreshOption(2); }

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
