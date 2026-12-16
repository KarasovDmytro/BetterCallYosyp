#include "Core/YosypCheatManager.h"

#include "BetterCallYosyp.h"
#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "EngineUtils.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Production/YosypEquipmentBase.h"
#include "World/YosypTimeSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/YosypInventoryComponent.h"

UYosypInventoryComponent* UYosypCheatManager::GetInventory() const
{
	const APawn* Pawn = GetOuterAPlayerController()->GetPawn();
	return Pawn ? Pawn->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
}

UYosypWalletComponent* UYosypCheatManager::GetWallet() const
{
	const APawn* Pawn = GetOuterAPlayerController()->GetPawn();
	return Pawn ? Pawn->FindComponentByClass<UYosypWalletComponent>() : nullptr;
}

void UYosypCheatManager::YosypGiveItem(FName ItemId, int32 Count)
{
	if (UYosypInventoryComponent* Inventory = GetInventory())
	{
		const int32 Added = Inventory->AddItem(ItemId, Count);
		UE_LOG(LogYosyp, Log, TEXT("YosypGiveItem: added %d of %d %s"), Added, Count, *ItemId.ToString());
	}
}

void UYosypCheatManager::YosypGiveMoney(int32 Amount)
{
	if (UYosypWalletComponent* Wallet = GetWallet())
	{
		Wallet->AddMoney(Amount);
	}
}

void UYosypCheatManager::YosypClearInventory()
{
	if (UYosypInventoryComponent* Inventory = GetInventory())
	{
		Inventory->Clear();
	}
}

void UYosypCheatManager::YosypListItems()
{
	for (const FName& Id : UYosypDataLibrary::GetAllItemIds())
	{
		UE_LOG(LogYosyp, Log, TEXT("  %s — %s"), *Id.ToString(), *UYosypDataLibrary::GetItemDisplayName(Id).ToString());
	}
}

void UYosypCheatManager::YosypFinishProduction()
{
	AYosypEquipmentBase::FinishAllInWorld(GetWorld());
}

void UYosypCheatManager::YosypResetClients()
{
	for (TActorIterator<AYosypClient> It(GetWorld()); It; ++It)
	{
		It->ResetCooldown();
	}
}

void UYosypCheatManager::YosypSetTime(float Hour)
{
	if (UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		Time->SetHour(Hour);
	}
}

void UYosypCheatManager::YosypEndDay()
{
	if (UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		Time->EndDay(/*bPassedOut*/ false);
	}
}

void UYosypCheatManager::YosypSetReputation(int32 Value)
{
	if (UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(GetWorld()))
	{
		Reputation->SetReputation(Value);
	}
}

void UYosypCheatManager::YosypOrder(FName ClientId, FName Product)
{
	UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(GetWorld());
	const int32 Id = Orders ? Orders->AddOrder(ClientId, Product) : INDEX_NONE;
	UE_CLOG(Id == INDEX_NONE, LogYosyp, Warning, TEXT("YosypOrder: cannot order for '%s' (unknown client or already has an order)"),
		*ClientId.ToString());
}
