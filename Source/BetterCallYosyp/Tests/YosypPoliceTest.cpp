// Автотест поліції, бійки, арешту й лікарні (F-05, F-06). Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Player/YosypCharacter.h"
#include "Player/YosypHealthComponent.h"
#include "Police/YosypPolice.h"
#include "Police/YosypPoliceSubsystem.h"
#include "Police/YosypYard.h"
#include "Tests/AutomationCommon.h"
#include "UObject/UnrealType.h"
#include "World/YosypTimeSubsystem.h"

namespace YosypPoliceTest
{
	UWorld* FindGameWorld()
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

	AYosypClient* SpawnClient(UWorld* World, const FVector& Location, FName ClientId)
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

	void Hold(UYosypInventoryComponent& Inventory, FName ItemId)
	{
		const TArray<FYosypItemStack>& Slots = Inventory.GetSlots();
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			if (Slots[Index].IsEmpty() ? ItemId.IsNone() : Slots[Index].ItemId == ItemId)
			{
				Inventory.SelectSlot(Index);
				return;
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypPoliceTest, "BetterCallYosyp.Police.ChaseArrestAndFights",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypPoliceTest::RunTest(const FString& Parameters)
{


	UWorld* World = YosypPoliceTest::FindGameWorld();
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	UYosypPoliceSubsystem* Police = World ? UYosypPoliceSubsystem::Get(World) : nullptr;
	UYosypOrderSubsystem* Orders = World ? UYosypOrderSubsystem::Get(World) : nullptr;
	// Підсистема поліції стежить за гравцем №0, тож тест працює з ним (і повертає на місце в кінці).
	AYosypCharacter* Player = World ? Cast<AYosypCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
	if (!TestNotNull(TEXT("Time (run in game or PIE)"), Time) || !TestNotNull(TEXT("Police subsystem"), Police)
		|| !TestNotNull(TEXT("Orders"), Orders) || !TestNotNull(TEXT("Player character"), Player))
	{
		return false;
	}
	UYosypInventoryComponent& Inventory = *Player->GetInventory();
	UYosypWalletComponent& Wallet = *Player->GetWallet();
	UYosypHealthComponent& Health = *Player->GetHealth();
	const FTransform PlayerStart = Player->GetActorTransform();
	const float StartHour = Time->GetHour();
	Inventory.Clear();
	Health.RestoreFull();
	Police->ResetForNewDay();

	const FVector Base(-70000.f, -70000.f, 100.f);
	auto PlacePlayer = [Player, Base](float X, float Y) { Player->SetActorLocation(Base + FVector(X, Y, 0.f), false, nullptr, ETeleportType::TeleportPhysics); };
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYosypPolice* Cop = World->SpawnActor<AYosypPolice>(Base, FRotator::ZeroRotator, Params); // дивиться вздовж +X
	if (!TestNotNull(TEXT("Police spawned"), Cop))
	{
		return false;
	}

	// --- Зір: конус, дальність, присідання, перешкоди ---
	PlacePlayer(800.f, 0.f);
	TestTrue(TEXT("Sees in front"), Cop->CanSee(Player));
	PlacePlayer(-800.f, 0.f);
	TestFalse(TEXT("Does not see behind"), Cop->CanSee(Player));
	PlacePlayer(3000.f, 0.f);
	TestFalse(TEXT("Does not see too far"), Cop->CanSee(Player));
	PlacePlayer(1000.f, 0.f);
	TestTrue(TEXT("Sees standing at 10 m"), Cop->CanSee(Player));
	Player->GetCharacterMovement()->Crouch();
	TestFalse(TEXT("Crouching hides at 10 m"), Cop->CanSee(Player));
	Player->GetCharacterMovement()->UnCrouch();

	AStaticMeshActor* Wall = World->SpawnActor<AStaticMeshActor>(Base + FVector(500.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
	Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Wall->SetActorScale3D(FVector(0.5f, 4.f, 4.f));
	TestFalse(TEXT("Wall blocks the view"), Cop->CanSee(Player));
	Wall->Destroy();
	TestTrue(TEXT("Sees again without the wall"), Cop->CanSee(Player));

	// --- Підозра: пляшка в руці на очах — увага росте до межі, але погоні немає ---
	PlacePlayer(800.f, 0.f);
	Inventory.AddItem(TEXT("Samohon"), 3);
	Inventory.AddItem(TEXT("Sugar"), 2);
	YosypPoliceTest::Hold(Inventory, TEXT("Samohon"));
	Police->Tick(3.f);
	TestTrue(TEXT("Suspicion grows"), Police->GetAttention() > 0.f);
	Police->Tick(30.f);
	TestEqual(TEXT("Suspicion capped"), Police->GetAttention(), UYosypDataLibrary::GetBalanceValue(TEXT("PoliceSuspicionCap"), 60.f));
	TestFalse(TEXT("Suspicion alone is no chase"), Police->IsChaseActive());
	YosypPoliceTest::Hold(Inventory, NAME_None);
	const float Suspicion = Police->GetAttention();
	Police->Tick(2.f);
	TestTrue(TEXT("Suspicion decays with empty hands"), Police->GetAttention() < Suspicion);

	// --- Продаж поза зором безпечний, на очах — погоня ---
	Time->SetHour(8.f);
	Orders->GenerateForDay();
	Orders->ExpireAll();
	AYosypClient* Mykhailo = YosypPoliceTest::SpawnClient(World, Base + FVector(-800.f, 120.f, -100.f), TEXT("Mykhailo"));
	PlacePlayer(-800.f, 0.f); // за спиною в поліцейського
	YosypPoliceTest::Hold(Inventory, TEXT("Samohon"));
	IYosypInteractable::Execute_Interact(Mykhailo, Player);
	TestEqual(TEXT("Hidden sale accepted"), Player->GetBargain()->Choose(EYosypBargainOption::Fair), EYosypBargainResult::Accepted);
	TestFalse(TEXT("Sale out of sight: no chase"), Police->IsChaseActive());

	Mykhailo->StopDrunkSequence(); // після самогону анімований Михайло пішов би спати на лавку й не торгував би
	Mykhailo->SetActorLocation(Base + FVector(800.f, 120.f, -100.f));
	Mykhailo->ResetCooldown();
	PlacePlayer(800.f, 0.f); // перед поліцейським
	IYosypInteractable::Execute_Interact(Mykhailo, Player);
	Player->GetBargain()->Choose(EYosypBargainOption::Fair);
	TestTrue(TEXT("Sale in sight: chase"), Police->IsChaseActive() && Cop->IsChasing());
	TestEqual(TEXT("Attention at max"), Police->GetAttention(), Police->GetMaxAttention());

	// --- Дубинка й оглушення ---
	TestFalse(TEXT("Baton does not reach 8 m"), Cop->TryAttack());
	PlacePlayer(120.f, 0.f);
	TestTrue(TEXT("Baton hits up close"), Cop->TryAttack());
	TestEqual(TEXT("Health after one hit"), Health.GetHealth(), Health.GetMaxHealth() - FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("PoliceHitDamage"), 25.f)));
	TestFalse(TEXT("Baton has a cooldown"), Cop->TryAttack());

	Cop->ReceivePunch(Player);
	TestTrue(TEXT("One punch does not stun"), Cop->IsChasing());
	Cop->ReceivePunch(Player);
	TestEqual(TEXT("Two punches stun"), Cop->GetState(), EYosypPoliceState::Stunned);
	TestFalse(TEXT("Stunned police sees nothing"), Cop->CanSee(Player));

	// --- Втеча: ніхто не бачить — увага спадає до нуля ---
	Police->Tick(3.f);
	TestTrue(TEXT("Still chasing while attention left"), Police->IsChaseActive());
	Police->Tick(30.f);
	TestFalse(TEXT("Escaped when attention ran out"), Police->IsChaseActive());
	TestEqual(TEXT("Attention zero after escape"), Police->GetAttention(), 0.f);
	Cop->Tick(5.f); // оговтався
	TestEqual(TEXT("Back to patrol after stun"), Cop->GetState(), EYosypPoliceState::Patrol);

	// --- Двір: поза зором у дворі — втеча одразу ---
	PlacePlayer(800.f, 0.f);
	Police->ReportSale(Player);
	TestTrue(TEXT("Chase again"), Police->IsChaseActive());
	PlacePlayer(-600.f, 0.f);
	AYosypYard* Yard = World->SpawnActor<AYosypYard>(Base + FVector(-600.f, 0.f, 0.f), FRotator::ZeroRotator, Params);
	TestTrue(TEXT("Player inside the yard"), AYosypYard::IsInAnyYard(Player));
	Police->Tick(0.1f);
	TestFalse(TEXT("Yard ends the chase"), Police->IsChaseActive());
	TestFalse(TEXT("Police back on patrol"), Cop->IsChasing());

	// --- Арешт: увесь товар і частка грошей, інгредієнти лишаються, день закінчується ---
	Wallet.AddMoney(100);
	const int32 MoneyBefore = Wallet.GetMoney();
	const int32 Bottles = Inventory.CountItem(TEXT("Samohon"));
	const int32 ExpectedLoss = FMath::RoundToInt(MoneyBefore * UYosypDataLibrary::GetBalanceValue(TEXT("PenaltyMoneyShare"), 0.3f));
	while (!Health.IsDepleted())
	{
		Health.ApplyDamage(25, EYosypDamageSource::Police);
	}
	TestTrue(TEXT("Arrest ends the day"), Time->IsShowingSummary());
	const FYosypDaySummary& Arrest = Time->GetLastSummary();
	TestEqual(TEXT("Reason: arrested"), Arrest.Reason, EYosypDayEndReason::Arrested);
	TestEqual(TEXT("Money share taken"), Arrest.MoneyLost, ExpectedLoss);
	TestEqual(TEXT("Wallet after arrest"), Wallet.GetMoney(), MoneyBefore - ExpectedLoss);
	TestEqual(TEXT("All goods confiscated"), Arrest.GoodsConfiscated, Bottles);
	TestEqual(TEXT("No goods left"), Inventory.CountItem(TEXT("Samohon")), 0);
	TestEqual(TEXT("Ingredients kept"), Inventory.CountItem(TEXT("Sugar")), 2);
	Time->StartNextDay();
	TestEqual(TEXT("Health restored next day"), Health.GetHealth(), Health.GetMaxHealth());

	// --- Бійка з клієнтом і лікарня: гроші забирають, товар лишається ---
	Time->SetHour(18.f);
	AYosypClient* Valera = YosypPoliceTest::SpawnClient(World, Base + FVector(150.f, 300.f, -100.f), TEXT("Valera"));  // запальний, ввечері
	AYosypClient* Stepan = YosypPoliceTest::SpawnClient(World, Base + FVector(150.f, -300.f, -100.f), TEXT("Stepan")); // спокійний, ввечері
	PlacePlayer(150.f, 150.f);
	TestFalse(TEXT("Calm client never gets aggressive"), Stepan->TryBecomeAggressive(Player, 1.f, 0.f));
	TestTrue(TEXT("Hot-tempered client gets aggressive"), Valera->TryBecomeAggressive(Player, 1.f, 0.f));
	TestTrue(TEXT("Aggressive client hits"), Valera->TryAttack());
	TestEqual(TEXT("Health after client hit"), Health.GetHealth(),
		Health.GetMaxHealth() - FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("ClientHitDamage"), 15.f)));
	for (int32 Hit = 0; Hit < 3; ++Hit)
	{
		Valera->ReceivePunch(Player);
	}
	TestFalse(TEXT("Punches calm the client"), Valera->IsAggressive());
	TestFalse(TEXT("Calm client does not hit"), Valera->TryAttack());

	Inventory.AddItem(TEXT("Pertsivka"), 2);
	Wallet.AddMoney(50);
	const int32 MoneyBeforeHospital = Wallet.GetMoney();
	Valera->BecomeAggressive(Player);
	while (!Health.IsDepleted())
	{
		Health.ApplyDamage(15, EYosypDamageSource::Client);
	}
	const FYosypDaySummary& Hospital = Time->GetLastSummary();
	TestEqual(TEXT("Reason: hospital"), Hospital.Reason, EYosypDayEndReason::Hospital);
	TestTrue(TEXT("Hospital takes money"), Hospital.MoneyLost > 0 && Wallet.GetMoney() == MoneyBeforeHospital - Hospital.MoneyLost);
	TestEqual(TEXT("Hospital keeps goods"), Inventory.CountItem(TEXT("Pertsivka")), 2);
	Time->StartNextDay();

	// Прибрати за собою.
	Time->SetHour(StartHour);
	Inventory.Clear();
	Player->SetActorTransform(PlayerStart, false, nullptr, ETeleportType::TeleportPhysics);
	Cop->Destroy();
	Yard->Destroy();
	Mykhailo->Destroy();
	Valera->Destroy();
	Stepan->Destroy();
	Police->ResetForNewDay();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypPolicePatrolTest, "BetterCallYosyp.Police.PatrolMoves",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypPolicePatrolTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypPoliceTest::FindGameWorld();
	UYosypPoliceSubsystem* Police = World ? UYosypPoliceSubsystem::Get(World) : nullptr;
	if (!TestNotNull(TEXT("Game world"), World) || !TestNotNull(TEXT("Police subsystem"), Police))
	{
		return false;
	}
	// Увага на нуль, патрульні на стартових місцях, у стані патрулювання.
	Police->ResetForNewDay();

	TArray<TWeakObjectPtr<AYosypPolice>> Officers;
	TArray<FVector> Starts;
	for (TActorIterator<AYosypPolice> It(World); It; ++It)
	{
		if (It->GetPatrolPoints().Num() > 0)
		{
			Officers.Add(*It);
			Starts.Add(It->GetActorLocation());
			AddInfo(FString::Printf(TEXT("%s: %d patrol points, navigation %s"), *It->GetActorNameOrLabel(),
				It->GetPatrolPoints().Num(), It->IsUsingNavigation() ? TEXT("on") : TEXT("off")));
		}
	}
	if (!TestTrue(TEXT("Map has patrolling police (Police_East, Police_West)"), Officers.Num() >= 2))
	{
		return false;
	}

	// За кілька секунд кожен патрульний має помітно відійти від старту (хода 200 см/с) і дійти до першої точки
	// маршруту (до неї 4–6 м), а потім іти далі. Раніше патрульні ставали за 87 см від першої точки й чекали вічно.
	TSharedRef<TArray<FVector>> Mid = MakeShared<TArray<FVector>>();
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(6.f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Officers, Starts, Mid]()
	{
		for (int32 i = 0; i < Officers.Num(); ++i)
		{
			const AYosypPolice* Officer = Officers[i].Get();
			if (!TestNotNull(TEXT("Officer still exists"), Officer))
			{
				Mid->Add(FVector::ZeroVector);
				continue;
			}
			const FString Name = Officer->GetActorNameOrLabel();
			const float Moved = FVector::Dist2D(Officer->GetActorLocation(), Starts[i]);
			TestTrue(*FString::Printf(TEXT("%s walked away from the start (moved %.0f cm)"), *Name, Moved), Moved > 150.f);
			TestTrue(*FString::Printf(TEXT("%s reached the first patrol point (now heading to #%d)"), *Name,
				Officer->GetPatrolIndex()), Officer->GetPatrolIndex() >= 1);
			TestEqual(*FString::Printf(TEXT("%s stays on patrol"), *Name), Officer->GetState(), EYosypPoliceState::Patrol);
			Mid->Add(Officer->GetActorLocation());
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(6.f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Officers, Mid, Police]()
	{
		for (int32 i = 0; i < Officers.Num() && i < Mid->Num(); ++i)
		{
			if (const AYosypPolice* Officer = Officers[i].Get())
			{
				const float Moved = FVector::Dist2D(Officer->GetActorLocation(), (*Mid)[i]);
				TestTrue(*FString::Printf(TEXT("%s keeps walking the route (moved %.0f cm in 6 s)"),
					*Officer->GetActorNameOrLabel(), Moved), Moved > 300.f);
			}
		}
		Police->ResetForNewDay();
		return true;
	}));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
