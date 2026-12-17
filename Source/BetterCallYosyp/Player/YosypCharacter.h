#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Player/YosypHealthComponent.h"
#include "YosypCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UYosypBargainComponent;
class UYosypPlacementComponent;
class UYosypHandsComponent;
class UYosypHealthComponent;
class UYosypInteractionComponent;
class UYosypInventoryComponent;
class UYosypWalletComponent;
struct FInputActionValue;

/**
 * Йосип: персонаж від першої особи (GDD 4.3 «Керування»).
 * WASD — рух, миша — огляд, Left Shift — біг, Left Ctrl — присісти, Space — стрибок, E — взаємодія,
 * Tab — інвентар, колесо миші — предмет у руці, Q — телефон із замовленнями, 1–3 — варіант ціни на торгу,
 * ліва кнопка миші — удар (F-06).
 * Нуль здоров'я: від поліції — арешт (увесь товар і частка грошей, F-05.5), від клієнта — лікарня (частка грошей);
 * в обох випадках день закінчується (рішення команди 16.12.2026).
 * Стрибка в GDD 4.3 немає; його додано за рішенням команди.
 *
 * Input Actions і Mapping Context можна призначити в Blueprint-нащадку.
 * Якщо поля порожні, персонаж створює їх сам у коді з розкладкою з GDD,
 * тому для прототипу жодних input-ассетів не потрібно.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AYosypCharacter();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Yosyp|Interaction")
	UYosypInteractionComponent* GetInteractionComponent() const { return Interaction; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Inventory")
	UYosypInventoryComponent* GetInventory() const { return Inventory; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Money")
	UYosypWalletComponent* GetWallet() const { return Wallet; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Orders")
	UYosypBargainComponent* GetBargain() const { return Bargain; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Health")
	UYosypHealthComponent* GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Placement")
	UYosypPlacementComponent* GetPlacement() const { return Placement; }

	UYosypHandsComponent* GetHands() const { return Hands; }

	/** Удар перед собою (ЛКМ). Повертає актора, у якого влучив. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Combat")
	AActor* Punch();

	/** Меню паузи (F-09): Esc або P. */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Menu")
	bool IsPauseMenuOpen() const { return bPauseMenuOpen; }

	/** Чи чекає «Нова гра» на повторне натискання. */
	bool IsNewGamePending() const { return bConfirmNewGame; }

	/** Остання відповідь меню («Збережено» тощо). */
	const FText& GetPauseMenuMessage() const { return PauseMenuMessage; }

	UFUNCTION(BlueprintCallable, Category = "Yosyp|Menu")
	void TogglePauseMenu();

	/** Чи відкрито розділ «Налаштування» в меню паузи (Esc із нього повертає до меню). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Menu")
	bool IsPauseSettingsOpen() const { return bPauseMenuOpen && bPauseSettingsOpen; }

	/** Відкрити чи закрити розділ «Налаштування» (лише коли пауза відкрита). */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Menu")
	void SetPauseSettingsOpen(bool bOpen);

	/** Пункт меню паузи 1–6 (6 — «Налаштування»). */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Menu")
	void ChoosePauseOption(int32 Option);

	UFUNCTION(BlueprintPure, Category = "Yosyp|Camera")
	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp|Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp|Interaction")
	TObjectPtr<UYosypInteractionComponent> Interaction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp|Inventory")
	TObjectPtr<UYosypInventoryComponent> Inventory;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp|Money")
	TObjectPtr<UYosypWalletComponent> Wallet;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp|Orders")
	TObjectPtr<UYosypBargainComponent> Bargain;

	/** Розстановка обладнання за сіткою (F-07). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UYosypPlacementComponent> Placement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UYosypHandsComponent> Hands;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp|Health")
	TObjectPtr<UYosypHealthComponent> Health;

	/** Швидкість ходьби, см/с. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Movement", meta = (ClampMin = "0"))
	float WalkSpeed = 300.f;

	/** Швидкість бігу (Left Shift), см/с. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Movement", meta = (ClampMin = "0"))
	float SprintSpeed = 550.f;

	/** Множник чутливості миші. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Input", meta = (ClampMin = "0.05"))
	float LookSensitivity = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> InventoryAction;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> SelectItemAction;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> PhoneAction;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> PunchAction;

	/** Клавіші 1, 2, 3 — варіанти ціни на торгу. */
	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> BargainNeighborlyAction;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> BargainFairAction;

	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> BargainGreedyAction;

	/** R: повернути обладнання під час розстановки або забрати порожнє (F-07). */
	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> RotateAction;

	/** Esc / P: меню паузи. */
	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> PauseAction;

	/** Клавіша 4: четвертий пункт меню паузи (1–3 — ті самі клавіші, що й торг). */
	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> MenuOption4Action;

	/** 5 у меню паузи: пропустити навчання (F-08). */
	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> MenuOption5Action;

	/** 6 у меню паузи: розділ «Налаштування». */
	UPROPERTY(EditDefaultsOnly, Category = "Yosyp|Input")
	TObjectPtr<UInputAction> MenuOption6Action;

private:
	/** Створює відсутні Input Actions і Mapping Context з розкладкою GDD 4.3. */
	void EnsureDefaultInput();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartSprint();
	void StopSprint();
	void StartCrouch();
	void StopCrouch();
	void DoInteract();
	void ToggleInventory();
	void SelectItem(const FInputActionValue& Value);
	void TogglePhone();
	void ChooseNeighborly();
	void ChooseFair();
	void ChooseGreedy();
	void DoPunch();
	void ChooseMenuOption4();
	void ChooseMenuOption5();
	void ChooseMenuOption6();
	void DoRotateOrPickUp();

	UFUNCTION()
	void HandleHealthDepleted(EYosypDamageSource Source);

	float LastPunchTime = -1000.f;
	float FootstepDistance = 65.f;
	int32 LastFootstepIndex = -1;
	bool bPauseMenuOpen = false;
	bool bPauseSettingsOpen = false;
	bool bConfirmNewGame = false;
	FText PauseMenuMessage;
};
