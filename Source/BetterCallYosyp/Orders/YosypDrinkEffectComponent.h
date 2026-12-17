#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Inventory/YosypItemTypes.h"
#include "YosypDrinkEffectComponent.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FYosypDrinkEffectSignature, EYosypDrinkEffect, Effect, int32, Quality);

/**
 * Косметичний ефект напою на клієнті (F-02). Поки немає арту — заглушки з простих форм:
 * синя «голова» (самогон), стрибки з обертанням (гопак), сірі кульки-дим з боків голови (медова з перцем),
 * помаранчеві кульки з «рота» (перцівка), великі червоні очі (хрінівка). Над клієнтом HUD пише підпис (GetLabel).
 * Гопак у будь-кого — кольорові ноти над головою; заглушка ще й підіймає пил, коли приземляється (анімований клієнт
 * пилить з-під ніг сам, AYosypClient::TickDrinkFx).
 * Арт підключається в Blueprint через OnEffectStarted / OnEffectEnded.
 */
UCLASS(ClassGroup = (Yosyp), meta = (BlueprintSpawnableComponent))
class BETTERCALLYOSYP_API UYosypDrinkEffectComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYosypDrinkEffectComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Почати ефект (замінює поточний). Тривалість — DrinkEffectSeconds. */
	UFUNCTION(BlueprintCallable, Category = "Yosyp|Effects")
	void Play(EYosypDrinkEffect InEffect, int32 InQuality);

	UFUNCTION(BlueprintCallable, Category = "Yosyp|Effects")
	void Stop();

	/** Те саме, що Play, але без DrinkEffectSeconds: триває, поки не викличуть Stop (сцена перцівки в AYosypClient). */
	void PlayUntilStopped(EYosypDrinkEffect InEffect, int32 InQuality);

	/** Помаранчеві кульки з «рота» заглушки під час FireBreath. Анімований клієнт зі сценою перцівки вимикає їх
	 *  й пускає частинки сам (SpawnPuff). */
	void SetShowStubFire(bool bShow) { bShowStubFire = bShow; }

	/** Сірі кульки «диму з вух» заглушки. Анімований клієнт з EarSmokeAnim пускає пару з вух сам (SpawnPuff). */
	void SetShowStubSmoke(bool bShow) { bShowStubSmoke = bShow; }

	/** Частинка-кулька в просторі актора (летить зі швидкістю, міняє розмір від Start до End за Life с).
	 *  Рухається, лише поки грає якийсь ефект. Gravity (см/с²) тягне вниз — краплі летять дугою. */
	void SpawnPuff(const FVector& LocalPos, const FVector& LocalVelocity, const FLinearColor& Color, float Life, float StartScale, float EndScale,
		float Gravity = 0.f)
	{
		SpawnParticle(LocalPos, LocalVelocity, Color, Life, StartScale, EndScale).Gravity = Gravity;
	}

	/** Синя куля-«голова» самогону над заглушкою. Анімований клієнт синіє обличчям, тож кулю вимикає. */
	void SetShowBlueHead(bool bShow) { bShowBlueHead = bShow; }

	/** Червоні кулі-очі хрінівки. Анімований клієнт з RedEyesAnim вирячує власні очі, тож кулі вимикає. */
	void SetShowStubEyes(bool bShow) { bShowStubEyes = bShow; }

	/** Висота верху голови над точкою актора, см (заглушка — 180; анімований клієнт ставить свій зріст). */
	void SetHeadHeight(float InHeight) { HeadHeight = FMath::Max(10.f, InHeight); }
	/** Зріст клієнта (верх голови відносно кореня актора): справжній для анімованого персонажа, 180 см для заглушки. */
	float GetHeadHeight() const;

	/** Нота гопака: кругла голівка з паличкою, летить угору (простір актора). Рухається, лише поки грає ефект. */
	void SpawnNote(const FVector& LocalPos, const FVector& LocalVelocity, const FLinearColor& Color, float Life, float Size);

	/** Скільки секунд грає поточний ефект. */
	float GetElapsed() const { return Elapsed; }

	/** Скільки триватиме ефект (DrinkEffectSeconds); для PlayUntilStopped — без обмеження. */
	float GetDuration() const { return bUntilStopped ? TNumericLimits<float>::Max() : Duration; }

	/** Що підкидати й крутити під час гопака (тіло клієнта). */
	void SetBody(USceneComponent* InBody) { BodyTarget = InBody; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Effects")
	bool IsPlaying() const { return Effect != EYosypDrinkEffect::None; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Effects")
	EYosypDrinkEffect GetEffect() const { return Effect; }

	/** Підпис над клієнтом: «Синька!», «Гопак!»... */
	FText GetLabel() const;

	static FText GetEffectLabel(EYosypDrinkEffect InEffect);

	/** Скільки частинок (дим, вогонь, пил, ноти) зараз видно — для тестів. */
	int32 GetVisibleParticles() const;

	/** Скільки нот гопака зараз видно — для тестів. */
	int32 GetVisibleNotes() const;

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Effects")
	FYosypDrinkEffectSignature OnEffectStarted;

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Effects")
	FYosypDrinkEffectSignature OnEffectEnded;

private:
	struct FParticle
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		/** Паличка ноти (лише в нот); рухається разом із Mesh. */
		TObjectPtr<UStaticMeshComponent> Stem;
		FVector Velocity = FVector::ZeroVector;
		float Gravity = 0.f;
		float Age = 0.f;
		float Life = 0.f;
		float StartScale = 0.f;
		float EndScale = 0.f;
	};

	UStaticMeshComponent* MakeShape(const FLinearColor& Color, float Scale, UStaticMesh* ShapeMesh = nullptr);
	FParticle& SpawnParticle(const FVector& LocalPos, const FVector& LocalVelocity, const FLinearColor& Color, float Life, float StartScale,
		float EndScale, bool bNote = false);
	/** Поставити паличку ноти поруч із голівкою за поточним розміром. */
	static void PlaceStem(const FParticle& Particle);
	void ClearShapes();

	EYosypDrinkEffect Effect = EYosypDrinkEffect::None;
	bool bShowBlueHead = true;
	bool bShowStubEyes = true;
	float HeadHeight = 180.f;
	/** Гопак заглушки: скільки разів уже приземлилася (пил на кожне приземлення). */
	int32 HopakLandings = 0;
	float NoteAccumulator = 0.f;
	bool bShowStubFire = true;
	bool bShowStubSmoke = true;
	/** PlayUntilStopped: не зупинятися через DrinkEffectSeconds. */
	bool bUntilStopped = false;
	int32 Quality = 0;
	float Elapsed = 0.f;
	float Duration = 0.f;
	float EmitAccumulator = 0.f;

	/** Головна форма клієнта (циліндр): для гопака її підкидаємо й крутимо. */
	TWeakObjectPtr<USceneComponent> BodyTarget;
	TWeakObjectPtr<USceneComponent> Body;
	FVector BodyLocation = FVector::ZeroVector;
	FRotator BodyRotation = FRotator::ZeroRotator;

	TArray<FParticle> Particles;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Shapes;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> SphereMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> ShapeMaterial;
};
