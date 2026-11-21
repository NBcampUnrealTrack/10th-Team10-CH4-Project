#include "Feedback/T10TowerLogWidget.h"
#include "UI/T10UIFont.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UT10TowerLogWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// WBP로 디자인한 경우에는 그 레이아웃을 그대로 사용
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTempLayout();
	}
}

void UT10TowerLogWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
	{
		FLogEntry& Entry = Entries[Index];
		Entry.Age += InDeltaTime;

		if (Entry.Age >= EntryLifeTime)
		{
			Entry.Border->RemoveFromParent();
			Entries.RemoveAt(Index);
			continue;
		}

		// 처음엔 살짝 커졌다가 원래 크기로, 끝날 때는 옅어짐
		const float PopAlpha = FMath::Clamp(Entry.Age / PopTime, 0.0f, 1.0f);
		Entry.Border->SetRenderScale(FVector2D(FMath::Lerp(1.15f, 1.0f, PopAlpha)));
		Entry.Border->SetRenderOpacity(FMath::Clamp((EntryLifeTime - Entry.Age) / FadeOutTime, 0.0f, 1.0f));
	}
}

void UT10TowerLogWidget::AddLog(const FText& Message, FLinearColor Color)
{
	OnLogAdded(Message, Color);

	// WBP로 디자인한 경우 LogBox가 없으므로 OnLogAdded만 호출됨
	if (!LogBox)
	{
		return;
	}

	if (Entries.Num() >= MaxEntries)
	{
		Entries[0].Border->RemoveFromParent();
		Entries.RemoveAt(0);
	}

	UBorder* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Border->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f));
	Border->SetPadding(FMargin(16.0f, 4.0f));
	Border->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetText(Message);
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetShadowOffset(FVector2D(1.0f, 1.0f));
	Text->SetShadowColorAndOpacity(FLinearColor::Black);

	FSlateFontInfo Font = Text->GetFont();
	Font.Size = 18;
	Font.TypefaceFontName = TEXT("Bold");
	Text->SetFont(T10UIFont::Apply(Font));
	Border->SetContent(Text);

	UVerticalBoxSlot* EntrySlot = LogBox->AddChildToVerticalBox(Border);
	EntrySlot->SetHorizontalAlignment(HAlign_Center);
	EntrySlot->SetPadding(FMargin(0.0f, 2.0f));

	FLogEntry& Entry = Entries.AddDefaulted_GetRef();
	Entry.Border = Border;
}

// 임시 레이아웃: 화면 위쪽 가운데에 로그를 쌓음
void UT10TowerLogWidget::BuildTempLayout()
{
	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	WidgetTree->RootWidget = Root;

	// 상단 HUD와 겹치지 않도록 띄움
	USpacer* TopSpace = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	TopSpace->SetSize(FVector2D(1.0f, 150.0f));
	Root->AddChildToVerticalBox(TopSpace);

	LogBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Root->AddChildToVerticalBox(LogBox)->SetHorizontalAlignment(HAlign_Center);
}
