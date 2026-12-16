#include "Core/YosypGameMode.h"

#include "Core/YosypPlayerController.h"
#include "Player/YosypCharacter.h"
#include "UI/YosypHUD.h"

AYosypGameMode::AYosypGameMode()
{
	DefaultPawnClass = AYosypCharacter::StaticClass();
	HUDClass = AYosypHUD::StaticClass();
	PlayerControllerClass = AYosypPlayerController::StaticClass();
}
