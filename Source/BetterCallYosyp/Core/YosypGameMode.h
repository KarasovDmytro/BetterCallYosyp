#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "YosypGameMode.generated.h"

/** Основний режим гри: гравець — Йосип від першої особи. */
UCLASS()
class BETTERCALLYOSYP_API AYosypGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AYosypGameMode();
};
