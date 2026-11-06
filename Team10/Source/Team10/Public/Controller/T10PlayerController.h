#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "T10PlayerController.generated.h"

class UInputMappingContext;
class UInputAction;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FT10OnOptionRequested);

UCLASS()
class TEAM10_API AT10PlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	AT10PlayerController();
protected:

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

#pragma region Delegate

public:

	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnOptionRequested OnOptionRequested;
#pragma endregion

#pragma region Input

private:
	void OnPauseInput();
	void OnOptionsInput();
	void OnToggleSpeedInput();
	
	UPROPERTY(EditDefaultsOnly, Category = "T10|Input")
	TObjectPtr<UInputMappingContext> DefaultMappingCoontext;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Input")
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Input")
	TObjectPtr<UInputAction> OptionsAction;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Input")
	TObjectPtr<UInputAction> ToggleSpeedAction;
#pragma endregion

};
