#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CheatManager.h"
#include "YosypCheatManager.generated.h"

class UYosypInventoryComponent;
class UYosypWalletComponent;

/**
 * Консольні команди для тестування (консоль — клавіша `). У Shipping-збірці їх немає.
 * Приклад: YosypGiveItem Sugar 5, YosypGiveMoney 100.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypCheatManager : public UCheatManager
{
	GENERATED_BODY()

public:
	/** Додати предмет в інвентар: YosypGiveItem <ID> [кількість] [якість 1–5] */
	UFUNCTION(Exec)
	void YosypGiveItem(FName ItemId, int32 Count = 1, int32 Quality = 0);

	/** Додати гроші: YosypGiveMoney <сума> */
	UFUNCTION(Exec)
	void YosypGiveMoney(int32 Amount);

	/** Очистити інвентар. */
	UFUNCTION(Exec)
	void YosypClearInventory();

	/** Миттєво завершити бродіння й перегін на всьому обладнанні рівня. */
	UFUNCTION(Exec)
	void YosypFinishProduction();

	/** Зняти паузу після покупки в усіх клієнтів. */
	UFUNCTION(Exec)
	void YosypResetClients();

	/** Перевести годинник: YosypSetTime 22 (або 22.5 = 22:30, 1 = 1:00 ночі). */
	UFUNCTION(Exec)
	void YosypSetTime(float Hour);

	/** Завершити день одразу (як сон на ліжку). */
	UFUNCTION(Exec)
	void YosypEndDay();

	/** Встановити репутацію: YosypSetReputation 50 */
	UFUNCTION(Exec)
	void YosypSetReputation(int32 Value);

	/** Замовлення одразу на телефон: YosypOrder Mykhailo [Samohon]. Без напою — улюблений клієнта. */
	UFUNCTION(Exec)
	void YosypOrder(FName ClientId, FName Product = NAME_None);

	/**
	 * Поставити поліцейського на Distance см перед Йосипом обличчям до нього (лише до кінця сесії, карта не змінюється):
	 * YosypSpawnPolice [1000]
	 */
	UFUNCTION(Exec)
	void YosypSpawnPolice(float Distance = 1000.f);

	/** Двір-сховок з центром там, де стоїть Йосип: YosypSpawnYard [400] (половина розміру, см). */
	UFUNCTION(Exec)
	void YosypSpawnYard(float HalfSize = 400.f);

	/** Встановити здоров'я: YosypSetHealth 30 (0 не приймається — для перевірки арешту бийся з поліцією). */
	UFUNCTION(Exec)
	void YosypSetHealth(int32 Value);

	/** Вивести в лог усі ID предметів. */
	UFUNCTION(Exec)
	void YosypListItems();

	/** Відкрити всі рецепти в записнику (F-02). */
	UFUNCTION(Exec)
	void YosypLearnRecipes();

private:
	UYosypInventoryComponent* GetInventory() const;
	UYosypWalletComponent* GetWallet() const;
};
