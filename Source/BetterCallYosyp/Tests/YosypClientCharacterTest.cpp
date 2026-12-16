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
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypDrinkEffectComponent.h"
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

	// Справжні налаштування проєкту: імпортовані персонажі клієнтів підхоплюються (дід Михайло, Колян).
	for (const TCHAR* RealId : {TEXT("Mykhailo"), TEXT("Kolyan")})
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
		TestTrue(TEXT("A little blue right after drinking"), bToBench && WoozyTint.B > WoozyTint.R + 0.2f && WoozyTint.R > 0.5f);
		TestEqual(TEXT("Backs up in small steps"), Client->GetCurrentAnim(), EYosypClientAnim::Shuffle);
		TestTrue(TEXT("Backs up and sits down"), RunUntil(EYosypDrunkPhase::SitDown, 15.f));
		TestTrue(TEXT("Actor over the seat when sitting"), FVector::Dist2D(Client->GetActorLocation(), Sit) < 1.f);
		TestTrue(TEXT("Dozes on the bench"), RunUntil(EYosypDrunkPhase::Sit, 5.f));
		Client->Tick(2.f);
		const FLinearColor SeatedTint = Client->GetFaceTint();
		TestTrue(TEXT("Bluer once seated"), SeatedTint.R < WoozyTint.R - 0.2f && SeatedTint.B > SeatedTint.R + 0.6f);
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

#endif
