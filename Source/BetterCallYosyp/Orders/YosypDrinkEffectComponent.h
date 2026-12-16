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

	/** Синя куля-«голова» самогону над заглушкою. Анімований клієнт синіє обличчям, тож кулю вимикає. */
	void SetShowBlueHead(bool bShow) { bShowBlueHead = bShow; }

	/** Що підкидати й крутити під час гопака (тіло клієнта). */
	void SetBody(USceneComponent* InBody) { BodyTarget = InBody; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Effects")
	bool IsPlaying() const { return Effect != EYosypDrinkEffect::None; }

	UFUNCTION(BlueprintPure, Category = "Yosyp|Effects")
	EYosypDrinkEffect GetEffect() const { return Effect; }

	/** Підпис над клієнтом: «Синька!», «Гопак!»... */
	FText GetLabel() const;

	static FText GetEffectLabel(EYosypDrinkEffect InEffect);

	/** Скільки частинок (дим, вогонь) зараз видно — для тестів. */
	int32 GetVisibleParticles() const;

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Effects")
	FYosypDrinkEffectSignature OnEffectStarted;

	UPROPERTY(BlueprintAssignable, Category = "Yosyp|Effects")
	FYosypDrinkEffectSignature OnEffectEnded;

private:
	struct FParticle
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FVector Velocity = FVector::ZeroVector;
		float Age = 0.f;
		float Life = 0.f;
		float StartScale = 0.f;
		float EndScale = 0.f;
	};

	UStaticMeshComponent* MakeShape(const FLinearColor& Color, float Scale);
	void SpawnParticle(const FVector& LocalPos, const FVector& LocalVelocity, const FLinearColor& Color, float Life, float StartScale, float EndScale);
	void ClearShapes();
	/** Зріст клієнта-заглушки (верх голови відносно кореня актора). */
	float GetHeadHeight() const;

	EYosypDrinkEffect Effect = EYosypDrinkEffect::None;
	bool bShowBlueHead = true;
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
	TObjectPtr<UMaterialInterface> ShapeMaterial;
};
