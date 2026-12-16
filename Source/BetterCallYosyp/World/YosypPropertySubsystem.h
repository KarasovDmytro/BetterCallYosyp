#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YosypPropertySubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYosypPropertyBoughtSignature, FName, PropertyId);

/**
 * Власність Йосипа (F-07): якими місцями він володіє (на старті — з OwnedAtStart у Data/Properties.csv)
 * і яке обладнання з карти він забрав в інвентар (щоб після завантаження його там не було).
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypPropertySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypPropertySubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Property")
	bool IsOwned(FName PropertyId) const { return Owned.Contains(PropertyId); }

	void SetOwned(FName PropertyId, bool bOwned);

	/** Стартовий стан (нова гра, тести). */
	void ResetToDefaults();

	TArray<FName> GetOwned() const { return Owned.Array(); }

	/** Обладнання, розміщене на карті, забрали в інвентар. */
	void NoteRemovedLevelEquipment(FName ActorName) { RemovedLevelEquipment.Add(ActorName); }
	TArray<FName> GetRemovedLevelEquipment() const { return RemovedLevelEquipment.Array(); }

	/** Відновити зі збереження (F-09). Порожній список власності — старе збереження: лишити стартовий. */
	void RestoreState(const TArray<FName>& InOwned, const TArray<FName>& InRemovedLevelEquipment);

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Property")
	FYosypPropertyBoughtSignature OnPropertyBought;

private:
	TSet<FName> Owned;
	TSet<FName> RemovedLevelEquipment;
};
