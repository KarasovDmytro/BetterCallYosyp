"""Builds Stage-1 MVP district layout in /Game/Maps/L_Prototype (idempotent).

Run headless (editor must be closed):
  UnrealEditor-Cmd.exe BetterCallYosyp.uproject -run=pythonscript -script=scripts/build_district_map.py -unattended -nosplash -nullrhi -stdout -FullStdOutLogOutput

Preserves core system actors and save-keyed equipment names:
  PlayerStart, Sun, Moon, DayNightCycle, SkyLight, SkyAtmosphere, HeightFog,
  Shack_*, Shack_Fermenter, Shack_Still, Shack_Bed, Pickup_*.
"""
import unreal

MAP_PATH = "/Game/Maps/L_Prototype"
MAT_DIR = "/Game/Materials"
MAT_MASTER = "/Game/Materials/M_LowPolyMaster"
MI_GRASS = "/Game/Materials/MI_Grass"
MI_ASPHALT = "/Game/Materials/MI_Asphalt"
MI_CONCRETE = "/Game/Materials/MI_Concrete"
MI_PLASTER_WARM = "/Game/Materials/MI_PlasterWarm"
MI_WOOD = "/Game/Materials/MI_Wood"
MI_WOOD_FLOOR = "/Game/Materials/MI_WoodFloor"
MI_BRICK = "/Game/Materials/MI_Brick"
MI_ROOF = "/Game/Materials/MI_Roof"
MI_METAL_DARK = "/Game/Materials/MI_MetalDark"
MI_ACCENT_RED = "/Game/Materials/MI_AccentRed"
MI_ACCENT_BLUE = "/Game/Materials/MI_AccentBlue"
MI_ACCENT_AMBER = "/Game/Materials/MI_AccentAmber"
MI_LAMP_GLOW = "/Game/Materials/MI_LampGlow"
MI_SKIN = "/Game/Materials/MI_Skin"
MI_FABRIC_CREAM = "/Game/Materials/MI_FabricCream"
MI_GLASS_BOTTLE = "/Game/Materials/MI_GlassBottle"

GRID = "/Engine/EngineMaterials/WorldGridMaterial"
BASIC_MAT = "/Engine/BasicShapes/BasicShapeMaterial"
CUBE = "/Engine/BasicShapes/Cube"
CYLINDER = "/Engine/BasicShapes/Cylinder"

SHOP_ITEM_CLASS = "/Script/BetterCallYosyp.YosypShopItem"
CLIENT_CLASS = "/Script/BetterCallYosyp.YosypClient"
POLICE_CLASS = "/Script/BetterCallYosyp.YosypPolice"
YARD_CLASS = "/Script/BetterCallYosyp.YosypYard"
PROPERTY_CLASS = "/Script/BetterCallYosyp.YosypProperty"

MANAGED_PREFIXES = (
    "District_",
    "Patrol_West_",
    "Patrol_East_",
    "Police_West",
    "Police_East",
    "Yard_West",
    "Yard_Center",
    "Yard_East",
    "Landmark_Hospital",
    "Property_",
    "Shop_Equipment_",
)

assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)


def fail(msg):
    unreal.log_error("build_district_map: " + msg)
    raise RuntimeError(msg)


def load_cls(path):
    cls = unreal.load_class(None, path)
    if not cls:
        fail("C++ class %s not found; build the project first" % path)
    return cls


def all_by_label():
    return {a.get_actor_label(): a for a in actors.get_all_level_actors()}


def spawn(cls, loc, yaw=0.0, pitch=0.0, roll=0.0, label=None, folder=None):
    actor = actors.spawn_actor_from_class(
        cls,
        unreal.Vector(*loc),
        unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw),
    )
    if not actor:
        fail("cannot spawn %s (%s)" % (cls, label))
    if label:
        actor.set_actor_label(label)
    if folder:
        actor.set_folder_path(folder)
    return actor


def block(label, loc, size_cm, mat=GRID, folder="Greybox/District", collision=True, yaw=0.0, pitch=0.0, roll=0.0):
    actor = spawn(unreal.StaticMeshActor, loc, yaw=yaw, pitch=pitch, roll=roll, label=label, folder=folder)
    comp = actor.static_mesh_component
    comp.set_static_mesh(unreal.load_asset(CUBE))
    comp.set_material(0, unreal.load_asset(mat))
    if not collision:
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    actor.set_actor_scale3d(
        unreal.Vector(size_cm[0] / 100.0, size_cm[1] / 100.0, size_cm[2] / 100.0)
    )
    return actor


def cylinder(label, loc, radius_cm, height_cm, mat=GRID, folder="Greybox/District", collision=True, yaw=0.0, pitch=0.0, roll=0.0):
    actor = spawn(unreal.StaticMeshActor, loc, yaw=yaw, pitch=pitch, roll=roll, label=label, folder=folder)
    comp = actor.static_mesh_component
    comp.set_static_mesh(unreal.load_asset(CYLINDER))
    comp.set_material(0, unreal.load_asset(mat))
    if not collision:
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    actor.set_actor_scale3d(
        unreal.Vector(radius_cm / 50.0, radius_cm / 50.0, height_cm / 100.0)
    )
    return actor


def point_light(label, loc, intensity, radius_cm, color_rgb, folder="Lighting/District"):
    light = spawn(unreal.PointLight, loc, label=label, folder=folder)
    comp = light.light_component
    comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    comp.set_editor_property("use_inverse_squared_falloff", False)
    comp.set_editor_property("light_falloff_exponent", 2.0)
    comp.set_intensity_units(unreal.LightUnits.UNITLESS)
    comp.set_intensity(intensity)
    comp.set_attenuation_radius(radius_cm)
    comp.set_light_color(unreal.LinearColor(color_rgb[0], color_rgb[1], color_rgb[2], 1.0))
    comp.set_cast_shadows(False)
    return light


def set_block_material(actor, mat_path):
    mat_asset = unreal.load_asset(mat_path)
    if not mat_asset:
        fail("material %s not found" % mat_path)
    actor.static_mesh_component.set_material(0, mat_asset)


def ensure_materials():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    mel = unreal.MaterialEditingLibrary

    if assets.does_asset_exist(MAT_MASTER):
        master_mat = unreal.load_asset(MAT_MASTER)
        if not master_mat:
            fail("cannot load " + MAT_MASTER)
    else:
        master_mat = asset_tools.create_asset(
            "M_LowPolyMaster", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew()
        )
        if not master_mat:
            fail("cannot create " + MAT_MASTER)

        mel.delete_all_material_expressions(master_mat)

        base_expr = mel.create_material_expression(
            master_mat, unreal.MaterialExpressionVectorParameter, -320, -180
        )
        base_expr.set_editor_property("parameter_name", "BaseColor")
        base_expr.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
        mel.connect_material_property(base_expr, "", unreal.MaterialProperty.MP_BASE_COLOR)

        rough_expr = mel.create_material_expression(
            master_mat, unreal.MaterialExpressionScalarParameter, -320, 0
        )
        rough_expr.set_editor_property("parameter_name", "Roughness")
        rough_expr.set_editor_property("default_value", 0.85)
        mel.connect_material_property(rough_expr, "", unreal.MaterialProperty.MP_ROUGHNESS)

        metal_expr = mel.create_material_expression(
            master_mat, unreal.MaterialExpressionScalarParameter, -320, 120
        )
        metal_expr.set_editor_property("parameter_name", "Metallic")
        metal_expr.set_editor_property("default_value", 0.0)
        mel.connect_material_property(metal_expr, "", unreal.MaterialProperty.MP_METALLIC)

        emissive_expr = mel.create_material_expression(
            master_mat, unreal.MaterialExpressionVectorParameter, -320, 260
        )
        emissive_expr.set_editor_property("parameter_name", "EmissiveColor")
        emissive_expr.set_editor_property("default_value", unreal.LinearColor(0.0, 0.0, 0.0, 1.0))
        mel.connect_material_property(emissive_expr, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

        mel.recompile_material(master_mat)
        assets.save_asset(MAT_MASTER, only_if_is_dirty=False)

    instances = (
        ("MI_Grass", (0.18, 0.30, 0.14), 0.95, 0.0, (0.0, 0.0, 0.0)),
        ("MI_Asphalt", (0.13, 0.14, 0.16), 0.88, 0.0, (0.0, 0.0, 0.0)),
        ("MI_Concrete", (0.52, 0.52, 0.50), 0.90, 0.0, (0.0, 0.0, 0.0)),
        ("MI_PlasterWarm", (0.76, 0.71, 0.60), 0.88, 0.0, (0.0, 0.0, 0.0)),
        ("MI_Wood", (0.36, 0.22, 0.12), 0.85, 0.0, (0.0, 0.0, 0.0)),
        ("MI_WoodFloor", (0.48, 0.33, 0.20), 0.80, 0.0, (0.0, 0.0, 0.0)),
        ("MI_Brick", (0.50, 0.21, 0.16), 0.88, 0.0, (0.0, 0.0, 0.0)),
        ("MI_Roof", (0.26, 0.27, 0.30), 0.82, 0.0, (0.0, 0.0, 0.0)),
        ("MI_MetalDark", (0.16, 0.18, 0.20), 0.45, 0.7, (0.0, 0.0, 0.0)),
        ("MI_AccentRed", (0.75, 0.12, 0.12), 0.55, 0.0, (0.0, 0.0, 0.0)),
        ("MI_AccentBlue", (0.16, 0.42, 0.62), 0.60, 0.0, (0.0, 0.0, 0.0)),
        ("MI_AccentAmber", (0.82, 0.56, 0.14), 0.50, 0.0, (0.0, 0.0, 0.0)),
        ("MI_LampGlow", (1.0, 0.88, 0.62), 0.20, 0.0, (1.4, 1.0, 0.45)),
        ("MI_Skin", (0.86, 0.70, 0.56), 0.85, 0.0, (0.0, 0.0, 0.0)),
        ("MI_FabricCream", (0.90, 0.86, 0.76), 0.92, 0.0, (0.0, 0.0, 0.0)),
        ("MI_GlassBottle", (0.34, 0.68, 0.48), 0.18, 0.05, (0.0, 0.0, 0.0)),
    )
    for name, base_rgb, roughness, metallic, emissive_rgb in instances:
        path = MAT_DIR + "/" + name
        if assets.does_asset_exist(path):
            continue
        mi = asset_tools.create_asset(
            name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()
        )
        if not mi:
            fail("cannot create " + path)
        mel.set_material_instance_parent(mi, master_mat)
        mel.set_material_instance_vector_parameter_value(
            mi, "BaseColor", unreal.LinearColor(base_rgb[0], base_rgb[1], base_rgb[2], 1.0)
        )
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", roughness)
        mel.set_material_instance_scalar_parameter_value(mi, "Metallic", metallic)
        mel.set_material_instance_vector_parameter_value(
            mi, "EmissiveColor", unreal.LinearColor(emissive_rgb[0], emissive_rgb[1], emissive_rgb[2], 1.0)
        )
        mel.update_material_instance(mi)
        assets.save_asset(path, only_if_is_dirty=False)

    return 1 + len(instances)


def move_or_spawn_block(existing, label, loc, size_cm, mat=GRID, folder="Greybox"):
    actor = existing.get(label)
    if actor:
        actor.set_actor_location(unreal.Vector(*loc), False, False)
        actor.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), False)
        actor.set_actor_scale3d(
            unreal.Vector(size_cm[0] / 100.0, size_cm[1] / 100.0, size_cm[2] / 100.0)
        )
        set_block_material(actor, mat)
        actor.set_folder_path(folder)
        return actor
    return block(label, loc, size_cm, mat=mat, folder=folder)


def move_or_spawn_client(existing, label, client_id, loc, yaw):
    actor = existing.get(label)
    if not actor:
        actor = spawn(load_cls(CLIENT_CLASS), loc, yaw=yaw, label=label, folder="Clients")
    else:
        actor.set_actor_location(unreal.Vector(*loc), False, False)
        actor.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), False)
        actor.set_folder_path("Clients")
    actor.set_editor_property("client_id", client_id)
    return actor


def clean_managed_actors():
    removed = 0
    for actor in list(actors.get_all_level_actors()):
        label = actor.get_actor_label()
        if isinstance(actor, unreal.RecastNavMesh) or any(label.startswith(prefix) for prefix in MANAGED_PREFIXES):
            actors.destroy_actor(actor)
            removed += 1
    unreal.log("build_district_map: cleaned %d previously managed actors" % removed)


def build_ground_and_roads(existing):
    # Split ground around underground Basement stairwell opening X in [1940, 2300], Y in [670, 830].
    move_or_spawn_block(existing, "Ground", (-1530.0, 0.0, -10.0), (6940.0, 9000.0, 20.0), mat=MI_GRASS, folder="Greybox")
    block("District_Ground_East", (3650.0, 0.0, -10.0), (2700.0, 9000.0, 20.0), mat=MI_GRASS, folder="Greybox")
    block("District_Ground_CellarSouth", (2120.0, -1915.0, -10.0), (360.0, 5170.0, 20.0), mat=MI_GRASS, folder="Greybox")
    block("District_Ground_CellarNorth", (2120.0, 2665.0, -10.0), (360.0, 3670.0, 20.0), mat=MI_GRASS, folder="Greybox")

    # Outer perimeter walls (260 cm tall, 40 cm thick).
    block("District_Border_North", (0.0, 4480.0, 130.0), (10000.0, 40.0, 260.0), mat=MI_CONCRETE, folder="Greybox/Borders")
    block("District_Border_South", (0.0, -4480.0, 130.0), (10000.0, 40.0, 260.0), mat=MI_CONCRETE, folder="Greybox/Borders")
    block("District_Border_East", (4980.0, 0.0, 130.0), (40.0, 8920.0, 260.0), mat=MI_CONCRETE, folder="Greybox/Borders")
    block("District_Border_West", (-4980.0, 0.0, 130.0), (40.0, 8920.0, 260.0), mat=MI_CONCRETE, folder="Greybox/Borders")

    # Flat visual road slabs (NoCollision, Z = 1 cm).
    road_specs = (
        ("District_Road_Central", (0.0, -1100.0, 1.0), (9600.0, 600.0, 2.0)),
        ("District_Road_MarketAve", (-1850.0, 250.0, 1.0), (400.0, 2100.0, 2.0)),
        ("District_Road_ResidentialLane", (-100.0, -500.0, 1.0), (500.0, 600.0, 2.0)),
        ("District_Road_EscapeAlley", (-400.0, -3700.0, 1.0), (7200.0, 500.0, 2.0)),
    )
    for label, loc, size_cm in road_specs:
        block(label, loc, size_cm, mat=MI_ASPHALT, folder="Greybox/Roads", collision=False)


def build_residential_reserves(existing):
    # Shack interior floor & architectural shell material tint (preserve Shack_Fermenter/Still/Bed untouched).
    block("District_Shack_Floor", (1000.0, 0.0, 0.5), (575.0, 475.0, 1.0), mat=MI_WOOD_FLOOR, folder="Greybox/Residential/Shack", collision=False)
    for label, actor in existing.items():
        if isinstance(actor, unreal.StaticMeshActor):
            if label.startswith("Shack_Wall"):
                set_block_material(actor, MI_PLASTER_WARM)
            elif label == "Shack_Roof":
                set_block_material(actor, MI_ROOF)

    # Shed (Сарай, F-07) centered at (2600, +1600), 800 x 600 x 340 cm, south doorway 180 cm.
    shed_folder = "Greybox/Residential/Shed"
    block("District_Shed_WallNorth", (2600.0, 1900.0, 170.0), (800.0, 20.0, 340.0), mat=MI_WOOD, folder=shed_folder)
    block("District_Shed_WallWest", (2200.0, 1600.0, 170.0), (20.0, 600.0, 340.0), mat=MI_WOOD, folder=shed_folder)
    block("District_Shed_WallEast", (3000.0, 1600.0, 170.0), (20.0, 600.0, 340.0), mat=MI_WOOD, folder=shed_folder)
    block("District_Shed_WallSouthLeft", (2355.0, 1300.0, 170.0), (310.0, 20.0, 340.0), mat=MI_WOOD, folder=shed_folder)
    block("District_Shed_WallSouthRight", (2845.0, 1300.0, 170.0), (310.0, 20.0, 340.0), mat=MI_WOOD, folder=shed_folder)
    block("District_Shed_Roof", (2600.0, 1600.0, 350.0), (820.0, 620.0, 20.0), mat=MI_ROOF, folder=shed_folder)
    block("District_Barn_Floor", (2600.0, 1600.0, 0.5), (775.0, 575.0, 1.0), mat=MI_WOOD_FLOOR, folder=shed_folder, collision=False)

    # Underground Cellar (Підвал / Погріб, F-07) at (2600, +750), floor at Z = -240, stairs down from X = 1940..2300.
    cellar_folder = "Greybox/Residential/Cellar"
    block("District_Basement_Floor", (2600.0, 750.0, -250.0), (640.0, 540.0, 20.0), mat=MI_CONCRETE, folder=cellar_folder)
    block("District_Cellar_WallNorth", (2600.0, 1000.0, -125.0), (600.0, 20.0, 250.0), mat=MI_CONCRETE, folder=cellar_folder)
    block("District_Cellar_WallSouth", (2600.0, 500.0, -125.0), (600.0, 20.0, 250.0), mat=MI_CONCRETE, folder=cellar_folder)
    block("District_Cellar_WallEast", (2900.0, 750.0, -125.0), (20.0, 520.0, 250.0), mat=MI_CONCRETE, folder=cellar_folder)
    block("District_Cellar_WallWestNorth", (2300.0, 915.0, -125.0), (20.0, 170.0, 250.0), mat=MI_CONCRETE, folder=cellar_folder)
    block("District_Cellar_WallWestSouth", (2300.0, 585.0, -125.0), (20.0, 170.0, 250.0), mat=MI_CONCRETE, folder=cellar_folder)
    block("District_Cellar_Ceiling", (2600.0, 750.0, -10.0), (620.0, 520.0, 20.0), mat=MI_CONCRETE, folder=cellar_folder)
    block("District_Cellar_Mound", (2600.0, 750.0, 18.0), (640.0, 540.0, 36.0), mat=MI_GRASS, folder=cellar_folder)
    cylinder("District_Cellar_VentPipe", (2820.0, 920.0, 52.0), 8.0, 70.0, mat=MI_METAL_DARK, folder=cellar_folder)
    cylinder("District_Cellar_VentCap", (2820.0, 920.0, 90.0), 14.0, 8.0, mat=MI_METAL_DARK, folder=cellar_folder)

    # Stairwell descending from ground (X=1940, Z=0) to cellar doorway (X=2300, Z=-240).
    for idx in range(12):
        top_z = -20.0 * (idx + 1)
        step_height = top_z - (-260.0)
        step_x = 1940.0 + idx * 26.0 + 13.0
        block(
            "District_Cellar_Step_%02d" % (idx + 1),
            (step_x, 750.0, -260.0 + step_height * 0.5),
            (28.0, 160.0, step_height),
            mat=MI_CONCRETE,
            folder=cellar_folder,
        )
    block("District_Cellar_Landing", (2280.0, 750.0, -250.0), (64.0, 180.0, 20.0), mat=MI_CONCRETE, folder=cellar_folder)

    # Stairwell retaining walls & above-ground cellar entry hut ("погрібник").
    block("District_Cellar_StairWallNorth", (2120.0, 840.0, -25.0), (390.0, 20.0, 470.0), mat=MI_CONCRETE, folder=cellar_folder)
    block("District_Cellar_StairWallSouth", (2120.0, 660.0, -25.0), (390.0, 20.0, 470.0), mat=MI_CONCRETE, folder=cellar_folder)
    block("District_Cellar_HutBack", (2310.0, 750.0, 95.0), (20.0, 180.0, 230.0), mat=MI_BRICK, folder=cellar_folder)
    block("District_Cellar_HutRoof", (2120.0, 750.0, 220.0), (440.0, 220.0, 20.0), mat=MI_ROOF, folder=cellar_folder)
    block("District_Cellar_DoorPostL", (1935.0, 675.0, 105.0), (18.0, 18.0, 210.0), mat=MI_WOOD, folder=cellar_folder)
    block("District_Cellar_DoorPostR", (1935.0, 825.0, 105.0), (18.0, 18.0, 210.0), mat=MI_WOOD, folder=cellar_folder)
    block("District_Cellar_DoorLintel", (1935.0, 750.0, 202.0), (22.0, 170.0, 20.0), mat=MI_WOOD, folder=cellar_folder)

    # Yard perimeter fence around residential outer edges.
    fence_folder = "Greybox/Residential/Fence"
    block("District_Residential_FenceEast", (3300.0, 950.0, 70.0), (20.0, 2300.0, 140.0), mat=MI_WOOD, folder=fence_folder)
    block("District_Residential_FenceNorth", (2150.0, 2100.0, 70.0), (2300.0, 20.0, 140.0), mat=MI_WOOD, folder=fence_folder)


def build_market(existing):
    market_folder = "Greybox/Market"
    block("District_Market_Pad", (-1900.0, 2200.0, 1.0), (2400.0, 1800.0, 2.0), mat=MI_CONCRETE, folder=market_folder, collision=False)

    move_or_spawn_block(existing, "Market_Counter", (-1900.0, 2400.0, 50.0), (340.0, 80.0, 100.0), mat=MI_WOOD, folder=market_folder)
    move_or_spawn_block(existing, "Market_Canopy", (-1900.0, 2460.0, 260.0), (400.0, 220.0, 10.0), mat=MI_ROOF, folder=market_folder)

    posts = ((-2080.0, 2360.0), (-1720.0, 2360.0), (-2080.0, 2550.0), (-1720.0, 2550.0))
    for idx, (px, py) in enumerate(posts, start=1):
        block("District_Market_Post_%d" % idx, (px, py, 130.0), (12.0, 12.0, 260.0), mat=MI_WOOD, folder=market_folder)

    shop_cls = load_cls(SHOP_ITEM_CLASS)
    ingredients = ("Sugar", "Yeast", "Pepper", "Salo", "Horseradish", "Honey", "Potato", "Nuts", "Jam", "Fruit")
    for idx, item_id in enumerate(ingredients):
        label = "Shop_Paraska_" + item_id
        loc = (-2035.0 + idx * 30.0, 2400.0, 110.0)
        item = existing.get(label)
        if not item:
            item = spawn(shop_cls, loc, label=label, folder="Shops/Paraska")
        else:
            item.set_actor_location(unreal.Vector(*loc), False, False)
            item.set_folder_path("Shops/Paraska")
        item.set_editor_property("item_id", item_id)
        item.set_editor_property("shop_name", "Баба Параска")

    # Neighbor market stalls & perimeter fence (south entrance kept open).
    block("District_Market_StallWest_Counter", (-2550.0, 2400.0, 50.0), (280.0, 80.0, 100.0), mat=MI_WOOD, folder=market_folder)
    block("District_Market_StallWest_Canopy", (-2550.0, 2460.0, 260.0), (340.0, 220.0, 10.0), mat=MI_ROOF, folder=market_folder)
    block("District_Market_StallEast_Counter", (-1250.0, 2400.0, 50.0), (280.0, 80.0, 100.0), mat=MI_WOOD, folder=market_folder)
    block("District_Market_StallEast_Canopy", (-1250.0, 2460.0, 260.0), (340.0, 220.0, 10.0), mat=MI_ROOF, folder=market_folder)

    block("District_Market_FenceNorth", (-1900.0, 3100.0, 70.0), (2400.0, 20.0, 140.0), mat=MI_WOOD, folder=market_folder)
    block("District_Market_FenceWest", (-3100.0, 2200.0, 70.0), (20.0, 1800.0, 140.0), mat=MI_WOOD, folder=market_folder)
    block("District_Market_FenceEast", (-700.0, 2200.0, 70.0), (20.0, 1800.0, 140.0), mat=MI_WOOD, folder=market_folder)


def build_central_street_buildings(existing):
    shops_folder = "Greybox/Shops"

    # Consumables shop (bottles).
    block("District_ShopConsumables_Building", (-2400.0, -150.0, 160.0), (500.0, 450.0, 320.0), mat=MI_PLASTER_WARM, folder=shops_folder)
    move_or_spawn_block(existing, "Shop_Consumables_Counter", (-2400.0, -520.0, 50.0), (240.0, 80.0, 100.0), mat=MI_WOOD, folder=shops_folder)
    move_or_spawn_block(existing, "Shop_Consumables_Canopy", (-2400.0, -480.0, 260.0), (300.0, 220.0, 10.0), mat=MI_ACCENT_BLUE, folder=shops_folder)
    block("District_ShopConsumables_PostLeft", (-2530.0, -570.0, 130.0), (12.0, 12.0, 260.0), mat=MI_WOOD, folder=shops_folder)
    block("District_ShopConsumables_PostRight", (-2270.0, -570.0, 130.0), (12.0, 12.0, 260.0), mat=MI_WOOD, folder=shops_folder)

    bottle_label = "Shop_Consumables_EmptyBottle"
    bottle_loc = (-2400.0, -520.0, 110.0)
    bottle = existing.get(bottle_label)
    if not bottle:
        bottle = spawn(load_cls(SHOP_ITEM_CLASS), bottle_loc, label=bottle_label, folder="Shops/Consumables")
    else:
        bottle.set_actor_location(unreal.Vector(*bottle_loc), False, False)
        bottle.set_folder_path("Shops/Consumables")
    bottle.set_editor_property("item_id", "EmptyBottle")
    bottle.set_editor_property("shop_name", "Магазин розхідників")

    # Equipment shop (F-07 upgrades).
    block("District_ShopEquipment_Building", (-1200.0, -150.0, 170.0), (600.0, 450.0, 340.0), mat=MI_BRICK, folder=shops_folder)
    block("District_ShopEquipment_Counter", (-1200.0, -520.0, 50.0), (260.0, 80.0, 100.0), mat=MI_WOOD, folder=shops_folder)
    block("District_ShopEquipment_Canopy", (-1200.0, -480.0, 260.0), (340.0, 220.0, 10.0), mat=MI_ROOF, folder=shops_folder)
    block("District_ShopEquipment_PostLeft", (-1350.0, -570.0, 130.0), (12.0, 12.0, 260.0), mat=MI_WOOD, folder=shops_folder)
    block("District_ShopEquipment_PostRight", (-1050.0, -570.0, 130.0), (12.0, 12.0, 260.0), mat=MI_WOOD, folder=shops_folder)

    equip_cls = load_cls(SHOP_ITEM_CLASS)
    for item_id, x in (
        ("FermenterPlastic", -1290.0),
        ("FermenterSteel", -1230.0),
        ("StillCopper", -1170.0),
        ("StillColumn", -1110.0),
    ):
        item = spawn(equip_cls, (x, -520.0, 110.0), label="Shop_Equipment_" + item_id, folder="Shops/Equipment")
        item.set_editor_property("item_id", item_id)
        item.set_editor_property("shop_name", "Магазин обладнання")

    # Village Club landmark.
    club_folder = "Greybox/Club"
    block("District_Club_Building", (3200.0, -150.0, 210.0), (1100.0, 700.0, 420.0), mat=MI_BRICK, folder=club_folder)
    block("District_Club_PorchCanopy", (3200.0, -580.0, 290.0), (500.0, 200.0, 15.0), mat=MI_ROOF, folder=club_folder)
    block("District_Club_PostLeft", (2970.0, -660.0, 145.0), (16.0, 16.0, 290.0), mat=MI_METAL_DARK, folder=club_folder)
    block("District_Club_PostRight", (3430.0, -660.0, 145.0), (16.0, 16.0, 290.0), mat=MI_METAL_DARK, folder=club_folder)

    # Factory alley gate landmark.
    gate_folder = "Greybox/Landmarks"
    block("District_FactoryGate_Wall", (4450.0, -1700.0, 160.0), (40.0, 600.0, 320.0), mat=MI_METAL_DARK, folder=gate_folder)
    block("District_FactoryGate_Wing", (4350.0, -2000.0, 140.0), (240.0, 30.0, 280.0), mat=MI_METAL_DARK, folder=gate_folder)


def build_south_zone(existing):
    # Bus stop shelter & bench.
    stop_folder = "Greybox/BusStop"
    block("District_BusStop_Back", (-3650.0, -2050.0, 130.0), (400.0, 20.0, 260.0), mat=MI_ROOF, folder=stop_folder)
    block("District_BusStop_SideLeft", (-3840.0, -1950.0, 130.0), (20.0, 200.0, 260.0), mat=MI_ROOF, folder=stop_folder)
    block("District_BusStop_SideRight", (-3460.0, -1950.0, 130.0), (20.0, 200.0, 260.0), mat=MI_ROOF, folder=stop_folder)
    block("District_BusStop_Roof", (-3650.0, -1950.0, 265.0), (420.0, 220.0, 12.0), mat=MI_ROOF, folder=stop_folder)
    move_or_spawn_block(existing, "Bench", (-3250.0, -1900.0, 22.0), (200.0, 50.0, 45.0), mat=MI_WOOD, folder="Greybox/Clients")

    # 3 Walled stealth yards (AYosypYard).
    yard_cls = load_cls(YARD_CLASS)
    yards = (("Yard_West", -2100.0), ("Yard_Center", -200.0), ("Yard_East", 1700.0))
    for yard_label, cx in yards:
        wall_folder = "Greybox/Yards/" + yard_label
        block(yard_label + "_WallWest", (cx - 550.0, -2700.0, 130.0), (25.0, 1100.0, 260.0), mat=MI_CONCRETE, folder=wall_folder)
        block(yard_label + "_WallEast", (cx + 550.0, -2700.0, 130.0), (25.0, 1100.0, 260.0), mat=MI_CONCRETE, folder=wall_folder)

        # North wall with 220 cm doorway at cx - 250.
        block(yard_label + "_WallNorthLeft", (cx - 455.0, -2150.0, 130.0), (190.0, 25.0, 260.0), mat=MI_CONCRETE, folder=wall_folder)
        block(yard_label + "_WallNorthRight", (cx + 205.0, -2150.0, 130.0), (690.0, 25.0, 260.0), mat=MI_CONCRETE, folder=wall_folder)

        # Sight-blocking baffle inside yard.
        block(yard_label + "_Baffle", (cx - 250.0, -2420.0, 130.0), (340.0, 25.0, 260.0), mat=MI_CONCRETE, folder=wall_folder)

        # South wall with 220 cm rear exit at cx + 250.
        block(yard_label + "_WallSouthLeft", (cx - 205.0, -3250.0, 130.0), (690.0, 25.0, 260.0), mat=MI_CONCRETE, folder=wall_folder)
        block(yard_label + "_WallSouthRight", (cx + 455.0, -3250.0, 130.0), (190.0, 25.0, 260.0), mat=MI_CONCRETE, folder=wall_folder)

        yard = spawn(yard_cls, (cx, -2700.0, 150.0), label=yard_label, folder="Police/Yards")
        yard.set_extent(unreal.Vector(480.0, 480.0, 200.0))

    # Hospital landmark + cross + TargetPoint marker.
    hosp_folder = "Greybox/Hospital"
    block("District_Hospital_Building", (3550.0, -3050.0, 190.0), (900.0, 700.0, 380.0), mat=MI_CONCRETE, folder=hosp_folder)
    block("District_Hospital_CrossV", (3550.0, -2685.0, 260.0), (45.0, 30.0, 160.0), mat=MI_ACCENT_RED, folder=hosp_folder)
    block("District_Hospital_CrossH", (3550.0, -2685.0, 260.0), (160.0, 30.0, 45.0), mat=MI_ACCENT_RED, folder=hosp_folder)
    spawn(unreal.TargetPoint, (3550.0, -2450.0, 100.0), label="Landmark_Hospital", folder=hosp_folder)


def build_clients(existing):
    clients_spec = (
        ("Client_Mykhailo", "Mykhailo", (-3250.0, -1750.0, 0.0), 90.0),
        ("Client_Stepan", "Stepan", (-3650.0, -1700.0, 0.0), 90.0),
        ("Client_Nina", "Nina", (-1300.0, 1900.0, 0.0), -90.0),
        ("Client_Halyna", "Halyna", (-1200.0, -680.0, 0.0), -90.0),
        ("Client_Kolyan", "Kolyan", (750.0, -2150.0, 0.0), 90.0),
        ("Client_Valera", "Valera", (4050.0, -1700.0, 0.0), 180.0),
        ("Client_Dimon", "Dimon", (2850.0, -660.0, 0.0), -90.0),
        ("Client_Arkadiy", "Arkadiy", (3950.0, -450.0, 0.0), 180.0),
    )
    placed = []
    for label, client_id, loc, yaw in clients_spec:
        move_or_spawn_client(existing, label, client_id, loc, yaw)
        placed.append(client_id)
    return placed


def build_police_and_navmesh():
    police_cls = load_cls(POLICE_CLASS)
    patrols = (
        (
            "Police_West",
            (-3000.0, -1100.0, 92.0),
            "Police/Patrol_West",
            "Patrol_West_",
            (
                (-3400.0, -1100.0, 10.0),
                (-1850.0, -1100.0, 10.0),
                (-1850.0, 700.0, 10.0),
                (-600.0, 700.0, 10.0),
                (-600.0, -1100.0, 10.0),
            ),
        ),
        (
            "Police_East",
            (800.0, -1100.0, 92.0),
            "Police/Patrol_East",
            "Patrol_East_",
            (
                (200.0, -1100.0, 10.0),
                (1800.0, -1100.0, 10.0),
                (3400.0, -1100.0, 10.0),
                (2700.0, -1800.0, 10.0),
                (800.0, -1800.0, 10.0),
            ),
        ),
    )

    police_summary = []
    for label, spawn_loc, folder, wp_prefix, coords in patrols:
        waypoints = []
        for idx, pt in enumerate(coords, start=1):
            wp = spawn(unreal.TargetPoint, pt, label="%s%02d" % (wp_prefix, idx), folder=folder)
            waypoints.append(wp)
        officer = spawn(police_cls, spawn_loc, label=label, folder="Police")
        officer.set_editor_property("patrol_points", waypoints)
        police_summary.append((label, len(waypoints)))

    nav = spawn(unreal.NavMeshBoundsVolume, (0.0, 0.0, 200.0), label="District_NavMesh", folder="Navigation")
    nav.set_actor_scale3d(unreal.Vector(50.0, 45.0, 6.0))
    brush_comp = nav.get_component_by_class(unreal.BrushComponent)
    origin, extent = nav.get_actor_bounds(False)
    unreal.log(
        "build_district_map: NavMeshBoundsVolume brush=%s brush_obj=%s bounds_origin=(%.0f,%.0f,%.0f) bounds_extent=(%.0f,%.0f,%.0f)"
        % (
            bool(brush_comp),
            bool(nav.brush) if hasattr(nav, "brush") else False,
            origin.x, origin.y, origin.z,
            extent.x, extent.y, extent.z,
        )
    )

    world = editor.get_editor_world()
    unreal.SystemLibrary.execute_console_command(world, "RebuildNavigation")
    return police_summary


def build_landmarks():
    lm_folder = "Greybox/Landmarks"

    # Shack silhouette: chimney + porch awning (without altering Shack_* actors).
    block("District_Shack_Chimney", (1220.0, 140.0, 360.0), (50.0, 50.0, 110.0), mat=MI_BRICK, folder=lm_folder)
    block("District_Shack_Awning", (650.0, 0.0, 245.0), (100.0, 180.0, 12.0), mat=MI_ROOF, folder=lm_folder)

    # Market South entrance arch.
    block("District_Market_ArchLeft", (-2150.0, 1300.0, 170.0), (30.0, 30.0, 340.0), mat=MI_WOOD, folder="Greybox/Market")
    block("District_Market_ArchRight", (-1550.0, 1300.0, 170.0), (30.0, 30.0, 340.0), mat=MI_WOOD, folder="Greybox/Market")
    block("District_Market_ArchTop", (-1850.0, 1300.0, 330.0), (660.0, 40.0, 36.0), mat=MI_ACCENT_AMBER, folder="Greybox/Market")

    # Bus stop signpost.
    cylinder("District_BusStop_SignPost", (-3410.0, -1620.0, 140.0), 5.0, 280.0, mat=MI_METAL_DARK, folder="Greybox/BusStop")
    block("District_BusStop_SignBoard", (-3410.0, -1620.0, 250.0), (65.0, 10.0, 45.0), mat=MI_ACCENT_BLUE, folder="Greybox/BusStop")

    # Club architectural crown & smooth entrance step.
    block("District_Club_Crown", (3200.0, -470.0, 465.0), (760.0, 60.0, 90.0), mat=MI_ACCENT_AMBER, folder="Greybox/Club")
    block("District_Club_Steps", (3200.0, -540.0, 6.0), (460.0, 100.0, 12.0), mat=MI_CONCRETE, folder="Greybox/Club")

    # Twin entrance gate markers for the 3 hideout yards.
    for yard_label, cx in (("Yard_West", -2100.0), ("Yard_Center", -200.0), ("Yard_East", 1700.0)):
        folder = "Greybox/Yards/" + yard_label
        block("District_" + yard_label + "_GateL", (cx - 375.0, -2130.0, 140.0), (28.0, 28.0, 280.0), mat=MI_METAL_DARK, folder=folder)
        block("District_" + yard_label + "_GateR", (cx - 125.0, -2130.0, 140.0), (28.0, 28.0, 280.0), mat=MI_METAL_DARK, folder=folder)

    # Shop fascia signboards.
    block("District_ShopConsumables_Sign", (-2400.0, -595.0, 295.0), (220.0, 12.0, 65.0), mat=MI_ACCENT_BLUE, folder="Greybox/Shops")
    block("District_ShopEquipment_Sign", (-1200.0, -595.0, 295.0), (260.0, 12.0, 65.0), mat=MI_ACCENT_AMBER, folder="Greybox/Shops")


def build_lighting(existing):
    # Calibrate preserved outdoor day/night actors for fixed exposure (AutoExposure=False).
    day_night = existing.get("DayNightCycle")
    if day_night:
        day_night.set_editor_property("sun_intensity", 3.5)
        day_night.set_editor_property("moon_intensity", 0.45)
    sun = existing.get("Sun")
    if sun:
        sun_comp = sun.get_component_by_class(unreal.DirectionalLightComponent)
        sun_comp.set_intensity(3.5)
        sun_comp.set_editor_property("forward_shading_priority", 1)
        sun_comp.set_editor_property("atmosphere_sun_light", True)
        sun_comp.set_editor_property("atmosphere_sun_light_index", 0)
    moon = existing.get("Moon")
    if moon:
        moon_comp = moon.get_component_by_class(unreal.DirectionalLightComponent)
        moon_comp.set_editor_property("forward_shading_priority", 0)
        moon_comp.set_editor_property("atmosphere_sun_light", False)
        moon_comp.set_editor_property("atmosphere_sun_light_index", 1)
    sky = existing.get("SkyLight")
    if sky:
        sky.get_component_by_class(unreal.SkyLightComponent).set_intensity(0.45)
    unreal.log("build_district_map: calibrated Sun/DayNight=3.5 Moon=0.45 SkyLight=0.45")

    lights = []

    def streetlamp(name, x, y, arm_dir_y=1.0, color=(1.0, 0.78, 0.45), intensity=2.8, radius=1000.0):
        folder = "Lighting/Streetlamps"
        cylinder("District_Lamp_" + name + "_Pole", (x, y, 220.0), 8.0, 440.0, mat=MI_METAL_DARK, folder=folder)
        block("District_Lamp_" + name + "_Arm", (x, y + arm_dir_y * 36.0, 434.0), (16.0, 80.0, 12.0), mat=MI_METAL_DARK, folder=folder, collision=False)
        block("District_Lamp_" + name + "_Head", (x, y + arm_dir_y * 72.0, 422.0), (28.0, 28.0, 16.0), mat=MI_LAMP_GLOW, folder=folder, collision=False)
        lights.append(point_light("District_Light_" + name, (x, y + arm_dir_y * 72.0, 415.0), intensity, radius, color))

    # Central Street (5 lamps).
    streetlamp("Street_BusStop", -3550.0, -1480.0, arm_dir_y=1.0)
    streetlamp("Street_Consumables", -2400.0, -720.0, arm_dir_y=-1.0)
    streetlamp("Street_Equipment", -1100.0, -720.0, arm_dir_y=-1.0)
    streetlamp("Street_ResTurn", 600.0, -720.0, arm_dir_y=-1.0)
    streetlamp("Street_ClubApproach", 2600.0, -720.0, arm_dir_y=-1.0)

    # Market Plaza (2 lamps).
    streetlamp("Market_West", -2350.0, 1950.0, arm_dir_y=1.0)
    streetlamp("Market_East", -1450.0, 1950.0, arm_dir_y=1.0)

    # Residential (Shack porch + lane lamp).
    lights.append(point_light("District_Light_ShackPorch", (640.0, 0.0, 230.0), 1.4, 450.0, (1.0, 0.78, 0.45)))
    streetlamp("Residential_Lane", 1920.0, 1060.0, arm_dir_y=-1.0)

    # Club porch accents (2 warm festive lights).
    lights.append(point_light("District_Light_ClubLeft", (2980.0, -580.0, 270.0), 1.8, 600.0, (1.0, 0.65, 0.35)))
    lights.append(point_light("District_Light_ClubRight", (3420.0, -580.0, 270.0), 1.8, 600.0, (1.0, 0.65, 0.35)))

    # Back escape alley (1 dim lamp to keep stealth mood).
    streetlamp("EscapeAlley", -200.0, -3700.0, arm_dir_y=1.0, intensity=1.2, radius=750.0)

    # Hospital cross cool accent.
    lights.append(point_light("District_Light_Hospital", (3550.0, -2580.0, 260.0), 1.8, 600.0, (0.75, 0.9, 1.0)))

    # Interior lights + ceiling bulbs for the 3 property buildings (plus cellar stairwell).
    interior_specs = (
        ("ShackInterior", "ShackCeiling", (1000.0, 0.0, 245.0), (1000.0, 0.0, 278.0), (22.0, 22.0, 10.0), 1.6, 380.0, (1.0, 0.84, 0.58)),
        ("BasementInterior", "BasementCeiling", (2600.0, 750.0, -40.0), (2600.0, 750.0, -25.0), (22.0, 22.0, 10.0), 1.6, 380.0, (0.95, 0.90, 0.78)),
        ("BasementStairs", "BasementStairsBulb", (2120.0, 750.0, -35.0), (2120.0, 750.0, 205.0), (18.0, 18.0, 8.0), 1.1, 340.0, (1.0, 0.85, 0.62)),
        ("BarnInterior", "BarnCeiling", (2600.0, 1600.0, 295.0), (2600.0, 1600.0, 326.0), (24.0, 24.0, 12.0), 1.8, 480.0, (1.0, 0.82, 0.52)),
    )
    for light_name, bulb_name, light_loc, bulb_loc, bulb_size, intensity, radius, color in interior_specs:
        block("District_Lamp_" + bulb_name, bulb_loc, bulb_size, mat=MI_LAMP_GLOW, folder="Lighting/Interiors", collision=False)
        lights.append(point_light("District_Light_" + light_name, light_loc, intensity, radius, color, folder="Lighting/Interiors"))

    return len(lights)


def build_interiors():
    def barrel(prefix, x, y, floor_z, folder):
        cylinder(prefix + "_Body", (x, y, floor_z + 36.0), 23.0, 72.0, mat=MI_WOOD, folder=folder)
        cylinder(prefix + "_HoopLow", (x, y, floor_z + 18.0), 23.8, 5.0, mat=MI_METAL_DARK, folder=folder, collision=False)
        cylinder(prefix + "_HoopHigh", (x, y, floor_z + 54.0), 23.8, 5.0, mat=MI_METAL_DARK, folder=folder, collision=False)

    def jar_row(prefix, cx, cy, z, axis, mats, folder):
        for idx, mat_path in enumerate(mats):
            offset = (idx - (len(mats) - 1) * 0.5) * 20.0
            jx = cx + (offset if axis == "x" else 0.0)
            jy = cy + (offset if axis == "y" else 0.0)
            cylinder("%s_Jar_%d" % (prefix, idx + 1), (jx, jy, z + 10.0), 6.0, 20.0, mat=mat_path, folder=folder, collision=False)
            cylinder("%s_Lid_%d" % (prefix, idx + 1), (jx, jy, z + 21.0), 4.5, 2.0, mat=MI_METAL_DARK, folder=folder, collision=False)

    # --- 1. Shack interior (keeps Bed (850,180), Fermenter (1150,150), Still (1150,-150) & center grid clear) ---
    shack_props = "Greybox/Residential/Shack/Props"
    block("District_Shack_RugOuter", (940.0, 0.0, 1.5), (210.0, 140.0, 1.0), mat=MI_ACCENT_RED, folder=shack_props, collision=False)
    block("District_Shack_RugInner", (940.0, 0.0, 2.1), (170.0, 100.0, 1.0), mat=MI_ACCENT_AMBER, folder=shack_props, collision=False)
    block("District_Shack_DoorTrimL", (700.0, -70.0, 120.0), (24.0, 10.0, 240.0), mat=MI_WOOD, folder=shack_props, collision=False)
    block("District_Shack_DoorTrimR", (700.0, 70.0, 120.0), (24.0, 10.0, 240.0), mat=MI_WOOD, folder=shack_props, collision=False)
    block("District_Shack_DoorTrimTop", (700.0, 0.0, 242.0), (26.0, 150.0, 16.0), mat=MI_WOOD, folder=shack_props, collision=False)

    # Nightstand beside bed (X=740, Y=210).
    block("District_Shack_Nightstand", (740.0, 210.0, 29.0), (46.0, 46.0, 58.0), mat=MI_WOOD, folder=shack_props)
    cylinder("District_Shack_Mug", (740.0, 210.0, 64.0), 5.0, 12.0, mat=MI_FABRIC_CREAM, folder=shack_props, collision=False)

    # Kitchen table & 2 stools tucked into South-West corner.
    block("District_Shack_TableTop", (810.0, -195.0, 72.0), (110.0, 65.0, 6.0), mat=MI_WOOD, folder=shack_props)
    block("District_Shack_TableCloth", (810.0, -195.0, 75.5), (56.0, 67.0, 1.0), mat=MI_FABRIC_CREAM, folder=shack_props, collision=False)
    for idx, (lx, ly) in enumerate(((765.0, -218.0), (855.0, -218.0), (765.0, -172.0), (855.0, -172.0)), start=1):
        block("District_Shack_TableLeg_%d" % idx, (lx, ly, 35.0), (6.0, 6.0, 70.0), mat=MI_WOOD, folder=shack_props, collision=False)
    block("District_Shack_Stool1", (810.0, -142.0, 22.0), (32.0, 32.0, 44.0), mat=MI_WOOD, folder=shack_props)
    block("District_Shack_Stool2", (890.0, -195.0, 22.0), (32.0, 32.0, 44.0), mat=MI_WOOD, folder=shack_props)
    cylinder("District_Shack_TableBottle", (825.0, -195.0, 91.0), 4.5, 30.0, mat=MI_GLASS_BOTTLE, folder=shack_props, collision=False)
    cylinder("District_Shack_TableJar", (795.0, -195.0, 86.0), 6.0, 18.0, mat=MI_ACCENT_AMBER, folder=shack_props, collision=False)

    # Wall shelves (high, NoCollision so floor stays 100% open).
    block("District_Shack_ShelfSouth", (1020.0, -228.0, 165.0), (130.0, 26.0, 6.0), mat=MI_WOOD, folder=shack_props, collision=False)
    jar_row("District_Shack_ShelfSouth", 1020.0, -228.0, 168.0, "x", (MI_GLASS_BOTTLE, MI_ACCENT_AMBER, MI_ACCENT_RED, MI_GLASS_BOTTLE), shack_props)
    block("District_Shack_ShelfEast", (1276.0, 0.0, 165.0), (26.0, 120.0, 6.0), mat=MI_WOOD, folder=shack_props, collision=False)
    jar_row("District_Shack_ShelfEast", 1276.0, 0.0, 168.0, "y", (MI_ACCENT_RED, MI_GLASS_BOTTLE, MI_ACCENT_AMBER), shack_props)

    # --- 2. Underground Basement interior (floor Z = -240, doorway West Y in [670, 830]) ---
    cellar_props = "Greybox/Residential/Cellar/Props"
    # East wall shelving unit.
    for z_shelf in (-210.0, -155.0, -100.0):
        block("District_Cellar_RackEast_Shelf_%d" % int(abs(z_shelf)), (2862.0, 770.0, z_shelf), (44.0, 220.0, 6.0), mat=MI_WOOD, folder=cellar_props, collision=False)
    for idx, py in enumerate((665.0, 770.0, 875.0), start=1):
        block("District_Cellar_RackEast_Post_%d" % idx, (2862.0, py, -155.0), (6.0, 6.0, 170.0), mat=MI_WOOD, folder=cellar_props)
    jar_row("District_Cellar_EastMid", 2862.0, 770.0, -152.0, "y", (MI_ACCENT_RED, MI_GRASS, MI_ACCENT_AMBER, MI_GLASS_BOTTLE, MI_ACCENT_RED), cellar_props)
    jar_row("District_Cellar_EastTop", 2862.0, 770.0, -97.0, "y", (MI_GLASS_BOTTLE, MI_ACCENT_AMBER, MI_GLASS_BOTTLE, MI_GRASS, MI_ACCENT_AMBER), cellar_props)

    # North wall hanging shelf.
    block("District_Cellar_ShelfNorth", (2580.0, 974.0, -110.0), (180.0, 32.0, 6.0), mat=MI_WOOD, folder=cellar_props, collision=False)
    jar_row("District_Cellar_North", 2580.0, 974.0, -107.0, "x", (MI_GLASS_BOTTLE, MI_ACCENT_RED, MI_ACCENT_AMBER, MI_GLASS_BOTTLE, MI_GRASS), cellar_props)

    # 2 oak barrels in South-East corner & stacked crates in North-West corner.
    barrel("District_Cellar_Barrel1", 2825.0, 560.0, -240.0, cellar_props)
    barrel("District_Cellar_Barrel2", 2825.0, 628.0, -240.0, cellar_props)
    block("District_Cellar_Crate1", (2365.0, 940.0, -218.0), (54.0, 54.0, 44.0), mat=MI_WOOD, folder=cellar_props)
    block("District_Cellar_Crate2", (2368.0, 938.0, -178.0), (44.0, 44.0, 36.0), mat=MI_WOOD, folder=cellar_props, yaw=12.0)

    # --- 3. Barn interior (center (2600, 1600), floor Z = 0, doorway South) ---
    barn_props = "Greybox/Residential/Shed/Props"
    # Heavy workbench along North wall.
    block("District_Barn_BenchTop", (2600.0, 1852.0, 84.0), (220.0, 66.0, 8.0), mat=MI_WOOD, folder=barn_props)
    for idx, (lx, ly) in enumerate(((2500.0, 1828.0), (2700.0, 1828.0), (2500.0, 1876.0), (2700.0, 1876.0)), start=1):
        block("District_Barn_BenchLeg_%d" % idx, (lx, ly, 40.0), (8.0, 8.0, 80.0), mat=MI_WOOD, folder=barn_props)
    block("District_Barn_Vise", (2520.0, 1830.0, 95.0), (22.0, 26.0, 14.0), mat=MI_METAL_DARK, folder=barn_props, collision=False)
    block("District_Barn_ToolBox", (2655.0, 1855.0, 98.0), (44.0, 24.0, 20.0), mat=MI_ACCENT_RED, folder=barn_props, collision=False)

    # Firewood rack along West wall.
    block("District_Barn_LogRack", (2238.0, 1680.0, 6.0), (46.0, 160.0, 12.0), mat=MI_METAL_DARK, folder=barn_props)
    for row in range(3):
        for col in range(4 - row):
            ly = 1626.0 + col * 36.0 + row * 18.0
            lz = 24.0 + row * 24.0
            cylinder("District_Barn_Log_%d_%d" % (row, col), (2238.0, ly, lz), 12.0, 44.0, mat=MI_WOOD, folder=barn_props, collision=False, pitch=90.0)

    # East wall storage rack + barrels in South-East corner.
    for z_shelf in (45.0, 115.0):
        block("District_Barn_RackEast_Shelf_%d" % int(z_shelf), (2955.0, 1730.0, z_shelf), (52.0, 180.0, 6.0), mat=MI_WOOD, folder=barn_props, collision=False)
    block("District_Barn_RackEast_Post1", (2955.0, 1645.0, 75.0), (8.0, 8.0, 150.0), mat=MI_WOOD, folder=barn_props)
    block("District_Barn_RackEast_Post2", (2955.0, 1815.0, 75.0), (8.0, 8.0, 150.0), mat=MI_WOOD, folder=barn_props)
    block("District_Barn_Crate1", (2945.0, 1530.0, 25.0), (54.0, 54.0, 50.0), mat=MI_WOOD, folder=barn_props)
    barrel("District_Barn_Barrel1", 2935.0, 1380.0, 0.0, barn_props)
    barrel("District_Barn_Barrel2", 2935.0, 1448.0, 0.0, barn_props)

    # Exposed wooden ceiling rafters.
    for idx, rx in enumerate((2380.0, 2600.0, 2820.0), start=1):
        block("District_Barn_Rafter_%d" % idx, (rx, 1600.0, 326.0), (16.0, 580.0, 22.0), mat=MI_WOOD, folder=barn_props, collision=False)


def build_paraska():
    # Stylized low-poly Baba Paraska behind Market_Counter (-1900, 2400), facing South (-Y), NoCollision so she never blocks [E].
    folder = "Greybox/Market/Paraska"
    px, py = -1900.0, 2480.0

    # Shoes & long blue skirt.
    block("District_Paraska_ShoeL", (px - 9.0, py - 4.0, 6.0), (12.0, 18.0, 12.0), mat=MI_METAL_DARK, folder=folder, collision=False)
    block("District_Paraska_ShoeR", (px + 9.0, py - 4.0, 6.0), (12.0, 18.0, 12.0), mat=MI_METAL_DARK, folder=folder, collision=False)
    cylinder("District_Paraska_Skirt", (px, py, 48.0), 21.0, 76.0, mat=MI_ACCENT_BLUE, folder=folder, collision=False)
    block("District_Paraska_Apron", (px, py - 19.0, 52.0), (26.0, 6.0, 64.0), mat=MI_FABRIC_CREAM, folder=folder, collision=False)

    # Cozy torso & arms reaching lightly toward counter.
    block("District_Paraska_Torso", (px, py, 108.0), (42.0, 26.0, 44.0), mat=MI_PLASTER_WARM, folder=folder, collision=False)
    block("District_Paraska_Vest", (px, py - 1.0, 109.0), (36.0, 27.5, 38.0), mat=MI_WOOD, folder=folder, collision=False)
    block("District_Paraska_ArmL", (px - 26.0, py - 6.0, 110.0), (11.0, 18.0, 36.0), mat=MI_PLASTER_WARM, folder=folder, collision=False, pitch=20.0)
    block("District_Paraska_ArmR", (px + 26.0, py - 6.0, 110.0), (11.0, 18.0, 36.0), mat=MI_PLASTER_WARM, folder=folder, collision=False, pitch=20.0)
    cylinder("District_Paraska_HandL", (px - 26.0, py - 15.0, 92.0), 5.0, 8.0, mat=MI_SKIN, folder=folder, collision=False)
    cylinder("District_Paraska_HandR", (px + 26.0, py - 15.0, 92.0), 5.0, 8.0, mat=MI_SKIN, folder=folder, collision=False)

    # Head & iconic red headscarf ("хустка").
    block("District_Paraska_Head", (px, py, 144.0), (22.0, 22.0, 24.0), mat=MI_SKIN, folder=folder, collision=False)
    block("District_Paraska_ScarfTop", (px, py + 1.0, 155.0), (26.0, 25.0, 10.0), mat=MI_ACCENT_RED, folder=folder, collision=False)
    block("District_Paraska_ScarfBack", (px, py + 9.0, 142.0), (26.0, 10.0, 26.0), mat=MI_ACCENT_RED, folder=folder, collision=False)
    block("District_Paraska_ScarfSideL", (px - 11.5, py + 1.0, 144.0), (5.0, 22.0, 22.0), mat=MI_ACCENT_RED, folder=folder, collision=False)
    block("District_Paraska_ScarfSideR", (px + 11.5, py + 1.0, 144.0), (5.0, 22.0, 22.0), mat=MI_ACCENT_RED, folder=folder, collision=False)
    block("District_Paraska_ScarfKnot", (px, py - 11.0, 130.0), (10.0, 8.0, 8.0), mat=MI_ACCENT_RED, folder=folder, collision=False)


def build_properties():
    prop_cls = load_cls(PROPERTY_CLASS)
    specs = (
        ("Property_Shack", "Shack", (1000.0, 0.0, 150.0), (290.0, 240.0, 150.0), (-315.0, -110.0, 0.0), 0.0),
        ("Property_Basement", "Basement", (2600.0, 750.0, -120.0), (285.0, 235.0, 120.0), (-685.0, 125.0, 240.0), 0.0),
        ("Property_Barn", "Barn", (2600.0, 1600.0, 160.0), (390.0, 290.0, 160.0), (-140.0, -315.0, -10.0), 90.0),
    )
    summary = []
    for label, prop_id, loc, extent, sign_loc, sign_yaw in specs:
        prop = spawn(prop_cls, loc, label=label, folder="Properties")
        prop.set_editor_property("property_id", prop_id)
        area = prop.get_editor_property("area")
        area.set_box_extent(unreal.Vector(*extent))
        sign = prop.get_editor_property("sign")
        sign.set_relative_location(unreal.Vector(*sign_loc), False, False)
        if sign_yaw != 0.0:
            sign.set_relative_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=sign_yaw), False, False)
        summary.append((prop_id, prop.get_capacity_cells()))
    return summary


def log_summary(placed_clients, police_summary, light_count, properties_summary, mat_count):
    all_actors = actors.get_all_level_actors()
    by_label = {a.get_actor_label(): a for a in all_actors}
    preserved = [
        name for name in ("PlayerStart", "Sun", "Moon", "DayNightCycle", "Shack_Fermenter", "Shack_Still", "Shack_Bed")
        if name in by_label
    ]
    missing_preserved = [
        name for name in ("PlayerStart", "Sun", "Moon", "DayNightCycle", "Shack_Fermenter", "Shack_Still", "Shack_Bed")
        if name not in by_label
    ]
    if missing_preserved:
        fail("missing critical preserved actors: " + ", ".join(missing_preserved))

    upright = 0
    for actor in all_actors:
        if actor.get_actor_label().startswith("Client_"):
            rot = actor.get_actor_rotation()
            if abs(rot.roll) >= 0.1 or abs(rot.pitch) >= 0.1:
                fail("client %s is tilted: roll=%.2f pitch=%.2f yaw=%.2f" % (actor.get_actor_label(), rot.roll, rot.pitch, rot.yaw))
            upright += 1

    unreal.log("build_district_map: total_actors=%d" % len(all_actors))
    unreal.log("build_district_map: materials=%d" % mat_count)
    unreal.log("build_district_map: preserved=%s" % ", ".join(preserved))
    unreal.log("build_district_map: clients(%d)=%s" % (len(placed_clients), ", ".join(placed_clients)))
    unreal.log("build_district_map: clients_upright=%d/%d" % (upright, len(placed_clients)))
    unreal.log("build_district_map: police=%s" % ", ".join("%s(%d wps)" % p for p in police_summary))
    unreal.log("build_district_map: lights=%d" % light_count)
    unreal.log("build_district_map: properties=%s" % ", ".join("%s(%d cells)" % p for p in properties_summary))


if not assets.does_asset_exist(MAP_PATH):
    fail("map %s does not exist" % MAP_PATH)
if not levels.load_level(MAP_PATH):
    fail("cannot load " + MAP_PATH)

mat_count = ensure_materials()
clean_managed_actors()
existing = all_by_label()

build_ground_and_roads(existing)
build_residential_reserves(existing)
build_market(existing)
build_central_street_buildings(existing)
build_south_zone(existing)
build_landmarks()
build_interiors()
build_paraska()
light_count = build_lighting(existing)
properties_summary = build_properties()
placed_clients = build_clients(existing)
police_summary = build_police_and_navmesh()
log_summary(placed_clients, police_summary, light_count, properties_summary, mat_count)

if not levels.save_current_level():
    fail("save_current_level failed (check git lfs lock on Content/Maps/L_Prototype.umap)")
unreal.log("build_district_map: saved " + MAP_PATH)
