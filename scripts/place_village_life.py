"""Ставить на L_Prototype нові Sculta-моделі 3 унікальних стелс-дворів (YardWattle, YardPO2 з літнім душем,
YardSlate з житловою хатинкою 3А), сільський туалет біля халупи (ShackOuthouse) та збалансоване озеленення смт.

Що робить:
  * Ховає сірі кубики стін/перегородок дворів (Yard_West_*, Yard_Center_*, Yard_East_*, District_Yard_*)
    зі збереженням їхньої колізії та блокування зору поліції; ставить YardWattle / YardPO2 / YardSlate
    + невидиму коробку колізії для хатинки в Дворі №3.
  * Ставить сільський туалет (ShackOuthouse) зліва при виході з халупи Йосипа з невидимою колізією.
  * Ховає примітивні меші існуючих дерев і соняшників (District_Tree_*, District_Sunflowers_*);
    прибирає квіти й ошатні клумби безпосередньо біля занедбаної халупи.
  * Щедро озеленює решту смт (дерева, кущі, клумби з шин/каменю/дерева, мальви) та виставляє
    тинки WattleBorder зв'язними рядами/кутами замість поодиноких секцій.

Мітки починаються з "VillageLife_" — build_district_map.py та place_dressing.py їх не чіпають;
повторний запуск ідеально перестворює все з нуля (ідемпотентність).

Пише Content/Maps/L_Prototype.umap (спочатку git lfs lock, редактор закритий):
  UnrealEditor-Cmd.exe BetterCallYosyp.uproject -run=pythonscript -script=scripts/place_village_life.py -unattended -nosplash -nullrhi -stdout -FullStdOutLogOutput
"""
import math
import unreal

MAP = "/Game/Maps/L_Prototype"
PREFIX = "VillageLife_"
CUBE = "/Engine/BasicShapes/Cube"
PICKUP_CLASS = "/Script/BetterCallYosyp.YosypItemPickup"

# Стримані знахідки-розхідники по карті (замість старої купки перед халупою): (мітка, item_id, count, x, y, z, yaw)
SCATTERED_PICKUPS = (
    ("Pickup_YardWest_Sugar", "Sugar", 1, -2450.0, -2950.0, 18.0, 25.0),
    ("Pickup_YardCenter_Yeast", "Yeast", 1, -480.0, -2950.0, 10.0, -35.0),
    ("Pickup_Club_EmptyBottle", "EmptyBottle", 2, 2720.0, -560.0, 14.0, 40.0),
    ("Pickup_BusStop_EmptyBottle", "EmptyBottle", 2, -3980.0, -1720.0, 14.0, -15.0),
    ("Pickup_Barn_Potato", "Potato", 1, 2240.0, 1460.0, 10.0, 60.0),
    ("Pickup_Market_Pepper", "Pepper", 1, -2350.0, 2720.0, 10.0, -50.0),
)

YARDS = (
    ("Yard_West", "YardWattle", -2100.0, -2700.0, 0.0),
    ("Yard_Center", "YardPO2", -200.0, -2700.0, 0.0),
    ("Yard_East", "YardSlate", 1700.0, -2700.0, 0.0),
)

# Невидимі коробки колізії: (мітка, x, y, z, sx_cm, sy_cm, sz_cm, yaw)
HIDDEN_COLLIDERS = (
    ("ShackOuthouse_Col", 310.0, 1000.0, 110.0, 120.0, 120.0, 220.0, 200.0),
    ("Yard_East_HouseCol", 1430.0, -2650.0, 130.0, 380.0, 460.0, 260.0, 0.0),
)

# Заміна існуючих примітивів природи за точними координатами з build_district_map.py
EXISTING_TREES = (
    ("Cherry_ShackSW", "TreeCherry", 520.0, -520.0, 15.0, 0.95),
    ("Cherry_ShackNE", "TreeOrchard", 1620.0, 460.0, -40.0, 1.00),
    ("Cherry_ResEast", "TreeCherry", 3520.0, 1450.0, 75.0, 1.05),
    ("Cherry_MarketW1", "TreeOrchard", -3380.0, 1550.0, 25.0, 1.00),
    ("Cherry_MarketW2", "TreeCherry", -3420.0, 2750.0, -85.0, 0.95),
    ("Cherry_ShopConsW", "TreeOrchard", -3120.0, -240.0, 50.0, 1.00),
    ("Cherry_BusStopW", "TreeCherry", -4320.0, -1720.0, -20.0, 0.95),
    ("Cherry_ClubNE", "TreeOrchard", 4080.0, 350.0, 110.0, 1.05),
    ("Cherry_SouthWest", "TreeCherry", -4150.0, -2950.0, -60.0, 1.00),
    ("Cherry_YardGapE", "TreeOrchard", 750.0, -2950.0, 35.0, 0.95),
    ("Poplar_NorthCenter", "TreePoplar", 150.0, 1450.0, 10.0, 1.05),
    ("Poplar_MarketNorth", "TreePoplar", -1900.0, 3420.0, 80.0, 1.10),
    ("Poplar_ClubEast", "TreePoplar", 4280.0, -680.0, -35.0, 1.05),
    ("Poplar_HospEast", "TreePoplar", 4350.0, -2950.0, 45.0, 1.00),
)

# Біля халупи прибрано яскраві квіти (Sunflowers_ShackFront / Sunflowers_ShackSouth не ставимо)
EXISTING_FLOWERS = (
    ("Sunflowers_WellSide", "FlowersHollyhock", 1360.0, 1140.0, -35.0, 1.00),
    ("Sunflowers_MarketGateW", "FlowersHollyhock", -2280.0, 1260.0, 0.0, 0.95),
    ("Sunflowers_MarketGateE", "FlowersHollyhock", -1420.0, 1260.0, 0.0, 0.95),
    ("Sunflowers_FenceCorner", "FlowersHollyhock", 3360.0, 920.0, 90.0, 1.00),
)

# Додаткові дерева по всьому смт (без берез, без перекриття доріг/дверних прорізів/патрулів/клієнтів)
EXTRA_TREES = (
    # Західний край та околиці ринку
    ("Tree_WestEdge1", "TreeCherry", -4580.0, -600.0, 30.0, 1.05),
    ("Tree_WestEdge2", "TreePoplar", -4580.0, 850.0, -15.0, 1.05),
    ("Tree_WestEdge3", "TreeOrchard", -4380.0, 2200.0, 120.0, 1.00),
    ("Tree_WestEdge4", "TreePoplar", -4450.0, 3350.0, 45.0, 1.05),
    ("Tree_BusStopBack", "TreeOrchard", -4420.0, -2380.0, -35.0, 1.00),
    ("Tree_MarketNW", "TreeOrchard", -3550.0, 3450.0, 15.0, 1.05),
    ("Tree_MarketNorthW", "TreeCherry", -2950.0, 3680.0, -50.0, 1.05),
    ("Tree_MarketNorthE", "TreeOrchard", -850.0, 3680.0, 65.0, 1.00),
    ("Tree_MarketEast1", "TreeCherry", -320.0, 1850.0, -25.0, 0.98),
    ("Tree_MarketEast2", "TreePoplar", -300.0, 2950.0, 40.0, 1.08),
    ("Tree_NorthMeadow", "TreeOrchard", 550.0, 2650.0, -75.0, 1.02),

    # Житловий квартал (подалі від халупи, біля сараю, на схід і північ)
    ("Tree_ResNorthW", "TreeCherry", 1350.0, 2450.0, 20.0, 1.00),
    ("Tree_ResNorthMid", "TreeOrchard", 2450.0, 2550.0, 85.0, 1.05),
    ("Tree_ResNorthE", "TreePoplar", 3550.0, 2450.0, -45.0, 1.10),
    ("Tree_ResEast2", "TreeOrchard", 3750.0, 1950.0, 15.0, 1.00),

    # Центральна вулиця (віддалені ділянки), клуб, схід і лікарня
    ("Tree_ShopMidN", "TreeCherry", -1250.0, 420.0, 60.0, 0.95),
    ("Tree_ClubNorth", "TreeOrchard", 3450.0, 620.0, -90.0, 1.02),
    ("Tree_ClubNW", "TreeCherry", 2450.0, 450.0, 25.0, 1.00),
    ("Tree_EastEdgeN", "TreePoplar", 4550.0, 1100.0, -20.0, 1.08),
    ("Tree_EastEdgeMid", "TreeCherry", 4580.0, 120.0, 50.0, 1.00),
    ("Tree_HospNorthW", "TreeCherry", 2750.0, -2750.0, -35.0, 0.98),
    ("Tree_HospSouthW", "TreeOrchard", 2780.0, -3280.0, 70.0, 1.02),
    ("Tree_HospEast2", "TreeCherry", 4550.0, -3650.0, -60.0, 1.00),

    # Між дворами та південний провулок втечі
    ("Tree_YardGapW", "TreeCherry", -1150.0, -2700.0, 55.0, 0.95),
    ("Tree_YardGapWN", "TreeOrchard", -1150.0, -1950.0, -20.0, 0.95),
    ("Tree_YardGapEN", "TreePoplar", 1250.0, -1620.0, 15.0, 1.02),
    ("Tree_SouthAlley1", "TreePoplar", -3200.0, -4180.0, 15.0, 1.05),
    ("Tree_SouthAlley2", "TreeCherry", -1450.0, -4180.0, 85.0, 0.98),
    ("Tree_SouthAlley3", "TreeOrchard", 250.0, -4180.0, -70.0, 1.02),
    ("Tree_SouthAlley4", "TreePoplar", 1850.0, -4180.0, 40.0, 1.08),
    ("Tree_SouthAlley5", "TreeCherry", 3100.0, -4180.0, -30.0, 1.00),
    ("Tree_SouthAlley6", "TreeOrchard", 3950.0, -4180.0, 65.0, 1.02),
)

# Пишне озеленення по смт (біля халупи свідомо мінімум — лише крайні дерева/природна трава без квітників)
EXTRA_PROPS = (
    # Сарай, погріб і колодязь (ошатне подвір'я подалі від занедбаної халупи)
    ("Tire_Well", "FlowerbedTire", 1720.0, 1120.0, 20.0, 1.00),
    ("Bush_WellE", "BushLilac", 1740.0, 820.0, -30.0, 0.95),
    ("Holly_WellN", "FlowersHollyhock", 1420.0, 1280.0, 15.0, 0.95),
    ("Bush_BarnCornerW", "BushHydrangea", 2100.0, 1340.0, 40.0, 0.98),
    ("Holly_BarnW", "FlowersHollyhock", 2090.0, 1560.0, 90.0, 0.95),
    ("Bed_BarnSW", "FlowerbedWood", 2240.0, 1220.0, 0.0, 0.95),
    ("Bed_BarnSE", "FlowerbedStone", 2960.0, 1220.0, 0.0, 0.95),
    ("Bed_BarnEast", "FlowerbedWood", 3120.0, 1480.0, 90.0, 0.95),
    ("Bush_BarnEast", "BushLilac", 3140.0, 1780.0, -40.0, 1.00),
    ("Bush_CellarBack", "BushKalyna", 3040.0, 940.0, -25.0, 0.98),
    ("Tire_CellarE", "FlowerbedTire", 3060.0, 620.0, 35.0, 0.95),

    # Магазин розхідників (палісадник із західного і переднього боку)
    ("Bed_ShopConsW1", "FlowerbedWood", -2780.0, -380.0, 90.0, 0.95),
    ("Tire_ShopConsW2", "FlowerbedTire", -2780.0, -140.0, 10.0, 1.00),
    ("Holly_ShopConsW", "FlowersHollyhock", -2800.0, 20.0, 45.0, 0.95),
    ("Bush_ShopConsNW", "BushHydrangea", -2720.0, 140.0, -20.0, 1.00),
    ("Bed_ShopConsFront", "FlowerbedStone", -2760.0, -610.0, 15.0, 0.95),
    ("Bush_ShopConsE", "BushLilac", -2160.0, -520.0, 30.0, 0.95),

    # Магазин обладнання (палісадник збоку й позаду, без перекриття Галі на -1200, -680)
    ("Bush_ShopEquipW", "BushLilac", -1560.0, -260.0, 45.0, 0.98),
    ("Tire_ShopEquipSW", "FlowerbedTire", -1580.0, -560.0, -15.0, 0.95),
    ("Flowers_ShopEquipE", "FlowersHollyhock", -820.0, -300.0, 0.0, 0.95),
    ("Bed_ShopEquipE", "FlowerbedStone", -780.0, -520.0, 90.0, 0.95),
    ("Bed_ShopEquipN1", "FlowerbedWood", -1240.0, 100.0, 0.0, 0.95),
    ("Bush_ShopEquipN2", "BushKalyna", -960.0, 100.0, -35.0, 0.98),

    # Смуга центральної вулиці (західна та східна частини, далеко від халупи)
    ("Bush_CentralW1", "BushKalyna", -3550.0, -640.0, 20.0, 1.00),
    ("Tire_CentralW2", "FlowerbedTire", -3120.0, -640.0, 45.0, 0.95),
    ("Bush_CentralE1", "BushHydrangea", 2150.0, -640.0, 25.0, 1.00),
    ("Tire_CentralE2", "FlowerbedTire", 2420.0, -640.0, -30.0, 0.95),

    # Сільський клуб (пишні клумби, кущі й мальви обабіч та за клубом)
    ("Bush_ClubW1", "BushLilac", 2530.0, -240.0, 30.0, 1.05),
    ("Bed_ClubW2", "FlowerbedStone", 2530.0, 20.0, 90.0, 1.00),
    ("Holly_ClubW3", "FlowersHollyhock", 2540.0, 160.0, 90.0, 0.95),
    ("Bush_ClubNW", "BushHydrangea", 2740.0, 280.0, -25.0, 1.00),
    ("Bush_ClubNE", "BushKalyna", 3650.0, 310.0, 40.0, 1.00),
    ("Bed_ClubN", "FlowerbedWood", 3200.0, 310.0, 0.0, 1.00),
    ("Bush_ClubE", "BushLilac", 3890.0, 120.0, -40.0, 1.02),
    ("Tire_ClubSE", "FlowerbedTire", 3890.0, -200.0, 15.0, 0.98),

    # Лікарня (симетричні палісадники перед входом + клумби з боків і ззаду)
    ("Bush_HospitalNW", "BushHydrangea", 3150.0, -2580.0, 20.0, 1.00),
    ("Bed_HospitalNW", "FlowerbedStone", 3220.0, -2540.0, 0.0, 0.95),
    ("Holly_HospitalW", "FlowersHollyhock", 2960.0, -2850.0, 90.0, 0.98),
    ("Tire_HospitalW", "FlowerbedTire", 2960.0, -3220.0, -20.0, 0.95),
    ("Bed_HospitalNE", "FlowerbedStone", 3880.0, -2540.0, 0.0, 0.95),
    ("Bush_HospitalNE", "BushHydrangea", 3950.0, -2580.0, -20.0, 1.00),
    ("Holly_HospitalE", "FlowersHollyhock", 4120.0, -2850.0, 90.0, 0.98),
    ("Tire_HospitalE", "FlowerbedTire", 4140.0, -3200.0, 45.0, 1.00),
    ("Bush_HospitalS1", "BushKalyna", 3350.0, -3540.0, 0.0, 1.05),
    ("Bush_HospitalS2", "BushLilac", 3750.0, -3540.0, 35.0, 1.05),

    # Ринок зовні та зупинка
    ("Bush_MarketW1", "BushKalyna", -3280.0, 1950.0, 15.0, 1.05),
    ("Bed_MarketW2", "FlowerbedWood", -3260.0, 2320.0, 90.0, 1.00),
    ("Holly_MarketW3", "FlowersHollyhock", -3260.0, 2650.0, 90.0, 0.98),
    ("Bush_MarketN1", "BushLilac", -2250.0, 3260.0, 0.0, 1.05),
    ("Bed_MarketN2", "FlowerbedStone", -1900.0, 3250.0, 0.0, 1.00),
    ("Bush_MarketN3", "BushHydrangea", -1550.0, 3260.0, -30.0, 1.05),
    ("Bed_MarketE1", "FlowerbedWood", -480.0, 1850.0, 90.0, 1.00),
    ("Holly_MarketE2", "FlowersHollyhock", -500.0, 2220.0, 90.0, 0.98),
    ("Bush_MarketE3", "BushHydrangea", -480.0, 2650.0, -60.0, 1.02),
    ("Bush_BusStopBackW", "BushLilac", -4020.0, -2160.0, 35.0, 0.98),
    ("Bush_BusStopBackS", "BushKalyna", -3680.0, -2220.0, -25.0, 0.98),
    ("Tire_BusStopSide", "FlowerbedTire", -4050.0, -1550.0, -25.0, 0.95),

    # Двори ззовні, прогалини та південний провулок втечі
    ("Bed_YardWestOutside", "FlowerbedWood", -2780.0, -2700.0, 90.0, 0.98),
    ("Bush_YardWestOutside", "BushHydrangea", -2780.0, -2450.0, -40.0, 1.00),
    ("Holly_YardWestOutside", "FlowersHollyhock", -2790.0, -2950.0, 90.0, 0.95),
    ("Flowers_YardGapW", "FlowersHollyhock", -1150.0, -2150.0, 0.0, 0.95),
    ("Bush_YardGapW1", "BushKalyna", -1180.0, -1620.0, 20.0, 0.95),
    ("Bed_YardGapW2", "FlowerbedStone", -1150.0, -3150.0, 0.0, 0.95),
    ("Bush_YardGapE", "BushLilac", 750.0, -3220.0, 45.0, 0.98),
    ("Bush_YardEastOutside1", "BushLilac", 2420.0, -2550.0, 50.0, 1.02),
    ("Tire_YardEastOutside2", "FlowerbedTire", 2440.0, -2920.0, -15.0, 0.98),
    ("Flowers_SouthAlley1", "FlowersHollyhock", -2400.0, -4140.0, 180.0, 1.00),
    ("Bush_SouthAlley2", "BushKalyna", -550.0, -4140.0, 180.0, 1.02),
    ("Bed_SouthAlley3", "FlowerbedStone", 1050.0, -4140.0, 0.0, 1.00),
    ("Bush_SouthAlley4", "BushLilac", 2500.0, -4140.0, -35.0, 1.02),
    ("Holly_SouthAlley5", "FlowersHollyhock", 3550.0, -4120.0, 180.0, 0.98),
)

# Зв'язні палісадники з WattleBorder (довжина секції 200 см уздовж локального X;
# суміжні секції в рядку зсунуті на 200 см, кут на 90° зі зсувом (±100, ±100) для з'єднання кілків)
WATTLE_ENCLOSURES = (
    # 1. Палісадник біля Магазину розхідників (Г-подібний кут, 4 секції)
    ("Wattle_ShopCons_W1", "WattleBorder", -2920.0, -460.0, 90.0, 1.00),
    ("Wattle_ShopCons_W2", "WattleBorder", -2920.0, -260.0, 90.0, 1.00),
    ("Wattle_ShopCons_W3", "WattleBorder", -2920.0, -60.0, 90.0, 1.00),
    ("Wattle_ShopCons_N", "WattleBorder", -2820.0, 40.0, 0.0, 1.00),

    # 2. Палісадник позаду й східніше Магазину обладнання (Г-подібний кут, 4 секції)
    ("Wattle_ShopEquip_N1", "WattleBorder", -1300.0, 190.0, 0.0, 1.00),
    ("Wattle_ShopEquip_N2", "WattleBorder", -1100.0, 190.0, 0.0, 1.00),
    ("Wattle_ShopEquip_N3", "WattleBorder", -900.0, 190.0, 0.0, 1.00),
    ("Wattle_ShopEquip_E", "WattleBorder", -800.0, 90.0, 90.0, 1.00),

    # 3. Огородження палісадника біля Сільського клубу (Г-подібний кут, 4 секції)
    ("Wattle_Club_W1", "WattleBorder", 2430.0, -260.0, 90.0, 1.00),
    ("Wattle_Club_W2", "WattleBorder", 2430.0, -60.0, 90.0, 1.00),
    ("Wattle_Club_W3", "WattleBorder", 2430.0, 140.0, 90.0, 1.00),
    ("Wattle_Club_N", "WattleBorder", 2530.0, 240.0, 0.0, 1.00),

    # 4. Два симетричні палісадники перед Лікарнею (по 3 секції кожен)
    ("Wattle_Hosp_WN", "WattleBorder", 3150.0, -2460.0, 0.0, 1.00),
    ("Wattle_Hosp_WW1", "WattleBorder", 3050.0, -2560.0, 90.0, 1.00),
    ("Wattle_Hosp_WW2", "WattleBorder", 3050.0, -2760.0, 90.0, 1.00),
    ("Wattle_Hosp_EN", "WattleBorder", 3950.0, -2460.0, 0.0, 1.00),
    ("Wattle_Hosp_EE1", "WattleBorder", 4050.0, -2560.0, 90.0, 1.00),
    ("Wattle_Hosp_EE2", "WattleBorder", 4050.0, -2760.0, 90.0, 1.00),

    # 5. Палісадник між криницею й сараєм (кут із 3 секцій)
    ("Wattle_Barn_W1", "WattleBorder", 1980.0, 1260.0, 90.0, 1.00),
    ("Wattle_Barn_W2", "WattleBorder", 1980.0, 1460.0, 90.0, 1.00),
    ("Wattle_Barn_N", "WattleBorder", 1880.0, 1560.0, 0.0, 1.00),

    # 6. Квітник уздовж західного боку Двору №1 (3 секції в ряд)
    ("Wattle_YardWest_1", "WattleBorder", -2880.0, -2900.0, 90.0, 1.00),
    ("Wattle_YardWest_2", "WattleBorder", -2880.0, -2700.0, 90.0, 1.00),
    ("Wattle_YardWest_3", "WattleBorder", -2880.0, -2500.0, 90.0, 1.00),
)

# Заміна прямокутного паркану за клубом і сараєм на плетений тин у стилі ринку (MarketFence, довжина 300 см)
RESIDENTIAL_WATTLE_FENCE = (
    [("ResFence_N_%d" % (i + 1), "MarketFence", 1143.75 + 287.5 * i, 2100.0, -90.0) for i in range(8)]
    + [("ResFence_E_%d" % (i + 1), "MarketFence", 3300.0, 365.0 + 266.0 * i, 180.0) for i in range(7)]
)

HIDE_PREFIXES = (
    "Yard_West_",
    "Yard_Center_",
    "Yard_East_",
    "District_Yard_West_",
    "District_Yard_Center_",
    "District_Yard_East_",
    "District_Residential_Fence",
    "District_ResFencePost",
    "District_Tree_Cherry_",
    "District_Tree_Poplar_",
    "District_Sunflowers_",
    "Water_Well_",
    "District_Well_",
)

# Прямокутники, у які не можна ставити додаткові дерева/кущі/клумби/огорожі
ROAD_RECTS = (
    (-4845.0, -1445.0, 4845.0, -755.0),     # Central
    (-2095.0, -845.0, -1605.0, 1345.0),     # MarketAve
    (-395.0, -845.0, 195.0, -155.0),        # ResidentialLane
    (-4045.0, -3995.0, 3245.0, -3405.0),    # EscapeAlley
)

BUILDING_RECTS = (
    (670.0, -280.0, 1330.0, 280.0),         # Shack
    (2180.0, 1280.0, 3020.0, 1920.0),       # Barn
    (1910.0, 620.0, 2340.0, 880.0),         # Cellar hut
    (2260.0, 460.0, 2940.0, 1040.0),        # Cellar mound
    (-2670.0, -400.0, -2130.0, 95.0),       # ShopConsumables
    (-1520.0, -400.0, -880.0, 95.0),        # ShopEquipment
    (2630.0, -520.0, 3770.0, 220.0),        # Club
    (3080.0, -3420.0, 4020.0, -2680.0),     # Hospital
    (-3870.0, -2080.0, -3430.0, -1820.0),   # BusStop
    (-2670.0, -3270.0, -1530.0, -2130.0),   # Yard_West
    (-770.0, -3270.0, 370.0, -2130.0),      # Yard_Center
    (1130.0, -3270.0, 2270.0, -2130.0),     # Yard_East
    (-3120.0, 1280.0, -680.0, 3120.0),      # Market interior
)

DOORWAY_KEEP_CLEAR = (
    (-2350.0, -2150.0), (-1850.0, -3250.0),   # Yard_West N/S
    (-450.0, -2150.0), (50.0, -3250.0),       # Yard_Center N/S
    (1450.0, -2150.0), (1950.0, -3250.0),     # Yard_East N/S
    (700.0, 0.0),                              # Shack doorway
    (1935.0, 750.0),                           # Cellar entrance
    (2600.0, 1300.0),                          # Barn doorway
    (3550.0, -2450.0),                         # Hospital marker
    (3200.0, -540.0),                          # Club entrance
    (-1850.0, 1300.0),                         # Market South gate
)

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def load_mesh(model):
    path = "/Game/Models/%s/SM_%s" % (model, model)
    mesh = unreal.load_asset(path)
    if not mesh:
        raise RuntimeError("missing %s (run scripts/import_models.py first)" % path)
    return mesh


def disable_collision(actor, comp):
    comp.set_collision_profile_name("NoCollision")
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    comp.set_editor_property("can_ever_affect_navigation", False)
    actor.set_actor_enable_collision(False)


def spawn_prop(label, model, x, y, yaw, scale=1.0, folder="VillageLife"):
    mesh = load_mesh(model)
    actor = actors.spawn_actor_from_class(
        unreal.StaticMeshActor,
        unreal.Vector(x, y, 0.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw),
    )
    if not actor:
        raise RuntimeError("cannot spawn " + label)
    actor.set_actor_label(PREFIX + label)
    actor.set_folder_path(folder)
    if abs(scale - 1.0) > 1e-4:
        actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    comp = actor.static_mesh_component
    comp.set_static_mesh(mesh)
    disable_collision(actor, comp)
    return actor


def spawn_hidden_collider(label, x, y, z, sx_cm, sy_cm, sz_cm, yaw=0.0, folder="VillageLife/Collision"):
    actor = actors.spawn_actor_from_class(
        unreal.StaticMeshActor,
        unreal.Vector(x, y, z),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw),
    )
    if not actor:
        raise RuntimeError("cannot spawn collider " + label)
    actor.set_actor_label(PREFIX + label)
    actor.set_folder_path(folder)
    actor.set_actor_scale3d(unreal.Vector(sx_cm / 100.0, sy_cm / 100.0, sz_cm / 100.0))
    comp = actor.static_mesh_component
    comp.set_static_mesh(unreal.load_asset(CUBE))
    comp.set_visibility(False)
    comp.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
    return actor


def spawn_pickup(label, item_id, count, x, y, z, yaw, folder="VillageLife/Pickups"):
    pickup_cls = unreal.load_class(None, PICKUP_CLASS)
    if not pickup_cls:
        raise RuntimeError("cannot load " + PICKUP_CLASS)
    actor = actors.spawn_actor_from_class(
        pickup_cls,
        unreal.Vector(x, y, z),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw),
    )
    if not actor:
        raise RuntimeError("cannot spawn pickup " + label)
    actor.set_actor_label(PREFIX + label)
    actor.set_folder_path(folder)
    actor.set_editor_property("item_id", item_id)
    actor.set_editor_property("count", count)
    return actor


def collect_clearance_points():
    clients, wells, patrols = [], [], []
    for actor in actors.get_all_level_actors():
        lbl = actor.get_actor_label()
        loc = actor.get_actor_location()
        if lbl.startswith("Client_"):
            clients.append((lbl, loc.x, loc.y))
        elif lbl.startswith("Water_Well_") and lbl.endswith("_Ring"):
            wells.append((lbl, loc.x, loc.y))
        elif lbl.startswith("Patrol_"):
            patrols.append((lbl, loc.x, loc.y))
    return clients, wells, patrols


def assert_clear(label, x, y, clients, wells, patrols):
    for x0, y0, x1, y1 in ROAD_RECTS:
        if x0 <= x <= x1 and y0 <= y <= y1:
            raise RuntimeError("clearance fail (road): %s at (%.0f, %.0f)" % (label, x, y))
    for x0, y0, x1, y1 in BUILDING_RECTS:
        if x0 <= x <= x1 and y0 <= y <= y1:
            raise RuntimeError("clearance fail (building): %s at (%.0f, %.0f)" % (label, x, y))
    for lbl, cx, cy in clients:
        if math.hypot(x - cx, y - cy) < 170.0:
            raise RuntimeError("clearance fail (client %s): %s at (%.0f, %.0f)" % (lbl, label, x, y))
    for lbl, wx, wy in wells:
        if math.hypot(x - wx, y - wy) < 190.0:
            raise RuntimeError("clearance fail (well %s): %s at (%.0f, %.0f)" % (lbl, label, x, y))
    for lbl, px, py in patrols:
        if math.hypot(x - px, y - py) < 160.0:
            raise RuntimeError("clearance fail (patrol %s): %s at (%.0f, %.0f)" % (lbl, label, x, y))
    for dx, dy in DOORWAY_KEEP_CLEAR:
        if math.hypot(x - dx, y - dy) < 200.0:
            raise RuntimeError("clearance fail (doorway %.0f,%.0f): %s at (%.0f, %.0f)" % (dx, dy, label, x, y))


def main():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level.load_level(MAP):
        raise RuntimeError("cannot load " + MAP)

    removed = 0
    for actor in list(actors.get_all_level_actors()):
        lbl = actor.get_actor_label()
        if lbl.startswith(PREFIX) or lbl.startswith("Pickup_"):
            actors.destroy_actor(actor)
            removed += 1

    hidden = 0
    water_wells = {}
    water_well_yaws = {}
    shack_light_updated = False
    for actor in actors.get_all_level_actors():
        lbl = actor.get_actor_label()
        if isinstance(actor, unreal.PointLight) and lbl == "District_Light_ShackInterior":
            comp = actor.light_component
            comp.set_editor_property("use_inverse_squared_falloff", False)
            comp.set_editor_property("light_falloff_exponent", 1.45)
            comp.set_intensity_units(unreal.LightUnits.UNITLESS)
            comp.set_intensity(2.5)
            comp.set_attenuation_radius(580.0)
            comp.set_light_color(unreal.LinearColor(1.0, 0.82, 0.56, 1.0))
            comp.set_cast_shadows(False)
            shack_light_updated = True
            continue
        if not isinstance(actor, unreal.StaticMeshActor):
            continue
        if lbl.startswith("Water_Well_") and lbl.endswith("_Ring"):
            wname = lbl[len("Water_Well_"):-len("_Ring")]
            loc = actor.get_actor_location()
            water_wells[wname] = (loc.x, loc.y)
        elif lbl.startswith("Water_Well_") and lbl.endswith("_Roof"):
            wname = lbl[len("Water_Well_"):-len("_Roof")]
            water_well_yaws[wname] = actor.get_actor_rotation().yaw
        if lbl.startswith(HIDE_PREFIXES):
            drop_well_col = (lbl.startswith("Water_Well_") and not lbl.endswith("_Ring")) or (
                lbl.startswith("District_Well_") and lbl != "District_Well_Curb"
            )
            for comp in actor.get_components_by_class(unreal.PrimitiveComponent):
                comp.set_visibility(False)
                if drop_well_col:
                    disable_collision(actor, comp)
            hidden += 1

    clients, wells, patrols = collect_clearance_points()

    for label, model, x, y, yaw in YARDS:
        spawn_prop(label, model, x, y, yaw, 1.0, "VillageLife/Yards")

    assert_clear("Shack_Outhouse", 310.0, 1000.0, clients, wells, patrols)
    spawn_prop("Shack_Outhouse", "ShackOuthouse", 310.0, 1000.0, 200.0, 1.0, "VillageLife/Shack")

    for label, x, y, z, sx, sy, sz, yaw in HIDDEN_COLLIDERS:
        spawn_hidden_collider(label, x, y, z, sx, sy, sz, yaw)

    for label, model, x, y, yaw, sc in EXISTING_TREES:
        spawn_prop(label, model, x, y, yaw, sc, "VillageLife/Trees")

    for label, model, x, y, yaw, sc in EXISTING_FLOWERS:
        spawn_prop(label, model, x, y, yaw, sc, "VillageLife/Flowers")

    for label, model, x, y, yaw, sc in EXTRA_TREES:
        assert_clear(label, x, y, clients, wells, patrols)
        spawn_prop(label, model, x, y, yaw, sc, "VillageLife/Trees")

    for label, model, x, y, yaw, sc in EXTRA_PROPS:
        assert_clear(label, x, y, clients, wells, patrols)
        spawn_prop(label, model, x, y, yaw, sc, "VillageLife/Nature")

    for label, model, x, y, yaw, sc in WATTLE_ENCLOSURES:
        assert_clear(label, x, y, clients, wells, patrols)
        spawn_prop(label, model, x, y, yaw, sc, "VillageLife/Fences")

    for label, model, x, y, yaw in RESIDENTIAL_WATTLE_FENCE:
        spawn_prop(label, model, x, y, yaw, 1.0, "VillageLife/Fences")

    placed_wells = 0
    for wname in sorted(water_wells):
        wx, wy = water_wells[wname]
        wyaw = water_well_yaws.get(wname, 0.0)
        spawn_prop("Well_" + wname, "WellLog", wx, wy, wyaw, 1.0, "VillageLife/Wells")
        placed_wells += 1
    spawn_prop("Well_Residential", "WellLog", 1500.0, 950.0, 180.0, 1.0, "VillageLife/Wells")
    placed_wells += 1

    for label, item_id, count, x, y, z, yaw in SCATTERED_PICKUPS:
        spawn_pickup(label, item_id, count, x, y, z, yaw)

    for actor in list(actors.get_all_level_actors()):
        if isinstance(actor, unreal.RecastNavMesh):
            actors.destroy_actor(actor)

    if not level.save_current_level():
        raise RuntimeError("save_current_level failed (git lfs lock Content/Maps/L_Prototype.umap?)")

    total = (
        len(YARDS) + 1 + len(HIDDEN_COLLIDERS) + len(EXISTING_TREES)
        + len(EXISTING_FLOWERS) + len(EXTRA_TREES) + len(EXTRA_PROPS)
        + len(WATTLE_ENCLOSURES) + len(RESIDENTIAL_WATTLE_FENCE) + placed_wells
        + len(SCATTERED_PICKUPS)
    )
    unreal.log(
        "place_village_life: removed=%d, hidden_greybox=%d, placed=%d, shack_light_updated=%s"
        % (removed, hidden, total, shack_light_updated)
    )


if __name__ == "__main__":
    main()
