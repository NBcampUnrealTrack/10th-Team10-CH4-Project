#include "UI/T10HUDWidget.h"
#include "UI/T10UIFont.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/NativeWidgetHost.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameState/T10GameStateBase.h"
#include "PaperSprite.h"
#include "PaperSpriteComponent.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Brushes/SlateColorBrush.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Text/STextBlock.h"
#include "../../TowerBase.h"
#include "../../TowerSummoner.h"

#define LOCTEXT_NAMESPACE "T10TowerInfo"

namespace
{
	constexpr float ActionHeight = 40;
	constexpr float ActionGap = 6;
	const FVector2D PanelSize(384, 198 + ActionHeight + ActionGap);
	constexpr float PanelScale = 1.36f;
	const FLinearColor Cream(FColor::FromHex(TEXT("FFF0D1")));

	enum class ETowerStatIcon : uint8 { Damage, Speed, Range };

	class STowerStatIcon final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(STowerStatIcon) : _Kind(ETowerStatIcon::Damage) {}
			SLATE_ARGUMENT(ETowerStatIcon, Kind)
		SLATE_END_ARGS()
		void Construct(const FArguments& Args) { Kind = Args._Kind; }
		FVector2D ComputeDesiredSize(float) const override { return FVector2D(22, 22); }

		int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const FLinearColor IconGold(FColor::FromHex(TEXT("EDC47B")));
			const auto Line = [&](TArray<FVector2f> Points, float Width)
			{
				FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points),
					ESlateDrawEffect::None, IconGold, true, Width);
			};
			switch (Kind)
			{
			case ETowerStatIcon::Damage:
				Line({{7,13},{14,5},{20,2},{17,8},{9,15},{7,13}}, 2.0f);
				Line({{4,10},{12,18}}, 2.0f);
				Line({{7,15},{3,19}}, 2.5f);
				break;
			case ETowerStatIcon::Speed:
				Line({{3,6},{19,6},{15,10},{6,10}}, 2.1f);
				Line({{3,13},{15,13},{11,17},{4,17}}, 2.1f);
				break;
			case ETowerStatIcon::Range:
				{
					TArray<FVector2f> Ring;
					for (int32 Step = 0; Step <= 24; ++Step)
					{
						const float Angle = Step * (2.0f * PI / 24.0f);
						Ring.Add(FVector2f(11, 11) + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * 6.5f);
					}
					Line(MoveTemp(Ring), 1.8f);
					Line({{11,1},{11,7}}, 1.8f);
					Line({{11,15},{11,21}}, 1.8f);
					Line({{1,11},{7,11}}, 1.8f);
					Line({{15,11},{21,11}}, 1.8f);
					break;
				}
			}
			return Layer;
		}

	private:
		ETowerStatIcon Kind = ETowerStatIcon::Damage;
	};

	TSharedRef<SImage> MakePanelArtwork(UTexture2D* Texture, const FVector2D& MinUV, const FVector2D& MaxUV)
	{
		const TSharedRef<FSlateBrush> Brush = MakeShared<FSlateBrush>();
		Brush->SetResourceObject(Texture);
		Brush->SetUVRegion(FBox2d(MinUV, MaxUV));
		return SNew(SImage).Image_Lambda([Brush]() { return &Brush.Get(); });
	}

	TSharedRef<SWidget> MakeTowerPortrait(UTexture2D* Texture, UPaperSprite* Sprite)
	{
		TSharedRef<FSlateBrush> Brush = MakeShared<FSlateBrush>();
		if (Texture)
		{
			Brush->SetResourceObject(Texture);
			Brush->SetImageSize(FVector2D(Texture->GetSizeX(), Texture->GetSizeY()));
		}
		else if (Sprite)
		{
			const FSlateAtlasData Atlas = Sprite->GetSlateAtlasData();
			Brush->SetResourceObject(Atlas.AtlasTexture);
			Brush->SetUVRegion(FBox2d(Atlas.StartUV, Atlas.StartUV + Atlas.SizeUV));
			Brush->SetImageSize(Atlas.GetSourceDimensions());
		}
		return SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFit)
			[
				SNew(SImage).Image_Lambda([Brush]() { return &Brush.Get(); })
			];
	}

	TSharedRef<SWidget> MakeTowerValue(TAttribute<FText> Value, EHorizontalAlignment Alignment, const FLinearColor& Color = Cream)
	{
		return SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFit)
			.StretchDirection(EStretchDirection::DownOnly)
			.HAlign(Alignment)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(MoveTemp(Value))
					.Font(T10UIFont::Make(13)).ColorAndOpacity(Color)
			];
	}

	TSharedRef<SWidget> MakeTowerAction(UTexture2D* Texture, const FText& Label, const FText& Tooltip,
		TAttribute<bool> Enabled, FOnClicked Clicked)
	{
		TSharedRef<SWidget> Content = Texture
			? StaticCastSharedRef<SWidget>(MakePanelArtwork(Texture, FVector2D(0.067, 0.226), FVector2D(0.933, 0.781)))
			: StaticCastSharedRef<SWidget>(SNew(STextBlock).Text(Label).Font(T10UIFont::Make(14)));

		return SNew(SButton)
			.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
			.IsFocusable(false)
			.IsEnabled(MoveTemp(Enabled))
			.OnClicked(MoveTemp(Clicked))
			.ToolTipText(Tooltip)
			.ContentPadding(0)
			[
				MoveTemp(Content)
			];
	}

	FText FormatTowerNumber(float Value, int32 MinFractionalDigits = 0)
	{
		FNumberFormattingOptions Format;
		Format.MinimumFractionalDigits = MinFractionalDigits;
		Format.MaximumFractionalDigits = 2;
		return FText::AsNumber(Value, &Format);
	}
}

UT10HUDWidget::UT10HUDWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Victory(
		TEXT("/Game/Team10/UI/CodexMenu/T_CodexMageVictory.T_CodexMageVictory"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Defeat(
		TEXT("/Game/Team10/UI/CodexMenu/T_CodexMageDefeat.T_CodexMageDefeat"));
	ResultVictoryArt = Victory.Object;
	ResultDefeatArt = Defeat.Object;
	static ConstructorHelpers::FObjectFinder<UTexture2D> Help(
		TEXT("/Game/Team10/UI/HUD/T_CrayonHUDHelp.T_CrayonHUDHelp"));
	HelpIllustration = Help.Object;

	static ConstructorHelpers::FObjectFinder<UTexture2D> Sell(
		TEXT("/Game/Team10/UI/TowerPanel/T_DarkTowerSell.T_DarkTowerSell"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Resummon(
		TEXT("/Game/Team10/UI/TowerPanel/T_DarkTowerResummon.T_DarkTowerResummon"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Panel(
		TEXT("/Game/Team10/UI/TowerPanel/T_DarkTowerPanel.T_DarkTowerPanel"));
	TowerPanelTexture = Panel.Object;
	TowerSellTexture = Sell.Object;
	TowerResummonTexture = Resummon.Object;
	static ConstructorHelpers::FObjectFinder<UTexture2D> AugmentCard(
		TEXT("/Game/Team10/UI/HUD/T_AugmentCardBack.T_AugmentCardBack"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Sunrise(
		TEXT("/Game/Team10/UI/HUD/T_WeatherSunrise.T_WeatherSunrise"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Sun(
		TEXT("/Game/Team10/UI/HUD/T_WeatherSun.T_WeatherSun"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Moon(
		TEXT("/Game/Team10/UI/HUD/T_WeatherMoon.T_WeatherMoon"));
	AugmentCardTexture = AugmentCard.Object;
	WeatherTextures.Add(ET10TimeOfDay::Morning, Sunrise.Object);
	WeatherTextures.Add(ET10TimeOfDay::Afternoon, Sun.Object);
	WeatherTextures.Add(ET10TimeOfDay::Dawn, Moon.Object);

	static constexpr const TCHAR* TowerNames[] = {
		TEXT("NormalAcherTower"), TEXT("NormalCastle"), TEXT("NormalMagicianTower"),
		TEXT("RareArcherTower"), TEXT("RareCastle"), TEXT("RareMagicianTower"),
		TEXT("EpicArcherTower"), TEXT("EpicCastle"), TEXT("EpicMagicianTower"),
		TEXT("ElecTower"), TEXT("FireTower"), TEXT("IceTower"), TEXT("WindTower")
	};
	for (const TCHAR* Name : TowerNames)
	{
		const FString TextureName = FString::Printf(TEXT("T_Portrait_%s"), Name);
		const FString Path = FString::Printf(TEXT("/Game/Team10/UI/TowerPanel/Portraits/%s.%s"), *TextureName, *TextureName);
		ConstructorHelpers::FObjectFinder<UTexture2D> Portrait(*Path);
		if (Portrait.Succeeded())
		{
			TowerPortraits.Add(FName(*FString::Printf(TEXT("SM_%s"), Name)), Portrait.Object);
		}
	}
}

UTexture2D* UT10HUDWidget::FindTowerPortrait(const ATowerBase& Tower) const
{
	const UStaticMeshComponent* MeshComponent = Cast<UStaticMeshComponent>(Tower.GetTowerVisual());
	const UStaticMesh* Mesh = MeshComponent ? MeshComponent->GetStaticMesh() : nullptr;
	return Mesh ? TowerPortraits.FindRef(Mesh->GetFName()).Get() : nullptr;
}

void UT10HUDWidget::ShowTowerInfo(ATowerBase& Tower)
{
	UCanvasPanel* Canvas = Cast<UCanvasPanel>(GetRootWidget());
	if (!Canvas || !WidgetTree)
	{
		return;
	}
	if (!TowerInfoHost)
	{
		TowerInfoHost = WidgetTree->ConstructWidget<UNativeWidgetHost>();
		UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(TowerInfoHost);
		PanelSlot->SetAnchors(FAnchors(1, 1));
		PanelSlot->SetAlignment(FVector2D(1, 1));
		PanelSlot->SetPosition(FVector2D(-23, -222));
		PanelSlot->SetSize(PanelSize * PanelScale);
		PanelSlot->SetZOrder(100);
	}

	TWeakObjectPtr<ATowerSummoner> Summoner;
	for (TActorIterator<ATowerSummoner> It(GetWorld()); It; ++It)
	{
		if (It->CanResummonTower(Tower))
		{
			Summoner = *It;
			break;
		}
	}

	const TWeakObjectPtr<ATowerBase> Target(&Tower);
	const TWeakObjectPtr<UT10HUDWidget> HUD(this);
	const FText SellLabel = LOCTEXT("Sell", "판매");
	const FText ResummonLabel = LOCTEXT("Resummon", "재소환");
	const TSharedRef<SWidget> SellButton = MakeTowerAction(TowerSellTexture, SellLabel,
		FText::Format(LOCTEXT("SellHintWithCap", "판매 시 {0} 마나 반환 (현재 마나 {1} 이하에서 판매 가능)"),
			ATowerSummoner::SellManaRefund, AT10GameStateBase::MaxMana - ATowerSummoner::SellManaRefund),
		TAttribute<bool>::CreateLambda([Target]() { return Target.IsValid() && Target->CanSell(); }),
		FOnClicked::CreateLambda([HUD, Target]()
		{
			if (Target.IsValid() && Target->TrySell() && HUD.IsValid())
			{
				HUD->HideTowerInfo();
			}
			return FReply::Handled();
		}));
	const TSharedRef<SWidget> ResummonButton = MakeTowerAction(TowerResummonTexture, ResummonLabel,
		FText::Format(LOCTEXT("ResummonHint", "재소환 비용 {0} 마나"), ATowerSummoner::ResummonManaCost),
		TAttribute<bool>::CreateLambda([Summoner, Target]()
		{
			if (!Summoner.IsValid() || !Target.IsValid() || !Summoner->CanResummonTower(*Target.Get()))
			{
				return false;
			}
			const auto* GameState = Summoner->GetWorld()->GetGameState<AT10GameStateBase>();
			return GameState && GameState->GetMana() >= ATowerSummoner::ResummonManaCost;
		}),
		FOnClicked::CreateLambda([HUD, Summoner, Target]()
		{
			if (Summoner.IsValid() && Target.IsValid())
			{
				if (ATowerBase* Replacement = Summoner->TryResummonTower(*Target.Get()); IsValid(Replacement) && HUD.IsValid())
				{
					HUD->ShowTowerInfo(*Replacement);
				}
			}
			return FReply::Handled();
		}));

	const auto TowerStatRow = [](ETowerStatIcon Icon, const FText& Label, TAttribute<FText> Value)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 7, 0)
			[
				SNew(STowerStatIcon).Kind(Icon)
			]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(0, 0, 8, 0)
			[
				SNew(STextBlock).Text(Label).Font(T10UIFont::Make(14)).ColorAndOpacity(Cream)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(MoveTemp(Value)).Font(T10UIFont::Make(15)).ColorAndOpacity(Cream)
			];
	};
	static const FSlateColorBrush StatBackground(FLinearColor(FColor::FromHex(TEXT("171514"))));
	UTexture2D* Portrait = FindTowerPortrait(Tower);
	UPaperSpriteComponent* Sprite = Tower.GetTowerSprite();
	const TSharedRef<SWidget> PanelContent = SNew(SVerticalBox)
		+ SVerticalBox::Slot().FillHeight(1)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				MakePanelArtwork(TowerPanelTexture, FVector2D(0.040, 0.073), FVector2D(0.960, 0.927))
			]
			+ SOverlay::Slot()
			[
				SNew(SConstraintCanvas)
				+ SConstraintCanvas::Slot().Alignment(FVector2D::ZeroVector).Offset(FMargin(28, 61, 140, 96))
				[
					MakeTowerPortrait(Portrait, Sprite ? Sprite->GetSprite() : nullptr)
				]
				+ SConstraintCanvas::Slot().Alignment(FVector2D::ZeroVector).Offset(FMargin(31, 163, 134, 22))
				[
					MakeTowerValue(Tower.GetTowerDisplayName(), HAlign_Center, Tower.GetTowerGradeColor())
				]
				+ SConstraintCanvas::Slot().Alignment(FVector2D::ZeroVector).Offset(FMargin(31, 36, 134, 25))
				[
					MakeTowerValue(FText::FromString(FString::ChrN(Tower.GetTowerStar(), TEXT('★'))),
						HAlign_Center, Tower.GetTowerGradeColor())
				]
				+ SConstraintCanvas::Slot().Alignment(FVector2D::ZeroVector).Offset(FMargin(176, 38, 198, 152))
				[
					SNew(SBorder)
					.BorderImage(&StatBackground)
					.Padding(FMargin(12, 9, 12, 2))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().FillHeight(1)
						[
							TowerStatRow(ETowerStatIcon::Damage, LOCTEXT("Attack", "공격력"), TAttribute<FText>::CreateLambda([Target]()
							{
								return Target.IsValid() ? FormatTowerNumber(Target->GetEffectiveAttackDamage()) : FText::GetEmpty();
							}))
						]
						+ SVerticalBox::Slot().FillHeight(1)
						[
							TowerStatRow(ETowerStatIcon::Speed, LOCTEXT("Speed", "공격속도"), TAttribute<FText>::CreateLambda([Target]()
							{
								return Target.IsValid() ? FText::Format(LOCTEXT("AttacksPerSecondCompact", "{0}/s"),
									FormatTowerNumber(1.0f / Target->GetEffectiveAttackInterval(), 1)) : FText::GetEmpty();
							}))
						]
						+ SVerticalBox::Slot().FillHeight(1)
						[
							TowerStatRow(ETowerStatIcon::Range, LOCTEXT("Range", "사거리"), TAttribute<FText>::CreateLambda([Target]()
							{
								return Target.IsValid() ? FormatTowerNumber(Target->GetEffectiveAttackRadius()) : FText::GetEmpty();
							}))
						]
					]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, ActionGap, 0, 0)
		[
			SNew(SBox).HeightOverride(ActionHeight)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 3, 0)[SellButton]
				+ SHorizontalBox::Slot().FillWidth(1).Padding(3, 0, 0, 0)[ResummonButton]
			]
		];

	TowerInfoHost->SetContent(
		SNew(SScaleBox)
		.Stretch(EStretch::ScaleToFit)
		[
			SNew(SBox).WidthOverride(PanelSize.X).HeightOverride(PanelSize.Y)
			[
				PanelContent
			]
		]);
	RangePreviewTower = &Tower;
	InvalidateLayoutAndVolatility();
	TowerInfoHost->SetVisibility(ESlateVisibility::Visible);
}

void UT10HUDWidget::HideTowerInfo()
{
	if (RangePreviewTower.IsValid())
	{
		InvalidateLayoutAndVolatility();
	}
	RangePreviewTower.Reset();
	if (TowerInfoHost)
	{
		TowerInfoHost->SetVisibility(ESlateVisibility::Collapsed);
		TowerInfoHost->SetContent(SNullWidget::NullWidget);
	}
}

bool UT10HUDWidget::IsPointerOverTowerInfo(const FVector2D& ScreenPosition) const
{
	return TowerInfoHost && TowerInfoHost->IsVisible() &&
		TowerInfoHost->GetCachedGeometry().IsUnderLocation(ScreenPosition);
}

bool UT10HUDWidget::IsPointerOverHUDControl(const FVector2D& ScreenPosition) const
{
	if ((SettingsButton && SettingsButton->IsVisible() && SettingsButton->GetCachedGeometry().IsUnderLocation(ScreenPosition)) ||
		(SettingsPanel && SettingsPanel->IsVisible() && SettingsPanel->GetCachedGeometry().IsUnderLocation(ScreenPosition)))
	{
		return true;
	}

	if ((StatusRail && StatusRail->IsVisible() && StatusRail->GetCachedGeometry().IsUnderLocation(ScreenPosition)) ||
		(AugmentPopup && AugmentPopup->IsVisible() && AugmentPopup->GetCachedGeometry().IsUnderLocation(ScreenPosition)))
	{
		return true;
	}

	for (const FName ControlName : {FName(TEXT("Build_1")), FName(TEXT("Build_Button")), FName(TEXT("Pause")),
		FName(TEXT("Retry")), FName(TEXT("DoubleSpeed")), FName(TEXT("Wave")),
		FName(TEXT("Gold")), FName(TEXT("HP_Bar")), FName(TEXT("Mana"))})
	{
		const UWidget* Control = GetWidgetFromName(ControlName);
		if (Control && Control->IsVisible() && Control->GetCachedGeometry().IsUnderLocation(ScreenPosition))
		{
			return true;
		}
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
