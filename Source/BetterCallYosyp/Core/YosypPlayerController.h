#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "YosypPlayerController.generated.h"

/** Контролер гравця. Поки лише підключає тестові консольні команди (UYosypCheatManager). */
UCLASS()
class BETTERCALLYOSYP_API AYosypPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AYosypPlayerController();
};
