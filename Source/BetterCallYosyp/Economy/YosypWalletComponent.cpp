#include "Economy/YosypWalletComponent.h"

#include "Core/YosypDataLibrary.h"

UYosypWalletComponent::UYosypWalletComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bWantsInitializeComponent = true;
}

void UYosypWalletComponent::InitializeComponent()
{
	Super::InitializeComponent();
	Money = FMath::Max(0, FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("StartingMoney"), 0.f)));
}

void UYosypWalletComponent::SetMoney(int32 NewMoney)
{
	NewMoney = FMath::Max(0, NewMoney);
	const int32 Delta = NewMoney - Money;
	if (Delta != 0)
	{
		Money = NewMoney;
		(Delta > 0 ? EarnedToday : SpentToday) += FMath::Abs(Delta);
		OnMoneyChanged.Broadcast(Money, Delta);
	}
}

void UYosypWalletComponent::AddMoney(int32 Amount)
{
	if (Amount > 0)
	{
		SetMoney(Money + Amount);
	}
}

bool UYosypWalletComponent::TrySpend(int32 Amount)
{
	if (Amount < 0 || !CanAfford(Amount))
	{
		return false;
	}
	SetMoney(Money - Amount);
	return true;
}

int32 UYosypWalletComponent::TakeShare(float Share)
{
	const int32 Taken = FMath::Clamp(FMath::RoundToInt(Money * FMath::Clamp(Share, 0.f, 1.f)), 0, Money);
	SetMoney(Money - Taken);
	return Taken;
}

void UYosypWalletComponent::RestoreState(int32 InMoney, int32 InEarnedToday, int32 InSpentToday)
{
	const int32 Delta = FMath::Max(0, InMoney) - Money;
	Money = FMath::Max(0, InMoney);
	EarnedToday = FMath::Max(0, InEarnedToday);
	SpentToday = FMath::Max(0, InSpentToday);
	OnMoneyChanged.Broadcast(Money, Delta);
}
