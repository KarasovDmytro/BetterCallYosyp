#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/YosypArtSettings.h"
#include "YosypVendor.generated.h"

class UAnimSequence;
class UCapsuleComponent;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/** Що зараз показує продавець (анімація й підфарбовування обличчя). */
UENUM(BlueprintType)
enum class EYosypVendorReaction : uint8
{
	/** Стоїть за прилавком (Idle). */
	None,
	/** Торг/розмова: Йосип щойно купив щось на її прилавку (Talk, цикл, поки триває реакція). */
	Talk,
	/** Обурення: подушка в пролозі, «а грошей нема» (Angry, раз). Перебиває розмову. */
	Angry,
};

/**
 * Продавець за прилавком (баба Параска на ринку). Сам нічого не продає — продають товари на прилавку (AYosypShopItem);
 * продавець лише реагує на покупки поруч (NotifyNearby) і повертається обличчям до Йосипа.
 *
 * Модель — Yosyp Art → Characters за ключем Vendor.<VendorId>, потім Vendor (Skeletal Mesh, анімації Idle/Talk/Angry,
 * слот обличчя з FaceTint), інакше статична модель з Art за тими самими ключами, інакше циліндр.
 * Точка актора — на підлозі (як у клієнта), перед — уздовж +X. Ставить на карту той, хто веде карту.
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypVendor : public AActor
{
	GENERATED_BODY()

public:
	AYosypVendor();

	virtual void Tick(float DeltaSeconds) override;

	/** Показати реакцію: Talk продовжує розмову, Angry перебиває все й грає один раз. None — повернутися до Idle. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Vendor")
	void React(EYosypVendorReaction NewReaction);

	/** Повідомити продавців у межах їхнього ReactRadius від Source (прилавка) про подію на прилавку. */
	static void NotifyNearby(const AActor* Source, EYosypVendorReaction Reaction);

	UFUNCTION(BlueprintPure, Category = "Yosyp|Vendor")
	EYosypVendorReaction GetReaction() const { return Reaction; }

	/** Чи стоїть анімований персонаж (а не заглушка). */
	UFUNCTION(BlueprintPure, Category = "Yosyp|Vendor")
	bool HasCharacter() const { return bHasCharacter; }

	FName GetVendorId() const { return VendorId; }
	float GetReactRadius() const { return ReactRadius; }

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Для звуку й реплік у Blueprint: викликається, коли починається реакція (не None). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Yosyp|Vendor")
	void OnReaction(EYosypVendorReaction NewReaction);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<USceneComponent> Root;

	/** Щоб Йосип не проходив крізь продавчиню. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UCapsuleComponent> Capsule;

	/** Заглушка або статична модель з Art; ховається, коли є анімований персонаж. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yosyp")
	TObjectPtr<USkeletalMeshComponent> CharacterMesh;

	/** Хто це: ключ арту Vendor.<VendorId>. Баба Параска — Paraska. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Vendor")
	FName VendorId = TEXT("Paraska");

	/** На покупки на якій відстані від продавця (см) вона реагує. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Vendor", meta = (ClampMin = "0"))
	float ReactRadius = 500.f;

	/** З якої відстані (см) вона повертається обличчям до Йосипа. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Vendor", meta = (ClampMin = "0"))
	float FaceRadius = 450.f;

	/** На скільки градусів вона може відвернутися від того, як її поставили на карті (щоб не крутилася спиною до прилавка). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Vendor", meta = (ClampMin = "0", ClampMax = "180"))
	float MaxTurnYaw = 70.f;

	/** Градусів за секунду. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Vendor", meta = (ClampMin = "1"))
	float TurnSpeed = 150.f;

	/** Скільки триває розмова після покупки, с (анімація Talk — цикл). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Vendor", meta = (ClampMin = "0.1"))
	float TalkDuration = 2.4f;

	/** Відтінок обличчя (FaceTint) під час обурення. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yosyp|Vendor")
	FLinearColor AngryFaceTint = FLinearColor(1.f, 0.70f, 0.64f);

private:
	void ApplyArt();
	bool ApplyCharacterArt();
	void LoadAnimations();
	bool PlayVendorAnim(EYosypVendorReaction Anim, bool bLoop);
	void SetFaceTint(const FLinearColor& Tint);
	void UpdateFacing(float DeltaSeconds);

	FYosypCharacterArtEntry CharacterArt;
	bool bHasCharacter = false;

	/** Idle, Talk, Angry (індекс = EYosypVendorReaction). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Anims;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FaceMaterial;

	EYosypVendorReaction Reaction = EYosypVendorReaction::None;
	float ReactionLeft = 0.f;
	float BaseYaw = 0.f;
};
