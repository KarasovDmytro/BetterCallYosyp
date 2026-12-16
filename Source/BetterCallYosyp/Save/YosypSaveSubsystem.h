#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "YosypSaveSubsystem.generated.h"

/**
 * Збереження прогресу (F-09): один слот, який пишуть і автозбереження (початок кожного дня), і меню паузи.
 * На старті гри, якщо збереження є, воно завантажується автоматично (на першому тіку, коли всі системи готові).
 * «Нова гра» в меню паузи видаляє збереження й перезапускає рівень.
 * Параметри командного рядка (автотести): -NoYosypAutoLoad вимикає автозавантаження,
 * -YosypSaveSlot=Name пише в інший слот, щоб не чіпати збереження гравця.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypSaveSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypSaveSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	UFUNCTION(BlueprintCallable, Category = "Yosyp|Save")
	bool SaveGame();

	/** Завантажити збереження в поточний світ. Повертає false, якщо його немає чи воно несумісне. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Save")
	bool LoadGame();

	UFUNCTION(BlueprintPure, Category = "Yosyp|Save")
	bool HasSave() const;

	UFUNCTION(BlueprintCallable, Category = "Yosyp|Save")
	void DeleteSave();

	/** Почати нову гру: видалити збереження й перезапустити рівень. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Save")
	void StartNewGame();

	/** Інший слот (автотести, щоб не чіпати збереження гравця). */
	void SetSlotName(const FString& InSlotName) { SlotName = InSlotName; }

	const FString& GetSlotName() const { return SlotName; }

private:
	FString SlotName = TEXT("Yosyp");
	bool bAutoLoadChecked = false;
};
