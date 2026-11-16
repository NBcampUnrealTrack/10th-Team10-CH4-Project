#include "Controller/T10MenuPlayerController.h"
#include "Blueprint/UserWidget.h"

#include "UI/T10TitleWidget.h"
#include "UI/T10StageWidget.h"
#include "UI/T10HUDWidget.h"
#include "UI/T10GameOverWidget.h"
#include "UI/T10GameClearWidget.h"

AT10MenuPlayerController::AT10MenuPlayerController()
{
	bShowMouseCursor = true;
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