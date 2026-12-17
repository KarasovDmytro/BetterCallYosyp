#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/YosypPrologueCutscene.h"
#include "World/YosypPrologueSubsystem.h"

namespace YosypCutsceneTest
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

	/** Текстура BaseColor на тілі (слот *_Body) — щоб переконатися, що позичену модель перефарбовано. */
	FString BodyTexture(USkeletalMeshComponent* Mesh)
	{
		const TArray<FName> Slots = Mesh->GetMaterialSlotNames();
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			if (Slots[Index].ToString().EndsWith(TEXT("_Body")))
			{
				UTexture* Texture = nullptr;
				if (UMaterialInterface* Material = Mesh->GetMaterial(Index))
				{
					Material->GetTextureParameterValue(TEXT("BaseColor"), Texture);
				}
				return Texture ? Texture->GetName() : FString();
			}
		}
		return FString();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypCutsceneTest, "BetterCallYosyp.Prologue.Cutscene",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypCutsceneTest::RunTest(const FString& Parameters)
{
	using namespace YosypCutsceneTest;
	UWorld* World = FindGameWorld();
	UYosypPrologueSubsystem* Prologue = World ? UYosypPrologueSubsystem::Get(World) : nullptr;
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!TestNotNull(TEXT("Game world"), World) || !TestNotNull(TEXT("Prologue"), Prologue) || !TestNotNull(TEXT("Player controller"), PC))
	{
		return false;
	}

	// Картка 1: живий кадр біля хати батьків замість чорного екрана, батьки у дверях.
	Prologue->Begin();
	AYosypPrologueCutscene* Cutscene = Prologue->GetCutscene();
	if (!TestNotNull(TEXT("Intro spawns the cutscene"), Cutscene))
	{
		Prologue->Skip();
		Prologue->RestoreState(EYosypPrologueStep::None);
		return false;
	}
	TestEqual(TEXT("Camera looks through the cutscene"), PC->GetViewTarget(), static_cast<AActor*>(Cutscene));
	TestEqual(TEXT("Card 0 shown"), Cutscene->GetCard(), 0);
	TestTrue(TEXT("Parents in the doorway on card 1"), Cutscene->AreParentsVisible());
	TestFalse(TEXT("Door open while the parents talk"), Cutscene->IsDoorClosed());
	TestTrue(TEXT("Stage is far from the village"), Cutscene->GetActorLocation().Size2D() > 20000.f);

	// Батьки на позичених моделях Параски й Коляна — у своїх кольорах, щоб їх не сплутати.
	TArray<USkeletalMeshComponent*> Bodies;
	Cutscene->GetComponents(Bodies);
	for (USkeletalMeshComponent* Body : Bodies)
	{
		if (Body->GetSkeletalMeshAsset())
		{
			const FString Texture = BodyTexture(Body);
			AddInfo(FString::Printf(TEXT("%s wears %s"), *Body->GetName(), *Texture));
			TestTrue(FString::Printf(TEXT("%s recoloured"), *Body->GetName()), Texture.StartsWith(TEXT("T_Cutscene")));
		}
	}

	// Картка 3: двері зачинилися, батьків немає, на ґанку цукор і подушка.
	Prologue->AdvanceIntro();
	Prologue->AdvanceIntro();
	TestEqual(TEXT("Card 2 shown"), Cutscene->GetCard(), 2);
	Cutscene->Tick(1.f);
	TestFalse(TEXT("Parents gone after the door slams"), Cutscene->AreParentsVisible());
	TestTrue(TEXT("Door slammed"), Cutscene->IsDoorClosed());

	// Після останньої картки — назад до Йосипа, декорацію прибрано.
	Prologue->AdvanceIntro();
	Prologue->AdvanceIntro();
	TestFalse(TEXT("Intro over"), Prologue->IsShowingIntro());
	TestNull(TEXT("Cutscene removed"), Prologue->GetCutscene());
	TestTrue(TEXT("Cutscene actor destroyed"), !IsValid(Cutscene));
	TestEqual(TEXT("Camera back on Yosyp"), PC->GetViewTarget(), static_cast<AActor*>(PC->GetPawn()));

	Prologue->Skip();
	Prologue->RestoreState(EYosypPrologueStep::None);
	return true;
}

#endif
