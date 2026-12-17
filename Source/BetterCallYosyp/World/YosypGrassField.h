#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "YosypGrassField.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/** Один шар об'ємної трави: модель і як густо вона росте. */
USTRUCT(BlueprintType)
struct FYosypGrassLayer
{
	GENERATED_BODY()

	/** Модель пучка (півот по центру дна). */
	UPROPERTY(EditAnywhere, Config, Category = "Grass")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Скільки пучків на квадратний метр там, де шар росте повністю. */
	UPROPERTY(EditAnywhere, Config, Category = "Grass", meta = (ClampMin = "0"))
	float Density = 1.f;

	UPROPERTY(EditAnywhere, Config, Category = "Grass", meta = (ClampMin = "0.01"))
	float ScaleMin = 0.8f;

	UPROPERTY(EditAnywhere, Config, Category = "Grass", meta = (ClampMin = "0.01"))
	float ScaleMax = 1.2f;

	/**
	 * Плямистість: 0 — рівномірно по всій землі; більше — шар росте латками (шум Перліна),
	 * де шум нижчий за поріг, шару немає. 0.5 — приблизно на половині землі.
	 */
	UPROPERTY(EditAnywhere, Config, Category = "Grass", meta = (ClampMin = "0", ClampMax = "0.95"))
	float Patchiness = 0.f;

	/** Розмір латок, см. */
	UPROPERTY(EditAnywhere, Config, Category = "Grass", meta = (ClampMin = "100"))
	float PatchSize = 1500.f;

	/** Не ближче до краю дороги, см (узбіччя лишається витоптаним). */
	UPROPERTY(EditAnywhere, Config, Category = "Grass", meta = (ClampMin = "0"))
	float RoadClearance = 60.f;

	/** Звідки пучки зникають (см від камери). */
	UPROPERTY(EditAnywhere, Config, Category = "Grass", meta = (ClampMin = "500"))
	float CullDistance = 5000.f;
};

/** Об'ємна трава на землі: які моделі й як густо. Порожній список — трави немає (лише текстура). */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Yosyp Grass"))
class BETTERCALLYOSYP_API UYosypGrassSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(EditAnywhere, Config, Category = "Grass")
	TArray<FYosypGrassLayer> Layers;

	/** Базовий матеріал землі: трава росте лише на акторах, чий матеріал успадковує його. */
	UPROPERTY(EditAnywhere, Config, Category = "Grass")
	FName GroundMaterialName = TEXT("M_YosypTerrain");

	/**
	 * Матеріал пучків (з прапорцем для інстансів і вітром, scripts/make_foliage_material.py). Колір кожного слота береться
	 * з параметра Color матеріалу моделі. Порожньо — матеріали моделі як є (без прапорця UE покаже їх сірими).
	 */
	UPROPERTY(EditAnywhere, Config, Category = "Grass")
	TSoftObjectPtr<UMaterialInterface> FoliageMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Materials/Foliage/M_YosypFoliage.M_YosypFoliage")));
};

/**
 * Шукає землю під точкою для трави. Видимі моделі без колізії (двори з доріжками, халупа, ринок, дерева) на час
 * пошуку стають видимими для променя: інакше трава проростала б крізь їхні доріжки й підлоги. Те, що в них нависає
 * вище 1 м над землею (крони, маркізи, верх тину), промінь проходить наскрізь. Після знищення пробника колізія моделей
 * повертається як була.
 */
class BETTERCALLYOSYP_API FYosypGrassGroundProbe
{
public:
	FYosypGrassGroundProbe(UWorld* InWorld, FName InGroundMaterial);
	~FYosypGrassGroundProbe();

	/** Є видима земля з матеріалом трави. */
	bool HasGround() const { return !Ground.IsEmpty(); }
	/** Межі всієї землі. */
	const FBox& GetGroundBounds() const { return GroundBounds; }
	/** Сховані плити доріг (колізія без видимої моделі). */
	const TArray<FBox>& GetRoads() const { return Roads; }
	/** Відкрита земля під точкою: верхня видима поверхня — сама земля. OutPoint — точка на землі. */
	bool FindOpenGround(const FVector2D& InPoint, FVector& OutPoint) const;

private:
	struct FSavedCollision
	{
		TWeakObjectPtr<UPrimitiveComponent> Component;
		ECollisionEnabled::Type Enabled = ECollisionEnabled::NoCollision;
		ECollisionChannel ObjectType = ECC_WorldStatic;
		FCollisionResponseContainer Responses;
		bool bCanEverAffectNavigation = false;
		/** Колізію можна вимкнути й на всьому акторі (SetActorEnableCollision) — так зроблено з дворами. */
		bool bActorEnableCollision = true;
	};

	UWorld* World = nullptr;
	TSet<const UPrimitiveComponent*> Ground;
	/** Моделі без колізії на карті та їхні межі: їх перевіряємо окремо (LineTraceComponent), бо щойно ввімкнена
	 *  колізія потрапляє в пошук сцени (LineTraceSingle) лише з наступного кадру. */
	TArray<TPair<UPrimitiveComponent*, FBox>> Decor;
	FBox GroundBounds = FBox(ForceInit);
	TArray<FBox> Roads;
	TArray<FSavedCollision> Saved;
};


/**
 * Розсипає пучки трави (HISM, без колізії й тіней) по видимій землі з матеріалом GroundMaterialName.
 * Точку перевіряє променем згори: якщо першим трапляється не земля (будинок, сховані кубики колізії, плита дороги,
 * криниця, ринок), трави там немає. Від схованих плит доріг тримає RoadClearance.
 * Карту не змінює: ставить його UYosypGrassSubsystem на початку гри. Розкид детермінований (Seed).
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypGrassField : public AActor
{
	GENERATED_BODY()

public:
	AYosypGrassField();

	/** Розсипати шари наново (старі пучки прибираються). Повертає кількість пучків. */
	int32 Build(const TArray<FYosypGrassLayer>& InLayers, FName InGroundMaterial, UMaterialInterface* InFoliageMaterial = nullptr);

	int32 GetInstanceCount() const;
	const TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& GetLayerComponents() const { return LayerComponents; }

	UPROPERTY(EditAnywhere, Category = "Grass")
	int32 Seed = 1337;

private:
	UPROPERTY()
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> LayerComponents;
};

UCLASS()
class BETTERCALLYOSYP_API UYosypGrassSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	AYosypGrassField* GetField() const { return Field.Get(); }

private:
	TWeakObjectPtr<AYosypGrassField> Field;
};
