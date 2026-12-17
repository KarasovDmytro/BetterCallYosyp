#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YosypHandsComponent.generated.h"

class UCameraComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * «Руки» Йосипа від першої особи без моделі кисті й зворотний зв'язок бійки для гравця.
 * Вибраний у хотбарі предмет видно внизу праворуч: він похитується при ходьбі й робить випад на ЛКМ.
 * Удар: камера смикається вперед, HUD малює дугу-розмах (GetSwingAlpha), а при влучанні — червоний хрестик
 * у прицілі (GetHitMarkerAlpha). Коли Йосипа б'ють, камера смикається, а HUD показує червону віньєтку (GetHurtAlpha).
 * Чих від хрінівки застилає очі сльозами (GetTearsAlpha): камера розмита й хитається, HUD малює краплі.
 * Модель рук (арт «Hands») необов'язкова: якщо її додадуть, вона з'явиться під камерою сама.
 */
UCLASS(ClassGroup = (Yosyp), meta = (BlueprintSpawnableComponent))
class BETTERCALLYOSYP_API UYosypHandsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYosypHandsComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Почати випад правим кулаком; bHit — кулак у щось влучив (відскок і поштовх камери). */
	void PlayPunch(bool bHit);

	/** Йосипа вдарили: смикнути камеру, засвітити віньєтку. */
	void PlayHurt(int32 Damage);

	/** 0..1 — наскільки видно червону віньєтку (свіжий удар або мало здоров'я). */
	float GetHurtAlpha() const;

	/** Клієнт чхнув хрінівкою в обличчя: Seconds секунд очі застилають сльози (HUD — краплі, камера — розмиття й хитання). */
	void PlayTears(float Seconds);

	/** 0..1 — наскільки сльози застилають очі. */
	float GetTearsAlpha() const;

	/** 0..1 — наскільки видно дугу-розмах удару (одразу після ЛКМ). */
	float GetSwingAlpha() const;

	/** 0..1 — наскільки видно червоний хрестик влучання в прицілі. */
	float GetHitMarkerAlpha() const;

	/** 0..1 — фаза випаду кулаком (0 — у стійці), для тестів. */
	float GetPunchPhase() const;

	/** Поставити іншу модель рук (nullptr — без рук, лише предмет у руці). Для порівняння варіантів. */
	void SetHandMesh(UStaticMesh* Mesh);

	UStaticMeshComponent* GetRightHand() const { return RightHand; }
	UStaticMeshComponent* GetLeftHand() const { return LeftHand; }
	UStaticMeshComponent* GetHeldItem() const { return HeldItem; }

	/** Позиції кулаків відносно камери, см (X — вперед, Y — праворуч, Z — вгору). */
	UPROPERTY(EditAnywhere, Category = "Yosyp|Hands")
	FVector RightHandOffset = FVector(2.f, 15.f, -17.f);

	UPROPERTY(EditAnywhere, Category = "Yosyp|Hands")
	FRotator RightHandRotation = FRotator(19.f, -11.f, 0.f);

	/** Наскільки далеко вперед іде кулак у випаді, см. */
	UPROPERTY(EditAnywhere, Category = "Yosyp|Hands")
	float PunchReach = 22.f;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleHealthChanged(int32 NewHealth, int32 Delta);

	UStaticMeshComponent* MakeHandPart(const TCHAR* Name, USceneComponent* Parent);
	void UpdateHeldItem();
	void ApplyCameraKick();

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> RightHand;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> LeftHand;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> HeldItem;

	FName HeldItemId;
	double PunchStartTime = -1000.0;
	bool bPunchHit = false;
	double HurtTime = -1000.0;
	float HurtStrength = 0.f;
	float HurtRollSign = 1.f;
	double TearsTime = -1000.0;
	float TearsSeconds = 0.f;
	float BobTime = 0.f;
	/** 0 — руки сховані під екраном, 1 — підняті. Права піднімається з предметом або в ударі, ліва — лише в ударі. */
	float RightRaise = 0.f;
	float LeftRaise = 0.f;
};
