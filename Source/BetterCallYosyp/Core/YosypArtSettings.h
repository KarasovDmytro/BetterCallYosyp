#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "YosypArtSettings.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/** Модель і матеріал, що замінюють заглушку-примітив одного виду об'єктів. */
USTRUCT(BlueprintType)
struct FYosypArtEntry
{
	GENERATED_BODY()

	/** Модель. Порожньо — лишається заглушка. */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Матеріал на всі слоти моделі. Порожньо — матеріали, з якими модель імпортована. */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	TSoftObjectPtr<UMaterialInterface> Material;

	/** Масштаб моделі (1 = як імпортована, 1 юніт = 1 см). */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	FVector Scale = FVector::OneVector;

	/** Зсув від точки актора. Для клієнтів, обладнання й ліжка точка актора — на підлозі, тож модель з півотом «під ногами» ставиться з нульовим зсувом. */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	FVector Offset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Config, Category = "Art")
	FRotator Rotation = FRotator::ZeroRotator;

	/**
	 * Підфарбовувати модель кольором стану (клієнт чекає — жовтий, поліція в погоні — червона, чан готовий — зелений…).
	 * Працює, лише якщо в матеріалі є векторний параметр «Color». Вимкнено — модель завжди у своїх кольорах.
	 */
	UPROPERTY(EditAnywhere, Config, Category = "Art")
	bool bTintByState = false;
};

/**
 * Арт замість заглушок (Project Settings → Game → Yosyp Art). Зберігається в Config/DefaultGame.ini (текст, зливається git),
 * тож щоб підключити модель, не треба чіпати ні карту, ні код.
 *
 * Ключі (спершу точний, потім загальний):
 *  - Police — поліцейський;
 *  - Client.<ClientId>, потім Client — клієнти (ID з Data/Clients.csv);
 *  - Equipment.<EquipmentId>, потім Fermenter / Still — чан і апарат (ID з Data/Equipment.csv);
 *  - Item.<ItemId> — предмет на підлозі й на прилавку (ID з Data/Items.csv); Shop.<ItemId> — лише на прилавку;
 *  - Bed — ліжко.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Yosyp Art"))
class BETTERCALLYOSYP_API UYosypArtSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Art")
	TMap<FName, FYosypArtEntry> Art;

	/** Перший заданий ключ зі списку (з моделлю) або nullptr. */
	static const FYosypArtEntry* Find(std::initializer_list<FName> Keys);

	/**
	 * Поставити арт на компонент замість заглушки. Повертає true, якщо модель знайдено й поставлено;
	 * bOutTint — чи лишати підфарбовування станом. Без арту компонент не змінюється.
	 */
	static bool Apply(UStaticMeshComponent* Component, std::initializer_list<FName> Keys, bool& bOutTint);

	/** Ключ виду «Prefix.Id». */
	static FName Key(const TCHAR* Prefix, FName Id);
};
