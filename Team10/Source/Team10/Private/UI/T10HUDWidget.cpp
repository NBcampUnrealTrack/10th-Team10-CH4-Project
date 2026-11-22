#include "UI/T10HUDWidget.h"
#include "Controller/T10PlayerController.h"
#include "GameState/T10GameStateBase.h"
#include "Augment/T10AugmentSubsystem.h"
#include "Components/Button.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Animation/WidgetAnimation.h"
#include "Blueprint/UserWidget.h"
#include "GameMode/T10GameModeBase.h"
#include "GameInstance/T10GameInstance.h"
#include "GameMode/T10GamePhase.h"
#include "Blueprint/SlateBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableText.h"
#include "Components/ProgressBar.h"
#include "Components/Image.h"
#include "Components/NativeWidgetHost.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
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
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "../../TowerBase.h"
#include "../../TowerSummoner.h"

namespace
{
	constexpr double DragThreshold = 5.0;
	constexpr double MinimumTowerSpacing = 75.0;
	constexpr double TargetPointSnapRadius = 150.0;
}

void UT10HUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	SetVisibility(ESlateVisibility::Visible);

	UWorld* World = GetWorld();
	TowerSlot = Cast<UButton>(GetWidgetFromName(TEXT("Build_1")));
	if (!World || !Build_Button || !TowerSlot)
	{
		return;
	}

	AT10GameStateBase* T10GameStateBase = GetWorld()->GetGameState<AT10GameStateBase>();

	if (!T10GameStateBase)
	{
		return;
	}

	BuildCombatLayout();
	if (AT10PlayerController* Controller = Cast<AT10PlayerController>(GetOwningPlayer()))
	{
		Controller->OnOptionRequested.AddUniqueDynamic(this, &UT10HUDWidget::HandleHUDBack);
	}

	if (Pause)
	{
		Pause->OnClicked.RemoveAll(this);
		Pause->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::OnClickedPauseButton);
	}
	if (Retry)
	{
		Retry->OnClicked.RemoveAll(this);
		Retry->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::OnClickedRetryButton);
	}

	if (DoubleSpeed)
	{
		// The Blueprint's original handler changes time dilation directly.
		DoubleSpeed->OnClicked.RemoveAll(this);
		DoubleSpeed->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::OnClickedDoubleSpeedButton);

		OnGameSpeedChanged(T10GameStateBase->GetGameSpeed());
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
	Build_Button->OnClicked.RemoveAll(this);
	Build_Button->OnClicked.AddUniqueDynamic(this, &UT10HUDWidget::HandleSummonClicked);

	for (TActorIterator<ATowerSummoner> It(World); It; ++It)
	{
		if (ATowerBase* Tower = It->GetPendingTower())
		{
			ShowPendingTower(*Tower);
			break;
		}
	}

	// Replace the legacy Blueprint result popups.
	FScriptDelegate LegacyResultHandler;
	LegacyResultHandler.BindUFunction(this, TEXT("OnPhaseChanged_Event"));
	T10GameStateBase->OnPhaseChanged.Remove(LegacyResultHandler);
	T10GameStateBase->OnPhaseChanged.AddUniqueDynamic(this, &UT10HUDWidget::OnPhaseChanged);
	T10GameStateBase->OnWaveChanged.AddUniqueDynamic(this, &UT10HUDWidget::OnWaveChanged);
	T10GameStateBase->OnBaseHPChanged.AddDynamic(this, &UT10HUDWidget::OnBaseHPChanged);
	T10GameStateBase->OnManaChanged.AddDynamic(this, &UT10HUDWidget::OnManaChanged);
	T10GameStateBase->OnRemainingEnemyChanged.AddDynamic(this, &UT10HUDWidget::OnRemainingEnemyChanged);
	T10GameStateBase->OnGameSpeedChanged.AddDynamic(this, &UT10HUDWidget::OnGameSpeedChanged);
	T10GameStateBase->OnPausedChanged.AddDynamic(this, &UT10HUDWidget::OnPausedChanged);
	T10GameStateBase->OnTimeOfDayChanged.AddUniqueDynamic(this, &UT10HUDWidget::OnHUDWeatherChanged);
	if (UT10AugmentSubsystem* Augments = World->GetSubsystem<UT10AugmentSubsystem>())
	{
		Augments->OnAugmentAcquired.AddUniqueDynamic(this, &UT10HUDWidget::OnHUDAugmentAcquired);
	}

	OnBaseHPChanged(T10GameStateBase->GetBaseHP(), T10GameStateBase->GetMaxBaseHP());

	OnManaChanged(T10GameStateBase->GetMana());

	OnRemainingEnemyChanged(T10GameStateBase->GetRemainingEnemyCount());
	OnWaveChanged(T10GameStateBase->GetCurrentWave(), T10GameStateBase->GetMaxWave());
	OnPausedChanged(T10GameStateBase->GetIsPaused());
	OnHUDWeatherChanged(T10GameStateBase->GetTimeOfDay());
	if (IsGameResultPhase(T10GameStateBase->GetPhase()))
	{
		ShowResultPanel(T10GameStateBase->GetPhase());
	}
}

void UT10HUDWidget::OnPhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase)
{
	CancelPlacementDrag();
	ReleasePlacementMouseCapture();
	HideTowerInfo();
	if (SettingsPanel)
	{
		SettingsPanel->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (HelpPanel && IsGameResultPhase(NewPhase))
	{
		HelpPanel->SetVisibility(ESlateVisibility::Collapsed);
		bHelpPausedGame = false;
	}
	if (IsGameResultPhase(NewPhase))
	{
		ShowResultPanel(NewPhase);
	}
}

void UT10HUDWidget::OnBaseHPChanged(int32 CurrentHP, int32 MaxHP)
{
	if (HealthLabel)
	{
		HealthLabel->SetText(FText::AsNumber(CurrentHP));
	}

	if (HP_Bar)
	{
		HP_Bar->SetPercent(MaxHP > 0 ? static_cast<float>(CurrentHP) / MaxHP : 0.0f);
	}
}

void UT10HUDWidget::OnWaveChanged(int32 CurrentWave, int32 MaxWave)
{
	if (RoundLabel)
	{
		RoundLabel->SetText(FText::Format(NSLOCTEXT("T10HUD", "WaveValue", "{0}/{1}"),
			FText::AsNumber(FMath::Max(1, CurrentWave)), FText::AsNumber(MaxWave)));
	}
}

void UT10HUDWidget::OnManaChanged(int32 CurrentMana)
{
	if (ManaLabel)
	{
		ManaLabel->SetText(FText::Format(NSLOCTEXT("T10HUD", "ManaAmountWithCap", "{0}/{1}"),
			FText::AsNumber(CurrentMana), FText::AsNumber(AT10GameStateBase::MaxMana)));
	}
	if (Gold)
	{
		Gold->SetText(FText::AsNumber(CurrentMana));
	}
}

void UT10HUDWidget::OnRemainingEnemyChanged(int32 RemainingEnemyCount)
{
	if (EnemyCountLabel)
	{
		EnemyCountLabel->SetText(FText::AsNumber(RemainingEnemyCount));
	}
	if (Wave)
	{
		Wave->SetText(FText::AsNumber(RemainingEnemyCount));
	}
}

void UT10HUDWidget::OnGameSpeedChanged(float NewSpeed)
{
	if (GameSpeedLabel)
	{
		GameSpeedLabel->SetText(FText::Format(
			NSLOCTEXT("T10HUD", "GameSpeedMultiplier", "▶▶ {0}×"), FText::AsNumber(NewSpeed)));
	}
}

void UT10HUDWidget::OnPausedChanged(bool bNetPaused)
{
	if (PauseIcon)
	{
		PauseIcon->SetActiveWidgetIndex(bNetPaused ? 1 : 0);
	}
	if (bNetPaused)
	{
		CancelPlacementDrag();
		ReleasePlacementMouseCapture();
		HideTowerInfo();
	}
}

void UT10HUDWidget::HandleSummonClicked()
{
	UWorld* World = GetWorld();
	AT10GameStateBase* GameState = World ? World->GetGameState<AT10GameStateBase>() : nullptr;
	if (!TowerIcon || PendingTower.IsValid() || !GameState || World->IsPaused() ||
		!GameState->CanSummon() || GameState->GetMana() < ATowerSummoner::SummonManaCost)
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

		if (!ShowPendingTower(*Tower) || !GameState->TrySpendMana(ATowerSummoner::SummonManaCost))
		{
			PendingTower.Reset();
			SetPendingTowerIndicator(false);
			Tower->Destroy();
		}
		return;
	}
}

bool UT10HUDWidget::SetTowerPortrait(UImage& Image, const ATowerBase& Tower) const
{
	if (UTexture2D* Portrait = FindTowerPortrait(Tower))
	{
		Image.SetBrushFromTexture(Portrait, true);
		return true;
	}

	UPaperSpriteComponent* SpriteComponent = Tower.GetTowerSprite();
	UPaperSprite* Sprite = SpriteComponent ? SpriteComponent->GetSprite() : nullptr;
	if (!Sprite)
	{
		return false;
	}
	Image.SetBrushFromAtlasInterface(TScriptInterface<ISlateTextureAtlasInterface>(Sprite), true);
	return true;
}

bool UT10HUDWidget::ShowPendingTower(ATowerBase& Tower)
{
	if (!TowerIcon || !SetTowerPortrait(*TowerIcon, Tower))
	{
		return false;
	}

	SetPendingTowerIndicator(true);
	Tower.SetActorHiddenInGame(true);
	PendingTower = &Tower;
	return true;
}

FReply UT10HUDWidget::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const FVector2D ScreenPosition = Event.GetScreenSpacePosition();
	if (IsPointerOverTowerInfo(ScreenPosition))
	{
		return Super::NativeOnPreviewMouseButtonDown(Geometry, Event);
	}
	if (!IsPointerOverHUDControl(ScreenPosition))
	{
		HideTowerInfo();
	}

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
	if (IsPointerOverTowerInfo(Event.GetScreenSpacePosition()))
	{
		return FReply::Handled();
	}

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

int32 UT10HUDWidget::PaintTowerRange(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 LayerId) const
{
	const ATowerBase* Tower = RangePreviewTower.Get();
	APlayerController* Controller = GetOwningPlayer();
	if (!Tower || !Controller)
	{
		return LayerId;
	}

	constexpr int32 Segments = 80;
	const FVector Center = Tower->GetActorLocation() -
		FVector(0.0, 0.0, Tower->GetPlacementHeightOffset());
	const double Radius = Tower->GetEffectiveAttackRadius();
	const auto Project = [&](const FVector& WorldPoint, FVector2f& Point)
	{
		FVector2D Pixel;
		if (!Controller->ProjectWorldLocationToScreen(WorldPoint, Pixel))
		{
			return false;
		}
		FVector2D Local;
		USlateBlueprintLibrary::ScreenToWidgetLocal(Controller, Geometry, Pixel, Local);
		Point = FVector2f(Local);
		return true;
	};

	FVector2f Origin;
	if (!Project(Center, Origin))
	{
		return LayerId;
	}

	TArray<FVector2f> Outline;
	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;
	Outline.Reserve(Segments + 1);
	Vertices.Reserve(Segments + 1);
	Indices.Reserve(Segments * 3);
	const FColor FillColor(243, 190, 92, 46);
	const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
	Vertices.Add(FSlateVertex::Make(Transform, Origin, FVector2f(0.5f, 0.5f), FillColor));
	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const double Angle = 2.0 * UE_DOUBLE_PI * Index / Segments;
		const FVector Point = Center + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.0);
		FVector2f ScreenPoint;
		if (!Project(Point, ScreenPoint))
		{
			return LayerId;
		}
		Outline.Add(ScreenPoint);
		Vertices.Add(FSlateVertex::Make(Transform, ScreenPoint, FVector2f(0.5f, 0.5f), FillColor));
		Indices.Add(0);
		Indices.Add(static_cast<SlateIndex>(Index + 1));
		Indices.Add(static_cast<SlateIndex>((Index + 1) % Segments + 1));
	}

	const FVector2f FirstPoint = Outline[0];
	Outline.Add(FirstPoint);
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(
		*FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")));
	FSlateDrawElement::MakeCustomVerts(Elements, LayerId, Handle, Vertices, Indices, nullptr, 0, 0);
	FSlateDrawElement::MakeLines(Elements, LayerId + 1, Geometry.ToPaintGeometry(), MoveTemp(Outline),
		ESlateDrawEffect::None, FLinearColor(0.98f, 0.72f, 0.29f, 0.85f), true, 2.0f);
	return LayerId + 2;
}

int32 UT10HUDWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 LastLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect,
		OutDrawElements, PaintTowerRange(AllottedGeometry, OutDrawElements, LayerId), InWidgetStyle, bParentEnabled);
	if (!bDraggingTower || !DragTowerPortrait || !DraggedTower.IsValid())
	{
		return LastLayer;
	}

	const FSlateBrush& Brush = DragTowerPortrait->GetBrush();
	const FVector2D ImageSize = Brush.GetImageSize();
	const double Scale = 104.0 / FMath::Max(1.0, FMath::Max(ImageSize.X, ImageSize.Y));
	const FVector2D Size = ImageSize * Scale;
	const FVector2D Position = AllottedGeometry.AbsoluteToLocal(DragScreenPosition) -
		FVector2D(Size.X * 0.5, Size.Y + 8.0);
	FSlateDrawElement::MakeBox(OutDrawElements, LastLayer + 1,
		AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position)),
		&Brush, ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, 0.65f));
	return LastLayer + 1;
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
		if (!bDraggingTower)
		{
			DragTowerPortrait = NewObject<UImage>(this);
			if (!SetTowerPortrait(*DragTowerPortrait, *DraggedTower.Get()))
			{
				DragTowerPortrait = nullptr;
			}
		}
		bDraggingTower = true;
		DragScreenPosition = ScreenPosition;
		InvalidateLayoutAndVolatility();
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
		ShowTowerInfo(*ClickedTower);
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
	if (DragTowerPortrait)
	{
		DragTowerPortrait = nullptr;
		InvalidateLayoutAndVolatility();
	}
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
		IsPointerOverTowerInfo(ScreenPosition))
	{
		return false;
	}

	if (IsPointerOverHUDControl(ScreenPosition))
	{
		return false;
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
		SetPendingTowerIndicator(false);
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
	if (AT10PlayerController* Controller = Cast<AT10PlayerController>(GetOwningPlayer()))
	{
		Controller->OnOptionRequested.RemoveDynamic(this, &UT10HUDWidget::HandleHUDBack);
	}
	CancelPlacementDrag();
	ReleasePlacementMouseCapture();
	HideTowerInfo();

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
		T10GameStateBase->OnTimeOfDayChanged.RemoveDynamic(this, &UT10HUDWidget::OnHUDWeatherChanged);
	}
	if (UT10AugmentSubsystem* Augments = World ? World->GetSubsystem<UT10AugmentSubsystem>() : nullptr)
	{
		Augments->OnAugmentAcquired.RemoveDynamic(this, &UT10HUDWidget::OnHUDAugmentAcquired);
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
	if (UT10GameInstance* Instance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this));
		Instance && !Instance->GetSelectedStageId().IsNone())
	{
		Instance->RestartStage();
		return;
	}
	const FName CurrentLevel(*UGameplayStatics::GetCurrentLevelName(this));
	if (!CurrentLevel.IsNone())
	{
		UGameplayStatics::OpenLevel(this, CurrentLevel);
	}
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
