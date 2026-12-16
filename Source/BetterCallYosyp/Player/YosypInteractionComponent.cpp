#include "Player/YosypInteractionComponent.h"

#include "BetterCallYosyp.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "World/YosypInteractable.h"

UYosypInteractionComponent::UYosypInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// 20 перевірок на секунду цілком достатньо для прицілу.
	PrimaryComponentTick.TickInterval = 0.05f;
}

APawn* UYosypInteractionComponent::GetOwnerPawn() const
{
	return Cast<APawn>(GetOwner());
}

AActor* UYosypInteractionComponent::FindInteractableInView() const
{
	const APawn* Pawn = GetOwnerPawn();
	const AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	if (!Controller)
	{
		return nullptr;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector TraceEnd = ViewLocation + ViewRotation.Vector() * InteractionDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(YosypInteraction), /*bTraceComplex*/ false, Pawn);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, TraceEnd, TraceChannel, Params))
	{
		return nullptr;
	}

	AActor* HitActor = Hit.GetActor();
	if (!HitActor || !HitActor->Implements<UYosypInteractable>())
	{
		return nullptr;
	}
	return IYosypInteractable::Execute_CanInteract(HitActor, const_cast<APawn*>(Pawn)) ? HitActor : nullptr;
}

void UYosypInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const APawn* Pawn = GetOwnerPawn();
	if (!Pawn || !Pawn->IsLocallyControlled())
	{
		return;
	}

	AActor* NewFocus = FindInteractableInView();
	if (NewFocus != FocusedActor.Get())
	{
		FocusedActor = NewFocus;
		OnFocusChanged.Broadcast(NewFocus);
	}
}

FText UYosypInteractionComponent::GetFocusedPrompt() const
{
	AActor* Focused = FocusedActor.Get();
	return Focused ? IYosypInteractable::Execute_GetInteractionPrompt(Focused, GetOwnerPawn()) : FText::GetEmpty();
}

bool UYosypInteractionComponent::TryInteract()
{
	// Перевіряємо заново: за 50 мс між тиками стан міг змінитися.
	AActor* Target = FindInteractableInView();
	if (!Target)
	{
		return false;
	}

	UE_LOG(LogYosyp, Verbose, TEXT("Interact with %s"), *GetNameSafe(Target));
	IYosypInteractable::Execute_Interact(Target, GetOwnerPawn());
	return true;
}
