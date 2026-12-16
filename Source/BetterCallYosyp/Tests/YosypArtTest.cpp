// Автотест підключення арту (Yosyp Art): модель із налаштувань замінює заглушку. Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Core/YosypArtSettings.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/Engine.h"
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

	UStaticMesh* MeshOf(const AActor* Actor)
	{
		const UStaticMeshComponent* Component = Actor ? Actor->FindComponentByClass<UStaticMeshComponent>() : nullptr;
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
	const FSoftObjectPath SpherePath(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* Sphere = Cast<UStaticMesh>(SpherePath.TryLoad());
	if (!TestNotNull(TEXT("Sphere mesh"), Sphere))
	{
		return false;
	}

	// Заглушки без арту лишаються.
	Settings->Art.Reset();
	const FVector Far(0.f, 0.f, -50000.f);
	AYosypPolice* Placeholder = World->SpawnActor<AYosypPolice>(Far, FRotator::ZeroRotator);
	TestNotEqual(TEXT("Police stays a placeholder without art"), YosypArtTest::MeshOf(Placeholder), Sphere);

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
		TestEqual(TEXT("Art scale"), Police->FindComponentByClass<UStaticMeshComponent>()->GetRelativeScale3D(), FVector(2.f));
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
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypProjectModelsTest, "BetterCallYosyp.Art.ProjectModels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

// Моделі з Art/Models прописані в налаштуваннях проєкту й завантажуються: усе обладнання (і його коробки-набори) та ключові предмети.
bool FYosypProjectModelsTest::RunTest(const FString& Parameters)
{
	const UYosypArtSettings* Settings = GetDefault<UYosypArtSettings>();
	TArray<FName> Keys;
	for (const FName Id : UYosypDataLibrary::GetAllEquipmentIds())
	{
		Keys.Add(UYosypArtSettings::Key(TEXT("Equipment"), Id));
		Keys.Add(UYosypArtSettings::Key(TEXT("Item"), Id));
	}
	for (const TCHAR* Item : {TEXT("Sugar"), TEXT("Yeast"), TEXT("EmptyBottle"), TEXT("Samohon"), TEXT("Pertsivka"),
			 TEXT("VodkaWithSalo"), TEXT("HoneyPepper"), TEXT("Khrinivka"), TEXT("Coil"), TEXT("Pillow")})
	{
		Keys.Add(UYosypArtSettings::Key(TEXT("Item"), FName(Item)));
	}
	TestTrue(TEXT("There is equipment in the data"), Keys.Num() > 10);
	for (const FName Key : Keys)
	{
		const FYosypArtEntry* Entry = Settings->Art.Find(Key);
		if (TestNotNull(*FString::Printf(TEXT("Model registered for %s"), *Key.ToString()), Entry))
		{
			TestNotNull(*FString::Printf(TEXT("Model loads for %s"), *Key.ToString()), Entry->Mesh.LoadSynchronous());
		}
	}
	return true;
}

#endif
