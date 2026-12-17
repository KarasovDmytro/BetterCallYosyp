#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YosypCellarMoldSubsystem.generated.h"

class AYosypMoldPatch;
class AYosypProperty;

/**
 * Підвальна пліснява (грибниця): іноді з'являється на стінах підвалу (PropertyId = "Basement").
 * Не більше MaxActivePatches одночасно; при настанні нового дня зішкрябані плями прибираються,
 * а на вільних місцях з'являються 0–2 нові. Нашкребти = 1x дріжджі.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypCellarMoldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxActivePatches = 2;

	static UYosypCellarMoldSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Оновити плісняву на початку нового дня: прибрати зішкрябані й заспавнити 0–2 нові (до MaxActivePatches). */
	void RefreshForNewDay(int32 Day);

	/** Детерміновано додати 1 пляму на вільну стіну підвалу (якщо < MaxActivePatches). */
	AYosypMoldPatch* SpawnOnePatch();

	/** Видалити всі відстежувані плями підвалу (тести). */
	void ClearAllPatches();

	/** Кількість активних (незішкрябаних) плям у підвалі. */
	int32 GetActivePatchCount() const;

private:
	UFUNCTION()
	void HandleDayStarted(int32 Day);

	UFUNCTION()
	void HandlePropertyBought(FName PropertyId);

	void PrunePatches();
	AYosypProperty* FindBasementProperty() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AYosypMoldPatch>> TrackedPatches;

	int32 LastRefreshedDay = 1;
};
