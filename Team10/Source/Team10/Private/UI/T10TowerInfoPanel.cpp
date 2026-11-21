#include "UI/T10HUDWidget.h"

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
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"
#include "../../TowerBase.h"
#include "../../TowerSummoner.h"

#define LOCTEXT_NAMESPACE "T10TowerInfo"

namespace
{
	const FVector2D PanelSize(384, 222);
	constexpr float PanelScale = 1.5f;
	const FLinearColor Navy(FColor::FromHex(TEXT("102B53")));
	const FLinearColor GoldBorder(FColor::FromHex(TEXT("CE9B36")));
	const FLinearColor Paper(FColor::FromHex(TEXT("FFF5E2")));
	const FLinearColor StatBackground(FColor::FromHex(TEXT("F2E1C1")));
	const FLinearColor Ink(FColor::FromHex(TEXT("271C14")));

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

	TSharedRef<SWidget> MakeTowerStat(const FText& Label, TAttribute<FText> Value)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(StatBackground)
			.Padding(FMargin(9, 6))
			.VAlign(VAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1)
				[
					SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12)).ColorAndOpacity(Ink)
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(STextBlock).Text(MoveTemp(Value)).Font(FCoreStyle::GetDefaultFontStyle("Bold", 13)).ColorAndOpacity(Navy)
				]
			];
	}

	TSharedRef<SWidget> MakeTowerAction(UTexture2D* Texture, const FText& Label, const FText& Tooltip,
		TAttribute<bool> Enabled, FOnClicked Clicked)
	{
		TSharedRef<FSlateBrush> Brush = MakeShared<FSlateBrush>();
		Brush->SetResourceObject(Texture);
		TSharedRef<SWidget> Content = Texture
			? StaticCastSharedRef<SWidget>(SNew(SImage).Image_Lambda([Brush]() { return &Brush.Get(); }))
			: StaticCastSharedRef<SWidget>(SNew(STextBlock).Text(Label).Font(FCoreStyle::GetDefaultFontStyle("Bold", 14)));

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

	FText FormatTowerNumber(float Value)
	{
		FNumberFormattingOptions Format;
		Format.MaximumFractionalDigits = 2;
		return FText::AsNumber(Value, &Format);
	}
}

UT10HUDWidget::UT10HUDWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Sell(
		TEXT("/Game/Team10/UI/TowerPanel/T_TowerSell.T_TowerSell"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Resummon(
		TEXT("/Game/Team10/UI/TowerPanel/T_TowerResummon.T_TowerResummon"));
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
		FText::Format(LOCTEXT("SellHint", "판매 시 {0} 마나 반환"), ATowerSummoner::SellManaRefund),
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

	const auto* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	UTexture2D* Portrait = FindTowerPortrait(Tower);
	UPaperSpriteComponent* Sprite = Tower.GetTowerSprite();
	const TSharedRef<SWidget> PanelContent = SNew(SVerticalBox)
		+ SVerticalBox::Slot().FillHeight(1)
		[
			SNew(SBorder).BorderImage(White).BorderBackgroundColor(GoldBorder).Padding(2)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBorder).BorderImage(White).BorderBackgroundColor(Navy).HAlign(HAlign_Center).Padding(6)
					[
						SNew(STextBlock).Text(LOCTEXT("Title", "타워 정보")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
							.ColorAndOpacity(Paper)
					]
				]
				+ SVerticalBox::Slot().FillHeight(1)
				[
					SNew(SBorder).BorderImage(White).BorderBackgroundColor(Paper).Padding(FMargin(11, 7))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(0.48f).Padding(0, 0, 8, 0)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().FillHeight(1)
							[
								MakeTowerPortrait(Portrait, Sprite ? Sprite->GetSprite() : nullptr)
							]
							+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4, 0, 0)
							[
								SNew(STextBlock).Text(Tower.GetTowerDisplayName())
									.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13)).ColorAndOpacity(Ink)
							]
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SBox).WidthOverride(1)
							[
								SNew(SBorder).BorderImage(White).BorderBackgroundColor(GoldBorder).Padding(0)
							]
						]
						+ SHorizontalBox::Slot().FillWidth(0.52f).Padding(9, 0, 0, 0).VAlign(VAlign_Center)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 7)
							[
								MakeTowerStat(LOCTEXT("Damage", "공격력"), TAttribute<FText>::CreateLambda([Target]()
								{
									return Target.IsValid() ? FormatTowerNumber(Target->GetEffectiveAttackDamage()) : FText::GetEmpty();
								}))
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								MakeTowerStat(LOCTEXT("AttackSpeed", "공격속도"), TAttribute<FText>::CreateLambda([Target]()
								{
									return Target.IsValid() ? FText::Format(LOCTEXT("AttacksPerSecond", "초당 {0}회"),
										FormatTowerNumber(1.0f / Target->GetEffectiveAttackInterval())) : FText::GetEmpty();
								}))
							]
						]
					]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
		[
			SNew(SBox).HeightOverride(42)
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
	TowerInfoHost->SetVisibility(ESlateVisibility::Visible);
}

void UT10HUDWidget::HideTowerInfo()
{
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
