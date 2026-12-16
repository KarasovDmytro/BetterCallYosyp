#include "Orders/YosypClient.h"

#include "BetterCallYosyp.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypDataLibrary.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypDrinkEffectComponent.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Player/YosypHealthComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "Core/YosypArtSettings.h"
#include "UObject/ConstructorHelpers.h"
#include "World/YosypTimeSubsystem.h"
#include "World/YosypPrologueSubsystem.h"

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

	DrinkEffect = CreateDefaultSubobject<UYosypDrinkEffectComponent>(TEXT("DrinkEffect"));
}

void AYosypClient::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	bool bTint = true;
	UYosypArtSettings::Apply(Mesh, {UYosypArtSettings::Key(TEXT("Client"), ClientId), TEXT("Client")}, bTint);
}

void AYosypClient::BeginPlay()
{
	Super::BeginPlay();
	UE_CLOG(!UYosypDataLibrary::FindClient(ClientId), LogYosyp, Error, TEXT("%s: unknown ClientId '%s' (not in Data/Clients.csv)"),
		*GetName(), *ClientId.ToString());
	bool bTint = true;
	UYosypArtSettings::Apply(Mesh, {UYosypArtSettings::Key(TEXT("Client"), ClientId), TEXT("Client")}, bTint);
	// Справжня модель — у своїх кольорах, якщо художник не попросив підфарбовувати станом.
	DynamicMaterial = bTint ? Mesh->CreateAndSetMaterialInstanceDynamic(0) : nullptr;
	DrinkEffect->SetBody(Mesh);
	UpdateColor();

	if (UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		Time->OnPeriodChanged.AddDynamic(this, &AYosypClient::HandlePeriodChanged);
		HandlePeriodChanged(Time->GetPeriod());
	}
	if (UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this))
	{
		Orders->OnOrdersChanged.AddDynamic(this, &AYosypClient::HandleOrdersChanged);
	}
	if (UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this))
	{
		Reputation->OnReputationChanged.AddDynamic(this, &AYosypClient::HandleReputationChanged);
	}
}

void AYosypClient::HandlePeriodChanged(EYosypDayPeriod NewPeriod)
{
	const FYosypClientRow* Row = UYosypDataLibrary::FindClient(ClientId);
	// Клієнт, якого чекає замовлення навчання, не йде додому, хоч би котра була година (F-08).
	const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this);
	const bool bPrologueGuest = UYosypPrologueSubsystem::IsRunning(this) && Prologue && Prologue->IsTradeAllowed(ClientId);
	SetPresent(!Row || Row->Period == NewPeriod || bPrologueGuest);
	if (!bPresent)
	{
		CalmDown(); // пішов додому — бійку закінчено
	}
}

void AYosypClient::SetPresent(bool bInPresent)
{
	bPresent = bInPresent;
	if (!bPresent)
	{
		DrinkEffect->Stop();
	}
	// Прихований актор без колізії не потрапляє під приціл, тож взаємодія неможлива.
	SetActorHiddenInGame(!bPresent);
	SetActorEnableCollision(bPresent);
}

void AYosypClient::UpdateColor()
{
	if (!DynamicMaterial)
	{
		return;
	}
	const UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
	FLinearColor Color(0.15f, 0.55f, 0.2f); // зелений — готовий купити
	if (bAggressive)
	{
		Color = FLinearColor(0.85f, 0.1f, 0.05f); // червоний — лізе битися
	}
	else if (!IsUnlocked())
	{
		Color = FLinearColor(0.08f, 0.08f, 0.1f); // темний — ще не знає Йосипа
	}
	else if (Orders && Orders->FindActiveOrder(ClientId))
	{
		Color = FLinearColor(0.9f, 0.7f, 0.1f); // жовтий — чекає замовлення
	}
	else if (!IsReadyToBuy())
	{
		Color = FLinearColor(0.35f, 0.35f, 0.35f); // сірий — щойно купив
	}
	DynamicMaterial->SetVectorParameterValue(TEXT("Color"), Color);
}

void AYosypClient::HandleOrdersChanged()
{
	if (const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		HandlePeriodChanged(Time->GetPeriod());
	}
	UpdateColor();
}

void AYosypClient::HandleReputationChanged(int32 NewReputation, int32 Delta)
{
	UpdateColor();
}

FText AYosypClient::GetClientName() const
{
	const FYosypClientRow* Row = UYosypDataLibrary::FindClient(ClientId);
	return Row ? Row->DisplayName : FText::FromName(ClientId);
}

int32 AYosypClient::GetMinReputation() const
{
	const FYosypClientRow* Row = UYosypDataLibrary::FindClient(ClientId);
	return Row ? Row->MinReputation : 0;
}

bool AYosypClient::IsUnlocked() const
{
	const UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this);
	return !Reputation || Reputation->GetReputation() >= GetMinReputation();
}

bool AYosypClient::IsReadyToBuy() const
{
	return !GetWorldTimerManager().IsTimerActive(CooldownTimer);
}

FText AYosypClient::GetInteractionPrompt_Implementation(APawn* Interactor) const
{
	const FText Name = GetClientName();
	if (bAggressive)
	{
		return FText::Format(LOCTEXT("Aggressive", "{0} лізе битися! [ЛКМ] — дати здачі"), Name);
	}
	if (const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this); Prologue && !Prologue->IsTradeAllowed(ClientId))
	{
		return FText::Format(LOCTEXT("PrologueBusy", "{0}: «Не зараз, синку»"), Name);
	}
	if (!IsUnlocked())
	{
		return FText::Format(LOCTEXT("Locked", "{0} тебе ще не знає (потрібна репутація {1})"), Name, GetMinReputation());
	}

	const UYosypBargainComponent* Bargain = Interactor ? Interactor->FindComponentByClass<UYosypBargainComponent>() : nullptr;
	if (Bargain && Bargain->IsOpen())
	{
		return LOCTEXT("CloseTalk", "Закінчити розмову");
	}

	const UYosypInventoryComponent* Inventory = Interactor ? Interactor->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	const FYosypItemStack Held = Inventory ? Inventory->GetSelectedStack() : FYosypItemStack();
	const FYosypItemRow* HeldRow = Held.IsEmpty() ? nullptr : UYosypDataLibrary::FindItemRow(Held.ItemId);
	const bool bHoldsDrink = HeldRow && HeldRow->Category == EYosypItemCategory::Product;

	const UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
	if (const FYosypOrder* Order = Orders ? Orders->FindActiveOrder(ClientId) : nullptr)
	{
		const FText Ordered = UYosypDataLibrary::GetItemDisplayName(Order->Product);
		if (!bHoldsDrink)
		{
			return FText::Format(LOCTEXT("WaitsOrder", "{0} чекає замовлення: {1}"), Name, Ordered);
		}
		if (Held.ItemId != Order->Product)
		{
			return FText::Format(LOCTEXT("WrongOrder", "Віддати {0} замість {1} — {2} (не те, що замовив!)"),
				UYosypDataLibrary::GetItemDisplayName(Held.ItemId), Ordered, Name);
		}
		return FText::Format(LOCTEXT("DeliverOrder", "Віддати замовлення — {0}: {1}"), Name, Ordered);
	}

	if (!IsReadyToBuy())
	{
		const int32 Seconds = FMath::CeilToInt(GetWorldTimerManager().GetTimerRemaining(CooldownTimer));
		return FText::Format(LOCTEXT("Cooldown", "{0}: поки нічого не треба, приходь за {1} с"), Name, Seconds);
	}
	if (!bHoldsDrink)
	{
		return FText::Format(LOCTEXT("NeedDrink", "{0}: візьми напій у руку, щоб продати"), Name);
	}
	return FText::Format(LOCTEXT("Sell", "Запропонувати {0} — {1}"), UYosypDataLibrary::GetItemDisplayName(Held.ItemId), Name);
}

void AYosypClient::Interact_Implementation(APawn* Interactor)
{
	UYosypBargainComponent* Bargain = Interactor ? Interactor->FindComponentByClass<UYosypBargainComponent>() : nullptr;
	if (!Bargain || !bPresent || bAggressive)
	{
		return;
	}
	if (const UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this); Prologue && !Prologue->IsTradeAllowed(ClientId))
	{
		return;
	}
	if (Bargain->IsOpen())
	{
		Bargain->Cancel();
		return;
	}
	Bargain->StartBargain(this);
}

void AYosypClient::StartCooldown()
{
	const float Cooldown = UYosypDataLibrary::GetBalanceValue(TEXT("ClientCooldownSeconds"), 60.f);
	GetWorldTimerManager().SetTimer(CooldownTimer, this, &AYosypClient::UpdateColor, FMath::Max(0.1f, Cooldown));
	UpdateColor();
}

void AYosypClient::NotifyBought(FName Product, int32 Price, int32 Quality)
{
	UE_LOG(LogYosyp, Log, TEXT("%s bought %s (quality %d) for %d"), *ClientId.ToString(), *Product.ToString(), Quality, Price);
	if (const FYosypRecipeRow* Recipe = UYosypDataLibrary::FindRecipeForProduct(Product))
	{
		DrinkEffect->Play(Recipe->Effect, Quality);
	}
	UpdateColor();
	OnBought.Broadcast(this, Product, Price);
}

void AYosypClient::ResetCooldown()
{
	GetWorldTimerManager().ClearTimer(CooldownTimer);
	UpdateColor();
}

bool AYosypClient::TryBecomeAggressive(APawn* Target, float Chance, float Roll)
{
	const FYosypClientRow* Row = UYosypDataLibrary::FindClient(ClientId);
	if (!Target || !bPresent || !Row || Row->Temper != EYosypTemper::HotTempered)
	{
		return false;
	}
	if ((Roll < 0.f ? FMath::FRand() : Roll) >= Chance)
	{
		return false;
	}
	BecomeAggressive(Target);
	return true;
}

void AYosypClient::BecomeAggressive(APawn* Target)
{
	if (!Target || bAggressive || UYosypPrologueSubsystem::IsRunning(this))
	{
		return;
	}
	bAggressive = true;
	AggressionTarget = Target;
	PunchesTaken = 0;
	UE_LOG(LogYosyp, Log, TEXT("%s gets aggressive"), *ClientId.ToString());
	const float Interval = FMath::Max(0.1f, UYosypDataLibrary::GetBalanceValue(TEXT("ClientAttackInterval"), 1.5f));
	GetWorldTimerManager().SetTimer(AttackTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { TryAttack(); }), Interval, true);
	GetWorldTimerManager().SetTimer(CalmTimer, this, &AYosypClient::CalmDown,
		FMath::Max(1.f, UYosypDataLibrary::GetBalanceValue(TEXT("ClientAggressionSeconds"), 20.f)));
	UpdateColor();
}

bool AYosypClient::TryAttack()
{
	if (!bAggressive || !AggressionTarget)
	{
		return false;
	}
	if (FVector::Dist2D(AggressionTarget->GetActorLocation(), GetActorLocation()) > UYosypDataLibrary::GetBalanceValue(TEXT("ClientAttackRange"), 200.f))
	{
		return false; // відійшов — не дістати
	}
	UYosypHealthComponent* Health = AggressionTarget->FindComponentByClass<UYosypHealthComponent>();
	if (!Health || Health->IsDepleted())
	{
		return false;
	}
	Health->ApplyDamage(FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("ClientHitDamage"), 15.f)), EYosypDamageSource::Client);
	return true;
}

void AYosypClient::ReceivePunch(APawn* Attacker)
{
	if (!bPresent || !Attacker || UYosypPrologueSubsystem::IsRunning(this))
	{
		return;
	}
	if (!bAggressive)
	{
		// Ні з того ні з сього вдарив клієнта: той дає здачі, а смт це запам'ятає.
		if (UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this))
		{
			Reputation->AddFromBalance(TEXT("RepPunchClient"), TEXT("punched calm client ") + ClientId.ToString());
		}
		BecomeAggressive(Attacker);
		return;
	}
	if (++PunchesTaken >= FMath::Max(1, FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("ClientHitsToCalm"), 3.f))))
	{
		CalmDown();
	}
}

void AYosypClient::CalmDown()
{
	if (!bAggressive)
	{
		return;
	}
	bAggressive = false;
	AggressionTarget = nullptr;
	PunchesTaken = 0;
	GetWorldTimerManager().ClearTimer(AttackTimer);
	GetWorldTimerManager().ClearTimer(CalmTimer);
	UE_LOG(LogYosyp, Log, TEXT("%s calmed down"), *ClientId.ToString());
	StartCooldown(); // ображений — якийсь час нічого не купує
}

#undef LOCTEXT_NAMESPACE
