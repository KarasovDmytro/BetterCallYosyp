#include "Inventory/YosypInventoryComponent.h"

#include "BetterCallYosyp.h"
#include "Core/YosypDataLibrary.h"

UYosypInventoryComponent::UYosypInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bWantsInitializeComponent = true;
}

void UYosypInventoryComponent::InitializeComponent()
{
	Super::InitializeComponent();

	// Fallback 1 лише на випадок, якщо таблиця балансу не імпортована (про це буде помилка в лозі).
	const int32 NumSlots = FMath::Max(1, FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("InventorySlots"), 1.f)));
	Slots.SetNum(NumSlots);
	SelectedIndex = 0;
}

int32 UYosypInventoryComponent::GetMaxStack(FName ItemId)
{
	const FYosypItemRow* Row = UYosypDataLibrary::FindItemRow(ItemId);
	return Row ? FMath::Max(1, Row->MaxStack) : 0;
}

FYosypItemStack UYosypInventoryComponent::GetSlot(int32 Index) const
{
	return Slots.IsValidIndex(Index) ? Slots[Index] : FYosypItemStack();
}

int32 UYosypInventoryComponent::GetRoomFor(FName ItemId, int32 Quality) const
{
	const int32 MaxStack = GetMaxStack(ItemId);
	int32 Room = 0;
	for (const FYosypItemStack& Stack : Slots)
	{
		if (Stack.IsEmpty())
		{
			Room += MaxStack;
		}
		else if (Stack.CanMergeWith(ItemId, Quality))
		{
			Room += FMath::Max(0, MaxStack - Stack.Count);
		}
	}
	return Room;
}

int32 UYosypInventoryComponent::CountItem(FName ItemId) const
{
	int32 Total = 0;
	for (const FYosypItemStack& Stack : Slots)
	{
		if (!Stack.IsEmpty() && Stack.ItemId == ItemId)
		{
			Total += Stack.Count;
		}
	}
	return Total;
}

int32 UYosypInventoryComponent::AddItem(FName ItemId, int32 Count, int32 Quality)
{
	if (Count <= 0)
	{
		return 0;
	}
	const int32 MaxStack = GetMaxStack(ItemId);
	if (MaxStack == 0)
	{
		UE_LOG(LogYosyp, Error, TEXT("AddItem: unknown item '%s' (not in Data/Items.csv)"), *ItemId.ToString());
		return 0;
	}

	int32 Left = Count;
	// Спершу доповнюємо наявні стопки, потім займаємо порожні слоти.
	for (int32 Pass = 0; Pass < 2 && Left > 0; ++Pass)
	{
		for (FYosypItemStack& Stack : Slots)
		{
			const bool bTarget = Pass == 0 ? (!Stack.IsEmpty() && Stack.CanMergeWith(ItemId, Quality)) : Stack.IsEmpty();
			if (!bTarget)
			{
				continue;
			}
			if (Stack.IsEmpty())
			{
				Stack = FYosypItemStack{ ItemId, 0, Quality };
			}
			const int32 Moved = FMath::Min(Left, MaxStack - Stack.Count);
			Stack.Count += Moved;
			Left -= Moved;
			if (Left == 0)
			{
				break;
			}
		}
	}

	const int32 Added = Count - Left;
	if (Added > 0)
	{
		OnInventoryChanged.Broadcast();
	}
	return Added;
}

bool UYosypInventoryComponent::RemoveItem(FName ItemId, int32 Count)
{
	if (Count <= 0 || CountItem(ItemId) < Count)
	{
		return false;
	}

	int32 Left = Count;
	// З кінця, щоб першими зникали стопки, які гравець набрав останніми.
	for (int32 Index = Slots.Num() - 1; Index >= 0 && Left > 0; --Index)
	{
		FYosypItemStack& Stack = Slots[Index];
		if (Stack.IsEmpty() || Stack.ItemId != ItemId)
		{
			continue;
		}
		const int32 Taken = FMath::Min(Left, Stack.Count);
		Stack.Count -= Taken;
		Left -= Taken;
		if (Stack.Count == 0)
		{
			Stack = FYosypItemStack();
		}
	}

	OnInventoryChanged.Broadcast();
	return true;
}

int32 UYosypInventoryComponent::RemoveFromSlot(int32 Index, int32 Count)
{
	if (!Slots.IsValidIndex(Index) || Slots[Index].IsEmpty() || Count <= 0)
	{
		return 0;
	}
	FYosypItemStack& Stack = Slots[Index];
	const int32 Taken = FMath::Min(Count, Stack.Count);
	Stack.Count -= Taken;
	if (Stack.Count == 0)
	{
		Stack = FYosypItemStack();
	}
	OnInventoryChanged.Broadcast();
	return Taken;
}

void UYosypInventoryComponent::Clear()
{
	for (FYosypItemStack& Stack : Slots)
	{
		Stack = FYosypItemStack();
	}
	OnInventoryChanged.Broadcast();
}

void UYosypInventoryComponent::SelectSlot(int32 Index)
{
	if (!Slots.IsValidIndex(Index) || Index == SelectedIndex)
	{
		return;
	}
	SelectedIndex = Index;
	OnSelectedSlotChanged.Broadcast(SelectedIndex);
}

void UYosypInventoryComponent::SelectNext(int32 Direction)
{
	const int32 Num = Slots.Num();
	if (Num == 0 || Direction == 0)
	{
		return;
	}
	const int32 Step = Direction > 0 ? 1 : -1;
	SelectSlot((SelectedIndex + Step + Num) % Num);
}

void UYosypInventoryComponent::RestoreState(const TArray<FYosypItemStack>& InSlots, int32 InSelectedIndex)
{
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		Slots[Index] = InSlots.IsValidIndex(Index) && UYosypDataLibrary::FindItemRow(InSlots[Index].ItemId) ? InSlots[Index] : FYosypItemStack();
	}
	OnInventoryChanged.Broadcast();
	SelectSlot(FMath::Clamp(InSelectedIndex, 0, Slots.Num() - 1));
}
