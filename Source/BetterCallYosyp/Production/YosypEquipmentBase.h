#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/YosypInteractable.h"
#include "Production/YosypEquipmentTypes.h"
#include "YosypEquipmentBase.generated.h"

class UMaterialInstanceDynamic;

/** Стан одиниці обладнання у збереженні (F-09). Поля спільні для чана й апарата; кожен бере свої. */
USTRUCT(BlueprintType)
struct BETTERCALLYOSYP_API FYosypEquipmentSave
{
	GENERATED_BODY()

	/** Ім'я актора на рівні — ключ, за яким стан повертається на місце. */
	UPROPERTY()
	FName ActorName;

	/** Обладнання, поставлене гравцем під час гри (F-07): після завантаження його створюють заново. */
	UPROPERTY()
	bool bPlacedByPlayer = false;

	/** Апарат зламаний (пролог, F-08). */
	UPROPERTY()
	bool bBroken = false;

	UPROPERTY()
	FName EquipmentId;

	UPROPERTY()
	FTransform Transform;

	UPROPERTY()
	uint8 State = 0;

	UPROPERTY()
	TMap<FName, int32> Contents;

	/** Рецепт (чан) або напій (апарат). */
	UPROPERTY()
	FName Batch;

	UPROPERTY()
	int32 Bottles = 0;

	UPROPERTY()
	int32 Quality = 0;

	/** Апарат: коли напій став готовим, ігрові години (GetTotalHours). */
	UPROPERTY()
	float ReadyAtHours = 0.f;

	/** Скільки секунд лишалося до кінця бродіння чи перегону. */
	UPROPERTY()
	float TimerRemaining = 0.f;
};

class UStaticMeshComponent;

/**
 * Спільна основа виробничого обладнання (чан, апарат).
 * Поки немає арту, стан видно за кольором заглушки (GDD F-01 «Фідбек»).
 * Анімації й звуки додаються в Blueprint-нащадку через подію OnEquipmentStateChanged.
 */
UCLASS(Abstract)
class BETTERCALLYOSYP_API AYosypEquipmentBase : public AActor, public IYosypInteractable
{
	GENERATED_BODY()

public:
	AYosypEquipmentBase();

	/** Миттєво завершити поточний таймер (бродіння чи перегін): за ніч, чит YosypFinishProduction, тести. */
	virtual void FinishTimerNow() {}

	/** Записати стан у збереження. ActorName заповнює той, хто зберігає. */
	virtual void WriteSave(FYosypEquipmentSave& Out) const {}

	/** Відновити стан зі збереження. */
	virtual void ReadSave(const FYosypEquipmentSave& In) {}

	/** ID з Data/Equipment.csv: рівень, швидкість, бонус якості, розмір (F-07). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Production")
	FName GetEquipmentId() const { return EquipmentId; }

	/** Задати до BeginPlay (SpawnActorDeferred) — для поставленого гравцем обладнання. */
	void SetEquipmentId(FName InEquipmentId) { EquipmentId = InEquipmentId; }

	const FYosypEquipmentRow* GetEquipmentRow() const;

	/** У скільки разів швидше працює (1, якщо ID невідомий). */
	float GetSpeedMultiplier() const;

	/** Скільки додає до якості напою. */
	int32 GetQualityBonus() const;

	/** Порожнє й нічого не робить — можна забрати в інвентар (F-07). */
	virtual bool IsIdle() const { return false; }

	/** Поставлене гравцем (а не розміщене на карті). */
	bool IsPlacedByPlayer() const { return bPlacedByPlayer; }
	void MarkPlacedByPlayer() { bPlacedByPlayer = true; }

	/** Завершити все виробництво на рівні: чан віддає брагу в апарат, апарат доганяє (за ніч). */
	static void FinishAllInWorld(UWorld* World);

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	/** Модель з Yosyp Art (Equipment.<ID>, потім Fermenter / Still); true — лишати підфарбовування станом. */
	bool ApplyArt();

	/** Викликається при кожній зміні стану. Реалізуй у Blueprint для анімацій, звуків, ефектів. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Yosyp|Production")
	void OnEquipmentStateChanged();

	/** Оновити колір заглушки й сповістити Blueprint. */
	void NotifyStateChanged(const FLinearColor& StateColor);

	/** Секунди, що лишилися до кінця таймера; 0, якщо таймер не активний. */
	float GetTimerRemaining(const FTimerHandle& Handle) const;

	static FText FormatSeconds(float Seconds);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Назва обладнання в підказках. Якщо EquipmentId відомий, замінюється назвою його предмета. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yosyp", meta = (GetOptions = "YosypDataLibrary.GetAllEquipmentIds"))
	FName EquipmentId;

	bool bPlacedByPlayer = false;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;
};
