#include "Orders/YosypClient.h"

#include "BetterCallYosyp.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "World/YosypTimeSubsystem.h"

#define LOCTEXT_NAMESPACE "YosypClient"

AYosypClient::AYosypClient()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, ShapeMaterial.Object);
	}
	// Людина-заглушка: 60 см у діаметрі, 180 см заввишки, стоїть на підлозі.
	Mesh->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.8f));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
}

void AYosypClient::BeginPlay()
{
	Super::BeginPlay();
	UE_CLOG(!UYosypDataLibrary::FindClient(ClientId), LogYosyp, Error, TEXT("%s: unknown ClientId '%s' (not in Data/Clients.csv)"),
		*GetName(), *ClientId.ToString());
	DynamicMaterial = Mesh->CreateAndSetMaterialInstanceDynamic(0);
	UpdateColor();

	if (UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		Time->OnPeriodChanged.AddDynamic(this, &AYosypClient::HandlePeriodChanged);
		HandlePeriodChanged(Time->GetPeriod());
	}
}

void AYosypClient::HandlePeriodChanged(EYosypDayPeriod NewPeriod)
{
	const FYosypClientRow* Row = UYosypDataLibrary::FindClient(ClientId);
	SetPresent(!Row || Row->Period == NewPeriod);
}

void AYosypClient::SetPresent(bool bInPresent)
{
	bPresent = bInPresent;
	// Прихований актор без колізії не потрапляє під приціл, тож взаємодія неможлива.
	SetActorHiddenInGame(!bPresent);
	SetActorEnableCollision(bPresent);
}

void AYosypClient::UpdateColor()
{
	if (DynamicMaterial)
	{
		// Зелений — готовий купити, сірий — щойно купив.
		DynamicMaterial->SetVectorParameterValue(TEXT("Color"),
			IsReadyToBuy() ? FLinearColor(0.15f, 0.55f, 0.2f) : FLinearColor(0.35f, 0.35f, 0.35f));
	}
}

FText AYosypClient::GetClientName() const
{
	const FYosypClientRow* Row = UYosypDataLibrary::FindClient(ClientId);
	return Row ? Row->DisplayName : FText::FromName(ClientId);
}

bool AYosypClient::IsReadyToBuy() const
{
	return !GetWorldTimerManager().IsTimerActive(CooldownTimer);
}

int32 AYosypClient::GetOfferFor(FName Product) const
{
	const FYosypItemRow* Item = UYosypDataLibrary::FindItemRow(Product);
	const FYosypClientRow* Client = UYosypDataLibrary::FindClient(ClientId);
	if (!Item || !Client || Item->Category != EYosypItemCategory::Product)
	{
		return 0;
	}
	return FMath::Min(Item->SellPrice, UYosypDataLibrary::GetBudgetAmount(Client->Budget));
}

FText AYosypClient::GetInteractionPrompt_Implementation(APawn* Interactor) const
{
	const FText Name = GetClientName();
	if (!IsReadyToBuy())
	{
		const int32 Seconds = FMath::CeilToInt(GetWorldTimerManager().GetTimerRemaining(CooldownTimer));
		return FText::Format(LOCTEXT("Cooldown", "{0}: вже купив, приходь за {1} с"), Name, Seconds);
	}

	const UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	const FYosypItemStack Held = Inventory ? Inventory->GetSelectedStack() : FYosypItemStack();
	const int32 Offer = Held.IsEmpty() ? 0 : GetOfferFor(Held.ItemId);
	if (Offer <= 0)
	{
		return FText::Format(LOCTEXT("NeedDrink", "{0}: візьми напій у руку, щоб продати"), Name);
	}
	return FText::Format(LOCTEXT("Sell", "Продати {0} — {1}: {2} грн"),
		UYosypDataLibrary::GetItemDisplayName(Held.ItemId), Name, Offer);
}

void AYosypClient::Interact_Implementation(APawn* Interactor)
{
	UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	UYosypWalletComponent* Wallet = Interactor ? Interactor->FindComponentByClass<UYosypWalletComponent>() : nullptr;
	if (!Inventory || !Wallet || !bPresent || !IsReadyToBuy())
	{
		return;
	}

	const FYosypItemStack Held = Inventory->GetSelectedStack();
	const int32 Offer = Held.IsEmpty() ? 0 : GetOfferFor(Held.ItemId);
	if (Offer <= 0 || Inventory->RemoveFromSlot(Inventory->GetSelectedIndex(), 1) != 1)
	{
		return;
	}
	Wallet->AddMoney(Offer);
	UE_LOG(LogYosyp, Log, TEXT("%s bought %s for %d"), *ClientId.ToString(), *Held.ItemId.ToString(), Offer);

	const float Cooldown = UYosypDataLibrary::GetBalanceValue(TEXT("ClientCooldownSeconds"), 60.f);
	GetWorldTimerManager().SetTimer(CooldownTimer, this, &AYosypClient::UpdateColor, FMath::Max(0.1f, Cooldown));
	UpdateColor();
	OnBought.Broadcast(this, Held.ItemId, Offer);
}

void AYosypClient::ResetCooldown()
{
	GetWorldTimerManager().ClearTimer(CooldownTimer);
	UpdateColor();
}

#undef LOCTEXT_NAMESPACE
