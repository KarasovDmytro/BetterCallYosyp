#include "World/YosypPrologueSubsystem.h"

#include "BetterCallYosyp.h"
#include "Components/AudioComponent.h"
#include "Core/YosypAudioSettings.h"
#include "Core/YosypDataLibrary.h"
#include "Economy/YosypWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Orders/YosypClient.h"
#include "Orders/YosypOrderSubsystem.h"
#include "Police/YosypPolice.h"
#include "Production/YosypFermenter.h"
#include "Production/YosypStill.h"
#include "Save/YosypSaveSubsystem.h"
#include "World/YosypItemPickup.h"
#include "World/YosypMoldPatch.h"
#include "World/YosypPrologueCutscene.h"
#include "World/YosypProperty.h"
#include "World/YosypShopItem.h"
#include "World/YosypPropertySubsystem.h"

#define LOCTEXT_NAMESPACE "YosypPrologue"

const FName UYosypPrologueSubsystem::CoilId(TEXT("Coil"));
const FName UYosypPrologueSubsystem::MykhailoId(TEXT("Mykhailo"));

namespace
{
	const FName SugarId(TEXT("Sugar"));
	const FName YeastId(TEXT("Yeast"));
	const FName PillowId(TEXT("Pillow"));
	const FName BottleId(TEXT("EmptyBottle"));
	const FName SamohonId(TEXT("Samohon"));
	const FName ShackId(TEXT("Shack"));
	const FName StarterFermenterId(TEXT("FermenterWood"));
	const FName StarterStillId(TEXT("StillRusty"));
}

UYosypPrologueSubsystem* UYosypPrologueSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UYosypPrologueSubsystem>() : nullptr;
}

bool UYosypPrologueSubsystem::IsRunning(const UObject* WorldContext)
{
	const UYosypPrologueSubsystem* Prologue = Get(WorldContext);
	return Prologue && (Prologue->IsActive() || Prologue->bPendingBegin);
}

void UYosypPrologueSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UYosypSaveSubsystem>();
	Super::Initialize(Collection);
}

bool UYosypPrologueSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UYosypPrologueSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UYosypPrologueSubsystem, STATGROUP_Tickables);
}

void UYosypPrologueSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Нова гра = немає збереження. Обмеження діють з першого кадру (щоб замовлення дня не згенерувалися),
	// а стартовий набір видаємо, щойно з'явиться гравець.
	const UYosypSaveSubsystem* Save = UYosypSaveSubsystem::Get(&InWorld);
	const bool bWillLoad = Save && Save->HasSave() && !FParse::Param(FCommandLine::Get(), TEXT("NoYosypAutoLoad"));
	bPendingBegin = !bWillLoad && !FParse::Param(FCommandLine::Get(), TEXT("NoYosypPrologue"));
}

APawn* UYosypPrologueSubsystem::GetPlayer() const
{
	return UGameplayStatics::GetPlayerPawn(this, 0);
}

int32 UYosypPrologueSubsystem::CountPlayerItem(FName ItemId) const
{
	const APawn* Player = GetPlayer();
	const UYosypInventoryComponent* Inventory = Player ? Player->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	return Inventory ? Inventory->CountItem(ItemId) : 0;
}

AYosypStill* UYosypPrologueSubsystem::FindShackStill() const
{
	AYosypStill* Fallback = nullptr;
	for (TActorIterator<AYosypStill> It(GetWorld()); It; ++It)
	{
		if (!IsValid(*It))
		{
			continue;
		}
		if (It->IsBroken())
		{
			return *It;
		}
		if (!Fallback || It->GetEquipmentId() == StarterStillId)
		{
			Fallback = *It;
		}
	}
	return Fallback;
}

bool UYosypPrologueSubsystem::HasFermentationStarted() const
{
	for (TActorIterator<AYosypFermenter> It(GetWorld()); It; ++It)
	{
		if (It->GetState() == EYosypFermenterState::Fermenting || It->GetState() == EYosypFermenterState::WaitingForStill)
		{
			return true;
		}
	}
	for (TActorIterator<AYosypStill> It(GetWorld()); It; ++It)
	{
		if (It->GetState() != EYosypStillState::Idle)
		{
			return true;
		}
	}
	return CountPlayerItem(SamohonId) > 0;
}

void UYosypPrologueSubsystem::Begin()
{
	APawn* Player = GetPlayer();
	if (!Player)
	{
		bPendingBegin = true;
		return;
	}
	bPendingBegin = false;
	OrderId = INDEX_NONE;
	IntroCard = 0;

	// Стартовий набір: батьки дали цукор і подушку, а грошей — нуль.
	if (UYosypInventoryComponent* Inventory = Player->FindComponentByClass<UYosypInventoryComponent>())
	{
		Inventory->Clear();
		Inventory->AddItem(SugarId, 2);
		Inventory->AddItem(PillowId, 1);
	}
	if (UYosypWalletComponent* Wallet = Player->FindComponentByClass<UYosypWalletComponent>())
	{
		Wallet->RestoreState(0, 0, 0);
	}

	// Іржавий апарат у халупі зламаний.
	if (AYosypStill* Still = FindShackStill())
	{
		Still->SetBroken(true);
	}

	// Чан — «коробкою» в інвентарі, щоб навчити розстановки. Лише якщо на карті є власна халупа,
	// куди його можна поставити; інакше лишаємо чан з карти (крок 4 проскочить сам).
	bool bShackPlaceable = false;
	for (TActorIterator<AYosypProperty> It(GetWorld()); It; ++It)
	{
		bShackPlaceable |= It->GetPropertyId() == ShackId && It->IsOwned();
	}
	if (bShackPlaceable)
	{
		UYosypPropertySubsystem* Properties = UYosypPropertySubsystem::Get(this);
		for (TActorIterator<AYosypFermenter> It(GetWorld()); It; ++It)
		{
			if (!It->IsPlacedByPlayer() && It->GetEquipmentId() == StarterFermenterId && Properties)
			{
				Properties->NoteRemovedLevelEquipment(It->GetFName());
				It->Destroy();
			}
		}
		if (UYosypInventoryComponent* Inventory = Player->FindComponentByClass<UYosypInventoryComponent>())
		{
			Inventory->AddItem(StarterFermenterId, 1);
		}
	}

	UE_LOG(LogYosyp, Log, TEXT("Prologue started"));
	SetStep(EYosypPrologueStep::Intro);
}

void UYosypPrologueSubsystem::Skip()
{
	if (!IsActive() && !bPendingBegin)
	{
		return;
	}
	if (bPendingBegin)
	{
		Begin();
	}
	for (TActorIterator<AYosypStill> It(GetWorld()); It; ++It)
	{
		It->SetBroken(false);
	}
	if (APawn* Player = GetPlayer())
	{
		UYosypInventoryComponent* Inventory = Player->FindComponentByClass<UYosypInventoryComponent>();
		if (Inventory && Inventory->CountItem(PillowId) > 0)
		{
			SellPillow(Player);
		}
		if (Inventory && Inventory->CountItem(YeastId) == 0 && !HasFermentationStarted())
		{
			Inventory->AddItem(YeastId, 1);
		}
	}
	UE_LOG(LogYosyp, Log, TEXT("Prologue skipped"));
	Finish();
}

void UYosypPrologueSubsystem::Finish()
{
	for (AYosypItemPickup* Pickup : SpawnedPickups)
	{
		if (IsValid(Pickup))
		{
			Pickup->Destroy();
		}
	}
	SpawnedPickups.Reset();
	if (IsValid(MoldPatch) && !MoldPatch->IsScraped())
	{
		MoldPatch->Destroy();
	}
	MoldPatch = nullptr;
	SetStep(EYosypPrologueStep::Done);
	// Замовлення першого дня — тепер, коли годинник рушив (виконане замовлення навчання лишається в підсумку).
	if (UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this))
	{
		Orders->GenerateForDay(/*bKeepExisting*/ true);
	}
	UE_LOG(LogYosyp, Log, TEXT("Prologue finished"));
}

void UYosypPrologueSubsystem::RestoreState(EYosypPrologueStep InStep)
{
	bPendingBegin = false;
	Step = InStep;
	IntroCard = 0;
	OrderId = INDEX_NONE;
	if (IsActive())
	{
		SpawnMissingSupplies();
	}
}

void UYosypPrologueSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Step == EYosypPrologueStep::Intro && !IsValid(Cutscene) && GetWorld()->HasBegunPlay() && GetPlayer())
	{
		ShowIntroCard(); // картки з відновленого збереження
	}
	if (bPendingBegin && GetWorld()->HasBegunPlay() && GetPlayer())
	{
		Begin();
	}
	if (IsActive() && !GetWorld()->IsPaused())
	{
		Evaluate();
	}
}

void UYosypPrologueSubsystem::Evaluate()
{
	// Кілька кроків за раз, якщо гравець зробив щось наперед.
	for (int32 Guard = 0; IsActive() && IsStepDone(Step) && Guard < 16; ++Guard)
	{
		const EYosypPrologueStep Next = static_cast<EYosypPrologueStep>(static_cast<uint8>(Step) + 1);
		if (Next == EYosypPrologueStep::Done)
		{
			Finish();
			return;
		}
		SetStep(Next);
	}
	if (Step == EYosypPrologueStep::Deliver)
	{
		EnsureOrder();
	}
}

bool UYosypPrologueSubsystem::IsStepDone(EYosypPrologueStep InStep)
{
	const APawn* Player = GetPlayer();
	switch (InStep)
	{
	case EYosypPrologueStep::Intro:
		return false; // лише AdvanceIntro
	case EYosypPrologueStep::GoToShack:
	{
		const AYosypStill* Still = FindShackStill();
		return !Still || (Player && FVector::Dist2D(Player->GetActorLocation(), Still->GetActorLocation())
			<= UYosypDataLibrary::GetBalanceValue(TEXT("PrologueArriveRadius"), 450.f));
	}
	case EYosypPrologueStep::FindSupplies:
	{
		const AYosypStill* Still = FindShackStill();
		const bool bHaveCoil = CountPlayerItem(CoilId) > 0 || !Still || !Still->IsBroken();
		const bool bHaveYeast = CountPlayerItem(YeastId) > 0 || HasFermentationStarted();
		return bHaveCoil && bHaveYeast;
	}
	case EYosypPrologueStep::RepairStill:
	{
		const AYosypStill* Still = FindShackStill();
		return !Still || !Still->IsBroken();
	}
	case EYosypPrologueStep::PlaceFermenter:
		return CountPlayerItem(StarterFermenterId) == 0;
	case EYosypPrologueStep::LoadFermenter:
		return HasFermentationStarted();
	case EYosypPrologueStep::SellPillow:
		return CountPlayerItem(PillowId) == 0;
	case EYosypPrologueStep::BuyBottles:
		return CountPlayerItem(BottleId) >= FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("PrologueBottles"), 5.f))
			|| CountPlayerItem(SamohonId) > 0;
	case EYosypPrologueStep::Bottle:
		return CountPlayerItem(SamohonId) > 0;
	case EYosypPrologueStep::Deliver:
	{
		const UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
		const FYosypOrder* Order = Orders ? Orders->FindOrder(OrderId) : nullptr;
		return Order && Order->State == EYosypOrderState::Completed;
	}
	case EYosypPrologueStep::Finale:
		return GetWorld()->GetTimeSeconds() >= FinaleEndTime;
	default:
		return true;
	}
}

void UYosypPrologueSubsystem::SetStep(EYosypPrologueStep NewStep)
{
	if (Step == NewStep)
	{
		return;
	}
	if (Step == EYosypPrologueStep::Intro)
	{
		StopIntroVoice(); // картки пропустили чи догортали — голос не тягнеться в гру
		EndCutscene();
	}
	Step = NewStep;
	UE_LOG(LogYosyp, Log, TEXT("Prologue step: %s"), *UEnum::GetValueAsString(Step));
	OnEnterStep(Step);
}

void UYosypPrologueSubsystem::OnEnterStep(EYosypPrologueStep InStep)
{
	switch (InStep)
	{
	case EYosypPrologueStep::Intro:
		ShowIntroCard();
		break;
	case EYosypPrologueStep::FindSupplies:
		SpawnMissingSupplies();
		break;
	case EYosypPrologueStep::Deliver:
		EnsureOrder();
		break;
	case EYosypPrologueStep::Finale:
		FinaleEndTime = GetWorld()->GetTimeSeconds() + UYosypDataLibrary::GetBalanceValue(TEXT("PrologueFinaleSeconds"), 10.f);
		break;
	default:
		break;
	}
}

void UYosypPrologueSubsystem::SpawnMissingSupplies()
{
	if (Step < EYosypPrologueStep::FindSupplies || Step > EYosypPrologueStep::LoadFermenter)
	{
		return;
	}
	AYosypStill* Still = FindShackStill();
	if (!Still)
	{
		return;
	}
	SpawnedPickups.RemoveAll([](const TObjectPtr<AYosypItemPickup>& Pickup) { return !IsValid(Pickup); });
	auto AlreadySpawned = [this](FName ItemId)
	{
		return SpawnedPickups.ContainsByPredicate([ItemId](const TObjectPtr<AYosypItemPickup>& Pickup) { return Pickup->GetItemId() == ItemId; });
	};
	// Змійовик і дріжджі лежать у халупі поруч з апаратом (зсув — у системі координат апарата).
	auto SpawnNear = [this, Still](FName ItemId, const FVector& LocalOffset)
	{
		const FVector Location = Still->GetActorTransform().TransformPosition(LocalOffset);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AYosypItemPickup* Pickup = GetWorld()->SpawnActor<AYosypItemPickup>(Location, FRotator::ZeroRotator, Params))
		{
			Pickup->Setup(ItemId, 1);
			SpawnedPickups.Add(Pickup);
		}
	};
	if (Still->IsBroken() && CountPlayerItem(CoilId) == 0 && !AlreadySpawned(CoilId))
	{
		SpawnNear(CoilId, FVector(-180.f, 40.f, 15.f));
	}
	// Дріжджі не лежать пачкою — їх нашкрібають зі запліснявілої стіни (рішення команди 16.12.2026).
	if (CountPlayerItem(YeastId) == 0 && !HasFermentationStarted() && !(IsValid(MoldPatch) && !MoldPatch->IsScraped()))
	{
		MoldPatch = AYosypMoldPatch::SpawnOnWallNear(GetWorld(), Still->GetActorLocation(), Still);
	}
}

void UYosypPrologueSubsystem::EnsureOrder()
{
	UYosypOrderSubsystem* Orders = UYosypOrderSubsystem::Get(this);
	if (!Orders)
	{
		return;
	}
	const FYosypOrder* Order = Orders->FindOrder(OrderId);
	if (Order && Order->State != EYosypOrderState::Failed)
	{
		return;
	}
	// Зірване замовлення (не той напій, відмова) — нове, але не частіше ніж раз на кілька секунд.
	if (GetWorld()->GetTimeSeconds() - LastOrderTime < 3.f)
	{
		return;
	}
	LastOrderTime = GetWorld()->GetTimeSeconds();
	// Замовлення навчання: дід Михайло (або перший клієнт, що знає Йосипа з нуля) хоче самогону.
	FName ClientId = NAME_None;
	for (TActorIterator<AYosypClient> It(GetWorld()); It; ++It)
	{
		if (It->GetClientId() == MykhailoId)
		{
			ClientId = MykhailoId;
			break;
		}
		if (ClientId.IsNone() && It->IsUnlocked())
		{
			ClientId = It->GetClientId();
		}
	}
	if (const FYosypOrder* Existing = Orders->FindActiveOrder(ClientId))
	{
		OrderId = Existing->Id;
		return;
	}
	OrderId = ClientId.IsNone() ? INDEX_NONE : Orders->AddScriptedOrder(ClientId, SamohonId);
	Orders->OnOrdersChanged.Broadcast(); // клієнт навчання лишається на місці, навіть поза своїм часом
}

static FName GetDeliverClient(const UYosypOrderSubsystem* Orders, int32 OrderId)
{
	const FYosypOrder* Order = Orders ? Orders->FindOrder(OrderId) : nullptr;
	return Order ? Order->ClientId : NAME_None;
}

bool UYosypPrologueSubsystem::IsTradeAllowed(FName ClientId) const
{
	if (!IsRunning(this))
	{
		return true;
	}
	return Step == EYosypPrologueStep::Deliver && GetDeliverClient(UYosypOrderSubsystem::Get(this), OrderId) == ClientId;
}

bool UYosypPrologueSubsystem::IsPurchaseAllowed(FName ItemId) const
{
	return !IsRunning(this) || ItemId == BottleId;
}

int32 UYosypPrologueSubsystem::GetPillowPrice()
{
	return FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("ProloguePillowPrice"), 50.f));
}

bool UYosypPrologueSubsystem::SellPillow(APawn* Seller)
{
	UYosypInventoryComponent* Inventory = Seller ? Seller->FindComponentByClass<UYosypInventoryComponent>() : nullptr;
	UYosypWalletComponent* Wallet = Seller ? Seller->FindComponentByClass<UYosypWalletComponent>() : nullptr;
	if (!Inventory || !Wallet || !Inventory->RemoveItem(PillowId, 1))
	{
		return false;
	}
	Wallet->AddMoney(GetPillowPrice());
	UE_LOG(LogYosyp, Log, TEXT("Sold the pillow for %d"), GetPillowPrice());
	return true;
}

void UYosypPrologueSubsystem::ShowMessage(const FText& Text)
{
	Message = Text;
	MessageTime = GetWorld()->GetTimeSeconds();
}

FText UYosypPrologueSubsystem::GetMessage() const
{
	return GetWorld()->GetTimeSeconds() - MessageTime < 5.f ? Message : FText::GetEmpty();
}

int32 UYosypPrologueSubsystem::GetIntroCardCount() const
{
	return 4;
}

FText UYosypPrologueSubsystem::GetIntroCard() const
{
	switch (IntroCard)
	{
	case 0:
		return LOCTEXT("Card0", "Мама: «Йосипе, тобі двадцять п'ять. Ти не працюєш, не допомагаєш, тільки п'єш горілку з батьковим кумом».");
	case 1:
		return LOCTEXT("Card1", "Тато: «Досить. Ось тобі цукор, ось подушка — і щоб до вечора тебе тут не було».");
	case 2:
		return LOCTEXT("Card2", "Йосип: «А куди ж я піду?..» Двері зачиняються. На ґанку — два мішки цукру й подушка.");
	default:
		return LOCTEXT("Card3", "За городами стоїть стара халупа, де колись дід гнав самогон. Здається, в Йосипа з'явився бізнес-план.");
	}
}

void UYosypPrologueSubsystem::AdvanceIntro()
{
	if (Step != EYosypPrologueStep::Intro)
	{
		return;
	}
	if (++IntroCard >= GetIntroCardCount())
	{
		IntroCard = 0;
		SetStep(EYosypPrologueStep::GoToShack);
		return;
	}
	ShowIntroCard();
}

void UYosypPrologueSubsystem::ShowIntroCard()
{
	PlayIntroVoice();
	if (!IsValid(Cutscene))
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Cutscene = GetWorld()->SpawnActor<AYosypPrologueCutscene>(AYosypPrologueCutscene::GetStageLocation(), AYosypPrologueCutscene::GetStageRotation(), Params);
		APawn* Player = GetPlayer();
		APlayerController* PC = Player ? Player->GetController<APlayerController>() : nullptr;
		if (Cutscene && PC)
		{
			PC->SetViewTarget(Cutscene); // камера актора — його UCameraComponent
		}
	}
	if (Cutscene)
	{
		Cutscene->ShowCard(IntroCard);
	}
}

void UYosypPrologueSubsystem::EndCutscene()
{
	if (!IsValid(Cutscene))
	{
		Cutscene = nullptr;
		return;
	}
	APawn* Player = GetPlayer();
	if (APlayerController* PC = Player ? Player->GetController<APlayerController>() : nullptr)
	{
		if (PC->GetViewTarget() == Cutscene)
		{
			PC->SetViewTarget(Player);
		}
	}
	Cutscene->Destroy();
	Cutscene = nullptr;
}

FName UYosypPrologueSubsystem::GetIntroVoiceKey(int32 Card)
{
	return FName(*FString::Printf(TEXT("VO_Prologue_Card%d"), Card));
}

void UYosypPrologueSubsystem::PlayIntroVoice()
{
	StopIntroVoice();
	IntroVoice = UYosypAudioSettings::PlayVoice(this, GetIntroVoiceKey(IntroCard));
}

void UYosypPrologueSubsystem::StopIntroVoice()
{
	if (IsValid(IntroVoice))
	{
		IntroVoice->Stop();
	}
	IntroVoice = nullptr;
}

FText UYosypPrologueSubsystem::GetObjective() const
{
	switch (Step)
	{
	case EYosypPrologueStep::GoToShack:
		return LOCTEXT("GoToShack", "Дійди до старої халупи");
	case EYosypPrologueStep::FindSupplies:
		return CountPlayerItem(CoilId) == 0 && FindShackStill() && FindShackStill()->IsBroken()
			? LOCTEXT("FindCoil", "Апарат без змійовика — пошукай у халупі. А дріжджі… може, щось уже само росте на стіні?")
			: LOCTEXT("FindYeast", "Дріжджів немає… а на стіні щось росте. Нашкреби [E]");
	case EYosypPrologueStep::RepairStill:
		return LOCTEXT("Repair", "Візьми змійовик у руку й полагодь апарат [E]");
	case EYosypPrologueStep::PlaceFermenter:
		return LOCTEXT("Place", "Візьми діжку в руку й постав її в халупі: [E] поставити, [R] повернути");
	case EYosypPrologueStep::LoadFermenter:
		return LOCTEXT("Load", "Засип у чан 2 мішки цукру й дріжджі (E з інгредієнтом у руці), потім [E] з порожніми руками — бродити");
	case EYosypPrologueStep::SellPillow:
		return FText::Format(LOCTEXT("Pillow", "Поки бродить брага: продай подушку бабі Парасці на ринку (E на її прилавку з подушкою в руці) — {0} грн"),
			GetPillowPrice());
	case EYosypPrologueStep::BuyBottles:
		return FText::Format(LOCTEXT("Bottles", "Купи {0} порожніх пляшок у крамниці"),
			FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("PrologueBottles"), 5.f)));
	case EYosypPrologueStep::Bottle:
		return LOCTEXT("Bottle", "Повертайся в халупу: коли апарат дожене, розлий самогон [E]");
	case EYosypPrologueStep::Deliver:
		return LOCTEXT("Deliver", "Дід Михайло замовив самогон (телефон — Q). Візьми пляшку в руку, віднеси йому й поторгуйся");
	case EYosypPrologueStep::Finale:
		return LOCTEXT("Finale", "Перші гроші! Навчання завершено. Обережно: смт патрулює поліція — не продавай у неї на очах");
	default:
		return FText::GetEmpty();
	}
}

AActor* UYosypPrologueSubsystem::GetObjectiveTarget() const
{
	auto FindClient = [this](FName ClientId) -> AActor*
	{
		for (TActorIterator<AYosypClient> It(GetWorld()); It; ++It)
		{
			if (It->GetClientId() == ClientId)
			{
				return *It;
			}
		}
		return nullptr;
	};
	switch (Step)
	{
	case EYosypPrologueStep::GoToShack:
	case EYosypPrologueStep::RepairStill:
	case EYosypPrologueStep::Bottle:
		return FindShackStill();
	case EYosypPrologueStep::FindSupplies:
		for (AYosypItemPickup* Pickup : SpawnedPickups)
		{
			if (IsValid(Pickup))
			{
				return Pickup;
			}
		}
		if (IsValid(MoldPatch) && !MoldPatch->IsScraped())
		{
			return MoldPatch;
		}
		return FindShackStill();
	case EYosypPrologueStep::SellPillow:
	case EYosypPrologueStep::BuyBottles:
	{
		const bool bPillow = Step == EYosypPrologueStep::SellPillow;
		for (TActorIterator<AYosypShopItem> It(GetWorld()); It; ++It)
		{
			const FYosypItemRow* Row = UYosypDataLibrary::FindItemRow(It->GetItemId());
			if (bPillow ? (Row && Row->Category == EYosypItemCategory::Ingredient) : It->GetItemId() == BottleId)
			{
				return *It;
			}
		}
		return nullptr;
	}
	case EYosypPrologueStep::Deliver:
		return FindClient(GetDeliverClient(UYosypOrderSubsystem::Get(this), OrderId));
	case EYosypPrologueStep::Finale:
	{
		// Найближчий патрульний — «удалині з'являється перший патруль».
		const APawn* Player = GetPlayer();
		AActor* Nearest = nullptr;
		for (TActorIterator<AYosypPolice> It(GetWorld()); It; ++It)
		{
			if (!Nearest || (Player && FVector::Dist(It->GetActorLocation(), Player->GetActorLocation())
				< FVector::Dist(Nearest->GetActorLocation(), Player->GetActorLocation())))
			{
				Nearest = *It;
			}
		}
		return Nearest;
	}
	default:
		return nullptr;
	}
}

#undef LOCTEXT_NAMESPACE
