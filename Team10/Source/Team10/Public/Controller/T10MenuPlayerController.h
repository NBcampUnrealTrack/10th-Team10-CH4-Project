#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "T10MenuPlayerController.generated.h"

class UUserWidget;
class UT10TitleWidget;
class UT10StageWidget;
class UT10HUDWidget;
class UT10GameOverWidget;
class UT10GameClearWidget;

UCLASS()
class TEAM10_API AT10MenuPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:
	AT10MenuPlayerController();

	UFUNCTION(BlueprintCallable, Category = "T10|Stage")
	void ShowStageWidget();
	void ReturnToTitleScreen();

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(EditDefaultsOnly, Category = "T10|UI")
	TSubclassOf<UUserWidget> MainMenuWidgetClass;

	UPROPERTY()
	TObjectPtr<UUserWidget> MainMenuWidget;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Title")
	TSubclassOf<UT10TitleWidget> TitleWidgetClass;

	UPROPERTY()
	TObjectPtr<UT10TitleWidget> TitleWidgetInstance;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Stage")
	TSubclassOf<UT10StageWidget> StageWidgetClass;

	UPROPERTY()
	TObjectPtr<UT10StageWidget> StageWidgetInstance;

	UPROPERTY(EditDefaultsOnly, Category = "T10|HUD")
	TSubclassOf<UT10HUDWidget> HUDWidgetClass;

	UPROPERTY()
	TObjectPtr<UT10HUDWidget> HUDWidgetInstance;

	UPROPERTY(EditDefaultsOnly, Category = "T10|GameOver")
	TSubclassOf<UT10GameOverWidget> GameOverWidgetClass;

	UPROPERTY()
	TObjectPtr<UT10GameOverWidget> GameOverWidgetInstance;

	UPROPERTY(EditDefaultsOnly, Category = "T10|GameClear")
	TSubclassOf<UT10GameClearWidget> GameClearWidgetClass;

	UPROPERTY()
	TObjectPtr<UT10GameClearWidget> GameClearWidgetInstance;

	UFUNCTION(BlueprintCallable, Category = "T10|Title")
	void ShowTitleWidget();
	UFUNCTION(BlueprintCallable, Category = "T10|HUD")
	void ShowHUDWidget();
	UFUNCTION(BlueprintCallable, Category = "T10|GameOver")
	void ShowGameOverWidget();
	UFUNCTION(BlueprintCallable, Category = "T10|GameClear")
	void ShowGameClearWidget();

	void ClearAllWidgets();
	void DisplayStageWidget();

	void RetryGame();

};
