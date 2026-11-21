#include "UI/T10HUDWidget.h"
#include "Feedback/T10RoundWidget.h"
#include "GameState/T10GameStateBase.h"
#include "Components/Button.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Animation/WidgetAnimation.h"
#include "Blueprint/UserWidget.h"
#include "GameMode/T10GameModeBase.h"
#include "GameMode/T10GamePhase.h"
#include "DataTable/T10TimeOfDayData.h"
#include "Blueprint/SlateBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableText.h"
#include "Components/ProgressBar.h"
#include "Components/Image.h"
#include "Components/NativeWidgetHost.h"
#include "Components/ScaleBox.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/PlayerController.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "PaperSprite.h"
#include "PaperSpriteComponent.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "../../TowerBase.h"
#include "../../TowerSummoner.h"

namespace
{
	constexpr int32 SummonManaCost = 100;
	constexpr double DragThreshold = 5.0;
	constexpr double MinimumTowerSpacing = 75.0;
	constexpr double TargetPointSnapRadius = 150.0;
	const FVector2D ResummonButtonSize(124.0, 36.0);
	constexpr int32 ResummonFontSize = 18;
}

void UT10HUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Visible);


	UWorld* World = GetWorld();
	UButton* SummonButton = Cast<UButton>(GetWidgetFromName(TEXT("Build_Button")));
	TowerSlot = Cast<UButton>(GetWidgetFromName(TEXT("Build_1")));
	if (!World || !SummonButton || !TowerSlot)
	{
		return;
	}

	AT10GameStateBase* T10GameStateBase = GetWorld()->GetGameState<AT10GameStateBase>();

	if (!T10GameStateBase)
	{
		return;
	}

	if (!TowerIcon)
	{
		TowerIcon = Cast<UImage>(TowerSlot->GetContent());
		if (!TowerIcon)
		{
			UScaleBox* IconScaleBox = WidgetTree->ConstructWidget<UScaleBox>();
			IconScaleBox->SetStretch(EStretch::ScaleToFit);
			IconScaleBox->SetVisibility(ESlateVisibility::HitTestInvisible);
			TowerIcon = WidgetTree->ConstructWidget<UImage>();
			IconScaleBox->SetContent(TowerIcon);
			TowerSlot->SetContent(IconScaleBox);
		}
		TowerIcon->SetVisibility(ESlateVisibility::Collapsed);
	}

	// WBP_HUD has a legacy handler on this button that charges mana and summons independently.
	SummonButton->OnClicked.RemoveAll(this);
	SummonButton->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::HandleSummonClicked);

	for (TActorIterator<ATowerSummoner> It(World); It; ++It)
	{
		if (ATowerBase* Tower = It->GetPendingTower())
		{
			ShowPendingTower(*Tower);
			break;
		}
	}

	T10GameStateBase->OnPhaseChanged.AddDynamic(this, &UT10HUDWidget::OnPhaseChanged);
	T10GameStateBase->OnWaveChanged.AddDynamic(this, &UT10HUDWidget::OnWaveChanged);
	T10GameStateBase->OnBaseHPChanged.AddDynamic(this, &UT10HUDWidget::OnBaseHPChanged);
	T10GameStateBase->OnManaChanged.AddDynamic(this, &UT10HUDWidget::OnManaChanged);
	T10GameStateBase->OnRemainingEnemyChanged.AddDynamic(this, &UT10HUDWidget::OnRemainingEnemyChanged);
	T10GameStateBase->OnGameSpeedChanged.AddDynamic(this, &UT10HUDWidget::OnGameSpeedChanged);
	T10GameStateBase->OnPausedChanged.AddDynamic(this, &UT10HUDWidget::OnPausedChanged);
	T10GameStateBase->OnTimeOfDayChanged.AddDynamic(this, &UT10HUDWidget::OnTimeOfDayChanged);

	OnBaseHPChanged(T10GameStateBase->GetBaseHP(), T10GameStateBase->GetMaxBaseHP());

	OnManaChanged(T10GameStateBase->GetMana());

	OnRemainingEnemyChanged(T10GameStateBase->GetRemainingEnemyCount());

	OnTimeOfDayChanged(T10GameStateBase->GetTimeOfDay());

	AddRoundPanel(*T10GameStateBase);
}

void UT10HUDWidget::AddRoundPanel(AT10GameStateBase& GameState)
{
	UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(GetRootWidget());
	if (RoundPanel || !RootCanvas)
	{
		return;
	}

	RoundPanel = CreateWidget<UT10RoundWidget>(this, UT10RoundWidget::StaticClass());
	if (!RoundPanel)
	{
		return;
	}

	UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(RoundPanel);
	PanelSlot->SetAutoSize(true);
	PanelSlot->SetPosition(FVector2D(24.0, 24.0));
	RoundPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
	RoundPanel->Bind(&GameState);
}

void UT10HUDWidget::OnPhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase)
{
	CancelPlacementDrag();
	ReleasePlacementMouseCapture();
	HideResummonButton();
}

void UT10HUDWidget::OnWaveChanged(int32 CurrentWave, int32 MaxValue)
{
}

void UT10HUDWidget::OnBaseHPChanged(int32 CurrentHP, int32 MaxHP)
{
	if (!HP_Bar)
	{
		return;
	}

	const float HPPercent = MaxHP > 0 ? static_cast<float>(CurrentHP) / static_cast<float>(MaxHP) : 0.0f;

	HP_Bar->SetPercent(HPPercent);
}

void UT10HUDWidget::OnManaChanged(int32 CurrentMana)
{
	if (!Mana)
	{
		return;
	}

	Mana->SetText(FText::AsNumber(CurrentMana));
}

void UT10HUDWidget::OnRemainingEnemyChanged(int32 RemainingEnemyCount)
{
	if (!Wave)
	{
		return;
	}

	Wave->SetText(FText::AsNumber(RemainingEnemyCount));
}

void UT10HUDWidget::OnGameSpeedChanged(float NewSpeed)
{
}

void UT10HUDWidget::OnPausedChanged(bool bNetPaused)
{
	if (bNetPaused)
	{
		CancelPlacementDrag();
		ReleasePlacementMouseCapture();
		HideResummonButton();
	}
}

void UT10HUDWidget::OnTimeOfDayChanged(ET10TimeOfDay NewTimeOfDay)
{
	AT10GameStateBase* GS = GetWorld()->GetGameState<AT10GameStateBase>();

	if (!GS || !Time)
	{
		return;
	}

	const FT10TimeOfDayData TimeData = GS->GetTimeOfDayData();
	Time->SetText(TimeData.DisplayName);
}

void UT10HUDWidget::HandleSummonClicked()
{
	UWorld* World = GetWorld();
	AT10GameStateBase* GameState = World ? World->GetGameState<AT10GameStateBase>() : nullptr;
	if (!TowerIcon || PendingTower.IsValid() || !GameState || World->IsPaused() ||
		!GameState->CanSummon() || GameState->GetMana() < SummonManaCost)
	{
		return;
	}

	for (TActorIterator<ATowerSummoner> It(World); It; ++It)
	{
		if (!It->CanSummon())
		{
			continue;
		}

		ATowerBase* Tower = It->SummonTower(FTransform(It->GetActorLocation()));
		if (!IsValid(Tower))
		{
			return;
		}

		if (!ShowPendingTower(*Tower) || !GameState->TrySpendMana(SummonManaCost))
		{
			PendingTower.Reset();
			TowerIcon->SetVisibility(ESlateVisibility::Collapsed);
			Tower->Destroy();
		}
		return;
	}
}

bool UT10HUDWidget::ShowPendingTower(ATowerBase& Tower)
{
	UPaperSpriteComponent* SpriteComponent = Tower.FindComponentByClass<UPaperSpriteComponent>();
	UPaperSprite* Sprite = SpriteComponent ? SpriteComponent->GetSprite() : nullptr;
	if (!Sprite)
	{
		return false;
	}

	TowerIcon->SetBrushFromAtlasInterface(TScriptInterface<ISlateTextureAtlasInterface>(Sprite), true);
	TowerIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
	Tower.SetActorHiddenInGame(true);
	PendingTower = &Tower;
	return true;
}

void UT10HUDWidget::ShowResummonButton(ATowerBase& Tower, const FVector2D& ScreenPosition)
{
	UCanvasPanel* Canvas = Cast<UCanvasPanel>(GetRootWidget());
	if (!Canvas)
	{
		return;
	}

	for (TActorIterator<ATowerSummoner> It(GetWorld()); It; ++It)
	{
		if (!It->CanResummonTower(Tower))
		{
			continue;
		}

		const TWeakObjectPtr<ATowerSummoner> Summoner(*It);
		const TWeakObjectPtr<ATowerBase> Target(&Tower);
		const UButton* SummonButton = Cast<UButton>(GetWidgetFromName(TEXT("Build_Button")));
		const UEditableText* SummonLabel = SummonButton ? Cast<UEditableText>(SummonButton->GetContent()) : nullptr;
		const FButtonStyle& ButtonStyle = SummonButton ? SummonButton->GetStyle() : FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
		FSlateFontInfo Font = SummonLabel ? SummonLabel->GetFont() : FCoreStyle::GetDefaultFontStyle("Regular", ResummonFontSize);
		Font.Size = ResummonFontSize;
		Font.OutlineSettings.OutlineSize = FMath::Min(Font.OutlineSettings.OutlineSize, 1);
		const FSlateColor TextColor = SummonLabel ? SummonLabel->WidgetStyle.ColorAndOpacity : FSlateColor::UseForeground();

		const TSharedRef<SButton> ResummonButton = SNew(SButton)
			.ButtonStyle(&ButtonStyle)
			.ButtonColorAndOpacity(SummonButton ? SummonButton->GetBackgroundColor() : FLinearColor::White)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.ContentPadding(FMargin(8.0f, 3.0f))
			.IsFocusable(false)
			.IsEnabled_Lambda([Summoner, Target]()
			{
				if (!Summoner.IsValid() || !Target.IsValid() || !Summoner->CanResummonTower(*Target.Get()))
				{
					return false;
				}
				const AT10GameStateBase* GameState = Summoner->GetWorld()->GetGameState<AT10GameStateBase>();
				return GameState->GetMana() >= ATowerSummoner::ResummonManaCost;
			})
			.OnClicked_Lambda([HUD = TWeakObjectPtr<UT10HUDWidget>(this), Summoner, Target]()
			{
				if (UT10HUDWidget* Widget = HUD.Get())
				{
					Widget->HideResummonButton();
				}
				if (Summoner.IsValid() && Target.IsValid())
				{
					Summoner->TryResummonTower(*Target.Get());
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(FText::Format(NSLOCTEXT("TowerHUD", "Resummon", "재소환 ({0})"), ATowerSummoner::ResummonManaCost))
				.Font(Font)
				.ColorAndOpacity(TextColor)
			];
		if (SummonButton)
		{
			ResummonButton->SetColorAndOpacity(SummonButton->GetColorAndOpacity());
		}

		if (!ResummonButtonHost)
		{
			ResummonButtonHost = WidgetTree->ConstructWidget<UNativeWidgetHost>();
			UCanvasPanelSlot* ButtonSlot = Canvas->AddChildToCanvas(ResummonButtonHost);
			ButtonSlot->SetSize(ResummonButtonSize);
			ButtonSlot->SetZOrder(100);
		}

		const FGeometry& CanvasGeometry = Canvas->GetCachedGeometry();
		const FVector2D ClickPosition = CanvasGeometry.AbsoluteToLocal(ScreenPosition);
		const FVector2D MaxPosition = CanvasGeometry.GetLocalSize() - ResummonButtonSize;
		UCanvasPanelSlot* ButtonSlot = CastChecked<UCanvasPanelSlot>(ResummonButtonHost->Slot);
		ButtonSlot->SetPosition(FVector2D(
			FMath::Clamp(ClickPosition.X, 0.0, FMath::Max(0.0, MaxPosition.X)),
			FMath::Clamp(ClickPosition.Y, 0.0, FMath::Max(0.0, MaxPosition.Y))));
		ResummonButtonHost->SetContent(ResummonButton);
		ResummonButtonHost->SetVisibility(ESlateVisibility::Visible);
		return;
	}
}

void UT10HUDWidget::HideResummonButton()
{
	if (ResummonButtonHost)
	{
		ResummonButtonHost->SetVisibility(ESlateVisibility::Collapsed);
	}
}

bool UT10HUDWidget::IsPointerOverResummonButton(const FVector2D& ScreenPosition) const
{
	return ResummonButtonHost && ResummonButtonHost->IsVisible() &&
		ResummonButtonHost->GetCachedGeometry().IsUnderLocation(ScreenPosition);
}

FReply UT10HUDWidget::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const FVector2D ScreenPosition = Event.GetScreenSpacePosition();
	if (IsPointerOverResummonButton(ScreenPosition))
	{
		return Super::NativeOnPreviewMouseButtonDown(Geometry, Event);
	}
	HideResummonButton();

	if (Event.GetEffectingButton() == EKeys::LeftMouseButton && !Event.IsMouseButtonDown(EKeys::RightMouseButton) &&
		PendingTower.IsValid() &&
		TowerSlot && TowerSlot->GetCachedGeometry().IsUnderLocation(ScreenPosition))
	{
		return BeginTowerDrag(*PendingTower.Get(), ScreenPosition);
	}
	return Super::NativeOnPreviewMouseButtonDown(Geometry, Event);
}

FReply UT10HUDWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() == EKeys::LeftMouseButton && !Event.IsMouseButtonDown(EKeys::RightMouseButton))
	{
		const FVector2D ScreenPosition = Event.GetScreenSpacePosition();
		FVector RayStart;
		FVector RayDirection;
		if (GetPlacementRay(ScreenPosition, RayStart, RayDirection))
		{
			if (ATowerBase* Tower = FindPlacedTower(RayStart, RayDirection))
			{
				return BeginTowerDrag(*Tower, ScreenPosition);
			}
		}
	}
	return Super::NativeOnMouseButtonDown(Geometry, Event);
}

FReply UT10HUDWidget::BeginTowerDrag(ATowerBase& Tower, const FVector2D& ScreenPosition)
{
	const TSharedPtr<SWidget> Widget = GetCachedWidget();
	if (bHoldingTower || !Widget)
	{
		return FReply::Unhandled();
	}

	DraggedTower = &Tower;
	bHoldingTower = true;
	PressPosition = ScreenPosition;
	return FReply::Handled().CaptureMouse(Widget.ToSharedRef());
}

FReply UT10HUDWidget::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bHoldingTower)
	{
		return Super::NativeOnMouseMove(Geometry, Event);
	}

	if (!Event.IsMouseButtonDown(EKeys::LeftMouseButton) || !DraggedTower.IsValid())
	{
		CancelPlacementDrag();
		return FReply::Handled().ReleaseMouseCapture();
	}

	const FVector2D ScreenPosition = Event.GetScreenSpacePosition();
	if (bDraggingTower || FVector2D::DistSquared(ScreenPosition, PressPosition) >= FMath::Square(DragThreshold))
	{
		bDraggingTower = true;
		UpdateTowerDrag(ScreenPosition, false);
	}
	return FReply::Handled();
}

FReply UT10HUDWidget::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bHoldingTower || Event.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnMouseButtonUp(Geometry, Event);
	}

	const FVector2D ScreenPosition = Event.GetScreenSpacePosition();
	const FVector2D ClickPosition = PressPosition;
	ATowerBase* ClickedTower = nullptr;
	if (bDraggingTower)
	{
		UpdateTowerDrag(ScreenPosition, true);
	}
	else if (FVector2D::DistSquared(ScreenPosition, PressPosition) < FMath::Square(DragThreshold))
	{
		ClickedTower = DraggedTower.Get();
	}
	CancelPlacementDrag();
	if (IsValid(ClickedTower) && ClickedTower->IsPlaced())
	{
		ShowResummonButton(*ClickedTower, ClickPosition);
	}
	return FReply::Handled().ReleaseMouseCapture();
}

void UT10HUDWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	CancelPlacementDrag();
	Super::NativeOnMouseCaptureLost(Event);
}

void UT10HUDWidget::ReleasePlacementMouseCapture()
{
	const TSharedPtr<SWidget> Widget = GetCachedWidget();
	if (FSlateApplication::IsInitialized() && Widget && Widget->HasMouseCapture())
	{
		if (const TSharedPtr<FSlateUser> User = FSlateApplication::Get().GetCursorUser())
		{
			User->ReleaseCapture(FSlateApplication::CursorPointerIndex);
		}
	}
}

void UT10HUDWidget::CancelPlacementDrag()
{
	bHoldingTower = false;
	bDraggingTower = false;
	if (IsValid(RelocationPreview))
	{
		RelocationPreview->DestroyComponent();
	}
	RelocationPreview = nullptr;
	DraggedTower.Reset();
	if (ATowerBase* Tower = PendingTower.Get())
	{
		Tower->SetActorHiddenInGame(true);
	}
}

bool UT10HUDWidget::GetPlacementRay(const FVector2D& ScreenPosition, FVector& RayStart, FVector& RayDirection) const
{
	APlayerController* Controller = GetOwningPlayer();
	UWorld* World = GetWorld();
	const AT10GameStateBase* GameState = World ? World->GetGameState<AT10GameStateBase>() : nullptr;
	if (!Controller || !GameState || World->IsPaused() || !GameState->CanSummon() ||
		IsPointerOverResummonButton(ScreenPosition))
	{
		return false;
	}

	for (const FName ButtonName : {FName(TEXT("Build_1")), FName(TEXT("Build_Button")),
		FName(TEXT("Pause")), FName(TEXT("Retry")), FName(TEXT("DoubleSpeed"))})
	{
		const UWidget* Button = GetWidgetFromName(ButtonName);
		if (Button && Button->IsVisible() && Button->GetCachedGeometry().IsUnderLocation(ScreenPosition))
		{
			return false;
		}
	}

	FVector2D PixelPosition;
	FVector2D ViewportPosition;
	USlateBlueprintLibrary::AbsoluteToViewport(World, ScreenPosition, PixelPosition, ViewportPosition);
	int32 Width = 0;
	int32 Height = 0;
	Controller->GetViewportSize(Width, Height);
	if (PixelPosition.X < 0.0 || PixelPosition.Y < 0.0 || PixelPosition.X >= Width || PixelPosition.Y >= Height)
	{
		return false;
	}

	return Controller->DeprojectScreenPositionToWorld(PixelPosition.X, PixelPosition.Y, RayStart, RayDirection);
}

ATowerBase* UT10HUDWidget::FindPlacedTower(const FVector& RayStart, const FVector& RayDirection) const
{
	ATowerBase* ClosestTower = nullptr;
	float ClosestHit = 1.0f;
	const FVector RayEnd = RayStart + RayDirection * HALF_WORLD_MAX;
	for (TActorIterator<ATowerBase> It(GetWorld()); It; ++It)
	{
		if (!It->IsPlaced() || It->IsHidden() || It->IsActorBeingDestroyed())
		{
			continue;
		}

		UPrimitiveComponent* Visual = It->GetTowerVisual();
		if (!Visual || !Visual->IsVisible())
		{
			continue;
		}

		const FTransform& VisualTransform = Visual->GetComponentTransform();
		FVector HitLocation;
		FVector HitNormal;
		float HitTime;
		if (FMath::LineExtentBoxIntersection(Visual->CalcBounds(FTransform::Identity).GetBox(),
			VisualTransform.InverseTransformPosition(RayStart), VisualTransform.InverseTransformPosition(RayEnd),
			FVector::ZeroVector, HitLocation, HitNormal, HitTime) &&
			HitTime < ClosestHit)
		{
			ClosestHit = HitTime;
			ClosestTower = *It;
		}
	}
	return ClosestTower;
}

const ATargetPoint* UT10HUDWidget::FindPlacementPoint(const FVector& RayStart, const FVector& RayDirection) const
{
	// TargetPoints are markers without collision. Find the closest one to the cursor ray.
	const ATargetPoint* SelectedPoint = nullptr;
	double ClosestDistanceSquared = FMath::Square(TargetPointSnapRadius);
	for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
	{
		const FVector ToPoint = It->GetActorLocation() - RayStart;
		const double Depth = FVector::DotProduct(ToPoint, RayDirection);
		if (Depth <= 0.0)
		{
			continue;
		}

		const double DistanceSquared = (ToPoint - RayDirection * Depth).SizeSquared();
		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			SelectedPoint = *It;
		}
	}
	return SelectedPoint;
}

ATowerBase* UT10HUDWidget::FindTowerAtPoint(const FVector& Location, const ATowerBase& Dragged) const
{
	ATowerBase* Occupant = nullptr;
	double ClosestDistanceSquared = FMath::Square(MinimumTowerSpacing);
	for (TActorIterator<ATowerBase> It(GetWorld()); It; ++It)
	{
		if (*It == &Dragged || !It->IsPlaced() || It->IsActorBeingDestroyed())
		{
			continue;
		}

		const double DistanceSquared = FVector::DistSquaredXY(It->GetActorLocation(), Location);
		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			Occupant = *It;
		}
	}
	return Occupant;
}

void UT10HUDWidget::UpdateTowerDrag(const FVector2D& ScreenPosition, bool bDrop)
{
	if (IsValid(RelocationPreview))
	{
		RelocationPreview->SetVisibility(false);
	}

	ATowerBase* Tower = DraggedTower.Get();
	if (!Tower)
	{
		return;
	}

	const bool bRelocating = Tower->IsPlaced();
	if (!bRelocating)
	{
		Tower->SetActorHiddenInGame(true);
	}

	FVector RayStart;
	FVector RayDirection;
	if (!GetPlacementRay(ScreenPosition, RayStart, RayDirection))
	{
		return;
	}

	ATowerBase* Occupant = bRelocating ? FindPlacedTower(RayStart, RayDirection) : nullptr;
	FVector Location = FVector::ZeroVector;
	if (!Occupant || Occupant == Tower)
	{
		const ATargetPoint* SelectedPoint = FindPlacementPoint(RayStart, RayDirection);
		if (!SelectedPoint)
		{
			return;
		}

		Location = SelectedPoint->GetActorLocation();
		if (bRelocating && FVector::DistSquaredXY(Tower->GetActorLocation(), Location) <= 1.0)
		{
			return;
		}
		Occupant = FindTowerAtPoint(Location, *Tower);
	}

	if (bRelocating)
	{
		const int32 CurrentWave = GetWorld()->GetGameState<AT10GameStateBase>()->GetCurrentWave();
		if (!Tower->CanRelocate(CurrentWave) || (Occupant && !Occupant->CanRelocate(CurrentWave)))
		{
			return;
		}
		if (Occupant)
		{
			Location = Occupant->GetActorLocation();
			Location.Z -= Occupant->GetPlacementHeightOffset();
		}
		Location.Z += Tower->GetPlacementHeightOffset();
		if (bDrop)
		{
			Tower->TryRelocate(Location, CurrentWave, Occupant);
		}
		else
		{
			ShowRelocationPreview(*Tower, Location);
		}
		return;
	}

	if (Occupant)
	{
		return;
	}

	Location.Z += Tower->GetPlacementHeightOffset();
	Tower->SetActorLocation(Location);
	Tower->FaceCamera();
	Tower->SetActorHiddenInGame(false);
	if (bDrop)
	{
		Tower->ConfirmPlacement();
		PendingTower.Reset();
		TowerIcon->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UT10HUDWidget::ShowRelocationPreview(ATowerBase& Tower, const FVector& Destination)
{
	UPrimitiveComponent* Visual = Tower.GetTowerVisual();
	if (!Visual)
	{
		return;
	}

	if (!IsValid(RelocationPreview))
	{
		if (const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Visual))
		{
			UStaticMeshComponent* PreviewMesh = NewObject<UStaticMeshComponent>(&Tower, NAME_None, RF_Transient);
			PreviewMesh->SetStaticMesh(Mesh->GetStaticMesh());
			RelocationPreview = PreviewMesh;
		}
		else if (UPaperSpriteComponent* Sprite = Cast<UPaperSpriteComponent>(Visual))
		{
			UPaperSpriteComponent* PreviewSprite = NewObject<UPaperSpriteComponent>(&Tower, NAME_None, RF_Transient);
			PreviewSprite->SetSprite(Sprite->GetSprite());
			PreviewSprite->SetMaterial(0, Sprite->GetMaterial(0));
			PreviewSprite->SetSpriteColor(FLinearColor(0.6f, 0.8f, 1.0f));
			RelocationPreview = PreviewSprite;
		}
		if (!RelocationPreview)
		{
			return;
		}
		RelocationPreview->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		RelocationPreview->RegisterComponent();
	}

	FTransform PreviewTransform = Visual->GetComponentTransform();
	PreviewTransform.AddToTranslation(Destination - Tower.GetActorLocation());
	RelocationPreview->SetWorldTransform(PreviewTransform);
	RelocationPreview->SetVisibility(true);
}

void UT10HUDWidget::NativeDestruct()
{
	CancelPlacementDrag();
	ReleasePlacementMouseCapture();
	HideResummonButton();

	UWorld* World = GetWorld();
	AT10GameStateBase* T10GameStateBase = World ? World->GetGameState<AT10GameStateBase>() : nullptr;

	if (T10GameStateBase)
	{
		T10GameStateBase->OnPhaseChanged.RemoveDynamic(this, &UT10HUDWidget::OnPhaseChanged);
		T10GameStateBase->OnWaveChanged.RemoveDynamic(this, &UT10HUDWidget::OnWaveChanged);
		T10GameStateBase->OnBaseHPChanged.RemoveDynamic(this, &UT10HUDWidget::OnBaseHPChanged);
		T10GameStateBase->OnManaChanged.RemoveDynamic(this, &UT10HUDWidget::OnManaChanged);
		T10GameStateBase->OnRemainingEnemyChanged.RemoveDynamic(this, &UT10HUDWidget::OnRemainingEnemyChanged);
		T10GameStateBase->OnGameSpeedChanged.RemoveDynamic(this, &UT10HUDWidget::OnGameSpeedChanged);
		T10GameStateBase->OnPausedChanged.RemoveDynamic(this, &UT10HUDWidget::OnPausedChanged);
		T10GameStateBase->OnTimeOfDayChanged.RemoveDynamic(this, &UT10HUDWidget::OnTimeOfDayChanged);
	}

	Super::NativeDestruct();
}

void UT10HUDWidget::OnClickedPauseButton()
{
	AT10GameModeBase* GameMode = Cast<AT10GameModeBase>(UGameplayStatics::GetGameMode(GetWorld()));

	if (!GameMode)
	{
		return;
	}

	GameMode->RequestTogglePause();
}

void UT10HUDWidget::OnClickedRetryButton()
{
	UGameplayStatics::OpenLevel(GetWorld(), FName(TEXT("Stage1")));
}

void UT10HUDWidget::OnClickedDoubleSpeedButton()
{
	AT10GameModeBase* GameMode = Cast<AT10GameModeBase>(UGameplayStatics::GetGameMode(GetWorld()));

	if (!GameMode)
	{
		return;
	}

	GameMode->RequestToggleGameSpeed();
}

void UT10HUDWidget::OnClickedBuildButton()
{
	HandleSummonClicked();
}
