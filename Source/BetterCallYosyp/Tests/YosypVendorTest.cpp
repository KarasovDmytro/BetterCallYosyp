// Автотест продавця за прилавком (AYosypVendor, баба Параска): арт за ключем Vendor.<Id>, реакції на події прилавка.
// Запуск: ./scripts/run-tests.sh Vendor

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/YosypArtSettings.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "World/YosypVendor.h"

namespace YosypVendorTest
{
	UWorld* GetVendorTestWorld()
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

	const UStaticMeshComponent* BodyOf(const AActor* Actor)
	{
		return Actor ? Actor->FindComponentByClass<UStaticMeshComponent>() : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypVendorTest, "BetterCallYosyp.World.Vendor",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypVendorTest::RunTest(const FString& Parameters)
{
	UWorld* World = YosypVendorTest::GetVendorTestWorld();
	if (!TestNotNull(TEXT("Game world"), World))
	{
		return false;
	}
	UYosypArtSettings* Settings = GetMutableDefault<UYosypArtSettings>();
	const TMap<FName, FYosypArtEntry> SavedArt = Settings->Art;
	const TArray<FYosypCharacterArtEntry> SavedCharacters = Settings->Characters;
	const FSoftObjectPath SpherePath(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* Sphere = Cast<UStaticMesh>(SpherePath.TryLoad());
	if (!TestNotNull(TEXT("Sphere mesh"), Sphere))
	{
		return false;
	}

	// Персонаж, якого ще не імпортовано, не заміняє заглушку.
	Settings->Art.Reset();
	Settings->Characters.Reset();
	FYosypCharacterArtEntry Missing;
	Missing.Key = TEXT("Vendor.Paraska");
	Missing.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/NotImported/SK_None.SK_None")));
	Settings->Characters.Add(Missing);
	const FVector Far(0.f, 0.f, -60000.f);
	AYosypVendor* Placeholder = World->SpawnActor<AYosypVendor>(Far, FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Vendor"), Placeholder))
	{
		TestFalse(TEXT("No character while not imported"), Placeholder->HasCharacter());
		TestTrue(TEXT("Placeholder visible while not imported"), YosypVendorTest::BodyOf(Placeholder)->IsVisible());
		TestEqual(TEXT("Placeholder stands on the floor (cylinder centre at half height)"),
			YosypVendorTest::BodyOf(Placeholder)->GetRelativeLocation().Z, 77.5f);
	}
	Settings->Characters.Reset();

	// Статична модель за точним ключем Vendor.<Id> важливіша за загальний Vendor і стоїть на підлозі (Offset 0).
	FYosypArtEntry Entry;
	Entry.Mesh = TSoftObjectPtr<UStaticMesh>(SpherePath);
	Settings->Art.Add(TEXT("Vendor.Paraska"), Entry);
	FYosypArtEntry Wrong;
	Wrong.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cone.Cone")));
	Settings->Art.Add(TEXT("Vendor"), Wrong);
	AYosypVendor* Vendor = World->SpawnActor<AYosypVendor>(Far, FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Vendor with art"), Vendor))
	{
		TestEqual(TEXT("Exact vendor key wins"), YosypVendorTest::BodyOf(Vendor)->GetStaticMesh(), Sphere);
		TestEqual(TEXT("Static art stands at the actor point"), YosypVendorTest::BodyOf(Vendor)->GetRelativeLocation(), FVector::ZeroVector);
	}

	// Реакції: подія поруч доходить, далека — ні; обурення перебиває розмову, розмова не перебиває обурення.
	AActor* NearStall = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Far + FVector(200.f, 0.f, 0.f)));
	AActor* FarStall = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Far + FVector(5000.f, 0.f, 0.f)));
	if (Vendor && NearStall && FarStall)
	{
		// Звичайний AActor без кореневого компонента стоїть у (0,0,0); ставимо корінь, щоб мати позицію.
		for (AActor* Stall : {NearStall, FarStall})
		{
			USceneComponent* StallRoot = NewObject<USceneComponent>(Stall, TEXT("StallRoot"));
			Stall->SetRootComponent(StallRoot);
			StallRoot->RegisterComponent();
		}
		NearStall->SetActorLocation(Far + FVector(200.f, 0.f, 0.f));
		FarStall->SetActorLocation(Far + FVector(5000.f, 0.f, 0.f));

		AYosypVendor::NotifyNearby(FarStall, EYosypVendorReaction::Talk);
		TestEqual(TEXT("Far stall does not reach the vendor"), Vendor->GetReaction(), EYosypVendorReaction::None);
		AYosypVendor::NotifyNearby(NearStall, EYosypVendorReaction::Talk);
		TestEqual(TEXT("Purchase nearby starts talking"), Vendor->GetReaction(), EYosypVendorReaction::Talk);
		AYosypVendor::NotifyNearby(NearStall, EYosypVendorReaction::Angry);
		TestEqual(TEXT("Outrage interrupts talking"), Vendor->GetReaction(), EYosypVendorReaction::Angry);
		AYosypVendor::NotifyNearby(NearStall, EYosypVendorReaction::Talk);
		TestEqual(TEXT("Talking does not interrupt outrage"), Vendor->GetReaction(), EYosypVendorReaction::Angry);
		Vendor->Tick(5.f);
		TestEqual(TEXT("Reaction ends and she goes back to idle"), Vendor->GetReaction(), EYosypVendorReaction::None);
	}

	for (AActor* Actor : TArray<AActor*>{Placeholder, Vendor, NearStall, FarStall})
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	Settings->Art = SavedArt;
	Settings->Characters = SavedCharacters;
	return true;
}

#endif
