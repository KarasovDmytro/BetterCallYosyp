#include "Core/YosypCheatManager.h"

#include "HAL/IConsoleManager.h"

#include "Production/YosypRecipeBookSubsystem.h"
#include "World/YosypProperty.h"
#include "World/YosypPropertySubsystem.h"
#include "World/YosypPrologueSubsystem.h"

#include "BetterCallYosyp.h"
#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "EngineUtils.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Player/YosypHealthComponent.h"
#include "Police/YosypPolice.h"
#include "Police/YosypYard.h"
#include "Engine/World.h"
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

void UYosypCheatManager::YosypGiveItem(FName ItemId, int32 Count, int32 Quality)
{
	if (UYosypInventoryComponent* Inventory = GetInventory())
	{
		const int32 Added = Inventory->AddItem(ItemId, Count, Quality);
		UE_LOG(LogYosyp, Log, TEXT("YosypGiveItem: added %d of %d %s"), Added, Count, *ItemId.ToString());
	}
}

void UYosypCheatManager::YosypHud(const FString& Style)
{
	const bool bClassic = Style.Equals(TEXT("Classic"), ESearchCase::IgnoreCase) || Style == TEXT("0");
	if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("yosyp.HUD")))
	{
		Variable->Set(bClassic ? 0 : 1, ECVF_SetByConsole);
	}
	UE_LOG(LogYosyp, Log, TEXT("HUD: %s"), bClassic ? TEXT("classic text") : TEXT("retro UMG"));
}

void UYosypCheatManager::YosypLearnRecipes()
{
	if (UYosypRecipeBookSubsystem* Book = UYosypRecipeBookSubsystem::Get(GetOuterAPlayerController()))
	{
		for (const FName Id : UYosypDataLibrary::GetAllRecipeIds())
		{
			Book->Discover(Id);
		}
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
		UE_LOG(LogYosyp, Log, TEXT("  %s - %s"), *Id.ToString(), *UYosypDataLibrary::GetItemDisplayName(Id).ToString());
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
		Time->EndDay(EYosypDayEndReason::Slept);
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

void UYosypCheatManager::YosypSpawnPolice(float Distance)
{
	const APawn* Pawn = GetOuterAPlayerController()->GetPawn();
	if (!Pawn)
	{
		return;
	}
	const FVector Forward = Pawn->GetActorForwardVector().GetSafeNormal2D();
	const FVector Location = Pawn->GetActorLocation() + Forward * Distance + FVector(0.f, 0.f, 20.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	GetWorld()->SpawnActor<AYosypPolice>(Location, (-Forward).Rotation(), Params);
}

void UYosypCheatManager::YosypSpawnYard(float HalfSize)
{
	const APawn* Pawn = GetOuterAPlayerController()->GetPawn();
	if (!Pawn)
	{
		return;
	}
	if (AYosypYard* Yard = GetWorld()->SpawnActor<AYosypYard>(Pawn->GetActorLocation(), FRotator::ZeroRotator))
	{
		Yard->SetExtent(FVector(HalfSize, HalfSize, 300.f));
	}
}

void UYosypCheatManager::YosypSpawnProperty(FName PropertyId, float HalfX, float HalfY)
{
	const APawn* Pawn = GetOuterAPlayerController()->GetPawn();
	if (!Pawn)
	{
		return;
	}
	const FRotator Facing(0.f, Pawn->GetActorRotation().Yaw, 0.f);
	const float Feet = Pawn->GetActorLocation().Z - Pawn->GetSimpleCollisionHalfHeight();
	FVector Center = Pawn->GetActorLocation() + Facing.Vector() * (HalfX + 100.f);
	Center.Z = Feet + 150.f;
	if (AYosypProperty* Property = GetWorld()->SpawnActor<AYosypProperty>(Center, Facing))
	{
		Property->Setup(PropertyId, FVector(HalfX, HalfY, 150.f));
	}
}

void UYosypCheatManager::YosypOwnProperty(FName PropertyId)
{
	if (UYosypPropertySubsystem* Properties = UYosypPropertySubsystem::Get(GetOuterAPlayerController()))
	{
		Properties->SetOwned(PropertyId, true);
	}
}

void UYosypCheatManager::YosypStartPrologue()
{
	if (UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(GetOuterAPlayerController()))
	{
		Prologue->Begin();
	}
}

void UYosypCheatManager::YosypSkipPrologue()
{
	if (UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(GetOuterAPlayerController()))
	{
		Prologue->Skip();
	}
}

void UYosypCheatManager::YosypSetHealth(int32 Value)
{
	const APawn* Pawn = GetOuterAPlayerController()->GetPawn();
	UYosypHealthComponent* Health = Pawn ? Pawn->FindComponentByClass<UYosypHealthComponent>() : nullptr;
	if (Health && Value > 0)
	{
		Health->RestoreFull();
		Health->ApplyDamage(Health->GetMaxHealth() - Value, EYosypDamageSource::Client);
	}
}
