#pragma once

#include "CoreMinimal.h"
#include "YosypOrderTypes.generated.h"

/** Стан замовлення (F-03, «Стани»). Доставка й торг — дія гравця, тому окремого стану «торг» немає. */
UENUM(BlueprintType)
enum class EYosypOrderState : uint8
{
	/** Ще не надійшло на телефон (надійде о ArriveHour). */
	Waiting,
	/** На телефоні, чекає доставки. */
	Active,
	/** Доставлено й оплачено. */
	Completed,
	/** Не доставлено до відходу клієнта або клієнт образився на торгу. */
	Failed
};

/** Замовлення з телефону (F-03.2): клієнт хоче пляшку конкретного напою. */
USTRUCT(BlueprintType)
struct BETTERCALLYOSYP_API FYosypOrder
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Order")
	int32 Id = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Order")
	FName ClientId;

	/** Замовлений напій (ID з Data/Items.csv). */
	UPROPERTY(BlueprintReadOnly, Category = "Order")
	FName Product;

	/** Коли замовлення з'являється на телефоні (година дня, після півночі > 24). */
	UPROPERTY(BlueprintReadOnly, Category = "Order")
	float ArriveHour = 0.f;

	/** До цієї години доставка вчасна. */
	UPROPERTY(BlueprintReadOnly, Category = "Order")
	float DeadlineHour = 0.f;

	/** Після цієї години клієнт іде додому, і замовлення провалено (кінець його періоду доби). */
	UPROPERTY(BlueprintReadOnly, Category = "Order")
	float ExpireHour = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Order")
	EYosypOrderState State = EYosypOrderState::Waiting;

	/** Чи встигло замовлення з'явитися на телефоні (інакше гравець про нього не знає). */
	UPROPERTY(BlueprintReadOnly, Category = "Order")
	bool bReceived = false;

	bool IsActive() const { return State == EYosypOrderState::Active; }
};

/** Варіанти ціни на торгу (формат торгу — рішення команди 16.12.2026). */
UENUM(BlueprintType)
enum class EYosypBargainOption : uint8
{
	/** «По-сусідськи»: дешевше, клієнт завжди згоден, за замовлення +репутація. */
	Neighborly,
	/** «Як у всіх»: базова ціна, клієнт завжди згоден. */
	Fair,
	/** «Задерти»: дорожче, клієнт може відмовитися; шанс росте з репутацією. */
	Greedy
};

/** Чим закінчився торг. */
UENUM(BlueprintType)
enum class EYosypBargainResult : uint8
{
	/** Торг не відбувся (немає пляшки, діалог закритий тощо). */
	None,
	Accepted,
	/** Клієнт відмовився від завищеної ціни. */
	Refused
};

/** Ціни трьох варіантів для конкретного клієнта й напою. Ціни вже обмежені бюджетом клієнта. */
USTRUCT(BlueprintType)
struct BETTERCALLYOSYP_API FYosypBargainOffer
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Bargain")
	int32 NeighborlyPrice = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Bargain")
	int32 FairPrice = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Bargain")
	int32 GreedyPrice = 0;

	/** Шанс, що клієнт погодиться на завищену ціну (0..1). */
	UPROPERTY(BlueprintReadOnly, Category = "Bargain")
	float GreedyChance = 0.f;

	/** Завищена ціна має сенс, лише якщо клієнт може заплатити більше за звичайну. */
	bool CanBeGreedy() const { return GreedyPrice > FairPrice; }

	bool IsValid() const { return FairPrice > 0; }

	int32 GetPrice(EYosypBargainOption Option) const
	{
		switch (Option)
		{
		case EYosypBargainOption::Neighborly: return NeighborlyPrice;
		case EYosypBargainOption::Greedy:     return GreedyPrice;
		default:                              return FairPrice;
		}
	}
};
