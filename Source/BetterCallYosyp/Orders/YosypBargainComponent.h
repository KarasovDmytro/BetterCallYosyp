#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Orders/YosypOrderTypes.h"
#include "YosypBargainComponent.generated.h"

class AYosypClient;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FYosypBargainFinishedSignature, AYosypClient*, Client, FName, Product,
	int32, Price, EYosypBargainResult, Result);

/**
 * Розмова й торг з клієнтом (F-03.3, F-03.4) — компонент на Йосипі.
 * E на клієнта з напоєм у руці відкриває діалог із трьома варіантами ціни (клавіші 1–3):
 * «по-сусідськи» (дешевше, +репутація за замовлення), «як у всіх», «задерти» (дорожче, клієнт може відмовитися).
 * Усі ціни обмежені бюджетом клієнта; шанс на завищену ціну росте з репутацією (Bargain* у Data/Balance.csv).
 * Якщо в клієнта є замовлення — це доставка: вчасно/із запізненням/не той напій змінюють репутацію (F-04).
 * Без замовлення — звичайний продаж «з рук», без впливу на репутацію.
 * Діалог закривається, якщо відійти, сховати пляшку або натиснути E ще раз.
 */
UCLASS(ClassGroup = (Yosyp), meta = (BlueprintSpawnableComponent))
class BETTERCALLYOSYP_API UYosypBargainComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYosypBargainComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Ціни й шанс для клієнта, напою й репутації. */
	static FYosypBargainOffer MakeOffer(FName ClientId, FName Product, int32 Reputation, int32 Quality = 0);

	/** Почати торг за напій у руці. Повертає false, якщо продати не можна. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Bargain")
	bool StartBargain(AYosypClient* Client);

	/**
	 * Вибрати варіант ціни. Roll у [0,1) — кидок для «задерти» (для тестів); від'ємний — випадковий.
	 * Повертає None, якщо вибір неможливий (діалог закритий, у клієнта немає стільки грошей тощо).
	 */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Bargain")
	EYosypBargainResult Choose(EYosypBargainOption Option, float Roll = -1.f);

	UFUNCTION(BlueprintCallable, Category = "Yosyp|Bargain")
	void Cancel();

	UFUNCTION(BlueprintPure, Category = "Yosyp|Bargain")
	bool IsOpen() const { return Client != nullptr; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Bargain")
	AYosypClient* GetClient() const { return Client; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Bargain")
	FName GetProduct() const { return Product; }

	/** Якість напою, що продається (F-01.5). */
	int32 GetQuality() const { return Quality; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Bargain")
	const FYosypBargainOffer& GetOffer() const { return Offer; }

	/** Доставка замовлення, а не продаж «з рук». */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Bargain")
	bool IsForOrder() const { return OrderId != INDEX_NONE; }

	/** Що було замовлено (якщо це доставка). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Bargain")
	FName GetOrderedProduct() const { return OrderedProduct; }

	/** Приніс не те, що замовлено (F-03, крайові випадки). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Bargain")
	bool IsWrongDrink() const { return IsForOrder() && Product != OrderedProduct; }

	/** Остання репліка клієнта після торгу і скільки секунд тому її сказано. */
	FText GetLastReply(float& OutAgeSeconds) const;

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Bargain")
	FYosypBargainFinishedSignature OnBargainFinished;

private:
	void SetReply(const FText& Reply);
	void Close();

	UPROPERTY(Transient)
	TObjectPtr<AYosypClient> Client;

	FName Product;
	int32 Quality = 0;
	FName OrderedProduct;
	int32 SlotIndex = INDEX_NONE;
	int32 OrderId = INDEX_NONE;
	FYosypBargainOffer Offer;

	FText LastReply;
	float LastReplyTime = -1000.f;
};
