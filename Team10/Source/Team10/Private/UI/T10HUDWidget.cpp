#include "UI/T10HUDWidget.h"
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
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameState/T10GameStateBase.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "PaperSprite.h"
#include "PaperSpriteComponent.h"
#include "../../TowerBase.h"
#include "../../TowerSummoner.h"

namespace
{
	constexpr int32 SummonManaCost = 100;
	constexpr double DragThreshold = 5.0;
	constexpr double MinimumTowerSpacing = 75.0;
	constexpr double TargetPointSnapRadius = 150.0;
}

void UT10HUDWidget::NativeConstruct()
{
	Super::NativeConstruct();


	UWorld* World = GetWorld();
	UButton* SummonButton = Cast<UButton>(GetWidgetFromName(TEXT("Build_Button")));
	TowerSlot = Cast<UButton>(GetWidgetFromName(TEXT("Build_1")));
	if (!World || !SummonButton || !TowerSlot)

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
}

void UT10HUDWidget::OnPhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase)
{

}

void UT10HUDWidget::OnWaveChanged(int32 CurrentWave, int32 MaxValue)
{

}

void UT10HUDWidget::OnBaseHPChanged(int32 CurrentHP, int32 MaxHP)
{

}

void UT10HUDWidget::OnManaChanged(int32 CurrentMana)
{

}

void UT10HUDWidget::OnRemainingEnemyChanged(int32 RemainingEnemyCount)
{

}

void UT10HUDWidget::OnGameSpeedChanged(float NewSpeed)
{

}

void UT10HUDWidget::OnPausedChanged(bool bNetPaused)
{

}

void UT10HUDWidget::OnTimeOfDayChanged(ET10TimeOfDay NewTimeOfDay)
{

}

void UT10HUDWidget::NativeDestruct()
{
	CancelPlacementDrag();
	Super::NativeDestruct();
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

FReply UT10HUDWidget::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const FVector2D ScreenPosition = Event.GetScreenSpacePosition();
	if (Event.GetEffectingButton() == EKeys::LeftMouseButton && PendingTower.IsValid() &&
		TowerSlot && TowerSlot->GetCachedGeometry().IsUnderLocation(ScreenPosition))
	{
		if (TSharedPtr<SWidget> Widget = GetCachedWidget())
		{
			bHoldingTower = true;
			PressPosition = ScreenPosition;
			return FReply::Handled().CaptureMouse(Widget.ToSharedRef());
		}
	}
	return Super::NativeOnPreviewMouseButtonDown(Geometry, Event);
}

FReply UT10HUDWidget::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bHoldingTower)
	{
		return Super::NativeOnMouseMove(Geometry, Event);
	}

	const FVector2D ScreenPosition = Event.GetScreenSpacePosition();
	if (bDraggingTower || FVector2D::DistSquared(ScreenPosition, PressPosition) >= FMath::Square(DragThreshold))
	{
		bDraggingTower = true;
		UpdatePlacementPreview(ScreenPosition);
	}
	return FReply::Handled();
}

FReply UT10HUDWidget::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bHoldingTower || Event.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnMouseButtonUp(Geometry, Event);
	}

	if (bDraggingTower && UpdatePlacementPreview(Event.GetScreenSpacePosition()))
	{
		PendingTower->ConfirmPlacement();
		PendingTower.Reset();
		TowerIcon->SetVisibility(ESlateVisibility::Collapsed);
	}
	CancelPlacementDrag();
	return FReply::Handled().ReleaseMouseCapture();
}

void UT10HUDWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	CancelPlacementDrag();
	Super::NativeOnMouseCaptureLost(Event);
}

void UT10HUDWidget::CancelPlacementDrag()
{
	bHoldingTower = false;
	bDraggingTower = false;
	if (ATowerBase* Tower = PendingTower.Get())
	{
		Tower->SetActorHiddenInGame(true);
	}
}

bool UT10HUDWidget::UpdatePlacementPreview(const FVector2D& ScreenPosition)
{
	ATowerBase* Tower = PendingTower.Get();
	if (!Tower)
	{
		return false;
	}

	Tower->SetActorHiddenInGame(true);
	APlayerController* Controller = GetOwningPlayer();
	UWorld* World = GetWorld();
	const AT10GameStateBase* GameState = World ? World->GetGameState<AT10GameStateBase>() : nullptr;
	if (!Controller || !GameState || World->IsPaused() || !GameState->CanSummon())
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
	USlateBlueprintLibrary::AbsoluteToViewport(this, ScreenPosition, PixelPosition, ViewportPosition);
	int32 Width = 0;
	int32 Height = 0;
	Controller->GetViewportSize(Width, Height);
	if (PixelPosition.X < 0.0 || PixelPosition.Y < 0.0 || PixelPosition.X >= Width || PixelPosition.Y >= Height)
	{
		return false;
	}

	FVector RayStart;
	FVector RayDirection;
	if (!Controller->DeprojectScreenPositionToWorld(PixelPosition.X, PixelPosition.Y, RayStart, RayDirection))
	{
		return false;
	}

	// TargetPoints are markers without collision. Find the closest one to the cursor ray.
	const ATargetPoint* SelectedPoint = nullptr;
	double ClosestDistanceSquared = FMath::Square(TargetPointSnapRadius);
	for (TActorIterator<ATargetPoint> It(World); It; ++It)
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
	if (!SelectedPoint)
	{
		return false;
	}

	FVector Location = SelectedPoint->GetActorLocation();
	for (TActorIterator<ATowerBase> It(World); It; ++It)
	{
		if (It->IsPlaced() && FVector::DistSquared2D(It->GetActorLocation(), Location) <
			FMath::Square(MinimumTowerSpacing))
		{
			return false;
		}
	}

	if (const UPaperSpriteComponent* Sprite = Tower->FindComponentByClass<UPaperSpriteComponent>())
	{
		Location.Z += FMath::Max(0.0, Tower->GetActorLocation().Z - Sprite->Bounds.GetBox().Min.Z);
	}
	Tower->SetActorLocation(Location);
	Tower->FaceCamera();
	Tower->SetActorHiddenInGame(false);
	return true;
}

	AT10GameStateBase* T10GameStateBase = GetWorld()->GetGameState<AT10GameStateBase>();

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

	if (!GameMode) return;

	GameMode->RequestTogglePause();
}

void UT10HUDWidget::OnClickedRetryButton()
{
	UGameplayStatics::OpenLevel(GetWorld(), FName(TEXT("Stage1")));
}

void UT10HUDWidget::OnClickedDoubleSpeedButton()
{
	AT10GameModeBase* GameMode = Cast<AT10GameModeBase>(UGameplayStatics::GetGameMode(GetWorld()));


	if (!GameMode) return;

	GameMode->RequestToggleGameSpeed();
}

void UT10HUDWidget::OnClickedBuildButton()
{
}
