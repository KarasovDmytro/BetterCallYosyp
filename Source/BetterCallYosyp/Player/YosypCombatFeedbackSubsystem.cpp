#include "Player/YosypCombatFeedbackSubsystem.h"

#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

UYosypCombatFeedbackSubsystem* UYosypCombatFeedbackSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypCombatFeedbackSubsystem>() : nullptr;
}

bool UYosypCombatFeedbackSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UYosypCombatFeedbackSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UYosypCombatFeedbackSubsystem, STATGROUP_Tickables);
}

void UYosypCombatFeedbackSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Завантажити заздалегідь: інакше шейдери компілюються на першому ударі, і перший спалах не видно.
	LoadFlashMaterial();
}

void UYosypCombatFeedbackSubsystem::LoadFlashMaterial()
{
	// Напівпрозорий червоний поверх моделі (overlay material); працює і на анімованих персонажах.
	// Матеріал створює scripts/make_hit_flash.py.
	if (UMaterialInterface* Flash = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/_Shared/M_YosypHitFlash.M_YosypHitFlash")))
	{
		FlashMaterial = UMaterialInstanceDynamic::Create(Flash, this);
	}
}

void UYosypCombatFeedbackSubsystem::SetFlash(AActor* Target, bool bOn)
{
	if (bOn && !FlashMaterial)
	{
		LoadFlashMaterial();
	}
	TArray<UMeshComponent*> Meshes;
	Target->GetComponents<UMeshComponent>(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		Mesh->SetOverlayMaterial(bOn ? FlashMaterial.Get() : nullptr);
	}
}

void UYosypCombatFeedbackSubsystem::OnPunchLanded(AActor* Target, AActor* Attacker, const FText& Label, const FLinearColor& Color)
{
	if (!Target)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	SetFlash(Target, true);
	Flashes.Add(Target, Now);

	// Персонажа (поліцейського) відкидає від Йосипа.
	if (ACharacter* Character = Cast<ACharacter>(Target); Character && Attacker)
	{
		const FVector Away = (Target->GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
		Character->LaunchCharacter(Away * 350.f + FVector(0.f, 0.f, 120.f), true, false);
	}

	if (!Label.IsEmpty())
	{
		// Один підпис на ціль: новий удар замінює старий.
		Labels.RemoveAll([Target](const FYosypCombatLabel& Old) { return Old.Target == Target; });
		FYosypCombatLabel& New = Labels.AddDefaulted_GetRef();
		New.Target = Target;
		New.Text = Label;
		New.Color = Color;
		New.StartTime = Now;
	}
}

bool UYosypCombatFeedbackSubsystem::IsFlashing(const AActor* Target) const
{
	return Flashes.Contains(const_cast<AActor*>(Target));
}

void UYosypCombatFeedbackSubsystem::Tick(float DeltaTime)
{
	const float Now = GetWorld()->GetTimeSeconds();
	for (auto It = Flashes.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
		else if (Now - It->Value > FlashSeconds)
		{
			SetFlash(It->Key.Get(), false);
			It.RemoveCurrent();
		}
	}
	Labels.RemoveAll([Now](const FYosypCombatLabel& Label) { return !Label.Target.IsValid() || Now - Label.StartTime > LabelSeconds; });
}
