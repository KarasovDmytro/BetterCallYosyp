"""Creates or updates the greybox prototype level /Game/Maps/L_Prototype.

Run with ./scripts/make-prototype-map.sh (editor must be closed), or from the
editor: Tools -> Execute Python Script.
- If the map does not exist, builds the greybox, lighting and test cubes.
- Then adds test content that is missing (matched by actor label), so it is safe
  to rerun on a map someone has already edited: nothing existing is changed,
  except actors listed in OBSOLETE_LABELS (old test content made by this script).
"""
import unreal

MAP_PATH = "/Game/Maps/L_Prototype"
GRID = "/Engine/EngineMaterials/WorldGridMaterial"
CUBE = "/Engine/BasicShapes/Cube"
CYLINDER = "/Engine/BasicShapes/Cylinder"
PICKUP_CLASS = "/Script/BetterCallYosyp.YosypItemPickup"
FERMENTER_CLASS = "/Script/BetterCallYosyp.YosypFermenter"
STILL_CLASS = "/Script/BetterCallYosyp.YosypStill"
SHOP_ITEM_CLASS = "/Script/BetterCallYosyp.YosypShopItem"
CLIENT_CLASS = "/Script/BetterCallYosyp.YosypClient"
BED_CLASS = "/Script/BetterCallYosyp.YosypBed"
DAY_NIGHT_CLASS = "/Script/BetterCallYosyp.YosypDayNightCycle"
SHACK = (1000, 0)  # shack centre (x, y)

# Test actors from earlier versions of this script, removed on update.
OBSOLETE_LABELS = {"Test_Cauldron", "Test_Still", "Test_Bottles", "Client_Placeholder"}

assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)


def fail(msg):
    unreal.log_error("make_prototype_map: " + msg)
    raise RuntimeError(msg)


def spawn(cls, loc, yaw=0.0, pitch=0.0, label=None, folder=None):
    actor = actors.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw))
    if not actor:
        fail("cannot spawn %s" % cls)
    if label:
        actor.set_actor_label(label)
    if folder:
        actor.set_folder_path(folder)
    return actor


def block(label, loc, size_cm, mesh=CUBE, folder="Greybox", yaw=0.0):
    """Grey box; size_cm is the full size (the engine cube is 100 cm)."""
    actor = spawn(unreal.StaticMeshActor, loc, yaw=yaw, label=label, folder=folder)
    comp = actor.static_mesh_component
    comp.set_static_mesh(unreal.load_asset(mesh))
    comp.set_material(0, unreal.load_asset(GRID))
    actor.set_actor_scale3d(unreal.Vector(size_cm[0] / 100.0, size_cm[1] / 100.0, size_cm[2] / 100.0))
    return actor


def movable(actor, comp_class):
    comp = actor.get_component_by_class(comp_class)
    comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    return comp


def build_base_level():
    """Greybox, lighting and interaction test cubes for a brand-new map."""
    world = editor.get_editor_world()
    world.get_world_settings().set_editor_property("force_no_precomputed_lighting", True)

    # --- Light and sky (all movable: no baked lighting, Lumen is off) ---
    sun = spawn(unreal.DirectionalLight, (0, 0, 1000), yaw=35.0, pitch=-50.0, label="Sun", folder="Lighting")
    sun_comp = movable(sun, unreal.DirectionalLightComponent)
    sun_comp.set_editor_property("atmosphere_sun_light", True)
    sun_comp.set_intensity(8.0)
    sky = spawn(unreal.SkyLight, (0, 0, 800), label="SkyLight", folder="Lighting")
    sky_comp = movable(sky, unreal.SkyLightComponent)
    sky_comp.set_editor_property("real_time_capture", True)
    spawn(unreal.SkyAtmosphere, (0, 0, 0), label="SkyAtmosphere", folder="Lighting")
    spawn(unreal.ExponentialHeightFog, (0, 0, 0), label="HeightFog", folder="Lighting")

    # --- Ground: 40 x 40 m, top surface at Z = 0 ---
    block("Ground", (0, 0, -10), (4000, 4000, 20))

    # --- Shack (халупа): 6 x 5 m room, door gap in the west wall ---
    SX, SY = SHACK
    H, T = 300, 20
    block("Shack_WallNorth", (SX, SY + 250, H / 2), (600, T, H), folder="Greybox/Shack")
    block("Shack_WallSouth", (SX, SY - 250, H / 2), (600, T, H), folder="Greybox/Shack")
    block("Shack_WallEast", (SX + 300, SY, H / 2), (T, 500, H), folder="Greybox/Shack")
    block("Shack_WallWestA", (SX - 300, SY + 160, H / 2), (T, 180, H), folder="Greybox/Shack")
    block("Shack_WallWestB", (SX - 300, SY - 160, H / 2), (T, 180, H), folder="Greybox/Shack")
    block("Shack_Roof", (SX, SY, H + 10), (620, 520, 20), folder="Greybox/Shack")

    # --- Baba Paraska's market stall and a client spot ---
    block("Market_Counter", (-900, 700, 50), (300, 80, 100), folder="Greybox/Market")
    block("Market_Canopy", (-900, 760, 260), (360, 220, 10), folder="Greybox/Market")

    # --- Player start, looking at the shack door ---
    spawn(unreal.PlayerStart, (0, 0, 100), yaw=0.0, label="PlayerStart")


def load_cls(path):
    cls = unreal.load_class(None, path)
    if not cls:
        fail("C++ class %s not found; build the project first" % path)
    return cls


def labels():
    return {a.get_actor_label(): a for a in actors.get_all_level_actors()}


def remove_obsolete():
    for label, actor in labels().items():
        if label in OBSOLETE_LABELS:
            actors.destroy_actor(actor)
            unreal.log("make_prototype_map: removed obsolete " + label)


def ensure_production():
    """Fermenter and still in the shack (F-01), linked to each other."""
    existing = labels()
    sx, sy = SHACK
    still = existing.get("Shack_Still")
    if not still:
        still = spawn(load_cls(STILL_CLASS), (sx + 150, sy - 150, 0), label="Shack_Still", folder="Production")
        unreal.log("make_prototype_map: added Shack_Still")
    if "Shack_Fermenter" not in existing:
        fermenter = spawn(load_cls(FERMENTER_CLASS), (sx + 150, sy + 150, 0), label="Shack_Fermenter", folder="Production")
        fermenter.set_editor_property("still", still)
        unreal.log("make_prototype_map: added Shack_Fermenter")


def ensure_block(existing, label, loc, size, folder):
    if label not in existing:
        block(label, loc, size, folder=folder)
        unreal.log("make_prototype_map: added " + label)


def ensure_shops():
    """Baba Paraska's ingredients and the consumables shop (bottles), one buyable item each."""
    existing = labels()
    shop_cls = load_cls(SHOP_ITEM_CLASS)

    # Paraska: all ingredients in a row on top of Market_Counter (top surface at Z = 100).
    ingredients = ("Sugar", "Yeast", "Pepper", "Salo", "Horseradish", "Honey", "Potato", "Nuts", "Jam", "Fruit")
    for i, item_id in enumerate(ingredients):
        label = "Shop_Paraska_" + item_id
        if label not in existing:
            item = spawn(shop_cls, (-1026 + i * 28, 700, 110), label=label, folder="Shops/Paraska")
            item.set_editor_property("item_id", item_id)
            item.set_editor_property("shop_name", "Баба Параска")
            unreal.log("make_prototype_map: added " + label)

    # Consumables shop on the "central street": a counter with bottles.
    ensure_block(existing, "Shop_Consumables_Counter", (-300, -1300, 50), (200, 80, 100), "Greybox/Shops")
    ensure_block(existing, "Shop_Consumables_Canopy", (-300, -1360, 260), (260, 220, 10), "Greybox/Shops")
    if "Shop_Consumables_EmptyBottle" not in existing:
        item = spawn(shop_cls, (-300, -1300, 110), label="Shop_Consumables_EmptyBottle", folder="Shops/Consumables")
        item.set_editor_property("item_id", "EmptyBottle")
        item.set_editor_property("shop_name", "Магазин розхідників")
        unreal.log("make_prototype_map: added Shop_Consumables_EmptyBottle")


def ensure_clients():
    """Two clients by the bench with different budgets (GDD 7.3: low and high)."""
    existing = labels()
    ensure_block(existing, "Bench", (-750, -850, 22), (200, 50, 45), "Greybox/Clients")
    client_cls = load_cls(CLIENT_CLASS)
    for label, client_id, loc in (
        ("Client_Mykhailo", "Mykhailo", (-900, -700, 0)),
        ("Client_Arkadiy", "Arkadiy", (-600, -700, 0)),
    ):
        if label not in existing:
            client = spawn(client_cls, loc, label=label, folder="Clients")
            client.set_editor_property("client_id", client_id)
            unreal.log("make_prototype_map: added " + label)


def ensure_day_cycle():
    """Bed in the shack, a moon and the day/night controller driving Sun and Moon."""
    existing = labels()
    sx, sy = SHACK
    if "Shack_Bed" not in existing:
        # Along the north wall; Yosyp wakes up 1.2 m south of it, inside the shack.
        spawn(load_cls(BED_CLASS), (sx - 150, sy + 180, 0), label="Shack_Bed", folder="Shack")
        unreal.log("make_prototype_map: added Shack_Bed")

    moon = existing.get("Moon")
    if not moon:
        moon = spawn(unreal.DirectionalLight, (0, 0, 1000), yaw=210.0, pitch=-40.0, label="Moon", folder="Lighting")
        comp = movable(moon, unreal.DirectionalLightComponent)
        comp.set_intensity(0.0)
        comp.set_light_color(unreal.LinearColor(0.55, 0.65, 1.0, 1.0))
        comp.set_editor_property("atmosphere_sun_light", False)
        unreal.log("make_prototype_map: added Moon")

    if "DayNightCycle" not in existing:
        cycle = spawn(load_cls(DAY_NIGHT_CLASS), (0, 0, 500), label="DayNightCycle", folder="Lighting")
        sun = existing.get("Sun")
        if not sun:
            fail("no actor labelled Sun on the level")
        cycle.set_editor_property("sun", sun)
        cycle.set_editor_property("moon", moon)
        unreal.log("make_prototype_map: added DayNightCycle")


def ensure_pickups():
    """Item pickups for the inventory test (F-08 prologue items and a few others)."""
    pickup_cls = load_cls(PICKUP_CLASS)
    existing = labels()
    # Two rows in front of the spawn point; enough for every MVP recipe in Data/Recipes.csv.
    items = (
        ("Sugar", 3), ("Yeast", 2), ("Pillow", 1), ("EmptyBottle", 12), ("Pepper", 2), ("Pertsivka", 3),
        ("Honey", 2), ("Salo", 1), ("Horseradish", 1),
    )
    for i, (item_id, count) in enumerate(items):
        label = "Pickup_" + item_id
        if label in existing:
            continue
        x, y = (250, -375 + i * 150) if i < 6 else (400, -375 + (i - 6) * 150)
        pickup = spawn(pickup_cls, (x, y, 15), label=label, folder="Pickups")
        pickup.set_editor_property("item_id", item_id)
        pickup.set_editor_property("count", count)
        unreal.log("make_prototype_map: added " + label)


if assets.does_asset_exist(MAP_PATH):
    if not levels.load_level(MAP_PATH):
        fail("cannot load " + MAP_PATH)
else:
    if not levels.new_level(MAP_PATH):
        fail("new_level failed")
    build_base_level()

remove_obsolete()
ensure_production()
ensure_pickups()
ensure_shops()
ensure_clients()
ensure_day_cycle()

if not levels.save_current_level():
    fail("save_current_level failed")
unreal.log("make_prototype_map: saved " + MAP_PATH)
