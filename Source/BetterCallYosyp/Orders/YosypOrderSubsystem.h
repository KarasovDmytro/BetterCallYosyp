#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Orders/YosypOrderTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/YosypTimeTypes.h"
#include "YosypOrderSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FYosypOrderReceivedSignature, const FYosypOrder&, Order);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FYosypOrdersChangedSignature);

/**
 * Замовлення на телефоні (F-03.2).
 * На початку кожного дня кілька клієнтів, що є на рівні й уже знають Йосипа (MinReputation),
 * замовляють по пляшці: найчастіше улюблений напій (OrderFavoriteChance), інколи інший.
 * Замовлення надходить за OrderLeadHours до періоду доби клієнта; вчасно — до OrderOnTimeHours від початку періоду;
 * із запізненням (штраф до репутації) — поки клієнт ще на місці; після цього замовлення провалено.
 * Доставка й торг — UYosypBargainComponent; тут лише список замовлень і їхні стани.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypOrderSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UYosypOrderSubsystem* Get(const UObject* WorldContext);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Усі замовлення поточного дня (включно з тими, що ще не надійшли). */
	const TArray<FYosypOrder>& GetOrders() const { return Orders; }

	/** Замовлення, що вже на телефоні (активні й закриті сьогодні), для екрана телефону. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Orders")
	TArray<FYosypOrder> GetVisibleOrders() const;

	/** Активне замовлення клієнта або nullptr. */
	const FYosypOrder* FindActiveOrder(FName ClientId) const;

	const FYosypOrder* FindOrder(int32 OrderId) const;

	/** Чи вчасно доставити замовлення зараз. */
	bool IsOnTime(const FYosypOrder& Order) const;

	/** Скласти замовлення на новий день. Викликається на старті гри й з UYosypTimeSubsystem::StartNextDay. */
	void GenerateForDay(bool bKeepExisting = false);

	/** Замовлення за сценарієм (пролог): надходить одразу, без випадкового набору дня. */
	int32 AddScriptedOrder(FName ClientId, FName Product);

	/**
	 * Додати замовлення вручну (чит, тести, пролог F-08). ArriveHour < 0 — надходить одразу.
	 * Product = NAME_None — улюблений напій клієнта. Повертає Id або INDEX_NONE.
	 */
	int32 AddOrder(FName ClientId, FName Product = NAME_None, float ArriveHour = -1.f);

	/** Доставлено й оплачено. Репутацію нараховує той, хто викликає (торг). */
	void CompleteOrder(int32 OrderId);

	/** Провалено. Репутацію знімає той, хто викликає. */
	void FailOrder(int32 OrderId);

	/** Відновити зі збереження (F-09); замовлення дня вже не генеруються. */
	void RestoreState(const TArray<FYosypOrder>& InOrders, int32 InNextId, int32 InCompletedToday, int32 InFailedToday);

	int32 GetNextId() const { return NextId; }

	/** Кінець дня: усе недоставлене провалено (−RepOrderMissed). */
	void ExpireAll();

	UFUNCTION(BlueprintPure, Category = "Yosyp|Orders")
	int32 GetCompletedToday() const { return CompletedToday; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Orders")
	int32 GetFailedToday() const { return FailedToday; }

	/** Останнє замовлення, що надійшло, і коли (реальний час світу) — для сповіщення на HUD. */
	const FYosypOrder* GetLastReceived(float& OutWorldTime) const;

	/** Нове замовлення з'явилося на телефоні. */
	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Orders")
	FYosypOrderReceivedSignature OnOrderReceived;

	/** Будь-яка зміна списку чи станів (клієнти перефарбовуються). */
	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Orders")
	FYosypOrdersChangedSignature OnOrdersChanged;

private:
	float GetPeriodStart(EYosypDayPeriod Period) const;
	float GetPeriodEnd(EYosypDayPeriod Period) const;
	void FailAndPenalize(FYosypOrder& Order, const TCHAR* Reason);

	TArray<FYosypOrder> Orders;
	int32 NextId = 1;
	bool bNeedsGeneration = false;
	bool bAddingScripted = false;
	int32 CompletedToday = 0;
	int32 FailedToday = 0;
	int32 LastReceivedId = INDEX_NONE;
	float LastReceivedTime = -1000.f;
	FRandomStream Random;
};
