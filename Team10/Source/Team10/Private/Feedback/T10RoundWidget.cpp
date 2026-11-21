#include "Feedback/T10RoundWidget.h"
#include "UI/T10UIFont.h"
#include "GameState/T10GameStateBase.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

void UT10RoundWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
}

void UT10RoundWidget::NativeDestruct()
{
	if (AT10GameStateBase* BoundGameState = GameState.Get())
	{
		BoundGameState->OnWaveChanged.RemoveDynamic(this, &UT10RoundWidget::HandleWaveChanged);
		BoundGameState->OnPhaseChanged.RemoveDynamic(this, &UT10RoundWidget::HandlePhaseChanged);
	}

	Super::NativeDestruct();
}

void UT10RoundWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (PopElapsed < PopTime && Panel)
	{
		PopElapsed += InDeltaTime;
		const float Alpha = FMath::Clamp(PopElapsed / PopTime, 0.0f, 1.0f);
		Panel->SetRenderScale(FVector2D(FMath::Lerp(1.25f, 1.0f, Alpha)));
	}
}

void UT10RoundWidget::Bind(AT10GameStateBase* InGameState)
{
	GameState = InGameState;
	if (!InGameState)
	{
		return;
	}

	InGameState->OnWaveChanged.AddUniqueDynamic(this, &UT10RoundWidget::HandleWaveChanged);
	InGameState->OnPhaseChanged.AddUniqueDynamic(this, &UT10RoundWidget::HandlePhaseChanged);

	HandleWaveChanged(InGameState->GetCurrentWave(), InGameState->GetMaxWave());
	RefreshPhase(InGameState->GetPhase());
	PopElapsed = PopTime;
}

void UT10RoundWidget::HandleWaveChanged(int32 CurrentWave, int32 MaxWave)
{
	if (!RoundText)
	{
		return;
	}

	const FString Round = MaxWave > 0
		? FString::Printf(TEXT("라운드 %d / %d"), FMath::Max(CurrentWave, 1), MaxWave)
		: FString::Printf(TEXT("라운드 %d"), FMath::Max(CurrentWave, 1));
	RoundText->SetText(FText::FromString(Round));
	PopElapsed = 0.0f;
}

void UT10RoundWidget::HandlePhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase)
{
	RefreshPhase(NewPhase);
}

void UT10RoundWidget::RefreshPhase(ET10GamePhase Phase)
{
	if (!PhaseText)
	{
		return;
	}

	FString PhaseName;
	FLinearColor PhaseColor = FLinearColor(0.8f, 0.8f, 0.8f);
	switch (Phase)
	{
	case ET10GamePhase::Preparing:
		PhaseName = TEXT("준비 중");
		PhaseColor = FLinearColor(0.6f, 0.85f, 1.0f);
		break;
	case ET10GamePhase::InWave:
		PhaseName = TEXT("전투 중");
		PhaseColor = FLinearColor(1.0f, 0.55f, 0.45f);
		break;
	case ET10GamePhase::AugmentSelect:
		PhaseName = TEXT("증강 선택");
		PhaseColor = FLinearColor(1.0f, 0.85f, 0.4f);
		break;
	case ET10GamePhase::Victory:
		PhaseName = TEXT("승리!");
		PhaseColor = FLinearColor(1.0f, 0.85f, 0.4f);
		break;
	case ET10GamePhase::Defeat:
		PhaseName = TEXT("패배");
		PhaseColor = FLinearColor(1.0f, 0.4f, 0.4f);
		break;
	default:
		break;
	}

	PhaseText->SetText(FText::FromString(PhaseName));
	PhaseText->SetColorAndOpacity(FSlateColor(PhaseColor));
	PhaseText->SetVisibility(PhaseName.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

// 반투명 상자 안에 "라운드 3 / 30"과 진행 상태
void UT10RoundWidget::BuildLayout()
{
	// HUD의 캔버스 안에 들어가므로 상자 자체를 루트로 사용 (위치는 HUD가 정함)
	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.5f));
	Panel->SetPadding(FMargin(18.0f, 8.0f));
	Panel->SetRenderTransformPivot(FVector2D(0.0f, 0.5f));
	WidgetTree->RootWidget = Panel;

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Content);

	RoundText = CreateText(26, FLinearColor::White);
	Content->AddChildToVerticalBox(RoundText);

	PhaseText = CreateText(15, FLinearColor(0.8f, 0.8f, 0.8f));
	Content->AddChildToVerticalBox(PhaseText);
}

UTextBlock* UT10RoundWidget::CreateText(int32 FontSize, const FLinearColor& Color)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetShadowOffset(FVector2D(1.0f, 1.0f));
	Text->SetShadowColorAndOpacity(FLinearColor::Black);

	FSlateFontInfo Font = Text->GetFont();
	Font.Size = FontSize;
	Font.TypefaceFontName = TEXT("Bold");
	Text->SetFont(T10UIFont::Apply(Font));
	return Text;
}
