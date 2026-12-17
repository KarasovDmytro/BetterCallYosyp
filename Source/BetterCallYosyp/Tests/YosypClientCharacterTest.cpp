// Автотест анімованого клієнта (AYosypClient + Yosyp Art → Characters, дід Михайло): заглушка, поки персонажа не імпортовано,
// вибір анімації за станом (Idle, Angry, Attack, Hit, Hopak), відтінок обличчя й коли клієнт дивиться на Йосипа.
// Запуск: ./scripts/run-tests.sh ClientCharacter

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypArtSettings.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Orders/YosypClient.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Orders/YosypDrinkEffectComponent.h"
#include "Player/YosypHandsComponent.h"
#include "Police/YosypPolice.h"
#include "UObject/UnrealType.h"
#include "World/YosypTimeSubsystem.h"

namespace YosypClientCharacterTest
{
	UWorld* GetClientCharacterTestWorld()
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

	AYosypClient* SpawnCharacterClient(UWorld* World, const FVector& Location, FName ClientId)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypClientCharacterTest, "BetterCallYosyp.Orders.ClientCharacter",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypClientCharacterTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypClientCharacterTest::GetClientCharacterTestWorld();
	APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	if (!TestNotNull(TEXT("Game world"), World) || !TestNotNull(TEXT("Player pawn"), Player) || !TestNotNull(TEXT("Time"), Time))
	{
		return false;
	}
	UYosypArtSettings* Settings = GetMutableDefault<UYosypArtSettings>();
	const TMap<FName, FYosypArtEntry> SavedArt = Settings->Art;
	const TArray<FYosypCharacterArtEntry> SavedCharacters = Settings->Characters;
	const float SavedHour = Time->GetHour();

	// Справжні налаштування проєкту: імпортовані персонажі клієнтів підхоплюються (дід Михайло, Колян, Степан).
	for (const TCHAR* RealId : {TEXT("Mykhailo"), TEXT("Kolyan"), TEXT("Stepan"), TEXT("Nina"), TEXT("Dimon")})
	{
		AYosypClient* Real = YosypClientCharacterTest::SpawnCharacterClient(World, Player->GetActorLocation() + FVector(0.f, 0.f, -60000.f), RealId);
		if (TestNotNull(TEXT("Real client"), Real))
		{
			TestTrue(FString::Printf(TEXT("%s: imported character is used"), RealId), Real->HasCharacter());
			Real->Destroy();
		}
	}

	// Персонаж, якого ще не імпортовано, не заміняє заглушку.
	Settings->Art.Reset();
	Settings->Characters.Reset();
	FYosypCharacterArtEntry Missing;
	Missing.Key = TEXT("Client.Mykhailo");
	Missing.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/NotImported/SK_None.SK_None")));
	Settings->Characters.Add(Missing);

	Time->SetHour(8.f); // дід Михайло приходить уранці: поза своїм періодом удари ігноруються
	const FVector Near = Player->GetActorLocation() + FVector(100.f, 0.f, 0.f);
	AYosypClient* Client = YosypClientCharacterTest::SpawnCharacterClient(World, Near, TEXT("Mykhailo"));
	if (!TestNotNull(TEXT("Client"), Client))
	{
		Settings->Art = SavedArt;
		Settings->Characters = SavedCharacters;
		Time->SetHour(SavedHour);
		return false;
	}
	TestFalse(TEXT("No character while not imported"), Client->HasCharacter());
	const UStaticMeshComponent* Placeholder = Client->FindComponentByClass<UStaticMeshComponent>();
	TestTrue(TEXT("Placeholder visible while not imported"), Placeholder && Placeholder->IsVisible());
	const USkeletalMeshComponent* CharacterMesh = Client->FindComponentByClass<USkeletalMeshComponent>();
	TestTrue(TEXT("Character mesh hidden while not imported"), CharacterMesh && !CharacterMesh->IsVisible());

	// Стан анімації: спокій -> бійка (цикл) -> удар (раз) -> знову бійка -> отримав удар -> заспокоївся.
	Client->Tick(0.1f);
	TestEqual(TEXT("Idle by default"), Client->GetCurrentAnim(), EYosypClientAnim::Idle);
	TestTrue(TEXT("Normal face by default"), Client->GetFaceTint().Equals(FLinearColor::White));
	TestFalse(TEXT("Idle client does not interact (keeps its own facing)"), Client->IsInteractingWithPlayer());
	Client->BecomeAggressive(Player);
	Client->Tick(0.1f);
	TestEqual(TEXT("Aggressive client shows Angry"), Client->GetCurrentAnim(), EYosypClientAnim::Angry);
	const FLinearColor AngryTint = Client->GetFaceTint();
	TestTrue(TEXT("Aggressive client has a red face"), AngryTint.R > AngryTint.G + 0.3f && AngryTint.R > AngryTint.B + 0.3f);
	TestTrue(TEXT("Fighting client faces Yosyp"), Client->IsInteractingWithPlayer());
	if (TestTrue(TEXT("Client hits the player up close"), Client->TryAttack()))
	{
		TestEqual(TEXT("Hit plays Attack"), Client->GetCurrentAnim(), EYosypClientAnim::Attack);
		Client->Tick(0.1f);
		TestEqual(TEXT("Attack is not interrupted by the loop"), Client->GetCurrentAnim(), EYosypClientAnim::Attack);
		Client->Tick(5.f);
		TestEqual(TEXT("Back to Angry after the strike"), Client->GetCurrentAnim(), EYosypClientAnim::Angry);
	}
	Client->ReceivePunch(Player);
	TestEqual(TEXT("Punched client plays Hit"), Client->GetCurrentAnim(), EYosypClientAnim::Hit);
	TestFalse(TEXT("Punch flashes the face"), Client->GetFaceTint().Equals(AngryTint));
	Client->Tick(0.1f);
	TestTrue(TEXT("Face stays red during back-to-back hits"), Client->GetFaceTint().R > Client->GetFaceTint().G + 0.3f);
	Client->CalmDown();
	Client->Tick(5.f);
	TestEqual(TEXT("Calmed down: Idle again"), Client->GetCurrentAnim(), EYosypClientAnim::Idle);
	TestTrue(TEXT("Calmed down: normal face"), Client->GetFaceTint().Equals(FLinearColor::White));
	TestFalse(TEXT("Calmed down: stops facing Yosyp"), Client->IsInteractingWithPlayer());

	// Самогон: синє обличчя, поки триває ефект.
	Client->GetDrinkEffect()->Play(EYosypDrinkEffect::BlueFace, 0);
	Client->Tick(0.1f);
	TestTrue(TEXT("Samohon turns the face blue"), Client->GetFaceTint().B > Client->GetFaceTint().R + 0.3f);
	Client->GetDrinkEffect()->Stop();
	Client->Tick(0.1f);

	// Горілка з салом: гопак, поки триває ефект.
	Client->GetDrinkEffect()->Play(EYosypDrinkEffect::Hopak, 0);
	Client->Tick(0.1f);
	TestEqual(TEXT("Hopak effect dances Hopak"), Client->GetCurrentAnim(), EYosypClientAnim::Hopak);
	Client->GetDrinkEffect()->Stop();
	Client->Tick(0.1f);
	TestEqual(TEXT("Effect over: Idle"), Client->GetCurrentAnim(), EYosypClientAnim::Idle);

	Client->Destroy();
	Settings->Art = SavedArt;
	Settings->Characters = SavedCharacters;
	Time->SetHour(SavedHour);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypClientDrunkBenchTest, "BetterCallYosyp.Orders.ClientDrunkBench",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// «Синька» від самогону: справжній дід Михайло синіє, каже репліку, задкує до лавки позаду, сідає, лягає, спить,
// встає й повертається на своє місце. Лавка — куб 200×50×45 см за спиною, як на карті.
bool FYosypClientDrunkBenchTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypClientCharacterTest::GetClientCharacterTestWorld();
	APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	if (!TestNotNull(TEXT("Game world"), World) || !TestNotNull(TEXT("Player pawn"), Player) || !TestNotNull(TEXT("Time"), Time))
	{
		return false;
	}
	const float SavedHour = Time->GetHour();
	Time->SetHour(8.f); // ранок — період Михайла

	// Далеко внизу, де немає карти: клієнт дивиться по +X, лавка — на 150 см позаду (центр), верх на 45 см.
	const FVector Home = Player->GetActorLocation() + FVector(0.f, 0.f, -80000.f);
	AStaticMeshActor* Bench = World->SpawnActor<AStaticMeshActor>(Home + FVector(-150.f, 0.f, 22.5f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Bench"), Bench))
	{
		Time->SetHour(SavedHour);
		return false;
	}
	Bench->SetMobility(EComponentMobility::Movable);
	Bench->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Bench->SetActorScale3D(FVector(0.5f, 2.f, 0.45f)); // 50 см углиб (X), 200 см уздовж (Y), 45 см заввишки
	Bench->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Bench->GetStaticMeshComponent()->SetCollisionResponseToAllChannels(ECR_Block);

	AYosypClient* Client = YosypClientCharacterTest::SpawnCharacterClient(World, Home, TEXT("Mykhailo"));
	AStaticMeshActor* Wall = nullptr;
	const bool bReady = TestNotNull(TEXT("Client"), Client) && Client->HasCharacter();
	if (!bReady)
	{
		AddWarning(TEXT("Mykhailo is not imported: drunk bench sequence skipped"));
	}
	else if (TestTrue(TEXT("Samohon starts the sequence"), Client->StartDrunkSequence()))
	{
		TestEqual(TEXT("Woozy first"), Client->GetDrunkPhase(), EYosypDrunkPhase::Woozy);
		TestEqual(TEXT("Woozy animation"), Client->GetCurrentAnim(), EYosypClientAnim::Woozy);
		TestFalse(TEXT("Says the line"), Client->GetSpeech().IsEmpty());
		TestTrue(TEXT("Bench found behind"), Client->HasBench());
		const FVector Sit = Client->GetBenchSitPoint();
		TestTrue(TEXT("Sits over the bench seat"), FMath::Abs(Sit.X - (Home.X - 150.f)) <= 25.f && FMath::Abs(Sit.Z - Home.Z) < 1.f);
		TestFalse(TEXT("No trading while drunk"), Client->IsInteractingWithPlayer());

		// Кроки по 0.1 с, поки не дійде до потрібного етапу (або не мине ліміт).
		auto RunUntil = [Client](EYosypDrunkPhase Phase, float MaxSeconds)
		{
			for (float Elapsed = 0.f; Elapsed < MaxSeconds && Client->GetDrunkPhase() != Phase; Elapsed += 0.1f)
			{
				Client->Tick(0.1f);
			}
			return Client->GetDrunkPhase() == Phase;
		};
		const bool bToBench = RunUntil(EYosypDrunkPhase::ToBench, 10.f);
		const FLinearColor WoozyTint = Client->GetFaceTint();
		TestTrue(TEXT("Fully blue right after drinking"), bToBench && WoozyTint.B > WoozyTint.R + 0.6f);
		TestEqual(TEXT("Backs up in small steps"), Client->GetCurrentAnim(), EYosypClientAnim::Shuffle);
		TestTrue(TEXT("Backs up and sits down"), RunUntil(EYosypDrunkPhase::SitDown, 15.f));
		TestTrue(TEXT("Actor over the seat when sitting"), FVector::Dist2D(Client->GetActorLocation(), Sit) < 1.f);
		TestTrue(TEXT("Dozes on the bench"), RunUntil(EYosypDrunkPhase::Sit, 5.f));
		Client->Tick(2.f);
		const FLinearColor SeatedTint = Client->GetFaceTint();
		TestTrue(TEXT("Still blue once seated"), SeatedTint.B > SeatedTint.R + 0.6f);
		TestTrue(TEXT("Prompt says the bench"), Client->GetInteractionPrompt_Implementation(nullptr).ToString().Contains(TEXT("на лавці")));
		TestTrue(TEXT("Lies down"), RunUntil(EYosypDrunkPhase::LieDown, 20.f));
		TestTrue(TEXT("Falls asleep"), RunUntil(EYosypDrunkPhase::Sleep, 5.f));
		TestEqual(TEXT("Sleep animation"), Client->GetCurrentAnim(), EYosypClientAnim::Sleep);
		Client->ReceivePunch(Player);
		TestEqual(TEXT("Sleeper ignores punches"), Client->GetDrunkPhase(), EYosypDrunkPhase::Sleep);
		TestFalse(TEXT("Sleeper is not aggressive"), Client->IsAggressive());
		TestTrue(TEXT("Gets up"), RunUntil(EYosypDrunkPhase::GetUp, 400.f));
		TestTrue(TEXT("Gets up, then steps back home"), RunUntil(EYosypDrunkPhase::Return, 5.f) && Client->GetCurrentAnim() == EYosypClientAnim::Shuffle);
		TestTrue(TEXT("Walks back"), RunUntil(EYosypDrunkPhase::None, 20.f));
		TestTrue(TEXT("Back on its spot"), FVector::Dist2D(Client->GetActorLocation(), Home) < 1.f);
		TestTrue(TEXT("Normal face again"), Client->GetFaceTint().Equals(FLinearColor::White));
		Client->Tick(0.1f);
		TestEqual(TEXT("Idle again"), Client->GetCurrentAnim(), EYosypClientAnim::Idle);

		// Без лавки: хитається на місці й нікуди не йде.
		Bench->Destroy();
		Bench = nullptr;
		if (TestTrue(TEXT("Sequence again without a bench"), Client->StartDrunkSequence()))
		{
			TestFalse(TEXT("No bench"), Client->HasBench());
			TestTrue(TEXT("Sways and recovers in place"), RunUntil(EYosypDrunkPhase::None, 30.f));
			TestTrue(TEXT("Stayed on its spot"), FVector::Dist2D(Client->GetActorLocation(), Home) < 1.f);
		}

		// Без лавки, але стіна праворуч за 2 м: «Фух… піду я перепочину», сідає на землю спиною до стіни й спить сидячи.
		Wall = World->SpawnActor<AStaticMeshActor>(Home + FVector(0.f, 200.f, 125.f), FRotator::ZeroRotator);
		Wall->SetMobility(EComponentMobility::Movable);
		Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Wall->SetActorScale3D(FVector(3.f, 0.2f, 2.5f)); // 300 см уздовж X, 20 см завтовшки, 250 см заввишки
		Wall->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Wall->GetStaticMeshComponent()->SetCollisionResponseToAllChannels(ECR_Block);
		if (TestTrue(TEXT("Sequence again by a wall"), Client->StartDrunkSequence()))
		{
			TestTrue(TEXT("Rests by the wall"), Client->IsSittingByWall());
			const FVector WallSit = Client->GetBenchSitPoint();
			TestTrue(TEXT("Sits with the back 40 cm from the wall"), FMath::Abs(WallSit.Y - (Home.Y + 190.f - 40.f)) < 5.f);
			TestTrue(TEXT("Walks to the wall"), RunUntil(EYosypDrunkPhase::ToBench, 10.f));
			TestTrue(TEXT("Says he'll have a rest"), Client->GetSpeech().ToString().Contains(TEXT("перепочину")));
			TestTrue(TEXT("Sits down on the ground"), RunUntil(EYosypDrunkPhase::SitDown, 20.f));
			TestEqual(TEXT("Wall sit-down animation"), Client->GetCurrentAnim(), EYosypClientAnim::WallSitDown);
			TestTrue(TEXT("Back to the wall"), FMath::Abs(FRotator::NormalizeAxis(Client->GetActorRotation().Yaw + 90.f)) < 2.f);
			TestTrue(TEXT("Sleeps sitting"), Client->IsSleepingSitting());
			TestTrue(TEXT("Dozes by the wall"), RunUntil(EYosypDrunkPhase::Sit, 10.f)
				&& Client->GetInteractionPrompt_Implementation(nullptr).ToString().Contains(TEXT("під стіною")));
			TestTrue(TEXT("Falls asleep without lying down"), RunUntil(EYosypDrunkPhase::Sleep, 30.f) && Client->GetCurrentAnim() == EYosypClientAnim::WallSit);
			TestTrue(TEXT("Prompt says asleep sitting"), Client->GetInteractionPrompt_Implementation(nullptr).ToString().Contains(TEXT("сидячи")));
			TestTrue(TEXT("Gets up from sitting"), RunUntil(EYosypDrunkPhase::GetUp, 400.f) && Client->GetCurrentAnim() == EYosypClientAnim::WallSitDown);
			TestTrue(TEXT("Walks home from the wall"), RunUntil(EYosypDrunkPhase::None, 30.f));
			TestTrue(TEXT("Home again"), FVector::Dist2D(Client->GetActorLocation(), Home) < 1.f);
		}
	}
	if (Wall)
	{
		Wall->Destroy();
	}
	if (Client)
	{
		Client->Destroy();
	}
	if (Bench)
	{
		Bench->Destroy();
	}
	Time->SetHour(SavedHour);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypClientDrunkCounterTest, "BetterCallYosyp.Orders.ClientDrunkCounter",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// «Синька» на прилавку: тітка Ніна (з анімаціями Counter*) задкує до прилавка 100 см за спиною, вилазить на нього, спить і злазить;
// дід Михайло без Counter* прилавка не бере.
bool FYosypClientDrunkCounterTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypClientCharacterTest::GetClientCharacterTestWorld();
	APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	if (!TestNotNull(TEXT("Game world"), World) || !TestNotNull(TEXT("Player pawn"), Player) || !TestNotNull(TEXT("Time"), Time))
	{
		return false;
	}
	const float SavedHour = Time->GetHour();
	// Далеко внизу: клієнт дивиться по +X, прилавок 90 см углиб, 280 см уздовж, 100 см заввишки; передній край — 300 см позаду.
	const FVector Home = Player->GetActorLocation() + FVector(0.f, 0.f, -60000.f);
	AStaticMeshActor* Counter = World->SpawnActor<AStaticMeshActor>(Home + FVector(-345.f, 0.f, 50.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Counter"), Counter))
	{
		return false;
	}
	Counter->SetMobility(EComponentMobility::Movable);
	Counter->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Counter->SetActorScale3D(FVector(0.9f, 2.8f, 1.f));
	Counter->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Counter->GetStaticMeshComponent()->SetCollisionResponseToAllChannels(ECR_Block);

	Time->SetHour(8.f);
	AYosypClient* Grandpa = YosypClientCharacterTest::SpawnCharacterClient(World, Home, TEXT("Mykhailo"));
	if (Grandpa && Grandpa->HasCharacter() && TestTrue(TEXT("Mykhailo gets drunk"), Grandpa->StartDrunkSequence()))
	{
		TestFalse(TEXT("Mykhailo does not climb counters"), Grandpa->HasBench() || Grandpa->IsCounterSeat());
		Grandpa->StopDrunkSequence();
	}
	if (Grandpa)
	{
		Grandpa->Destroy();
	}

	Time->SetHour(13.f);
	AYosypClient* Client = YosypClientCharacterTest::SpawnCharacterClient(World, Home, TEXT("Nina"));
	if (!TestNotNull(TEXT("Client"), Client) || !Client->HasCharacter())
	{
		AddWarning(TEXT("Nina is not imported: drunk counter sequence skipped"));
	}
	else if (TestTrue(TEXT("Samohon starts the sequence"), Client->StartDrunkSequence()))
	{
		auto RunUntil = [Client](EYosypDrunkPhase Phase, float MaxSeconds)
		{
			for (float Elapsed = 0.f; Elapsed < MaxSeconds && Client->GetDrunkPhase() != Phase; Elapsed += 0.1f)
			{
				Client->Tick(0.1f);
			}
			return Client->GetDrunkPhase() == Phase;
		};
		TestTrue(TEXT("Counter found behind"), Client->HasBench() && Client->IsCounterSeat());
		const FVector Sit = Client->GetBenchSitPoint();
		TestTrue(TEXT("Sits over the counter edge"), FMath::Abs(Sit.X - (Home.X - 322.f)) <= 15.f);
		TestTrue(TEXT("Heads for the counter"), RunUntil(EYosypDrunkPhase::ToBench, 25.f));
		Client->Tick(0.1f);
		TestEqual(TEXT("Walks to the counter face first"), Client->GetCurrentAnim(), EYosypClientAnim::Walk);
		for (int32 Step = 0; Step < 20; ++Step)
		{
			Client->Tick(0.1f);
		}
		TestTrue(TEXT("Turned towards the counter"), FMath::Abs(FRotator::NormalizeAxis(Client->GetActorRotation().Yaw - 180.f)) < 10.f);
		TestTrue(TEXT("Reaches the counter"), RunUntil(EYosypDrunkPhase::SitDown, 25.f));
		TestTrue(TEXT("Turns her back to the counter"), FMath::Abs(FRotator::NormalizeAxis(Client->GetActorRotation().Yaw)) < 1.f);
		TestEqual(TEXT("Climbs onto the counter"), Client->GetCurrentAnim(), EYosypClientAnim::CounterSitDown);
		TestTrue(TEXT("Sits on the counter"), RunUntil(EYosypDrunkPhase::Sit, 5.f) && Client->GetCurrentAnim() == EYosypClientAnim::CounterSit);
		Client->Tick(2.f);
		const FLinearColor Tint = Client->GetFaceTint();
		TestTrue(TEXT("Blue on the counter"), Tint.B > Tint.R + 0.6f);
		TestTrue(TEXT("Sleeps on the counter"), RunUntil(EYosypDrunkPhase::Sleep, 30.f) && Client->GetCurrentAnim() == EYosypClientAnim::CounterSleep);
		TestTrue(TEXT("Climbs down"), RunUntil(EYosypDrunkPhase::GetUp, 400.f) && Client->GetCurrentAnim() == EYosypClientAnim::CounterGetUp);
		TestTrue(TEXT("Walks back"), RunUntil(EYosypDrunkPhase::None, 30.f));
		TestTrue(TEXT("Back on her spot"), FVector::Dist2D(Client->GetActorLocation(), Home) < 1.f);
	}
	if (Client)
	{
		Client->Destroy();
	}
	Counter->Destroy();
	Time->SetHour(SavedHour);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypClientGroundRestTest, "BetterCallYosyp.Orders.ClientGroundRest",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Колян (RestSpot=Ground у Data/Clients.csv) лавок не визнає: навіть з лавкою за спиною й без стіни сідає просто на землю,
// куняє, лягає й спить там же; каже свої репліки, а не дідові.
bool FYosypClientGroundRestTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypClientCharacterTest::GetClientCharacterTestWorld();
	APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	if (!TestNotNull(TEXT("Game world"), World) || !TestNotNull(TEXT("Player pawn"), Player) || !TestNotNull(TEXT("Time"), Time))
	{
		return false;
	}
	const float SavedHour = Time->GetHour();
	Time->SetHour(19.f); // вечір — період Коляна
	const FVector Home = Player->GetActorLocation() + FVector(0.f, 0.f, -70000.f);
	AStaticMeshActor* Bench = World->SpawnActor<AStaticMeshActor>(Home + FVector(-150.f, 0.f, 22.5f), FRotator::ZeroRotator);
	if (Bench)
	{
		Bench->SetMobility(EComponentMobility::Movable);
		Bench->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Bench->SetActorScale3D(FVector(0.5f, 2.f, 0.45f));
		Bench->GetStaticMeshComponent()->SetCollisionResponseToAllChannels(ECR_Block);
	}
	AYosypClient* Client = YosypClientCharacterTest::SpawnCharacterClient(World, Home, TEXT("Kolyan"));
	if (!TestNotNull(TEXT("Client"), Client) || !Client->HasCharacter())
	{
		AddWarning(TEXT("Kolyan is not imported: ground rest skipped"));
	}
	else if (TestTrue(TEXT("Samohon starts the sequence"), Client->StartDrunkSequence()))
	{
		auto RunUntil = [Client](EYosypDrunkPhase Phase, float MaxSeconds)
		{
			for (float Elapsed = 0.f; Elapsed < MaxSeconds && Client->GetDrunkPhase() != Phase; Elapsed += 0.1f)
			{
				Client->Tick(0.1f);
			}
			return Client->GetDrunkPhase() == Phase;
		};
		const FString Line = Client->GetSpeech().ToString();
		TestFalse(TEXT("Not grandpa's line"), Line.Contains(TEXT("внучку")));
		TestTrue(TEXT("Kolyan's own line"), Line.Contains(TEXT("трактор")));
		TestTrue(TEXT("Ignores the bench, rests on the ground"), Client->IsSittingByWall());
		TestTrue(TEXT("Sits right where he stood"), FVector::Dist2D(Client->GetBenchSitPoint(), Home - FVector(50.f, 0.f, 0.f)) < 1.f);
		TestTrue(TEXT("Says he'll have a rest"), RunUntil(EYosypDrunkPhase::ToBench, 10.f) && Client->GetSpeech().ToString().Contains(TEXT("перепочину")));
		TestTrue(TEXT("Sits down on the ground"), RunUntil(EYosypDrunkPhase::SitDown, 5.f) && Client->GetCurrentAnim() == EYosypClientAnim::WallSitDown);
		TestTrue(TEXT("Dozes on the ground"), RunUntil(EYosypDrunkPhase::Sit, 5.f) && Client->GetCurrentAnim() == EYosypClientAnim::WallSit);
		TestTrue(TEXT("Sleeps on the ground"), RunUntil(EYosypDrunkPhase::Sleep, 30.f) && Client->GetCurrentAnim() == EYosypClientAnim::WallSleep);
		TestTrue(TEXT("Gets up and goes home"), RunUntil(EYosypDrunkPhase::None, 420.f));
		TestTrue(TEXT("Home"), FVector::Dist2D(Client->GetActorLocation(), Home) < 1.f);
	}
	if (Client)
	{
		Client->Destroy();
	}
	if (Bench)
	{
		Bench->Destroy();
	}
	Time->SetHour(SavedHour);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypClientMapSpotsTest, "BetterCallYosyp.Orders.ClientMapSpots",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// На справжній карті: Колян після самогону знаходить стіну, біля якої сяде (лавки біля нього немає), а Михайло й Колян
// після перцівки біжать до свого колодязя (scripts/place_water_wells.py).
bool FYosypClientMapSpotsTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypClientCharacterTest::GetClientCharacterTestWorld();
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	if (!TestNotNull(TEXT("Game world"), World) || !TestNotNull(TEXT("Time"), Time))
	{
		return false;
	}
	const float SavedHour = Time->GetHour();
	struct FCase { const TCHAR* Id; float Hour; };
	// Степан задкує до зупинки й перечіпляється через її підлогу (~1.3 м позаду), Ніна вилазить на прилавок ятки (~4.6 м),
	// Дімон біля клубу лавки не має — сідає під стіну клубу.
	for (const FCase& Case : { FCase{ TEXT("Stepan"), 19.f }, FCase{ TEXT("Nina"), 13.f }, FCase{ TEXT("Dimon"), 23.f } })
	{
		AYosypClient* Client = nullptr;
		for (TActorIterator<AYosypClient> It(World); It; ++It)
		{
			if (It->GetClientId() == Case.Id)
			{
				Client = *It;
			}
		}
		if (!Client || !Client->HasCharacter())
		{
			AddWarning(FString::Printf(TEXT("Client %s with a character is not on the map: skipped"), Case.Id));
			continue;
		}
		Time->SetHour(Case.Hour);
		Client->Tick(0.1f);
		if (!TestTrue(FString::Printf(TEXT("%s is present"), Case.Id), Client->IsPresent()))
		{
			continue;
		}
		// як у грі: Йосип продає самогон (ефект напою + «синька»)
		Client->NotifyBought(TEXT("Samohon"), 60, 3);
		if (!TestTrue(FString::Printf(TEXT("%s gets drunk"), Case.Id), Client->GetDrunkPhase() != EYosypDrunkPhase::None))
		{
			continue;
		}
		const bool bNina = FCString::Strcmp(Case.Id, TEXT("Nina")) == 0;
		const bool bStepan = FCString::Strcmp(Case.Id, TEXT("Stepan")) == 0;
		const float Distance = FVector::Dist2D(Client->GetBenchSitPoint(), Client->GetActorLocation());
		AddInfo(FString::Printf(TEXT("%s: spot %.0f cm away, wall %d, counter %d, trip %d (ledge %.1f cm)"), Case.Id, Distance,
			Client->IsSittingByWall(), Client->IsCounterSeat(), Client->IsTripSeat(), Client->GetTripLedgeHeight()));
		if (FCString::Strcmp(Case.Id, TEXT("Dimon")) == 0)
		{
			TestTrue(TEXT("Dimon rests by the club wall"), Client->HasBench() && Client->IsSittingByWall() && Distance < 300.f);
			TestTrue(TEXT("Dimon sleeps sitting"), Client->IsSleepingSitting());
		}
		else
		{
			TestTrue(FString::Printf(TEXT("%s finds a place to sleep behind"), Case.Id), Client->HasBench() && !Client->IsSittingByWall());
			TestEqual(FString::Printf(TEXT("%s: counter"), Case.Id), Client->IsCounterSeat(), bNina);
			TestEqual(FString::Printf(TEXT("%s: trips over a ledge"), Case.Id), Client->IsTripSeat(), bStepan);
			TestTrue(FString::Printf(TEXT("%s: the spot is behind (%.0f cm)"), Case.Id, Distance),
				bStepan ? Distance > 60.f && Distance < 250.f : Distance > 250.f && Distance < 500.f);
		}
		if (bStepan && Client->IsTripSeat())
		{
			auto RunUntil = [Client](EYosypDrunkPhase Phase, float MaxSeconds)
			{
				for (float Elapsed = 0.f; Elapsed < MaxSeconds && Client->GetDrunkPhase() != Phase; Elapsed += 0.1f)
				{
					Client->Tick(0.1f);
				}
				return Client->GetDrunkPhase() == Phase;
			};
			TestTrue(TEXT("Stepan trips over the stop floor"), RunUntil(EYosypDrunkPhase::SitDown, 20.f)
				&& Client->GetCurrentAnim() == EYosypClientAnim::TripFall && !Client->GetSpeech().IsEmpty());
			TestTrue(TEXT("Stepan dozes on the ledge"), RunUntil(EYosypDrunkPhase::Sit, 5.f) && Client->GetCurrentAnim() == EYosypClientAnim::TripSit);
			TestTrue(TEXT("Stepan sleeps on the stop floor"), RunUntil(EYosypDrunkPhase::Sleep, 15.f)
				&& Client->GetCurrentAnim() == EYosypClientAnim::TripSleep);
		}
		Client->StopDrunkSequence();
		Client->GetDrinkEffect()->Stop();
	}
	for (const FCase& Case : { FCase{ TEXT("Mykhailo"), 8.f }, FCase{ TEXT("Kolyan"), 19.f } })
	{
		AYosypClient* Client = nullptr;
		for (TActorIterator<AYosypClient> It(World); It; ++It)
		{
			if (It->GetClientId() == Case.Id)
			{
				Client = *It;
			}
		}
		if (!Client || !Client->HasCharacter())
		{
			AddWarning(FString::Printf(TEXT("Client %s with a character is not on the map: skipped"), Case.Id));
			continue;
		}
		Time->SetHour(Case.Hour);
		Client->Tick(0.1f);
		if (!TestTrue(FString::Printf(TEXT("%s is present"), Case.Id), Client->IsPresent()))
		{
			continue;
		}
		const FVector Home = Client->GetActorLocation();
		if (FCString::Strcmp(Case.Id, TEXT("Kolyan")) == 0 && TestTrue(TEXT("Kolyan gets drunk"), Client->StartDrunkSequence()))
		{
			TestTrue(TEXT("Kolyan rests on the ground"), Client->IsSittingByWall());
			Client->StopDrunkSequence();
		}
		if (TestTrue(FString::Printf(TEXT("%s takes pertsivka"), Case.Id), Client->StartFireSequence()))
		{
			for (float Elapsed = 0.f; Elapsed < 20.f && Client->GetFirePhase() != EYosypFirePhase::ToWater; Elapsed += 0.1f)
			{
				Client->Tick(0.1f);
			}
			const AActor* Water = Client->GetWaterTarget();
			// свій колодязь стоїть за 4–8 м від місця клієнта
			TestTrue(FString::Printf(TEXT("%s runs to its well"), Case.Id), Water && Water->ActorHasTag(TEXT("YosypWater"))
				&& FVector::Dist2D(Water->GetActorLocation(), Home) < 900.f && Client->GetFirePhase() == EYosypFirePhase::ToWater);
			for (float Elapsed = 0.f; Elapsed < 10.f && Client->GetFirePhase() == EYosypFirePhase::ToWater; Elapsed += 0.05f)
			{
				Client->Tick(0.05f);
			}
			TestEqual(FString::Printf(TEXT("%s reaches well and dunks smoothly"), Case.Id), Client->GetFirePhase(), EYosypFirePhase::Dunk);
			Client->StopFireSequence();
		}
		TestTrue(FString::Printf(TEXT("%s back home"), Case.Id), FVector::Dist2D(Client->GetActorLocation(), Home) < 1.f);
	}
	Time->SetHour(SavedHour);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypClientPertsivkaTest, "BetterCallYosyp.Orders.ClientPertsivka",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Перцівка: справжній дід Михайло закипає, видихає вогонь (оглушує поліцейського попереду й відкидає Йосипа, обсмалює
// вуса), бігає з палаючою головою, тоді біжить до колодязя за 30 м (куб з тегом YosypWater), пірнає, стоїть мокрий і йде на місце.
// Потім без діжки: вогонь гасне сам за PanicMaxSeconds.
bool FYosypClientPertsivkaTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypClientCharacterTest::GetClientCharacterTestWorld();
	APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	UYosypTimeSubsystem* Time = World ? UYosypTimeSubsystem::Get(World) : nullptr;
	if (!TestNotNull(TEXT("Game world"), World) || !TestNotNull(TEXT("Player pawn"), Player) || !TestNotNull(TEXT("Time"), Time))
	{
		return false;
	}
	const float SavedHour = Time->GetHour();
	Time->SetHour(8.f); // ранок — період Михайла
	const FVector SavedPlayer = Player->GetActorLocation();

	// Далеко внизу, де немає карти: клієнт дивиться по +X; діжка 60×60×80 см — за 5–6 м убік.
	const FVector Home = SavedPlayer + FVector(0.f, 0.f, -90000.f);
	AStaticMeshActor* Barrel = World->SpawnActor<AStaticMeshActor>(Home + FVector(2500.f, 1600.f, 40.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Barrel"), Barrel))
	{
		Time->SetHour(SavedHour);
		return false;
	}
	Barrel->SetMobility(EComponentMobility::Movable);
	Barrel->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Barrel->SetActorScale3D(FVector(0.6f, 0.6f, 0.8f));
	Barrel->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Barrel->GetStaticMeshComponent()->SetCollisionResponseToAllChannels(ECR_Block);
	Barrel->Tags.Add(TEXT("YosypWater"));

	FActorSpawnParameters PoliceParams;
	PoliceParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYosypPolice* Police = World->SpawnActor<AYosypPolice>(Home + FVector(200.f, 0.f, 90.f), FRotator(0.f, 180.f, 0.f), PoliceParams);

	AYosypClient* Client = YosypClientCharacterTest::SpawnCharacterClient(World, Home, TEXT("Mykhailo"));
	const bool bReady = TestNotNull(TEXT("Client"), Client) && Client->HasCharacter() && TestNotNull(TEXT("Police"), Police);
	if (!bReady)
	{
		AddWarning(TEXT("Mykhailo is not imported: pertsivka sequence skipped"));
	}
	else if (TestTrue(TEXT("Pertsivka starts the sequence"), Client->StartFireSequence()))
	{
		// Йосип стоїть трохи збоку попереду — під вогнем.
		Player->SetActorLocation(Home + FVector(150.f, 60.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);

		auto RunUntil = [Client](EYosypFirePhase Phase, float MaxSeconds)
		{
			for (float Elapsed = 0.f; Elapsed < MaxSeconds && Client->GetFirePhase() != Phase; Elapsed += 0.1f)
			{
				Client->Tick(0.1f);
			}
			return Client->GetFirePhase() == Phase;
		};
		TestEqual(TEXT("Boils first"), Client->GetFirePhase(), EYosypFirePhase::Boil);
		TestEqual(TEXT("Boil animation"), Client->GetCurrentAnim(), EYosypClientAnim::Boil);
		TestFalse(TEXT("Says the line"), Client->GetSpeech().IsEmpty());
		TestFalse(TEXT("No trading while boiling"), Client->IsInteractingWithPlayer());
		TestTrue(TEXT("Breathes fire"), RunUntil(EYosypFirePhase::Breath, 5.f));
		TestTrue(TEXT("Face red to the top of the head"), Client->GetHeatLevel() > 150.f);
		TestTrue(TEXT("Runs in panic"), RunUntil(EYosypFirePhase::Panic, 5.f));
		TestEqual(TEXT("Police in front is scorched"), Police->GetState(), EYosypPoliceState::Stunned);
		TestTrue(TEXT("Yosyp is knocked back"), Client->GetPlayerKnockbacks() >= 1);
		TestEqual(TEXT("Moustache singed"), Client->GetSootAmount(), 1.f);
		Player->SetActorLocation(SavedPlayer, false, nullptr, ETeleportType::TeleportPhysics);
		Client->Tick(0.1f);
		TestEqual(TEXT("Panic run animation"), Client->GetCurrentAnim(), EYosypClientAnim::PanicRun);
		TestTrue(TEXT("Sooty face while burning"), Client->GetFaceTint().R < 0.5f);
		TestTrue(TEXT("Head is on fire"), Client->GetDrinkEffect()->GetVisibleParticles() > 0);
		Client->ReceivePunch(Player);
		TestFalse(TEXT("Burning client ignores punches"), Client->IsAggressive());
		TestFalse(TEXT("Runs around first"), RunUntil(EYosypFirePhase::ToWater, 3.f));
		TestTrue(TEXT("Heads for the well 30 m away"), RunUntil(EYosypFirePhase::ToWater, 3.f) && Client->GetWaterTarget() == Barrel);
		TestTrue(TEXT("Dunks the head"), RunUntil(EYosypFirePhase::Dunk, 40.f));
		const float FromBarrel = FVector::Dist2D(Client->GetActorLocation(), Barrel->GetActorLocation());
		TestTrue(TEXT("Stands by the barrel"), FMath::Abs(FromBarrel - 60.f) < 5.f);
		TestEqual(TEXT("Dunk animation"), Client->GetCurrentAnim(), EYosypClientAnim::Dunk);
		TestTrue(TEXT("Stands wet"), RunUntil(EYosypFirePhase::Wet, 5.f));
		TestTrue(TEXT("Face washed"), Client->GetFaceTint().Equals(FLinearColor::White));
		TestTrue(TEXT("Walks back"), RunUntil(EYosypFirePhase::Return, 25.f) && Client->GetCurrentAnim() == EYosypClientAnim::Walk);
		TestEqual(TEXT("Moustache stays singed"), Client->GetSootAmount(), 1.f);
		TestTrue(TEXT("Back home"), RunUntil(EYosypFirePhase::None, 80.f));
		TestTrue(TEXT("On its spot"), FVector::Dist2D(Client->GetActorLocation(), Home) < 1.f);
		Client->Tick(0.1f);
		TestEqual(TEXT("Idle again"), Client->GetCurrentAnim(), EYosypClientAnim::Idle);
		TestFalse(TEXT("Effect over"), Client->GetDrinkEffect()->IsPlaying());

		// Без діжки: бігає, поки вогонь не згасне сам, і йде на місце.
		Barrel->Destroy();
		Barrel = nullptr;
		if (TestTrue(TEXT("Sequence again without water"), Client->StartFireSequence()))
		{
			TestTrue(TEXT("Panics"), RunUntil(EYosypFirePhase::Panic, 10.f));
			TestTrue(TEXT("Fire goes out by itself"), RunUntil(EYosypFirePhase::Return, 70.f));
			TestTrue(TEXT("Comes home"), RunUntil(EYosypFirePhase::None, 40.f));
			TestTrue(TEXT("On its spot again"), FVector::Dist2D(Client->GetActorLocation(), Home) < 1.f);
		}
	}
	Player->SetActorLocation(SavedPlayer, false, nullptr, ETeleportType::TeleportPhysics);
	if (Client)
	{
		Client->Destroy();
	}
	if (Police)
	{
		Police->Destroy();
	}
	if (Barrel)
	{
		Barrel->Destroy();
	}
	Time->SetHour(SavedHour);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypClientDrinkFxTest, "BetterCallYosyp.Orders.ClientDrinkFx",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Гопак (горілка з салом): над головою злітають ноти, клієнт вигукує й рум'яніє; заглушка ще й пилить, коли приземляється.
// Хрінівка у Степана: анімація RedEyes («очі на лоба»), білки червоніють (EyeRed), течуть сльози, без куль-заглушок.
bool FYosypClientDrinkFxTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypClientCharacterTest::GetClientCharacterTestWorld();
	APawn* Player = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	if (!TestNotNull(TEXT("Game world"), World) || !TestNotNull(TEXT("Player pawn"), Player))
	{
		return false;
	}
	const FVector Base = Player->GetActorLocation() + FVector(0.f, 0.f, -70000.f);
	auto TickBoth = [](AYosypClient* Client, float Seconds)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += 0.05f)
		{
			Client->GetDrinkEffect()->TickComponent(0.05f, LEVELTICK_All, nullptr);
			Client->Tick(0.05f);
		}
	};

	// Заглушка (Аркадій не має персонажа; у Валери модель з'явилась у PR #40): підскакує, пилить і пускає ноти.
	AYosypClient* Stub = YosypClientCharacterTest::SpawnCharacterClient(World, Base, TEXT("Arkadiy"));
	if (TestNotNull(TEXT("Stub client"), Stub))
	{
		Stub->GetDrinkEffect()->Play(EYosypDrinkEffect::Hopak, 0);
		TickBoth(Stub, 1.1f);
		const UYosypDrinkEffectComponent* Effect = Stub->GetDrinkEffect();
		TestTrue(TEXT("Stub hopak: notes fly"), Effect->GetVisibleNotes() >= 2);
		TestTrue(TEXT("Stub hopak: dust on landing"), Effect->GetVisibleParticles() > Effect->GetVisibleNotes());
		TestFalse(TEXT("Stub hopak: shouts"), Stub->GetSpeech().IsEmpty());
		Stub->GetDrinkEffect()->Stop();
		TestTrue(TEXT("Stub hopak over: silent"), Stub->GetSpeech().IsEmpty());
		Stub->Destroy();
	}

	// Анімований дід Михайло: гопак анімацією, рум'янець, вигуки по черзі, ноти над його справжньою головою.
	AYosypClient* Dancer = YosypClientCharacterTest::SpawnCharacterClient(World, Base + FVector(400.f, 0.f, 0.f), TEXT("Mykhailo"));
	if (TestNotNull(TEXT("Mykhailo"), Dancer) && Dancer->HasCharacter())
	{
		Dancer->GetDrinkEffect()->Play(EYosypDrinkEffect::Hopak, 0);
		TickBoth(Dancer, 0.1f);
		TestEqual(TEXT("Dances the hopak"), Dancer->GetCurrentAnim(), EYosypClientAnim::Hopak);
		TestTrue(TEXT("Blushes while dancing"), Dancer->GetFaceTint().G < 0.9f && Dancer->GetFaceTint().R > 0.9f);
		const FString FirstLine = Dancer->GetSpeech().ToString();
		TestFalse(TEXT("Shouts while dancing"), FirstLine.IsEmpty());
		TickBoth(Dancer, 1.7f);
		TestNotEqual(TEXT("Next shout"), Dancer->GetSpeech().ToString(), FirstLine);
		TestTrue(TEXT("Notes over the head"), Dancer->GetDrinkEffect()->GetVisibleNotes() >= 2);
		Dancer->GetDrinkEffect()->Stop();
		TickBoth(Dancer, 0.1f);
		TestTrue(TEXT("Hopak over: normal face"), Dancer->GetFaceTint().Equals(FLinearColor::White));
	}
	else
	{
		AddWarning(TEXT("Mykhailo is not imported: animated hopak skipped"));
	}
	if (Dancer)
	{
		Dancer->Destroy();
	}

	// Хрінівка в клієнтів з кістками очей: очі на лоба, сльози, «а-а-а…» і «Апчхи!».
	float Offset = 800.f;
	for (const TCHAR* EyesId : {TEXT("Stepan"), TEXT("Nina"), TEXT("Mykhailo"), TEXT("Kolyan"), TEXT("Dimon")})
	{
		AYosypClient* Drinker = YosypClientCharacterTest::SpawnCharacterClient(World, Base + FVector(Offset, 0.f, 0.f), EyesId);
		Offset += 300.f;
		if (TestNotNull(EyesId, Drinker) && Drinker->HasCharacter())
		{
			USkeletalMeshComponent* Body = Drinker->FindComponentByClass<USkeletalMeshComponent>();
			TestTrue(FString::Printf(TEXT("%s has eye bones"), EyesId), Body && Body->GetBoneIndex(TEXT("eye_l")) != INDEX_NONE && Body->GetBoneIndex(TEXT("eye_r")) != INDEX_NONE);
			// маска очей (червоне все око на EyeRed) — у кольорі вершин
			TestTrue(FString::Printf(TEXT("%s has the eye mask in vertex colors"), EyesId), Body && Body->GetSkeletalMeshAsset() && Body->GetSkeletalMeshAsset()->GetHasVertexColors());
			Drinker->GetDrinkEffect()->Play(EYosypDrinkEffect::RedEyes, 0);
			TickBoth(Drinker, 0.1f);
			TestEqual(FString::Printf(TEXT("%s: eyes pop out"), EyesId), Drinker->GetCurrentAnim(), EYosypClientAnim::RedEyes);
			TestFalse(FString::Printf(TEXT("%s: says it"), EyesId), Drinker->GetSpeech().IsEmpty());
			TickBoth(Drinker, 0.6f);
			TestEqual(FString::Printf(TEXT("%s: eye whites fully red"), EyesId), Drinker->GetEyeRedAmount(), 1.f);
			TestTrue(FString::Printf(TEXT("%s: tears run"), EyesId), Drinker->GetDrinkEffect()->GetVisibleParticles() > 0);
			const FString PopLine = Drinker->GetSpeech().ToString();
			TickBoth(Drinker, Drinker->GetSneezeTime() - 0.5f - 0.7f);
			const FString WindupLine = Drinker->GetSpeech().ToString();
			TestTrue(FString::Printf(TEXT("%s: takes a breath before sneezing"), EyesId), WindupLine != PopLine && !Drinker->HasSneezed());
			TickBoth(Drinker, 0.7f);
			TestTrue(FString::Printf(TEXT("%s: sneezes"), EyesId), Drinker->HasSneezed() && Drinker->GetSpeech().ToString() != WindupLine);
			TestEqual(FString::Printf(TEXT("%s: nobody in front"), EyesId), Drinker->GetSneezeHits(), 0);
			TickBoth(Drinker, Drinker->GetDrinkEffect()->GetDuration());
			TestFalse(FString::Printf(TEXT("%s: effect over"), EyesId), Drinker->GetDrinkEffect()->IsPlaying());
			TestEqual(FString::Printf(TEXT("%s: eyes back to normal"), EyesId), Drinker->GetEyeRedAmount(), 0.f);
			TestEqual(FString::Printf(TEXT("%s: back to idle"), EyesId), Drinker->GetCurrentAnim(), EYosypClientAnim::Idle);
		}
		else
		{
			AddWarning(FString::Printf(TEXT("%s is not imported: khrinivka skipped"), EyesId));
		}
		if (Drinker)
		{
			Drinker->Destroy();
		}
	}

	// Медова з перцем у Дімона: «чайник» — червоніє (HeatLevel), з вух б'є пара, свистить, видихає хмарку, без сірих куль.
	AYosypClient* Kettle = YosypClientCharacterTest::SpawnCharacterClient(World, Base + FVector(Offset, 0.f, 0.f), TEXT("Dimon"));
	if (TestNotNull(TEXT("Dimon"), Kettle) && Kettle->HasCharacter())
	{
		Kettle->GetDrinkEffect()->Play(EYosypDrinkEffect::EarSmoke, 0);
		TickBoth(Kettle, 0.1f);
		TestEqual(TEXT("Kettle animation"), Kettle->GetCurrentAnim(), EYosypClientAnim::EarSmoke);
		const FString HeatLine = Kettle->GetSpeech().ToString();
		TestFalse(TEXT("Kettle: says it burns"), HeatLine.IsEmpty());
		TestEqual(TEXT("Kettle: no stub smoke yet"), Kettle->GetDrinkEffect()->GetVisibleParticles(), 0);
		const USkeletalMeshComponent* KettleBody = Kettle->FindComponentByClass<USkeletalMeshComponent>();
		const float Height = KettleBody && KettleBody->GetSkeletalMeshAsset() ? KettleBody->GetSkeletalMeshAsset()->GetImportedBounds().BoxExtent.Z * 2.f : 178.f;
		TickBoth(Kettle, Kettle->GetKettleJetStart() + 0.4f);
		TestTrue(TEXT("Kettle: face red up to the crown"), Kettle->GetHeatLevel() > Height);
		TestTrue(TEXT("Kettle: steam from the ears"), Kettle->GetKettleSteamPuffs() > 20 && Kettle->GetDrinkEffect()->GetVisibleParticles() > 10);
		TestNotEqual(TEXT("Kettle: whistles"), Kettle->GetSpeech().ToString(), HeatLine);
		TestFalse(TEXT("Kettle: not exhaled yet"), Kettle->HasKettleExhaled());
		TickBoth(Kettle, Kettle->GetKettleExhaleTime() - Kettle->GetKettleJetStart());
		TestTrue(TEXT("Kettle: exhales a cloud"), Kettle->HasKettleExhaled());
		TickBoth(Kettle, Kettle->GetDrinkEffect()->GetDuration());
		TestFalse(TEXT("Kettle: effect over"), Kettle->GetDrinkEffect()->IsPlaying());
		TestTrue(TEXT("Kettle: face normal again"), Kettle->GetHeatLevel() < 0.f);
		TestEqual(TEXT("Kettle: back to idle"), Kettle->GetCurrentAnim(), EYosypClientAnim::Idle);
	}
	else
	{
		AddWarning(TEXT("Dimon is not imported: kettle skipped"));
	}
	if (Kettle)
	{
		Kettle->Destroy();
	}

	// Чих у Йосипа: Степан за 1.5 м перед гравцем дивиться на нього — Йосипа відкидає, очі застилають сльози.
	ACharacter* PlayerCharacter = Cast<ACharacter>(Player);
	UYosypHandsComponent* Hands = Player->FindComponentByClass<UYosypHandsComponent>();
	const FVector PlayerHome = Player->GetActorLocation();
	const float HalfHeight = PlayerCharacter ? PlayerCharacter->GetSimpleCollisionHalfHeight() : 90.f;
	AYosypClient* Sneezer = YosypClientCharacterTest::SpawnCharacterClient(World, PlayerHome - FVector(150.f, 0.f, HalfHeight), TEXT("Stepan"));
	if (TestNotNull(TEXT("Sneezer"), Sneezer) && Sneezer->HasCharacter() && TestNotNull(TEXT("Hands"), Hands))
	{
		Sneezer->GetDrinkEffect()->Play(EYosypDrinkEffect::RedEyes, 0);
		TickBoth(Sneezer, Sneezer->GetSneezeTime() + 0.1f);
		TestEqual(TEXT("Sneeze hits Yosyp"), Sneezer->GetSneezeHits(), 1);
		Hands->TickComponent(0.2f, LEVELTICK_All, nullptr);
		TestTrue(TEXT("Yosyp's eyes fill with tears"), Hands->GetTearsAlpha() > 0.5f);
		const bool bLaunched = PlayerCharacter
			&& (PlayerCharacter->GetCharacterMovement()->PendingLaunchVelocity.X > 100.f || PlayerCharacter->GetVelocity().X > 100.f);
		TestTrue(TEXT("Yosyp is knocked back"), bLaunched);
	}
	else
	{
		AddWarning(TEXT("Stepan is not imported: sneeze at Yosyp skipped"));
	}
	if (Sneezer)
	{
		Sneezer->Destroy();
	}
	if (PlayerCharacter)
	{
		PlayerCharacter->GetCharacterMovement()->StopMovementImmediately();
		PlayerCharacter->GetCharacterMovement()->PendingLaunchVelocity = FVector::ZeroVector;
	}
	Player->SetActorLocation(PlayerHome);
	if (Hands)
	{
		Hands->PlayTears(0.5f);
		Hands->TickComponent(1.f, LEVELTICK_All, nullptr);
	}
	return true;
}

#endif
