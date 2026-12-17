#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/YosypInteractable.h"
#include "YosypMoldPatch.generated.h"

class UStaticMeshComponent;

/**
 * Пліснява на стіні халупи (пролог, F-08): «дріжджі» Йосип не знаходить, а нашкрібає зі стіни.
 * E — отримати дріжджі (раз), на екрані — коментар. Створюється з коду, на карту не ставиться.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypMoldPatch : public AActor, public IYosypInteractable
{
	GENERATED_BODY()

public:
	AYosypMoldPatch();

	virtual FText GetInteractionPrompt_Implementation(APawn* Interactor) const override;
	virtual bool CanInteract_Implementation(APawn* Interactor) const override;
	virtual void Interact_Implementation(APawn* Interactor) override;

	bool IsScraped() const { return bScraped; }
	bool IsUsingArt() const { return bUsingArt; }

	/** Поставити пляму в конкретній точці й орієнтації (+X — від стіни). */
	static AYosypMoldPatch* SpawnAt(UWorld* World, const FVector& Location, const FRotator& Rotation);

	/** Поставити пляму на найближчу стіну біля точки (пошук променями в чотири боки). */
	static AYosypMoldPatch* SpawnOnWallNear(UWorld* World, const FVector& Origin, const AActor* Ignore);

protected:
	virtual void BeginPlay() override;

private:
	void ApplyArt();

	UPROPERTY(VisibleAnywhere, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Mesh;

	bool bScraped = false;
	bool bUsingArt = false;
	bool bArtApplied = false;
};
