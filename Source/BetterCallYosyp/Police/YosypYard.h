#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YosypYard.generated.h"

class UBoxComponent;

/**
 * Двір, де можна сховатися від погоні (F-05.3). Невидима в грі зона-коробка, яку дизайнер ставить на рівні
 * й розтягує під двір. Якщо Йосип у дворі й жоден поліцейський його не бачить — погоня закінчується втечею.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypYard : public AActor
{
	GENERATED_BODY()

public:
	AYosypYard();

	/** Чи точка всередині двору. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Police")
	bool ContainsPoint(const FVector& Point) const;

	/** Чи актор у якомусь із дворів рівня. */
	static bool IsInAnyYard(const AActor* Actor);

	/** Розмір зони (половина ребра, см). */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Police")
	void SetExtent(const FVector& HalfExtent);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UBoxComponent> Area;
};
