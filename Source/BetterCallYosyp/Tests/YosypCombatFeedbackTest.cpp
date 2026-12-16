// Автотест рук від першої особи й зворотного зв'язку бійки. Запуск: ./scripts/run-tests.sh BetterCallYosyp.Combat

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Player/YosypCharacter.h"
#include "Player/YosypCombatFeedbackSubsystem.h"
#include "Player/YosypHandsComponent.h"
#include "Player/YosypHealthComponent.h"
#include "Police/YosypPolice.h"
#include "Police/YosypPoliceSubsystem.h"
#include "Tests/AutomationCommon.h"

namespace YosypCombatTest
{
	AYosypCharacter* GetPlayer()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if ((Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::PIE) && Context.World())
			{
				const APlayerController* Controller = Context.World()->GetFirstPlayerController();
				return Controller ? Cast<AYosypCharacter>(Controller->GetPawn()) : nullptr;
			}
		}
		return nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypHandsTest, "BetterCallYosyp.Combat.Hands",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Руки під камерою: модель із арту, випад кулаком, предмет із хотбару в правій руці, віньєтка від удару по Йосипу.
bool FYosypHandsTest::RunTest(const FString& Parameters)
{
	AYosypCharacter* Player = YosypCombatTest::GetPlayer();
	UYosypHandsComponent* Hands = Player ? Player->GetHands() : nullptr;
	if (!TestNotNull(TEXT("Player hands"), Hands) || !TestNotNull(TEXT("Right hand"), Hands->GetRightHand()))
	{
		return false;
	}
	const UStaticMesh* HandMesh = Hands->GetRightHand()->GetStaticMesh();
	TestTrue(TEXT("Hands use the hand model"), HandMesh && HandMesh->GetName() == TEXT("SM_HandMitten"));
	TestTrue(TEXT("Left hand is the mirrored right hand"), Hands->GetLeftHand()->GetStaticMesh() == HandMesh && Hands->GetLeftHand()->GetRelativeScale3D().Y < 0.f);

	UYosypInventoryComponent* Inventory = Player->GetInventory();
	const TArray<FYosypItemStack> SavedSlots = Inventory->GetSlots();
	const int32 SavedSelected = Inventory->GetSelectedIndex();
	Inventory->Clear();
	Inventory->AddItem(TEXT("Samohon"), 1);
	Inventory->SelectSlot(0);

	const float RestX = Hands->GetRightHand()->GetRelativeLocation().X;
	Hands->PlayPunch(/*bHit*/ false);
	Player->GetHealth()->ApplyDamage(20, EYosypDamageSource::Client);

	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.07f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Hands, RestX, Player, Inventory, SavedSlots, SavedSelected]()
	{
		TestTrue(TEXT("Punch is under way"), Hands->GetPunchPhase() > 0.3f);
		TestTrue(TEXT("Right fist moves forward in a punch"), Hands->GetRightHand()->GetRelativeLocation().X > RestX + 8.f);
		TestTrue(TEXT("Hurt vignette shows after a hit"), Hands->GetHurtAlpha() > 0.2f);
		const UStaticMesh* Held = Hands->GetHeldItem()->GetStaticMesh();
		TestTrue(TEXT("Selected bottle is in the right hand"), Held && Held->GetName() == TEXT("SM_Samohon") && Hands->GetHeldItem()->IsVisible());
		Player->GetHealth()->RestoreFull();
		Inventory->RestoreState(SavedSlots, SavedSelected);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Hands]()
	{
		TestTrue(TEXT("Fist is back in guard after the punch"), Hands->GetPunchPhase() == 0.f);
		return true;
	}));

	// Порожні руки без удару ховаються, щоб Йосип не ходив «як зомбі» з витягнутими руками.
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Inventory]() { Inventory->SelectSlot(Inventory->GetSlots().Num() - 1); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Hands, Inventory, SavedSelected]()
	{
		if (Inventory->GetSelectedStack().IsEmpty())
		{
			TestFalse(TEXT("Empty hands are hidden"), Hands->GetRightHand()->IsVisible() || Hands->GetLeftHand()->IsVisible());
		}
		Inventory->SelectSlot(SavedSelected);
		return true;
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypPunchFeedbackTest, "BetterCallYosyp.Combat.PunchFeedback",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Удар по поліцейському видно: ціль червоніє, над головою «Удар 1/2», а другий удар — «Оглушено!».
bool FYosypPunchFeedbackTest::RunTest(const FString& Parameters)
{
	AYosypCharacter* Player = YosypCombatTest::GetPlayer();
	UWorld* World = Player ? Player->GetWorld() : nullptr;
	UYosypCombatFeedbackSubsystem* Feedback = UYosypCombatFeedbackSubsystem::Get(World);
	if (!TestNotNull(TEXT("Player"), Player) || !TestNotNull(TEXT("Feedback subsystem"), Feedback))
	{
		return false;
	}
	FVector Eye;
	FRotator View;
	Player->GetActorEyesViewPoint(Eye, View);
	const FVector Forward = View.Vector().GetSafeNormal2D();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AYosypPolice* Police = World->SpawnActor<AYosypPolice>(Eye + Forward * 110.f - FVector(0.f, 0.f, 40.f), FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("Police spawned"), Police))
	{
		return false;
	}
	// Дивимося прямо на поліцейського.
	Player->GetController()->SetControlRotation((Police->GetActorLocation() - Eye).Rotation());

	TestTrue(TEXT("Punch hits the police"), Player->Punch() == Police);
	TestTrue(TEXT("Police flashes red"), Feedback->IsFlashing(Police));
	const FYosypCombatLabel* First = Feedback->GetLabels().FindByPredicate([Police](const FYosypCombatLabel& L) { return L.Target == Police; });
	TestTrue(TEXT("Label counts hits to stun"), First && First->Text.ToString() == TEXT("Удар 1/2"));

	TestTrue(TEXT("Second punch hits too"), Player->Punch() == Police);
	const FYosypCombatLabel* Second = Feedback->GetLabels().FindByPredicate([Police](const FYosypCombatLabel& L) { return L.Target == Police; });
	TestTrue(TEXT("Second hit stuns"), Second && Second->Text.ToString() == TEXT("Оглушено!"));
	TestEqual(TEXT("One label per target"), Feedback->GetLabels().FilterByPredicate([Police](const FYosypCombatLabel& L) { return L.Target == Police; }).Num(), 1);

	Police->Destroy();
	if (UYosypPoliceSubsystem* PoliceSystem = UYosypPoliceSubsystem::Get(World))
	{
		PoliceSystem->ResetForNewDay();
	}
	return true;
}

#endif
