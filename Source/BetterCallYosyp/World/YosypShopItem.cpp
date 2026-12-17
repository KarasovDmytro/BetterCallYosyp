#include "World/YosypShopItem.h"

#include "BetterCallYosyp.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypAudioSettings.h"
#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Materials/MaterialInterface.h"
#include "Core/YosypArtSettings.h"
#include "UObject/ConstructorHelpers.h"
#include "World/YosypPrologueSubsystem.h"
#include "World/YosypVendor.h"

#define LOCTEXT_NAMESPACE "YosypShopItem"

AYosypShopItem::AYosypShopItem()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
	}
	Mesh->SetRelativeScale3D(FVector(0.2f));

	ShopName = LOCTEXT("DefaultShop", "Магазин");
}

void AYosypShopItem::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	bool bTint = true;
	UYosypArtSettings::Apply(Mesh, {UYosypArtSettings::Key(TEXT("Shop"), ItemId), UYosypArtSettings::Key(TEXT("Item"), ItemId)}, bTint);
}

int32 AYosypShopItem::GetPrice() const
{
	const FYosypItemRow* Row = UYosypDataLibrary::FindItemRow(ItemId);
	return Row ? Row->BuyPrice : 0;
}

bool AYosypShopItem::CanInteract_Implementation(APawn* Interactor) const
{
	return GetPrice() > 0;
}

bool AYosypShopItem::IsMarketStall() const
{
	const FYosypItemRow* Row = UYosypDataLibrary::FindItemRow(ItemId);
	return Row && Row->Category == EYosypItemCategory::Ingredient;
}

FText AYosypShopItem::GetInteractionPrompt_Implementation(APawn* Interactor) const
{
	const FText Name = UYosypDataLibrary::GetItemDisplayName(ItemId);
	const int32 Price = GetPrice();
	const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this);
	const UYosypInventoryComponent* HeldInventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	if (Prologue && IsMarketStall() && HeldInventory && HeldInventory->GetSelectedStack().ItemId == TEXT("Pillow"))
	{
		return FText::Format(LOCTEXT("SellPillow", "{0}: продати подушку за {1} грн"), ShopName, UYosypPrologueSubsystem::GetPillowPrice());
	}
	if (Prologue && !Prologue->IsPurchaseAllowed(ItemId))
	{
		return FText::Format(LOCTEXT("PrologueLater", "{0}: {1} - потім, зараз потрібні пляшки"), ShopName, Name);
	}
	const UYosypWalletComponent* Wallet = Interactor ? Interactor->FindComponentByClass<UYosypWalletComponent>() : nullptr;
	const UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;

	if (Wallet && !Wallet->CanAfford(Price))
	{
		return FText::Format(LOCTEXT("NoMoney", "{0}: {1} - {2} грн (не вистачає грошей)"), ShopName, Name, Price);
	}
	if (Inventory && Inventory->GetRoomFor(ItemId) == 0)
	{
		return FText::Format(LOCTEXT("NoRoom", "{0}: {1} - {2} грн (немає місця)"), ShopName, Name, Price);
	}
	return FText::Format(LOCTEXT("Buy", "{0}: купити {1} за {2} грн"), ShopName, Name, Price);
}

void AYosypShopItem::Interact_Implementation(APawn* Interactor)
{
	UYosypWalletComponent* Wallet = Interactor ? Interactor->FindComponentByClass<UYosypWalletComponent>() : nullptr;
	UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	const int32 Price = GetPrice();
	UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this);
	if (Prologue && IsMarketStall() && Inventory && Inventory->GetSelectedStack().ItemId == TEXT("Pillow"))
	{
		if (Prologue->SellPillow(Interactor))
		{
			UYosypAudioSettings::Play2D(this, TEXT("Cash"));
			AYosypVendor::NotifyNearby(this, EYosypVendorReaction::Angry); // «Подушку? Мені?!»
		}
		return;
	}
	if (Prologue && !Prologue->IsPurchaseAllowed(ItemId))
	{
		return;
	}
	if (!Wallet || !Inventory || Inventory->GetRoomFor(ItemId) == 0)
	{
		return;
	}
	if (!Wallet->TrySpend(Price))
	{
		UYosypAudioSettings::Play2D(this, TEXT("Error"));
		AYosypVendor::NotifyNearby(this, EYosypVendorReaction::Angry); // а грошей нема
		return;
	}
	Inventory->AddItem(ItemId, 1);
	UYosypAudioSettings::Play2D(this, TEXT("Cash"));
	AYosypVendor::NotifyNearby(this, EYosypVendorReaction::Talk);
	UE_LOG(LogYosyp, Log, TEXT("Bought %s for %d"), *ItemId.ToString(), Price);
}

#undef LOCTEXT_NAMESPACE
