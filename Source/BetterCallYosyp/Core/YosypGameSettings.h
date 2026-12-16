#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "YosypGameSettings.generated.h"

class UDataTable;

/** Налаштування проєкту: Project Settings → Game → Better Call Yosyp. Зберігаються в DefaultGame.ini. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Better Call Yosyp"))
class BETTERCALLYOSYP_API UYosypGameSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Таблиця предметів (рядки FYosypItemRow), імпортується з Data/Items.csv. */
	UPROPERTY(Config, EditAnywhere, Category = "Data", meta = (RequiredAssetDataTags = "RowStructure=/Script/BetterCallYosyp.YosypItemRow"))
	TSoftObjectPtr<UDataTable> ItemsTable;

	/** Таблиця балансу (рядки FYosypBalanceRow), імпортується з Data/Balance.csv. */
	UPROPERTY(Config, EditAnywhere, Category = "Data", meta = (RequiredAssetDataTags = "RowStructure=/Script/BetterCallYosyp.YosypBalanceRow"))
	TSoftObjectPtr<UDataTable> BalanceTable;

	/** Таблиця рецептів (рядки FYosypRecipeRow), імпортується з Data/Recipes.csv. */
	UPROPERTY(Config, EditAnywhere, Category = "Data", meta = (RequiredAssetDataTags = "RowStructure=/Script/BetterCallYosyp.YosypRecipeRow"))
	TSoftObjectPtr<UDataTable> RecipesTable;

	/** Таблиця архетипів клієнтів (рядки FYosypClientRow), імпортується з Data/Clients.csv. */
	UPROPERTY(Config, EditAnywhere, Category = "Data", meta = (RequiredAssetDataTags = "RowStructure=/Script/BetterCallYosyp.YosypClientRow"))
	TSoftObjectPtr<UDataTable> ClientsTable;

	/** Таблиця обладнання (рядки FYosypEquipmentRow), імпортується з Data/Equipment.csv. */
	UPROPERTY(Config, EditAnywhere, Category = "Data", meta = (RequiredAssetDataTags = "RowStructure=/Script/BetterCallYosyp.YosypEquipmentRow"))
	TSoftObjectPtr<UDataTable> EquipmentTable;

	/** Таблиця місць проживання (рядки FYosypPropertyRow), імпортується з Data/Properties.csv. */
	UPROPERTY(Config, EditAnywhere, Category = "Data", meta = (RequiredAssetDataTags = "RowStructure=/Script/BetterCallYosyp.YosypPropertyRow"))
	TSoftObjectPtr<UDataTable> PropertiesTable;

	/** Бізнес-план Йосипа (рядки FYosypGoalRow), імпортується з Data/Goals.csv. */
	UPROPERTY(Config, EditAnywhere, Category = "Data", meta = (RequiredAssetDataTags = "RowStructure=/Script/BetterCallYosyp.YosypGoalRow"))
	TSoftObjectPtr<UDataTable> GoalsTable;
};
