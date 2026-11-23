#include "Controller/T10MenuPlayerController.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "GameInstance/T10GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/T10TitleWidget.h"
#include "UI/T10StageWidget.h"
#include "UI/T10HUDWidget.h"
#include "UI/T10GameOverWidget.h"
#include "UI/T10GameClearWidget.h"
#include "UObject/ConstructorHelpers.h"

AT10MenuPlayerController::AT10MenuPlayerController()
	: TitleWidgetClass(nullptr),
	  TitleWidgetInstance(nullptr),
	  StageWidgetClass(nullptr),
	  StageWidgetInstance(nullptr),
	  HUDWidgetClass(nullptr),
      HUDWidgetInstance(nullptr),
	  GameOverWidgetClass(nullptr),
	  GameOverWidgetInstance(nullptr),
	  GameClearWidgetClass(nullptr),
	  GameClearWidgetInstance(nullptr)
{
	bShowMouseCursor = true;

	static ConstructorHelpers::FClassFinder<UT10StageWidget> StageWidget(TEXT("/Game/Team10/UI/WBP_Stage"));
	StageWidgetClass = StageWidget.Class;
}

void AT10MenuPlayerController::BeginPlay()
{
	// 엔진이 PC 기본 준비를 하는 부분
	Super::BeginPlay();

	// 어떤 위젯을 만들지 정하는 클래스
	if (MainMenuWidgetClass)
	{
		// 클래스로 실제 위젯 하나 생성
		MainMenuWidget = CreateWidget<UUserWidget>(this, MainMenuWidgetClass);
		if (MainMenuWidget)
		{
			// 만든 위젯을 화면에 띄운다
			MainMenuWidget->AddToViewport();
			if (UT10GameInstance* Instance = GetGameInstance<UT10GameInstance>())
			{
				Instance->RevealMenu();
			}
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("AT10MenuPlayerController: MainMenuWidgetClass 미지정"));
	}

	// 입력을 전부 UI로만 보내라는 모드
	FInputModeUIOnly InputMode;
	if (MainMenuWidget)
	{
		// TakeWidget()은 UMG 위젯을 엔진 내부 UI 시스템(Slate)이 쓰는 형태로 꺼내주는 함수
		InputMode.SetWidgetToFocus(MainMenuWidget->TakeWidget());
	}
	// 마우스가 게임 창 밖으로 나갈 수 있게 둠
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
}

void AT10MenuPlayerController::ShowTitleWidget()
{
	if (!TitleWidgetInstance)
	{
		return;
	}

	ClearAllWidgets();

	UUserWidget* TitleWidget = CreateWidget<UT10TitleWidget>(this, TitleWidgetClass);

	if (TitleWidget)
	{
		TitleWidget->AddToViewport();
	}

	bShowMouseCursor = true;
	SetShowMouseCursor(true);

	FInputModeUIOnly InputMode;
	SetInputMode(InputMode);
}

void AT10MenuPlayerController::ShowStageWidget()
{
	if (UT10GameInstance* Instance = GetGameInstance<UT10GameInstance>())
	{
		const TWeakObjectPtr<AT10MenuPlayerController> Menu(this);
		Instance->FadeBetweenMenus([Menu]()
		{
			if (AT10MenuPlayerController* Controller = Menu.Get())
			{
				Controller->DisplayStageWidget();
			}
		});
		return;
	}

	DisplayStageWidget();
}

void AT10MenuPlayerController::ReturnToTitleScreen()
{
	const TWeakObjectPtr<AT10MenuPlayerController> Menu(this);
	const auto ShowMain = [Menu]()
	{
		AT10MenuPlayerController* Controller = Menu.Get();
		if (!Controller || !Controller->MainMenuWidgetClass)
		{
			return;
		}
		UUserWidget* Title = CreateWidget<UUserWidget>(Controller, Controller->MainMenuWidgetClass);
		if (!Title)
		{
			return;
		}
		Controller->ClearAllWidgets();
		Controller->MainMenuWidget = Title;
		Title->AddToViewport();
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(Title->TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Controller->SetInputMode(InputMode);
	};
	if (UT10GameInstance* Instance = GetGameInstance<UT10GameInstance>())
	{
		Instance->FadeBetweenMenus(ShowMain);
	}
	else
	{
		ShowMain();
	}
}

void AT10MenuPlayerController::DisplayStageWidget()
{
	if (!StageWidgetClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("AT10MenuPlayerController: StageWidgetClass is missing"));
		return;
	}

	UT10StageWidget* StageWidget = CreateWidget<UT10StageWidget>(this, StageWidgetClass);
	if (!StageWidget)
	{
		return;
	}

	ClearAllWidgets();
	StageWidgetInstance = StageWidget;
	StageWidgetInstance->AddToViewport();
	SetShowMouseCursor(true);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(StageWidgetInstance->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
}

void AT10MenuPlayerController::ShowHUDWidget()
{
	if (!HUDWidgetInstance)
	{
		return;
	}

	ClearAllWidgets();

	UUserWidget* HUDWidget = CreateWidget<UT10HUDWidget>(this, HUDWidgetClass);
		
	if (HUDWidget)
	{
		HUDWidget->AddToViewport();
	}
	
	bShowMouseCursor = true;
	SetShowMouseCursor(true);

	FInputModeUIOnly InputMode;
	SetInputMode(InputMode);
}

void AT10MenuPlayerController::ShowGameOverWidget()
{
	if (!GameOverWidgetInstance)
	{
		return;
	}

	ClearAllWidgets();

	UUserWidget* GameOverWidget = CreateWidget<UT10GameOverWidget>(this, GameOverWidgetClass);

	if (GameOverWidget)
	{
		GameOverWidget->AddToViewport();
	}

	bShowMouseCursor = true;
	SetShowMouseCursor(true);

	FInputModeUIOnly InputMode;
	SetInputMode(InputMode);
}

void AT10MenuPlayerController::ShowGameClearWidget()
{
	if (!GameClearWidgetInstance)
	{
		return;
	}

	ClearAllWidgets();

	UUserWidget* GameClearWidget = CreateWidget<UT10GameClearWidget>(this, GameClearWidgetClass);

	if (GameClearWidget)
	{
		GameClearWidget->AddToViewport();
	}

	bShowMouseCursor = true;

	FInputModeUIOnly InputMode;
	SetInputMode(InputMode);
}

void AT10MenuPlayerController::ClearAllWidgets()
{
	if (MainMenuWidget)
	{
		MainMenuWidget->RemoveFromParent();
		MainMenuWidget = nullptr;
	}

	if (TitleWidgetInstance)
	{
		TitleWidgetInstance->RemoveFromParent();
		TitleWidgetInstance = nullptr;
	}

	if (StageWidgetInstance)
	{
		StageWidgetInstance->RemoveFromParent();
		StageWidgetInstance = nullptr;
	}

	if (HUDWidgetInstance)
	{
		HUDWidgetInstance->RemoveFromParent();
		HUDWidgetInstance = nullptr;
	}

	if (GameOverWidgetInstance)
	{
		GameOverWidgetInstance->RemoveFromParent();
		GameOverWidgetInstance = nullptr;
	}

	if (GameClearWidgetInstance)
	{
		GameClearWidgetInstance->RemoveFromParent();
		GameClearWidgetInstance = nullptr;
	}
}

void AT10MenuPlayerController::RetryGame()
{
	UGameplayStatics::OpenLevel(
		GetWorld(),
		FName(TEXT("Stage1")));
}
