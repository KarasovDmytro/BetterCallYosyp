// Автотест якості напоїв, записника рецептів і ефектів (F-01.5, F-02). Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypDrinkEffectComponent.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Player/YosypCharacter.h"
#include "Production/YosypFermenter.h"
#include "Production/YosypRecipeBookSubsystem.h"
#include "Production/YosypStill.h"
#include "UObject/UnrealType.h"
#include "World/YosypTimeSubsystem.h"

namespace YosypQualityTest
{
	UWorld* FindWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if ((Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::PIE) && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	/** Взяти предмет у руку (NAME_None — порожні руки) і натиснути E по цілі. */
	void UseOn(AYosypCharacter& Character, AActor& Target, FName ItemId, int32 Times = 1)
	{
		UYosypInventoryComponent& Inventory = *Character.GetInventory();
		for (int32 Time = 0; Time < Times; ++Time)
		{
			const TArray<FYosypItemStack>& Slots = Inventory.GetSlots();
			for (int32 Index = 0; Index < Slots.Num(); ++Index)
			{
				if (ItemId.IsNone() ? Slots[Index].IsEmpty() : (!Slots[Index].IsEmpty() && Slots[Index].ItemId == ItemId))
				{
					Inventory.SelectSlot(Index);
					break;
				}
			}
			IYosypInteractable::Execute_Interact(&Target, &Character);
		}
	}

	/** Якість першої стопки цього предмета в інвентарі (−1, якщо немає). */
	int32 QualityOf(const UYosypInventoryComponent& Inventory, FName ItemId)
	{
		for (const FYosypItemStack& Stack : Inventory.GetSlots())
		{
			if (!Stack.IsEmpty() && Stack.ItemId == ItemId)
			{
				return Stack.Quality;
			}
		}
		return -1;
	}

	AYosypClient* MakeClient(UWorld* World, const FVector& Location, FName ClientId)
	{
		const FTransform Transform(Location);
		AYosypClient* Client = World->SpawnActorDeferred<AYosypClient>(AYosypClient::StaticClass(), Transform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (FNameProperty* Property = FindFProperty<FNameProperty>(AYosypClient::StaticClass(), TEXT("ClientId")))
		{
			Property->SetPropertyValue_InContainer(Client, ClientId);
		}
		Client->FinishSpawning(Transform);
		return Client;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypQualityTest, "BetterCallYosyp.Production.QualityRecipesEffects",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypQualityTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypQualityTest::FindWorld();
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	UYosypOrderSubsystem* Orders = World ? UYosypOrderSubsystem::Get(World) : nullptr;
	UYosypRecipeBookSubsystem* Book = World ? UYosypRecipeBookSubsystem::Get(World) : nullptr;
	AYosypCharacter* Player = World ? Cast<AYosypCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
	if (!TestNotNull(TEXT("Time (run in game or PIE)"), Time) || !TestNotNull(TEXT("Orders"), Orders)
		|| !TestNotNull(TEXT("Recipe book"), Book) || !TestNotNull(TEXT("Player"), Player))
	{
		return false;
	}
	UYosypInventoryComponent& Inventory = *Player->GetInventory();
	const float StartHour = Time->GetHour();

	// --- Формули якості ---
	TestEqual(TEXT("Quality 0 counts as base"), UYosypDataLibrary::GetEffectiveQuality(0), 3);
	TestEqual(TEXT("Quality clamped to max"), UYosypDataLibrary::GetEffectiveQuality(9), 5);
	TestTrue(TEXT("Best quality costs more"), UYosypDataLibrary::GetQualityPriceMultiplier(5) > 1.f);
	TestTrue(TEXT("Worst quality costs less"), UYosypDataLibrary::GetQualityPriceMultiplier(1) < 1.f);
	TestTrue(TEXT("Low quality makes fights likelier"),
		UYosypDataLibrary::GetDrinkAggressionChance(1) > UYosypDataLibrary::GetDrinkAggressionChance(3)
		&& UYosypDataLibrary::GetDrinkAggressionChance(3) > UYosypDataLibrary::GetDrinkAggressionChance(5));
	TestTrue(TEXT("Quality changes the bargain price"),
		UYosypBargainComponent::MakeOffer(TEXT("Arkadiy"), TEXT("Pertsivka"), 50, 5).FairPrice
		> UYosypBargainComponent::MakeOffer(TEXT("Arkadiy"), TEXT("Pertsivka"), 50, 1).FairPrice);

	// --- Записник: на старті відомий лише самогон, клієнти замовляють лише його ---
	Book->ResetToDefaults();
	TestTrue(TEXT("Samohon known at start"), Book->IsKnown(TEXT("Samohon")));
	TestFalse(TEXT("Pertsivka unknown at start"), Book->IsKnown(TEXT("Pertsivka")));
	Time->SetHour(8.f);
	Orders->GenerateForDay();
	Orders->ExpireAll();
	for (const FName ClientId : { FName(TEXT("Mykhailo")), FName(TEXT("Nina")), FName(TEXT("Halyna")) })
	{
		const FYosypOrder* Order = Orders->FindOrder(Orders->AddOrder(ClientId));
		TestTrue(FString::Printf(TEXT("%s orders only known drinks"), *ClientId.ToString()), Order && Order->Product == TEXT("Samohon"));
	}
	Orders->ExpireAll();

	// --- Щедра порція: +1 якості, і невідомий рецепт відкривається ---
	const FVector Base(-60000.f, 60000.f, 100.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYosypStill* Still = World->SpawnActor<AYosypStill>(Base, FRotator::ZeroRotator, Params);
	AYosypFermenter* Fermenter = World->SpawnActor<AYosypFermenter>(Base + FVector(150.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Still"), Still) || !TestNotNull(TEXT("Fermenter"), Fermenter))
	{
		return false;
	}
	Inventory.Clear();
	Inventory.AddItem(TEXT("Sugar"), 5);
	Inventory.AddItem(TEXT("Yeast"), 2);
	Inventory.AddItem(TEXT("Pepper"), 1);
	Inventory.AddItem(TEXT("EmptyBottle"), 10);
	YosypQualityTest::UseOn(*Player, *Fermenter, TEXT("Sugar"), 3);
	YosypQualityTest::UseOn(*Player, *Fermenter, TEXT("Yeast"));
	YosypQualityTest::UseOn(*Player, *Fermenter, TEXT("Pepper"));
	YosypQualityTest::UseOn(*Player, *Fermenter, NAME_None);
	TestEqual(TEXT("Generous batch ferments"), Fermenter->GetState(), EYosypFermenterState::Fermenting);
	TestTrue(TEXT("Pertsivka discovered"), Book->IsKnown(TEXT("Pertsivka")));
	TestEqual(TEXT("HUD hears about the new recipe"), Book->GetLastDiscovered(), FName(TEXT("Pertsivka")));
	Fermenter->FinishTimerNow();
	Still->FinishTimerNow();
	TestEqual(TEXT("Generous batch: quality 4"), Still->GetBottlingQuality(), 4);
	YosypQualityTest::UseOn(*Player, *Still, NAME_None);
	TestEqual(TEXT("Bottles carry the quality"), YosypQualityTest::QualityOf(Inventory, TEXT("Pertsivka")), 4);

	// --- Застояний напій втрачає якість ---
	YosypQualityTest::UseOn(*Player, *Fermenter, TEXT("Sugar"), 2);
	YosypQualityTest::UseOn(*Player, *Fermenter, TEXT("Yeast"));
	YosypQualityTest::UseOn(*Player, *Fermenter, NAME_None);
	Fermenter->FinishTimerNow();
	Still->FinishTimerNow();
	TestEqual(TEXT("Exact recipe: base quality"), Still->GetBottlingQuality(), 3);
	Still->SetReadyAtHours(Time->GetTotalHours() - 13.f);
	TestEqual(TEXT("Stale drink loses quality"), Still->GetBottlingQuality(), 2);
	YosypQualityTest::UseOn(*Player, *Still, NAME_None);
	TestEqual(TEXT("Stale bottles"), YosypQualityTest::QualityOf(Inventory, TEXT("Samohon")), 2);

	// --- Ефекти: кожен напій — свій, ефект минає сам ---
	AYosypClient* Client = YosypQualityTest::MakeClient(World, Base + FVector(0.f, 600.f, -100.f), TEXT("Mykhailo"));
	UYosypDrinkEffectComponent* Effect = Client->GetDrinkEffect();
	struct FCase { const TCHAR* Product; EYosypDrinkEffect Expected; };
	for (const FCase& Case : { FCase{ TEXT("Samohon"), EYosypDrinkEffect::BlueFace }, FCase{ TEXT("Pertsivka"), EYosypDrinkEffect::FireBreath },
		FCase{ TEXT("VodkaWithSalo"), EYosypDrinkEffect::Hopak }, FCase{ TEXT("HoneyPepper"), EYosypDrinkEffect::EarSmoke },
		FCase{ TEXT("Khrinivka"), EYosypDrinkEffect::RedEyes } })
	{
		Client->NotifyBought(Case.Product, 50, 3);
		TestEqual(FString::Printf(TEXT("%s effect"), Case.Product), Effect->GetEffect(), Case.Expected);
		TestFalse(FString::Printf(TEXT("%s has a label"), Case.Product), Effect->GetLabel().IsEmpty());
	}
	Client->NotifyBought(TEXT("Pertsivka"), 50, 3);
	Client->Tick(0.5f); // анімований клієнт сам пускає пару й вогонь (YosypClientFire.cpp), заглушка — компонент ефекту
	Effect->TickComponent(0.5f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("Fire breath emits particles"), Effect->GetVisibleParticles() > 0);

	// Заглушку гопак підкидає; анімований персонаж (Yosyp Art → Characters, Client.Mykhailo) танцює анімацією Hopak.
	UStaticMeshComponent* Body = Client->FindComponentByClass<UStaticMeshComponent>();
	const FVector BodyAtRest = Body->GetRelativeLocation();
	Client->NotifyBought(TEXT("VodkaWithSalo"), 50, 3);
	Effect->TickComponent(0.1f, LEVELTICK_All, nullptr);
	if (Client->HasCharacter())
	{
		Client->Tick(0.1f);
		TestEqual(TEXT("Hopak dances the Hopak animation"), Client->GetCurrentAnim(), EYosypClientAnim::Hopak);
	}
	else
	{
		TestFalse(TEXT("Hopak moves the body"), Body->GetRelativeLocation().Equals(BodyAtRest, 0.1f));
	}
	Effect->TickComponent(10.f, LEVELTICK_All, nullptr);
	TestFalse(TEXT("Effect wears off"), Effect->IsPlaying());
	TestTrue(TEXT("Body back in place after hopak"), Body->GetRelativeLocation().Equals(BodyAtRest, 0.1f));

	// --- Записник у збереженні ---
	Book->RestoreState({ TEXT("Samohon"), TEXT("Khrinivka") });
	TestTrue(TEXT("Restored recipe known"), Book->IsKnown(TEXT("Khrinivka")));
	TestFalse(TEXT("Not saved recipe unknown"), Book->IsKnown(TEXT("Pertsivka")));
	Book->RestoreState({});
	TestTrue(TEXT("Empty list from an old save keeps the book"), Book->IsKnown(TEXT("Khrinivka")));

	// Прибрати за собою.
	Client->Destroy();
	Fermenter->Destroy();
	Still->Destroy();
	Inventory.Clear();
	Book->ResetToDefaults();
	Time->SetHour(StartHour);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
