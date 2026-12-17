#include "Orders/YosypBargainComponent.h"

#include "BetterCallYosyp.h"
#include "Core/YosypAudioSettings.h"
#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Orders/YosypReputationSubsystem.h"
#include "Police/YosypPoliceSubsystem.h"

#define LOCTEXT_NAMESPACE "YosypBargain"

UYosypBargainComponent::UYosypBargainComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
}

FYosypBargainOffer UYosypBargainComponent::MakeOffer(FName ClientId, FName Product, int32 Reputation, int32 Quality)
{
	FYosypBargainOffer Result;
	const FYosypItemRow* Item = UYosypDataLibrary::FindItemRow(Product);
	const FYosypClientRow* ClientRow = UYosypDataLibrary::FindClient(ClientId);
	if (!Item || !ClientRow || Item->Category != EYosypItemCategory::Product || Item->SellPrice <= 0)
	{
		return Result;
	}

	// Ціна напою = SellPrice × множник якості (F-01.5, GDD 6.1). Більше за свій бюджет клієнт не дасть.
	const int32 Budget = UYosypDataLibrary::GetBudgetAmount(ClientRow->Budget);
	const float BasePrice = Item->SellPrice * UYosypDataLibrary::GetQualityPriceMultiplier(Quality);
	auto PriceFor = [BasePrice, Budget](FName MultiplierKey, float Fallback)
	{
		const float Multiplier = UYosypDataLibrary::GetBalanceValue(MultiplierKey, Fallback);
		return FMath::Max(1, FMath::Min(FMath::RoundToInt(BasePrice * Multiplier), Budget));
	};
	Result.NeighborlyPrice = PriceFor(TEXT("BargainNeighborlyMult"), 0.8f);
	Result.FairPrice = PriceFor(TEXT("BargainFairMult"), 1.f);
	Result.GreedyPrice = PriceFor(TEXT("BargainGreedyMult"), 1.4f);

	const float MaxReputation = FMath::Max(1.f, UYosypDataLibrary::GetBalanceValue(TEXT("ReputationMax"), 100.f));
	float Chance = UYosypDataLibrary::GetBalanceValue(TEXT("BargainGreedyBaseChance"), 0.25f)
		+ UYosypDataLibrary::GetBalanceValue(TEXT("BargainGreedyRepWeight"), 0.5f) * (Reputation / MaxReputation);
	if (ClientRow->Temper == EYosypTemper::HotTempered)
	{
		Chance -= UYosypDataLibrary::GetBalanceValue(TEXT("BargainGreedyHotPenalty"), 0.1f);
	}
	Result.GreedyChance = FMath::Clamp(Chance, 0.05f, 0.95f);
	return Result;
}

bool UYosypBargainComponent::StartBargain(AYosypClient* InClient)
{
	const UYosypInventoryComponent* Inventory = GetOwner()->FindComponentByClass<UYosypInventoryComponent>();
	if (!InClient || !Inventory || IsOpen() || !InClient->IsPresent() || !InClient->IsUnlocked())
	{
		return false;
	}

	const FYosypItemStack Held = Inventory->GetSelectedStack();
	const UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
	const FYosypOrder* Order = Orders ? Orders->FindActiveOrder(InClient->GetClientId()) : nullptr;
	if (!Order && !InClient->IsReadyToBuy())
	{
		return false;
	}

	const UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this);
	const FYosypBargainOffer NewOffer = MakeOffer(InClient->GetClientId(), Held.ItemId, Reputation ? Reputation->GetReputation() : 0, Held.Quality);
	if (Held.IsEmpty() || !NewOffer.IsValid())
	{
		return false;
	}

	Client = InClient;
	Product = Held.ItemId;
	Quality = Held.Quality;
	SlotIndex = Inventory->GetSelectedIndex();
	OrderId = Order ? Order->Id : INDEX_NONE;
	OrderedProduct = Order ? Order->Product : NAME_None;
	Offer = NewOffer;
	LastReplyTime = -1000.f;
	return true;
}

EYosypBargainResult UYosypBargainComponent::Choose(EYosypBargainOption Option, float Roll)
{
	if (!IsOpen())
	{
		return EYosypBargainResult::None;
	}
	if (Option == EYosypBargainOption::Greedy && !Offer.CanBeGreedy())
	{
		return EYosypBargainResult::None; // у клієнта немає більше грошей — цей варіант недоступний
	}

	UYosypInventoryComponent* Inventory = GetOwner()->FindComponentByClass<UYosypInventoryComponent>();
	UYosypWalletComponent* Wallet = GetOwner()->FindComponentByClass<UYosypWalletComponent>();
	if (!Inventory || !Wallet || !Inventory->GetSlots().IsValidIndex(SlotIndex) || Inventory->GetSlots()[SlotIndex].ItemId != Product
		|| Inventory->GetSlots()[SlotIndex].Quality != Quality)
	{
		Cancel();
		return EYosypBargainResult::None;
	}

	UYosypReputationSubsystem* Reputation = UYosypReputationSubsystem::Get(this);
	UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
	const FYosypOrder* Order = Orders && IsForOrder() ? Orders->FindOrder(OrderId) : nullptr;
	const FYosypClientRow* ClientRow = UYosypDataLibrary::FindClient(Client->GetClientId());
	const bool bHot = ClientRow && ClientRow->Temper == EYosypTemper::HotTempered;
	const FText Name = Client->GetClientName();
	const FString Tag = FString::Printf(TEXT("%s, %s"), *Client->GetClientId().ToString(), *Product.ToString());

	const bool bAccepted = Option != EYosypBargainOption::Greedy || (Roll < 0.f ? FMath::FRand() : Roll) < Offer.GreedyChance;
	const int32 Price = Offer.GetPrice(Option);
	AYosypClient* SoldTo = Client;
	const FName SoldProduct = Product;
	const int32 SoldQuality = Quality;

	if (bAccepted)
	{
		if (Inventory->RemoveFromSlot(SlotIndex, 1) != 1)
		{
			Cancel();
			return EYosypBargainResult::None;
		}
		Wallet->AddMoney(Price);
		UYosypAudioSettings::Play2D(this, TEXT("Cash"));

		if (Order && Order->IsActive() && Reputation)
		{
			// F-04: вчасність, відповідність замовленню, вподобання, щедрість.
			if (IsWrongDrink())
			{
				Reputation->AddFromBalance(TEXT("RepWrongDrink"), TEXT("wrong drink: ") + Tag);
			}
			else
			{
				const bool bOnTime = Orders->IsOnTime(*Order);
				Reputation->AddFromBalance(bOnTime ? TEXT("RepOrderOnTime") : TEXT("RepOrderLate"),
					(bOnTime ? TEXT("order on time: ") : TEXT("order late: ")) + Tag);
				if (ClientRow && ClientRow->Favorite == Product)
				{
					Reputation->AddFromBalance(TEXT("RepFavoriteBonus"), TEXT("favorite drink: ") + Tag);
				}
			}
			if (Option == EYosypBargainOption::Neighborly)
			{
				Reputation->AddFromBalance(TEXT("RepNeighborly"), TEXT("neighborly price: ") + Tag);
			}
			Orders->CompleteOrder(OrderId);
		}
		else
		{
			SoldTo->StartCooldown();
		}

		// Своя репліка клієнта з Data/Clients.csv, а як порожня - загальна.
		const auto Own = [ClientRow](FText FYosypClientRow::* Field, const FText& Fallback) -> FText
		{
			return ClientRow && !(ClientRow->*Field).IsEmpty() ? ClientRow->*Field : Fallback;
		};
		FText Reply;
		if (IsWrongDrink())
		{
			Reply = Own(&FYosypClientRow::WrongDrinkSpeech, LOCTEXT("WrongDrink", "Я ж не це замовляв... Ну давай вже."));
		}
		else if (Option == EYosypBargainOption::Neighborly)
		{
			Reply = Own(&FYosypClientRow::ThanksSpeech, LOCTEXT("Neighborly", "Ото людина! Дякую."));
		}
		else if (Option == EYosypBargainOption::Greedy)
		{
			Reply = Own(&FYosypClientRow::GreedySpeech, LOCTEXT("GreedyOk", "Ех, грабіжник... Бери."));
		}
		else
		{
			Reply = Own(&FYosypClientRow::DealSpeech, LOCTEXT("FairOk", "Домовились."));
		}
		SetReply(FText::Format(LOCTEXT("ReplyFormat", "{0}: «{1}»  +{2} грн"), Name, Reply, Price));
		UE_LOG(LogYosyp, Log, TEXT("Bargain accepted (%s): option %d, %d UAH"), *Tag, static_cast<int32>(Option), Price);
		SoldTo->NotifyBought(SoldProduct, Price, SoldQuality);

		// F-05.2: продаж на очах у патруля — погоня. F-02: запальний клієнт після напою може полізти битися.
		APawn* Seller = Cast<APawn>(GetOwner());
		if (UYosypPoliceSubsystem* Police = UYosypPoliceSubsystem::Get(this))
		{
			Police->ReportSale(Seller);
		}
		SoldTo->TryBecomeAggressive(Seller, UYosypDataLibrary::GetDrinkAggressionChance(SoldQuality));
	}
	else
	{
		UYosypAudioSettings::Play2D(this, TEXT("Error"));
		if (Order && Order->IsActive())
		{
			// Образився — замовлення зірвано.
			if (Reputation)
			{
				Reputation->AddFromBalance(bHot ? TEXT("RepGreedyFailHot") : TEXT("RepGreedyFail"), TEXT("greedy refused: ") + Tag);
			}
			Orders->FailOrder(OrderId);
		}
		else
		{
			SoldTo->StartCooldown();
		}
		SoldTo->TryBecomeAggressive(Cast<APawn>(GetOwner()), UYosypDataLibrary::GetBalanceValue(TEXT("ClientAggressionOnRefuseChance"), 0.5f));
		const FText Refused = ClientRow && !ClientRow->RefuseSpeech.IsEmpty() ? ClientRow->RefuseSpeech
			: bHot ? LOCTEXT("RefusedHot", "Ти мене за дурня тримаєш?!") : LOCTEXT("Refused", "Та ти здурів? Обійдуся.");
		SetReply(FText::Format(LOCTEXT("RefusedFormat", "{0}: «{1}»"), Name, Refused));
		UE_LOG(LogYosyp, Log, TEXT("Bargain refused (%s)"), *Tag);
	}

	const EYosypBargainResult Result = bAccepted ? EYosypBargainResult::Accepted : EYosypBargainResult::Refused;
	Close();
	OnBargainFinished.Broadcast(SoldTo, SoldProduct, bAccepted ? Price : 0, Result);
	return Result;
}

void UYosypBargainComponent::Cancel()
{
	Close();
}

void UYosypBargainComponent::Close()
{
	Client = nullptr;
	Product = NAME_None;
	OrderedProduct = NAME_None;
	SlotIndex = INDEX_NONE;
	OrderId = INDEX_NONE;
	Offer = FYosypBargainOffer();
}

void UYosypBargainComponent::SetReply(const FText& Reply)
{
	LastReply = Reply;
	LastReplyTime = GetWorld()->GetTimeSeconds();
}

FText UYosypBargainComponent::GetLastReply(float& OutAgeSeconds) const
{
	OutAgeSeconds = GetWorld()->GetTimeSeconds() - LastReplyTime;
	return LastReply;
}

void UYosypBargainComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!IsOpen())
	{
		return;
	}

	// Відійшов, клієнт пішов чи пляшку сховано — розмову закінчено.
	const UYosypInventoryComponent* Inventory = GetOwner()->FindComponentByClass<UYosypInventoryComponent>();
	const float MaxDistance = UYosypDataLibrary::GetBalanceValue(TEXT("BargainDistance"), 300.f);
	if (!IsValid(Client) || !Client->IsPresent() || !Inventory || Inventory->GetSelectedIndex() != SlotIndex
		|| Inventory->GetSelectedStack().ItemId != Product
		|| FVector::Dist2D(Client->GetActorLocation(), GetOwner()->GetActorLocation()) > MaxDistance)
	{
		Cancel();
	}
}

#undef LOCTEXT_NAMESPACE
