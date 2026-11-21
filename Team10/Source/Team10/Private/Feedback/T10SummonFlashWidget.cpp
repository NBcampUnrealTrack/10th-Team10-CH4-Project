#include "Feedback/T10SummonFlashWidget.h"
#include "UI/T10UIFont.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"

namespace
{
	float FlashEaseOut(float Alpha)
	{
		return 1.0f - FMath::Square(1.0f - Alpha);
	}
}

void UT10SummonFlashWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	WidgetTree->RootWidget = Root;

	Backdrop = CreateCircle(false);
	SetCircleColor(Backdrop, false, FLinearColor::Black);
	Glow = CreateCircle(false);
	Core = CreateCircle(false);
	for (int32 Index = 0; Index < MaxRings; ++Index)
	{
		Rings.Add(CreateCircle(true));
	}

	StarText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	StarText->SetShadowOffset(FVector2D(1.0f, 1.0f));
	StarText->SetShadowColorAndOpacity(FLinearColor::Black);
	StarText->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	FSlateFontInfo Font = StarText->GetFont();
	Font.Size = 34;
	Font.OutlineSettings.OutlineSize = 2;
	Font.OutlineSettings.OutlineColor = FLinearColor::Black;
	Font.TypefaceFontName = TEXT("Bold");
	StarText->SetFont(T10UIFont::Apply(Font));

	// 원들은 위젯 전체를 채워야 가운데에 제 크기로 그려짐 (기본값은 왼쪽 위 정렬)
	TArray<UImage*> Circles = { Backdrop, Glow, Core };
	Circles.Append(Rings);
	for (UImage* Circle : Circles)
	{
		UOverlaySlot* CircleSlot = Root->AddChildToOverlay(Circle);
		CircleSlot->SetHorizontalAlignment(HAlign_Fill);
		CircleSlot->SetVerticalAlignment(VAlign_Fill);
	}
	UOverlaySlot* TextSlot = Root->AddChildToOverlay(StarText);
	TextSlot->SetHorizontalAlignment(HAlign_Center);
	TextSlot->SetVerticalAlignment(VAlign_Center);

	SetVisibility(ESlateVisibility::HitTestInvisible);
}

UImage* UT10SummonFlashWidget::CreateCircle(bool bOutline)
{
	UImage* Circle = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	SetCircleColor(Circle, bOutline, FLinearColor::White);
	Circle->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	Circle->SetRenderOpacity(0.0f);
	return Circle;
}

// 둥근 상자를 반지름 최대로 그려 원으로 만듦
// 테두리 색은 이미지 색이 곱해지지 않으므로 브러시에 직접 넣음
void UT10SummonFlashWidget::SetCircleColor(UImage* Circle, bool bOutline, const FLinearColor& InColor)
{
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	Brush.TintColor = FSlateColor(bOutline ? FLinearColor::Transparent : InColor);
	Brush.OutlineSettings.Color = FSlateColor(bOutline ? InColor : FLinearColor::Transparent);
	Brush.OutlineSettings.Width = bOutline ? 8.0f : 0.0f;
	Circle->SetBrush(Brush);
}

void UT10SummonFlashWidget::Setup(int32 InStar, const FLinearColor& InColor)
{
	Star = FMath::Clamp(InStar, 1, 4);
	Color = InColor;
	Duration = 0.8f + 0.25f * Star;
	Elapsed = 0.0f;

	// ★1 흰색은 HUD와 구분이 안 되므로 은빛으로 살짝 물들임
	FLinearColor VividColor = Star <= 1 ? FLinearColor(0.85f, 0.9f, 1.0f) : Color;
	SetCircleColor(Glow, false, VividColor);
	SetCircleColor(Core, false, VividColor);
	for (UImage* Ring : Rings)
	{
		SetCircleColor(Ring, true, VividColor);
	}

	StarText->SetText(FText::FromString(FString::ChrN(Star, TEXT('★'))));
	StarText->SetColorAndOpacity(FSlateColor(Color));
}

void UT10SummonFlashWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	Elapsed += InDeltaTime;
	const float Alpha = FMath::Clamp(Elapsed / Duration, 0.0f, 1.0f);
	const float Remain = 1.0f - Alpha;

	// 어두운 바탕: 색이 잘 보이도록 살짝 깔림
	Backdrop->SetRenderScale(FVector2D(FMath::Lerp(0.4f, 0.75f + 0.08f * Star, FlashEaseOut(Alpha))));
	Backdrop->SetRenderOpacity(0.45f * Remain);

	// 가운데 빛: 확 커졌다가 사라짐
	Glow->SetRenderScale(FVector2D(FMath::Lerp(0.3f, 0.7f + 0.08f * Star, FlashEaseOut(Alpha))));
	Glow->SetRenderOpacity(0.7f * Remain);

	// 진한 중심: 처음에 꽉 찼다가 작아지며 사라짐
	Core->SetRenderScale(FVector2D(FMath::Lerp(0.55f, 0.15f, Alpha)));
	Core->SetRenderOpacity(FMath::Clamp(Remain * 1.5f, 0.0f, 1.0f));

	// 고리: ★1~2는 1개, ★3은 2개, ★4는 3개가 차례로 퍼짐
	const int32 RingCount = FMath::Clamp(Star - 1, 1, MaxRings);
	for (int32 Index = 0; Index < Rings.Num(); ++Index)
	{
		const float RingAlpha = FMath::Clamp((Elapsed - Index * RingDelay) / (Duration * 0.8f), 0.0f, 1.0f);
		const bool bActive = Index < RingCount && Elapsed >= Index * RingDelay;
		Rings[Index]->SetRenderScale(FVector2D(FMath::Lerp(0.3f, 0.85f + 0.1f * Star, FlashEaseOut(RingAlpha))));
		Rings[Index]->SetRenderOpacity(bActive ? 1.0f - RingAlpha : 0.0f);
	}

	// 별: 튀어나왔다가 위로 살짝 떠오르며 사라짐
	const float PopAlpha = FMath::Clamp(Elapsed / 0.15f, 0.0f, 1.0f);
	StarText->SetRenderScale(FVector2D(FMath::Lerp(1.6f, 1.0f, PopAlpha)));
	StarText->SetRenderTranslation(FVector2D(0.0f, -30.0f * FlashEaseOut(Alpha)));
	StarText->SetRenderOpacity(FMath::Clamp(Remain * 2.0f, 0.0f, 1.0f));

	if (Alpha >= 1.0f)
	{
		RemoveFromParent();
	}
}
