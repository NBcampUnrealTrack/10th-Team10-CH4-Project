#include "GameMode/T10MenuGameMode.h"
#include "Controller/T10MenuPlayerController.h"

AT10MenuGameMode::AT10MenuGameMode()
{
	PlayerControllerClass = AT10MenuPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
}

