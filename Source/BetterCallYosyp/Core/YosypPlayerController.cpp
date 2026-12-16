#include "Core/YosypPlayerController.h"

#include "Core/YosypCheatManager.h"

AYosypPlayerController::AYosypPlayerController()
{
	CheatClass = UYosypCheatManager::StaticClass();
}
