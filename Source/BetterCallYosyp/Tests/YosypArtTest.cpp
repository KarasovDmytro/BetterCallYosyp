// Автотест підключення арту (Yosyp Art): модель із налаштувань замінює заглушку. Запуск: ./scripts/run-tests.sh

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypArtSettings.h"
#include "Core/YosypDataLibrary.h"
#include "Engine/Engine.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "World/YosypInteractable.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypProjectModelsTest, "BetterCallYosyp.Art.ProjectModels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

// Моделі з Art/Models прописані в налаштуваннях проєкту й завантажуються: усе обладнання (і його коробки-набори), усі предмети й ліжко.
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
			 TEXT("VodkaWithSalo"), TEXT("HoneyPepper"), TEXT("Khrinivka"), TEXT("Coil"), TEXT("Pillow"), TEXT("Potato"), TEXT("Nuts"),
			 TEXT("Honey"), TEXT("Jam"), TEXT("Fruit"), TEXT("Pepper"), TEXT("Horseradish"), TEXT("Salo")})
	{
		Keys.Add(UYosypArtSettings::Key(TEXT("Item"), FName(Item)));
	}
	Keys.Add(TEXT("Bed"));
	TestTrue(TEXT("There is equipment in the data"), Keys.Num() > 10);
	for (const FName Key : Keys)
	{
		const FYosypArtEntry* Entry = Settings->Art.Find(Key);
		if (TestNotNull(*FString::Printf(TEXT("Model registered for %s"), *Key.ToString()), Entry))
		{
			UStaticMesh* Mesh = Entry->Mesh.LoadSynchronous();
			if (TestNotNull(*FString::Printf(TEXT("Model loads for %s"), *Key.ToString()), Mesh))
			{
				// Без колізії погляд проходить крізь модель, і на E нічого не реагує (плейтест: «нічого не підсвічується»).
				const UBodySetup* Body = Mesh->GetBodySetup();
				TestTrue(*FString::Printf(TEXT("Model has collision for traces: %s"), *Key.ToString()),
					Body && (Body->AggGeom.GetElementCount() > 0 || Body->CollisionTraceFlag == CTF_UseComplexAsSimple));
			}
		}
	}

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypMapInteractablesTest, "BetterCallYosyp.Art.MapInteractables",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Кожен об'єкт для E на карті ловиться поглядом гравця: камера за 1,5 м дивиться в центр об'єкта, промінь той самий,
// що в UYosypInteractionComponent (ECC_Visibility, без самого гравця). Ловить моделі без колізії.
bool FYosypMapInteractablesTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypArtTest::GetArtTestWorld();
	APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	if (!TestNotNull(TEXT("Player pawn"), Pawn))
	{
		return false;
	}
	const FTransform SavedTransform = Pawn->GetActorTransform();
	const FRotator SavedControl = Controller->GetControlRotation();
	int32 Checked = 0;
	TArray<FString> Missed;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Target = *It;
		if (Target == Pawn || !Target->Implements<UYosypInteractable>() || Target->IsHidden())
		{
			continue;
		}
		FVector Center, Extent;
		// Лише те, що має колізію: у місця (YosypProperty) це табличка «Продається», а не вся зона.
		Target->GetActorBounds(/*bOnlyColliding*/ true, Center, Extent);
		// Камера дивиться згори під кутом, як гравець, що стоїть поруч.
		const FVector Eye = Center + FVector(-120.f, 0.f, 90.f);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(YosypArtTestInteract), false, Pawn);
		FHitResult Hit;
		World->LineTraceSingleByChannel(Hit, Eye, Center, ECC_Visibility, Params);
		// Якщо між «оком» і об'єктом щось стоїть (стіна, прилавок), пробуємо з інших боків.
		bool bHit = Hit.GetActor() == Target;
		for (int32 Side = 1; Side < 4 && !bHit; ++Side)
		{
			const FVector Offset = FRotator(0.f, 90.f * Side, 0.f).RotateVector(FVector(-120.f, 0.f, 90.f));
			World->LineTraceSingleByChannel(Hit, Center + Offset, Center, ECC_Visibility, Params);
			bHit = Hit.GetActor() == Target;
		}
		++Checked;
		if (!bHit)
		{
			Missed.Add(FString::Printf(TEXT("%s (%s)"), *Target->GetName(), *Target->GetClass()->GetName()));
		}
	}
	Pawn->SetActorTransform(SavedTransform);
	Controller->SetControlRotation(SavedControl);
	AddInfo(FString::Printf(TEXT("Checked %d interactables on the map"), Checked));
	TestTrue(TEXT("There are interactables on the map"), Checked > 0);
	TestTrue(*FString::Printf(TEXT("Every interactable is hit by the interaction trace; missed: %s"), *FString::Join(Missed, TEXT(", "))), Missed.IsEmpty());
	return true;
}

#endif
