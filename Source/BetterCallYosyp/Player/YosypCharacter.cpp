#include "Player/YosypCharacter.h"

#include "BetterCallYosyp.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Economy/YosypWalletComponent.h"
#include "Inventory/YosypInventoryComponent.h"
#include "Core/YosypDataLibrary.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypClient.h"
#include "Police/YosypPolice.h"
#include "Player/YosypInteractionComponent.h"
#include "UI/YosypHUD.h"
#include "World/YosypTimeSubsystem.h"

AYosypCharacter::AYosypCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	BaseEyeHeight = 64.f;
	CrouchedEyeHeight = 32.f;

	// Тіло повертається разом із мишею; камера дивиться туди, куди дивиться контролер.
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, BaseEyeHeight));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetFieldOfView(90.f);

	Interaction = CreateDefaultSubobject<UYosypInteractionComponent>(TEXT("Interaction"));
	Inventory = CreateDefaultSubobject<UYosypInventoryComponent>(TEXT("Inventory"));
	Wallet = CreateDefaultSubobject<UYosypWalletComponent>(TEXT("Wallet"));
	Bargain = CreateDefaultSubobject<UYosypBargainComponent>(TEXT("Bargain"));
	Health = CreateDefaultSubobject<UYosypHealthComponent>(TEXT("Health"));

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = WalkSpeed;
	Movement->MaxWalkSpeedCrouched = 150.f;
	Movement->GetNavAgentPropertiesRef().bCanCrouch = true;
	Movement->bOrientRotationToMovement = false;
}

void AYosypCharacter::BeginPlay()
{
	Super::BeginPlay();

	// WalkSpeed могли змінити в Blueprint-нащадку чи на рівні після конструктора.
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	Health->OnHealthDepleted.AddDynamic(this, &AYosypCharacter::HandleHealthDepleted);
}

void AYosypCharacter::EnsureDefaultInput()
{
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};

	if (!MoveAction)     { MoveAction = MakeAction(TEXT("IA_Move"), EInputActionValueType::Axis2D); }
	if (!LookAction)     { LookAction = MakeAction(TEXT("IA_Look"), EInputActionValueType::Axis2D); }
	if (!SprintAction)   { SprintAction = MakeAction(TEXT("IA_Sprint"), EInputActionValueType::Boolean); }
	if (!CrouchAction)   { CrouchAction = MakeAction(TEXT("IA_Crouch"), EInputActionValueType::Boolean); }
	if (!JumpAction)     { JumpAction = MakeAction(TEXT("IA_Jump"), EInputActionValueType::Boolean); }
	if (!InteractAction)
	{
		InteractAction = MakeAction(TEXT("IA_Interact"), EInputActionValueType::Boolean);
		// E закриває підсумок дня, коли гра на паузі.
		InteractAction->bTriggerWhenPaused = true;
	}
	if (!InventoryAction) { InventoryAction = MakeAction(TEXT("IA_Inventory"), EInputActionValueType::Boolean); }
	if (!SelectItemAction) { SelectItemAction = MakeAction(TEXT("IA_SelectItem"), EInputActionValueType::Axis1D); }
	if (!PhoneAction) { PhoneAction = MakeAction(TEXT("IA_Phone"), EInputActionValueType::Boolean); }
	if (!PunchAction) { PunchAction = MakeAction(TEXT("IA_Punch"), EInputActionValueType::Boolean); }
	if (!BargainNeighborlyAction) { BargainNeighborlyAction = MakeAction(TEXT("IA_BargainNeighborly"), EInputActionValueType::Boolean); }
	if (!BargainFairAction) { BargainFairAction = MakeAction(TEXT("IA_BargainFair"), EInputActionValueType::Boolean); }
	if (!BargainGreedyAction) { BargainGreedyAction = MakeAction(TEXT("IA_BargainGreedy"), EInputActionValueType::Boolean); }

	if (DefaultMappingContext)
	{
		return;
	}

	UInputMappingContext* Context = NewObject<UInputMappingContext>(this, TEXT("IMC_Default"));

	// Рух: вісь X — вправо/вліво, вісь Y — вперед/назад.
	auto MapMove = [this, Context](FKey Key, bool bSwizzle, bool bNegate)
	{
		FEnhancedActionKeyMapping& Mapping = Context->MapKey(MoveAction, Key);
		if (bSwizzle)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Context));
		}
		if (bNegate)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Context));
		}
	};
	MapMove(EKeys::W, true, false);
	MapMove(EKeys::S, true, true);
	MapMove(EKeys::D, false, false);
	MapMove(EKeys::A, false, true);

	Context->MapKey(LookAction, EKeys::Mouse2D);
	Context->MapKey(SprintAction, EKeys::LeftShift);
	Context->MapKey(CrouchAction, EKeys::LeftControl);
	Context->MapKey(JumpAction, EKeys::SpaceBar);
	Context->MapKey(InteractAction, EKeys::E);
	Context->MapKey(InventoryAction, EKeys::Tab);
	Context->MapKey(SelectItemAction, EKeys::MouseWheelAxis);
	Context->MapKey(PhoneAction, EKeys::Q);
	Context->MapKey(PunchAction, EKeys::LeftMouseButton);
	Context->MapKey(BargainNeighborlyAction, EKeys::One);
	Context->MapKey(BargainFairAction, EKeys::Two);
	Context->MapKey(BargainGreedyAction, EKeys::Three);

	DefaultMappingContext = Context;
}

void AYosypCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();

	EnsureDefaultInput();

	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(DefaultMappingContext, 0);
	}
}

void AYosypCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	EnsureDefaultInput();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		UE_LOG(LogYosyp, Error, TEXT("Enhanced Input is not the default input component class; check DefaultInput.ini"));
		return;
	}

	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AYosypCharacter::Move);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AYosypCharacter::Look);
	Input->BindAction(SprintAction, ETriggerEvent::Started, this, &AYosypCharacter::StartSprint);
	Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &AYosypCharacter::StopSprint);
	Input->BindAction(CrouchAction, ETriggerEvent::Started, this, &AYosypCharacter::StartCrouch);
	Input->BindAction(CrouchAction, ETriggerEvent::Completed, this, &AYosypCharacter::StopCrouch);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
	Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AYosypCharacter::DoInteract);
	Input->BindAction(InventoryAction, ETriggerEvent::Started, this, &AYosypCharacter::ToggleInventory);
	Input->BindAction(SelectItemAction, ETriggerEvent::Triggered, this, &AYosypCharacter::SelectItem);
	Input->BindAction(PhoneAction, ETriggerEvent::Started, this, &AYosypCharacter::TogglePhone);
	Input->BindAction(PunchAction, ETriggerEvent::Started, this, &AYosypCharacter::DoPunch);
	Input->BindAction(BargainNeighborlyAction, ETriggerEvent::Started, this, &AYosypCharacter::ChooseNeighborly);
	Input->BindAction(BargainFairAction, ETriggerEvent::Started, this, &AYosypCharacter::ChooseFair);
	Input->BindAction(BargainGreedyAction, ETriggerEvent::Started, this, &AYosypCharacter::ChooseGreedy);
}

void AYosypCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddMovementInput(GetActorForwardVector(), Axis.Y);
	AddMovementInput(GetActorRightVector(), Axis.X);
}

void AYosypCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X * LookSensitivity);
	AddControllerPitchInput(-Axis.Y * LookSensitivity);
}

void AYosypCharacter::StartSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;
}

void AYosypCharacter::StopSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void AYosypCharacter::StartCrouch()
{
	Crouch();
}

void AYosypCharacter::StopCrouch()
{
	UnCrouch();
}

void AYosypCharacter::DoInteract()
{
	UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	if (Time && Time->IsShowingSummary())
	{
		Time->StartNextDay();
		return;
	}
	if (GetWorld()->IsPaused())
	{
		return;
	}
	if (Bargain->IsOpen())
	{
		Bargain->Cancel(); // E під час торгу — піти без угоди
		return;
	}
	Interaction->TryInteract();
}

void AYosypCharacter::TogglePhone()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (AYosypHUD* HUD = PC ? PC->GetHUD<AYosypHUD>() : nullptr)
	{
		HUD->TogglePhone();
	}
}

void AYosypCharacter::ChooseNeighborly()
{
	Bargain->Choose(EYosypBargainOption::Neighborly);
}

void AYosypCharacter::ChooseFair()
{
	Bargain->Choose(EYosypBargainOption::Fair);
}

void AYosypCharacter::ChooseGreedy()
{
	Bargain->Choose(EYosypBargainOption::Greedy);
}

void AYosypCharacter::ToggleInventory()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (AYosypHUD* HUD = PC ? PC->GetHUD<AYosypHUD>() : nullptr)
	{
		HUD->ToggleInventoryList();
	}
}

void AYosypCharacter::SelectItem(const FInputActionValue& Value)
{
	// Колесо вгору (+1) — попередній слот, вниз (-1) — наступний.
	const float Axis = Value.Get<float>();
	if (!FMath::IsNearlyZero(Axis))
	{
		Inventory->SelectNext(Axis > 0.f ? -1 : 1);
	}
}

void AYosypCharacter::DoPunch()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (GetWorld()->IsPaused() || Now - LastPunchTime < UYosypDataLibrary::GetBalanceValue(TEXT("PunchCooldown"), 0.5f))
	{
		return;
	}
	LastPunchTime = Now;
	Punch();
}

AActor* AYosypCharacter::Punch()
{
	FVector ViewLocation;
	FRotator ViewRotation;
	GetActorEyesViewPoint(ViewLocation, ViewRotation);
	const FVector End = ViewLocation + ViewRotation.Vector() * UYosypDataLibrary::GetBalanceValue(TEXT("PunchRange"), 180.f);

	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(YosypPunch), false, this);
	FHitResult Hit;
	if (!GetWorld()->SweepSingleByObjectType(Hit, ViewLocation, End, FQuat::Identity, Objects, FCollisionShape::MakeSphere(20.f), Params))
	{
		return nullptr;
	}
	AActor* Target = Hit.GetActor();
	if (AYosypPolice* Police = Cast<AYosypPolice>(Target))
	{
		Police->ReceivePunch(this);
	}
	else if (AYosypClient* Client = Cast<AYosypClient>(Target))
	{
		Client->ReceivePunch(this);
	}
	else
	{
		return nullptr;
	}
	UE_LOG(LogYosyp, Log, TEXT("Punched %s"), *Target->GetName());
	return Target;
}

void AYosypCharacter::HandleHealthDepleted(EYosypDamageSource Source)
{
	Bargain->Cancel();
	const bool bArrested = Source == EYosypDamageSource::Police;

	// GDD 4.4: частка грошей однакова для арешту й лікарні; товар забирає лише поліція (F-05.5).
	const int32 MoneyLost = Wallet->TakeShare(UYosypDataLibrary::GetBalanceValue(TEXT("PenaltyMoneyShare"), 0.3f));
	int32 Confiscated = 0;
	if (bArrested)
	{
		const TArray<FYosypItemStack> Slots = Inventory->GetSlots();
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			const FYosypItemRow* Row = Slots[Index].IsEmpty() ? nullptr : UYosypDataLibrary::FindItemRow(Slots[Index].ItemId);
			if (Row && Row->Category == EYosypItemCategory::Product)
			{
				Confiscated += Inventory->RemoveFromSlot(Index, Slots[Index].Count);
			}
		}
	}
	UE_LOG(LogYosyp, Log, TEXT("%s: lost %d UAH, confiscated %d bottles"), bArrested ? TEXT("Arrested") : TEXT("Hospital"), MoneyLost, Confiscated);

	if (UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this))
	{
		Time->EndDay(bArrested ? EYosypDayEndReason::Arrested : EYosypDayEndReason::Hospital, MoneyLost, Confiscated);
	}
}
