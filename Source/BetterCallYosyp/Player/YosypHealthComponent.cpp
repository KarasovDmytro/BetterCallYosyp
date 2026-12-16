#include "Player/YosypHealthComponent.h"

#include "BetterCallYosyp.h"
#include "Core/YosypDataLibrary.h"

UYosypHealthComponent::UYosypHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bWantsInitializeComponent = true;
}

void UYosypHealthComponent::InitializeComponent()
{
	Super::InitializeComponent();
	MaxHealth = FMath::Max(1, FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("PlayerMaxHealth"), 100.f)));
	Health = MaxHealth;
}

void UYosypHealthComponent::ApplyDamage(int32 Amount, EYosypDamageSource Source)
{
	if (Amount <= 0 || IsDepleted())
	{
		return;
	}
	const int32 Old = Health;
	Health = FMath::Max(0, Health - Amount);
	UE_LOG(LogYosyp, Log, TEXT("Health -%d (%s): %d/%d"), Old - Health, *UEnum::GetValueAsString(Source), Health, MaxHealth);
	OnHealthChanged.Broadcast(Health, Health - Old);
	if (IsDepleted())
	{
		OnHealthDepleted.Broadcast(Source);
	}
}

void UYosypHealthComponent::RestoreFull()
{
	const int32 Old = Health;
	Health = MaxHealth;
	if (Health != Old)
	{
		OnHealthChanged.Broadcast(Health, Health - Old);
	}
}

void UYosypHealthComponent::RestoreState(int32 InHealth)
{
	const int32 Old = Health;
	Health = FMath::Clamp(InHealth, 1, MaxHealth);
	OnHealthChanged.Broadcast(Health, Health - Old);
}
