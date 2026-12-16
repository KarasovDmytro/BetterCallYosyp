// Автотест підключення арту (Yosyp Art): модель із налаштувань замінює заглушку. Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypArtSettings.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Police/YosypPolice.h"
#include "Production/YosypFermenter.h"
#include "World/YosypItemPickup.h"

namespace YosypArtTest
{
	UWorld* GetArtTestWorld()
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

	/** Компонент моделі актора: перший статичний меш, крім предмета в руці анімованого персонажа (HandProp). */
	const UStaticMeshComponent* BodyOf(const AActor* Actor)
	{
		if (!Actor)
		{
			return nullptr;
		}
		TInlineComponentArray<UStaticMeshComponent*> Components(Actor);
		for (const UStaticMeshComponent* Component : Components)
		{
			if (Component->GetFName() != TEXT("HandProp"))
			{
				return Component;
			}
		}
		return nullptr;
	}

	UStaticMesh* MeshOf(const AActor* Actor)
	{
		const UStaticMeshComponent* Component = BodyOf(Actor);
		return Component ? Component->GetStaticMesh() : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypArtTest, "BetterCallYosyp.Art.ReplacePlaceholders",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypArtTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypArtTest::GetArtTestWorld();
	if (!TestNotNull(TEXT("Game world"), World))
	{
		return false;
	}
	UYosypArtSettings* Settings = GetMutableDefault<UYosypArtSettings>();
	const TMap<FName, FYosypArtEntry> Saved = Settings->Art;
	const TArray<FYosypCharacterArtEntry> SavedCharacters = Settings->Characters;
	const FSoftObjectPath SpherePath(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* Sphere = Cast<UStaticMesh>(SpherePath.TryLoad());
	if (!TestNotNull(TEXT("Sphere mesh"), Sphere))
	{
		return false;
	}

	// Заглушки без арту лишаються; анімований персонаж, якого ще не імпортовано, теж не заміняє заглушку.
	Settings->Art.Reset();
	Settings->Characters.Reset();
	FYosypCharacterArtEntry Missing;
	Missing.Key = TEXT("Police");
	Missing.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/NotImported/SK_None.SK_None")));
	Settings->Characters.Add(Missing);
	const FVector Far(0.f, 0.f, -50000.f);
	AYosypPolice* Placeholder = World->SpawnActor<AYosypPolice>(Far, FRotator::ZeroRotator);
	TestNotEqual(TEXT("Police stays a placeholder without art"), YosypArtTest::MeshOf(Placeholder), Sphere);
	if (Placeholder)
	{
		TestTrue(TEXT("Placeholder visible while the character is not imported"), YosypArtTest::BodyOf(Placeholder)->IsVisible());
		TestNull(TEXT("No skeletal mesh while the character is not imported"), Placeholder->GetMesh()->GetSkeletalMeshAsset());
	}
	Settings->Characters.Reset();

	// Поліція: загальний ключ, без підфарбовування.
	FYosypArtEntry Entry;
	Entry.Mesh = TSoftObjectPtr<UStaticMesh>(SpherePath);
	Entry.Scale = FVector(2.f);
	Settings->Art.Add(TEXT("Police"), Entry);
	// Чан: точний ключ обладнання важливіший за загальний.
	Settings->Art.Add(TEXT("Equipment.FermenterSteel"), Entry);
	FYosypArtEntry Wrong;
	Wrong.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cone.Cone")));
	Settings->Art.Add(TEXT("Fermenter"), Wrong);
	// Предмет на підлозі, що з'являється з коду.
	Settings->Art.Add(TEXT("Item.Sugar"), Entry);

	AYosypPolice* Police = World->SpawnActor<AYosypPolice>(Far, FRotator::ZeroRotator);
	TestEqual(TEXT("Police uses art mesh"), YosypArtTest::MeshOf(Police), Sphere);
	if (Police)
	{
		TestEqual(TEXT("Art scale"), YosypArtTest::BodyOf(Police)->GetRelativeScale3D(), FVector(2.f));
	}

	AYosypFermenter* Fermenter = World->SpawnActorDeferred<AYosypFermenter>(AYosypFermenter::StaticClass(), FTransform(Far));
	if (TestNotNull(TEXT("Fermenter"), Fermenter))
	{
		Fermenter->SetEquipmentId(TEXT("FermenterSteel"));
		Fermenter->FinishSpawning(FTransform(Far));
		TestEqual(TEXT("Exact equipment key wins"), YosypArtTest::MeshOf(Fermenter), Sphere);
	}

	AYosypItemPickup* Pickup = World->SpawnActor<AYosypItemPickup>(Far, FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Pickup"), Pickup))
	{
		Pickup->Setup(TEXT("Sugar"), 1);
		TestEqual(TEXT("Pickup uses item art"), YosypArtTest::MeshOf(Pickup), Sphere);
		TestEqual(TEXT("Root pickup is not moved by art"), Pickup->GetActorLocation(), Far);
	}

	for (AActor* Actor : TArray<AActor*>{Placeholder, Police, Fermenter, Pickup})
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	Settings->Art = Saved;
	Settings->Characters = SavedCharacters;
	return true;
}

#endif
