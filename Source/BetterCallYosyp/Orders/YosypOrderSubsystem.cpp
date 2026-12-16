#include "Orders/YosypOrderSubsystem.h"

#include "BetterCallYosyp.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Production/YosypRecipeBookSubsystem.h"
#include "World/YosypTimeSubsystem.h"
#include "World/YosypPrologueSubsystem.h"

UYosypOrderSubsystem* UYosypOrderSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypOrderSubsystem>() : nullptr;
}

bool UYosypOrderSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UYosypOrderSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UYosypOrderSubsystem, STATGROUP_Tickables);
}

void UYosypOrderSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Random.GenerateNewSeed();
	// Замовлення першого дня — на першому тіку, коли репутація й клієнти вже ініціалізовані.
	bNeedsGeneration = true;
}

float UYosypOrderSubsystem::GetPeriodStart(EYosypDayPeriod Period) const
{
	switch (Period)
	{
	case EYosypDayPeriod::Morning: return UYosypDataLibrary::GetBalanceValue(TEXT("DayStartHour"), 6.f);
	case EYosypDayPeriod::Day:     return UYosypDataLibrary::GetBalanceValue(TEXT("DayPeriodStart"), 11.f);
	case EYosypDayPeriod::Evening: return UYosypDataLibrary::GetBalanceValue(TEXT("EveningPeriodStart"), 17.f);
	default:                       return UYosypDataLibrary::GetBalanceValue(TEXT("NightPeriodStart"), 22.f);
	}
}

float UYosypOrderSubsystem::GetPeriodEnd(EYosypDayPeriod Period) const
{
	switch (Period)
	{
	case EYosypDayPeriod::Morning: return GetPeriodStart(EYosypDayPeriod::Day);
	case EYosypDayPeriod::Day:     return GetPeriodStart(EYosypDayPeriod::Evening);
	case EYosypDayPeriod::Evening: return GetPeriodStart(EYosypDayPeriod::Night);
	default:                       return UYosypDataLibrary::GetBalanceValue(TEXT("DayEndHour"), 26.f);
	}
}

void UYosypOrderSubsystem::GenerateForDay(bool bKeepExisting)
{
	bNeedsGeneration = false;
	if (!bKeepExisting)
	{
		Orders.Reset();
		CompletedToday = 0;
		FailedToday = 0;
		LastReceivedId = INDEX_NONE;
	}

	// Кандидати: клієнти на рівні, які вже знають Йосипа. Один клієнт — одне замовлення на день.
	TArray<FName> Candidates;
	for (TActorIterator<AYosypClient> It(GetWorld()); It; ++It)
	{
		const FName Id = It->GetClientId();
		const bool bHadOrderToday = Orders.ContainsByPredicate([Id](const FYosypOrder& Order) { return Order.ClientId == Id; });
		if (It->IsUnlocked() && UYosypDataLibrary::FindClient(Id) && !bHadOrderToday)
		{
			Candidates.AddUnique(It->GetClientId());
		}
	}
	for (int32 Index = Candidates.Num() - 1; Index > 0; --Index)
	{
		Candidates.Swap(Index, Random.RandRange(0, Index));
	}

	const int32 PerDay = FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("OrdersPerDay"), 3.f));
	for (int32 Index = 0; Index < FMath::Min(PerDay, Candidates.Num()); ++Index)
	{
		const FYosypClientRow* Client = UYosypDataLibrary::FindClient(Candidates[Index]);
		const float DayStart = GetPeriodStart(EYosypDayPeriod::Morning);
		const float Lead = UYosypDataLibrary::GetBalanceValue(TEXT("OrderLeadHours"), 3.f);
		AddOrder(Candidates[Index], NAME_None, FMath::Max(DayStart, GetPeriodStart(Client->Period) - Lead));
	}
	UE_LOG(LogYosyp, Log, TEXT("Orders for the day: %d (candidates %d)"), Orders.Num(), Candidates.Num());
	OnOrdersChanged.Broadcast();
}

int32 UYosypOrderSubsystem::AddScriptedOrder(FName ClientId, FName Product)
{
	bNeedsGeneration = false; // випадкові замовлення дня — після прологу
	bAddingScripted = true;
	const int32 Id = AddOrder(ClientId, Product, -1.f);
	bAddingScripted = false;
	return Id;
}

int32 UYosypOrderSubsystem::AddOrder(FName ClientId, FName Product, float ArriveHour)
{
	if (bNeedsGeneration)
	{
		GenerateForDay();
	}
	const FYosypClientRow* Client = UYosypDataLibrary::FindClient(ClientId);
	if (!Client || FindActiveOrder(ClientId))
	{
		return INDEX_NONE;
	}

	if (Product.IsNone())
	{
		// Найчастіше — улюблений напій; інколи будь-який інший (F-04: гравець, що знає вподобання, у виграші).
		// Замовляють лише те, що Йосип уміє варити (F-02: записник рецептів).
		const UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(this);
		TArray<FName> Products;
		for (const FName ItemId : UYosypDataLibrary::GetAllItemIds())
		{
			const FYosypItemRow* Item = UYosypDataLibrary::FindItemRow(ItemId);
			if (Item && Item->Category == EYosypItemCategory::Product && (!Book || Book->IsProductKnown(ItemId)))
			{
				Products.Add(ItemId);
			}
		}
		const bool bFavoriteKnown = Products.Contains(Client->Favorite);
		Product = Client->Favorite;
		if (Products.Num() > 0 && (!bFavoriteKnown || Random.FRand() >= UYosypDataLibrary::GetBalanceValue(TEXT("OrderFavoriteChance"), 0.7f)))
		{
			Product = Products[Random.RandRange(0, Products.Num() - 1)];
		}
	}

	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	const float Now = Time ? Time->GetHour() : 0.f;
	const float PeriodStart = GetPeriodStart(Client->Period);

	FYosypOrder& Order = Orders.AddDefaulted_GetRef();
	Order.Id = NextId++;
	Order.ClientId = ClientId;
	Order.Product = Product;
	Order.ArriveHour = ArriveHour < 0.f ? Now : ArriveHour;
	Order.ExpireHour = GetPeriodEnd(Client->Period);
	Order.DeadlineHour = FMath::Min(Order.ExpireHour,
		FMath::Max(PeriodStart, Order.ArriveHour) + UYosypDataLibrary::GetBalanceValue(TEXT("OrderOnTimeHours"), 3.f));
	if (bAddingScripted)
	{
		// Замовлення за сценарієм не згорає і не запізнюється, хоч би котра була година (чит часу, довгий пролог).
		Order.ExpireHour = Order.DeadlineHour = UYosypDataLibrary::GetBalanceValue(TEXT("DayEndHour"), 26.f);
	}
	Order.State = EYosypOrderState::Waiting;
	UE_LOG(LogYosyp, Log, TEXT("Order #%d: %s wants %s (arrives %.1f, on time until %.1f, expires %.1f)"),
		Order.Id, *ClientId.ToString(), *Product.ToString(), Order.ArriveHour, Order.DeadlineHour, Order.ExpireHour);

	const int32 Id = Order.Id;
	if (ArriveHour < 0.f)
	{
		Tick(0.f); // надходить одразу
	}
	OnOrdersChanged.Broadcast();
	return Id;
}

void UYosypOrderSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	if (!Time || Time->IsShowingSummary())
	{
		return;
	}
	if (bNeedsGeneration && !UYosypPrologueSubsystem::IsRunning(this))
	{
		GenerateForDay();
	}
	const float Now = Time->GetHour();

	bool bChanged = false;
	for (FYosypOrder& Order : Orders)
	{
		if (Order.State == EYosypOrderState::Waiting && Now >= Order.ArriveHour && Now < Order.ExpireHour)
		{
			Order.State = EYosypOrderState::Active;
			Order.bReceived = true;
			LastReceivedId = Order.Id;
			LastReceivedTime = GetWorld()->GetTimeSeconds();
			bChanged = true;
			OnOrderReceived.Broadcast(Order);
		}
		else if (Order.State != EYosypOrderState::Completed && Order.State != EYosypOrderState::Failed && Now >= Order.ExpireHour)
		{
			// Клієнт пішов додому, так і не дочекавшись (або замовлення взагалі не встигло надійти).
			if (Order.State == EYosypOrderState::Active)
			{
				FailAndPenalize(Order, TEXT("client left"));
			}
			else
			{
				Order.State = EYosypOrderState::Failed;
			}
			bChanged = true;
		}
	}
	if (bChanged)
	{
		OnOrdersChanged.Broadcast();
	}
}

TArray<FYosypOrder> UYosypOrderSubsystem::GetVisibleOrders() const
{
	TArray<FYosypOrder> Result;
	for (const FYosypOrder& Order : Orders)
	{
		if (Order.bReceived)
		{
			Result.Add(Order);
		}
	}
	return Result;
}

const FYosypOrder* UYosypOrderSubsystem::FindActiveOrder(FName ClientId) const
{
	return Orders.FindByPredicate([ClientId](const FYosypOrder& Order) { return Order.IsActive() && Order.ClientId == ClientId; });
}

const FYosypOrder* UYosypOrderSubsystem::FindOrder(int32 OrderId) const
{
	return Orders.FindByPredicate([OrderId](const FYosypOrder& Order) { return Order.Id == OrderId; });
}

bool UYosypOrderSubsystem::IsOnTime(const FYosypOrder& Order) const
{
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	return !Time || Time->GetHour() <= Order.DeadlineHour;
}

void UYosypOrderSubsystem::CompleteOrder(int32 OrderId)
{
	FYosypOrder* Order = Orders.FindByPredicate([OrderId](const FYosypOrder& O) { return O.Id == OrderId; });
	if (Order && Order->IsActive())
	{
		Order->State = EYosypOrderState::Completed;
		++CompletedToday;
		UE_LOG(LogYosyp, Log, TEXT("Order #%d completed"), OrderId);
		OnOrdersChanged.Broadcast();
	}
}

void UYosypOrderSubsystem::FailOrder(int32 OrderId)
{
	FYosypOrder* Order = Orders.FindByPredicate([OrderId](const FYosypOrder& O) { return O.Id == OrderId; });
	if (Order && Order->IsActive())
	{
		Order->State = EYosypOrderState::Failed;
		++FailedToday;
		UE_LOG(LogYosyp, Log, TEXT("Order #%d failed"), OrderId);
		OnOrdersChanged.Broadcast();
	}
}

void UYosypOrderSubsystem::FailAndPenalize(FYosypOrder& Order, const TCHAR* Reason)
{
	Order.State = EYosypOrderState::Failed;
	++FailedToday;
	if (UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this))
	{
		Reputation->AddFromBalance(TEXT("RepOrderMissed"), FString::Printf(TEXT("order #%d missed: %s"), Order.Id, Reason));
	}
}

void UYosypOrderSubsystem::ExpireAll()
{
	for (FYosypOrder& Order : Orders)
	{
		if (Order.State == EYosypOrderState::Active)
		{
			FailAndPenalize(Order, TEXT("day ended"));
		}
		else if (Order.State == EYosypOrderState::Waiting)
		{
			Order.State = EYosypOrderState::Failed;
		}
	}
	OnOrdersChanged.Broadcast();
}

const FYosypOrder* UYosypOrderSubsystem::GetLastReceived(float& OutWorldTime) const
{
	OutWorldTime = LastReceivedTime;
	return FindOrder(LastReceivedId);
}

void UYosypOrderSubsystem::RestoreState(const TArray<FYosypOrder>& InOrders, int32 InNextId, int32 InCompletedToday, int32 InFailedToday)
{
	bNeedsGeneration = false;
	Orders = InOrders;
	NextId = FMath::Max(InNextId, 1);
	CompletedToday = InCompletedToday;
	FailedToday = InFailedToday;
	LastReceivedId = INDEX_NONE;
	OnOrdersChanged.Broadcast();
}
