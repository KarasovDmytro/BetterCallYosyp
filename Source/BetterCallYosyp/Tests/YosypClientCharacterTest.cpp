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

#endif
