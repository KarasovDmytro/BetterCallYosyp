#include "Player/YosypCharacter.h"

#include "BetterCallYosyp.h"
#include "Camera/CameraComponent.h"
#include "Core/YosypUserSettings.h"
#include "Player/YosypCombatFeedbackSubsystem.h"
#include "Player/YosypHandsComponent.h"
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
#include "Core/YosypAudioSettings.h"
#include "Core/YosypDataLibrary.h"
#include "Orders/YosypBargainComponent.h"
#include "Orders/YosypClient.h"
#include "Police/YosypPolice.h"
#include "Player/YosypInteractionComponent.h"
#include "Player/YosypPlacementComponent.h"
#include "Production/YosypEquipmentBase.h"
#include "UI/YosypHUD.h"
#include "World/YosypTimeSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Save/YosypSaveSubsystem.h"
#include "World/YosypPrologueSubsystem.h"

#define LOCTEXT_NAMESPACE "YosypCharacter"

AYosypCharacter::AYosypCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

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
	Placement = CreateDefaultSubobject<UYosypPlacementComponent>(TEXT("Placement"));
	Hands = CreateDefaultSubobject<UYosypHandsComponent>(TEXT("Hands"));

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

void AYosypCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	const float Speed = Movement && Movement->IsMovingOnGround() ? GetVelocity().Size2D() : 0.f;
	if (Speed < 30.f)
	{
		FootstepDistance = 65.f;
		return;
	}
	FootstepDistance += Speed * DeltaSeconds;
	const float Stride = bIsCrouched ? 115.f : (Speed > WalkSpeed + 60.f ? 180.f : 135.f);
	if (FootstepDistance >= Stride)
	{
		static const FName FootstepKeys[4] = {
			TEXT("Footstep"), TEXT("Footstep2"), TEXT("Footstep3"), TEXT("Footstep4")
		};
		FootstepDistance = 0.f;
		const int32 StepIdx = (LastFootstepIndex < 0)
			? FMath::RandRange(0, 3)
			: (LastFootstepIndex + FMath::RandRange(1, 3)) % 4;
		LastFootstepIndex = StepIdx;
		UYosypAudioSettings::Play2D(this, FootstepKeys[StepIdx], bIsCrouched ? 0.35f : 1.f);
	}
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
	if (!RotateAction) { RotateAction = MakeAction(TEXT("IA_Rotate"), EInputActionValueType::Boolean); }
	if (!PauseAction) { PauseAction = MakeAction(TEXT("IA_Pause"), EInputActionValueType::Boolean); }
	PauseAction->bTriggerWhenPaused = true;
	NumberKeyActions.SetNum(9);
	for (int32 Index = 0; Index < NumberKeyActions.Num(); ++Index)
	{
		if (!NumberKeyActions[Index])
		{
			NumberKeyActions[Index] = MakeAction(*FString::Printf(TEXT("IA_Number%d"), Index + 1), EInputActionValueType::Boolean);
		}
		// Меню паузи працює, коли гра на паузі: цифри мають спрацьовувати й тоді.
		NumberKeyActions[Index]->bTriggerWhenPaused = true;
	}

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
	Context->MapKey(RotateAction, EKeys::R);
	Context->MapKey(PauseAction, EKeys::Escape); // у PIE Esc зупиняє гру — там користуйся P
	Context->MapKey(PauseAction, EKeys::P);
	const FKey NumberKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	for (int32 Index = 0; Index < NumberKeyActions.Num(); ++Index)
	{
		Context->MapKey(NumberKeyActions[Index], NumberKeys[Index]);
	}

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
	Input->BindAction(PauseAction, ETriggerEvent::Started, this, &AYosypCharacter::TogglePauseMenu);
	Input->BindAction(RotateAction, ETriggerEvent::Started, this, &AYosypCharacter::DoRotateOrPickUp);
	for (int32 Index = 0; Index < NumberKeyActions.Num(); ++Index)
	{
		Input->BindActionValueLambda(NumberKeyActions[Index], ETriggerEvent::Started,
			[this, Number = Index + 1](const FInputActionValue&) { PressNumberKey(Number); });
	}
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
	// LookSensitivity — базова (дизайнер), множник — з налаштувань гравця (меню паузи).
	const float Sensitivity = LookSensitivity * UYosypUserSettings::GetMouseSensitivity();
	AddControllerYawInput(Axis.X * Sensitivity);
	AddControllerPitchInput(-Axis.Y * Sensitivity);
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
	if (UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this); Prologue && Prologue->IsShowingIntro())
	{
		Prologue->AdvanceIntro(); // картки виселення (F-08)
		return;
	}
	if (Placement->IsPlacing())
	{
		Placement->TryPlace(); // з обладнанням у руці E лише ставить його (F-07)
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

void AYosypCharacter::PressNumberKey(int32 Number)
{
	if (bPauseMenuOpen)
	{
		if (Number <= 6)
		{
			ChoosePauseOption(Number); // у меню паузи шість пунктів
		}
		return;
	}
	if (GetWorld()->IsPaused())
	{
		return;
	}
	if (Bargain->IsOpen())
	{
		static const EYosypBargainOption Options[] = { EYosypBargainOption::Neighborly, EYosypBargainOption::Fair, EYosypBargainOption::Greedy };
		if (Number >= 1 && Number <= UE_ARRAY_COUNT(Options))
		{
			Bargain->Choose(Options[Number - 1]);
		}
		return;
	}
	Inventory->SelectSlot(Number - 1); // слот, якого немає, SelectSlot ігнорує
}

void AYosypCharacter::DoRotateOrPickUp()
{
	if (GetWorld()->IsPaused())
	{
		return;
	}
	if (Placement->IsPlacing())
	{
		Placement->Rotate();
		return;
	}
	if (AYosypEquipmentBase* Equipment = Cast<AYosypEquipmentBase>(Interaction->GetFocusedActor()))
	{
		Placement->TryPickUp(Equipment);
	}
}

void AYosypCharacter::TogglePauseMenu()
{
	const UYosypTimeSubsystem* Time = UYosypTimeSubsystem::Get(this);
	if (Time && Time->IsShowingSummary())
	{
		return; // підсумок дня — своя пауза, з неї виходять клавішею E
	}
	if (bPauseMenuOpen && bPauseSettingsOpen)
	{
		bPauseSettingsOpen = false; // Esc у налаштуваннях — назад до меню паузи
		return;
	}
	bPauseMenuOpen = !bPauseMenuOpen;
	bPauseSettingsOpen = false;
	bConfirmNewGame = false;
	PauseMenuMessage = FText::GetEmpty();
	if (bPauseMenuOpen)
	{
		Bargain->Cancel();
	}
	UGameplayStatics::SetGamePaused(this, bPauseMenuOpen);
}

void AYosypCharacter::SetPauseSettingsOpen(bool bOpen)
{
	bPauseSettingsOpen = bPauseMenuOpen && bOpen;
	bConfirmNewGame = false;
	PauseMenuMessage = FText::GetEmpty();
}

void AYosypCharacter::ChoosePauseOption(int32 Option)
{
	if (!bPauseMenuOpen || bPauseSettingsOpen)
	{
		return; // у налаштуваннях цифри не тиснуть кнопок меню, яких не видно
	}
	if (Option == 6)
	{
		SetPauseSettingsOpen(true);
		return;
	}
	UYosypSaveSubsystem* Save = UYosypSaveSubsystem::Get(this);
	const bool bWasConfirming = bConfirmNewGame;
	bConfirmNewGame = false;
	switch (Option)
	{
	case 1:
		PauseMenuMessage = Save && Save->SaveGame()
			? NSLOCTEXT("YosypMenu", "Saved", "Збережено.")
			: NSLOCTEXT("YosypMenu", "SaveFailed", "Не вдалося зберегти.");
		break;
	case 2:
		PauseMenuMessage = Save && Save->LoadGame()
			? NSLOCTEXT("YosypMenu", "Loaded", "Завантажено останнє збереження.")
			: NSLOCTEXT("YosypMenu", "NoSave", "Збереження немає.");
		break;
	case 3:
		if (bWasConfirming && Save)
		{
			bPauseMenuOpen = false;
			Save->StartNewGame();
			return;
		}
		bConfirmNewGame = true;
		PauseMenuMessage = NSLOCTEXT("YosypMenu", "ConfirmNewGame", "Увесь прогрес буде втрачено. Натисни 3 ще раз.");
		break;
	case 4:
		if (Save)
		{
			Save->SaveGame();
		}
		UKismetSystemLibrary::QuitGame(this, Cast<APlayerController>(GetController()), EQuitPreference::Quit, false);
		break;
	case 5:
		if (UYosypPrologueSubsystem* Prologue = UYosypPrologueSubsystem::Get(this); Prologue && UYosypPrologueSubsystem::IsRunning(this))
		{
			Prologue->Skip();
			PauseMenuMessage = NSLOCTEXT("YosypMenu", "PrologueSkipped", "Навчання пропущено: апарат полагоджено, подушку продано.");
		}
		break;
	default:
		break;
	}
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
	const AActor* Target = Punch();
	Hands->PlayPunch(Target != nullptr);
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
		UYosypAudioSettings::Play2D(this, TEXT("PunchSwing"));
		return nullptr;
	}
	AActor* Target = Hit.GetActor();
	// Над головою — скільки ще бити: до оглушення поліцейського чи до того, як заспокоїться клієнт.
	FText Label;
	FLinearColor LabelColor(1.f, 0.9f, 0.3f);
	if (AYosypPolice* Police = Cast<AYosypPolice>(Target))
	{
		Police->ReceivePunch(this);
		if (Police->GetState() == EYosypPoliceState::Stunned)
		{
			Label = LOCTEXT("PoliceStunned", "Оглушено!");
			LabelColor = FLinearColor(0.4f, 0.8f, 1.f);
		}
		else
		{
			Label = FText::Format(LOCTEXT("PoliceHits", "Удар {0}/{1}"), Police->GetPunchesTaken(),
				FMath::Max(1, FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("PoliceHitsToStun"), 2.f))));
		}
	}
	else if (AYosypClient* Client = Cast<AYosypClient>(Target))
	{
		const bool bWasAggressive = Client->IsAggressive();
		const int32 PunchesBefore = Client->GetPunchesTaken();
		Client->ReceivePunch(this);
		if (!bWasAggressive && Client->IsAggressive())
		{
			Label = LOCTEXT("ClientAngry", "Розлютився!");
			LabelColor = FLinearColor(1.f, 0.25f, 0.2f);
		}
		else if (bWasAggressive && !Client->IsAggressive())
		{
			Label = LOCTEXT("ClientCalm", "Заспокоївся");
			LabelColor = FLinearColor(0.4f, 0.9f, 0.4f);
		}
		else if (Client->GetPunchesTaken() != PunchesBefore)
		{
			Label = FText::Format(LOCTEXT("ClientHits", "Удар {0}/{1}"), Client->GetPunchesTaken(),
				FMath::Max(1, FMath::RoundToInt(UYosypDataLibrary::GetBalanceValue(TEXT("ClientHitsToCalm"), 3.f))));
		}
	}
	else
	{
		UYosypAudioSettings::Play2D(this, TEXT("PunchSwing"));
		return nullptr;
	}
	if (UYosypCombatFeedbackSubsystem* Feedback = UYosypCombatFeedbackSubsystem::Get(this))
	{
		Feedback->OnPunchLanded(Target, this, Label, LabelColor);
	}
	UYosypAudioSettings::PlayAtLocation(this, TEXT("PunchHit"), Hit.ImpactPoint);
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

#undef LOCTEXT_NAMESPACE
