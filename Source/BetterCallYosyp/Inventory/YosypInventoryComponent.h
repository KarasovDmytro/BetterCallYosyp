#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Inventory/YosypItemTypes.h"
#include "YosypInventoryComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FYosypInventoryChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYosypSelectedSlotChangedSignature, int32, NewIndex);

/**
 * Інвентар Йосипа: фіксована кількість слотів, у кожному стопка однакових предметів.
 * Кількість слотів — ключ InventorySlots у Data/Balance.csv, розмір стопки — MaxStack у Data/Items.csv.
 * Вибраний слот — це те, що Йосип тримає в руці (колесо миші, GDD 4.3).
 */
UCLASS(ClassGroup = (Yosyp), meta = (BlueprintSpawnableComponent))
class BETTERCALLYOSYP_API UYosypInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYosypInventoryComponent();

	UFUNCTION(BlueprintPure, Category = "Yosyp|Inventory")
	int32 GetNumSlots() const { return Slots.Num(); }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Inventory")
	const TArray<FYosypItemStack>& GetSlots() const { return Slots; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Inventory")
	FYosypItemStack GetSlot(int32 Index) const;

	/** Скільки штук предмета з такою якістю ще поміститься. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Inventory")
	int32 GetRoomFor(FName ItemId, int32 Quality = 0) const;

	/** Скільки штук предмета є (будь-якої якості). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Inventory")
	int32 CountItem(FName ItemId) const;

	/** Додає скільки поміститься: спершу в наявні стопки, потім у порожні слоти. Повертає, скільки додано. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Inventory")
	int32 AddItem(FName ItemId, int32 Count, int32 Quality = 0);

	/** Забирає Count штук предмета (будь-якої якості). Якщо стільки немає, нічого не забирає й повертає false. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Inventory")
	bool RemoveItem(FName ItemId, int32 Count);

	/** Забирає до Count штук зі слота. Повертає, скільки забрано. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Inventory")
	int32 RemoveFromSlot(int32 Index, int32 Count);

	UFUNCTION(BlueprintCallable, Category = "Yosyp|Inventory")
	void Clear();

	/** Відновити зі збереження (F-09). Зайві слоти відкидаються, відсутні — порожні. */
	void RestoreState(const TArray<FYosypItemStack>& InSlots, int32 InSelectedIndex);

	// --- Предмет у руці ---

	UFUNCTION(BlueprintPure, Category = "Yosyp|Inventory")
	int32 GetSelectedIndex() const { return SelectedIndex; }

	/** Стопка у вибраному слоті; порожня, якщо руки вільні. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Inventory")
	FYosypItemStack GetSelectedStack() const { return GetSlot(SelectedIndex); }

	UFUNCTION(BlueprintCallable, Category = "Yosyp|Inventory")
	void SelectSlot(int32 Index);

	/** Гортає слоти по колу: +1 — наступний, -1 — попередній. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Inventory")
	void SelectNext(int32 Direction);

	/** Будь-яка зміна вмісту слотів. */
	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Inventory")
	FYosypInventoryChangedSignature OnInventoryChanged;

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Inventory")
	FYosypSelectedSlotChangedSignature OnSelectedSlotChanged;

protected:
	virtual void InitializeComponent() override;

private:
	static int32 GetMaxStack(FName ItemId);

	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Inventory")
	TArray<FYosypItemStack> Slots;

	UPROPERTY(VisibleInstanceOnly, Category = "Yosyp|Inventory")
	int32 SelectedIndex = 0;
};
