#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "T10MenuPlayerController.generated.h"

class UUserWidget;

UCLASS()
class TEAM10_API AT10MenuPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:
	AT10MenuPlayerController();

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(EditDefaultsOnly, Category = "T10|UI")
	TSubclassOf<UUserWidget> MainMenuWidgetClass;

	UPROPERTY()
	TObjectPtr<UUserWidget> MainMenuWidget;
};
