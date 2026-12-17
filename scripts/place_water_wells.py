"""Puts a water well next to the clients Mykhailo and Kolyan on L_Prototype.

After pertsivka an animated client (AYosypClient, Source/BetterCallYosyp/Orders/YosypClientFire.cpp) runs around with
a burning head for a few seconds, then runs to the nearest actor tagged "YosypWater" and dunks its head into it. The
dunk animation (Art/Characters/Shared/fire_anims.py) expects a rim about 80 cm high; the client stands 30 cm from the
rim. Only the stone ring carries the tag and collision: the posts, roof, crank and bucket are decoration.

The spot is picked by the script: the first free circle (no building, fence, prop or road) 4-8 m from the client's
place on the map. Labels start with "Water_Well_", which build_district_map.py does not manage, so a district rebuild
keeps the wells (re-run this script if it moved a client). Running it twice puts the wells back on the same spots.

Writes Content/Maps/L_Prototype.umap: lock it first (git lfs lock), editor closed:
  UnrealEditor-Cmd.exe BetterCallYosyp.uproject -run=pythonscript -script=scripts/place_water_wells.py -unattended -nosplash -stdout
"""
import math
import unreal

MAP = "/Game/Maps/L_Prototype"
PREFIX = "Water_Well_"
FOLDER = "Greybox/Clients/WaterWells"
CLIENTS = ("Mykhailo", "Kolyan")
WATER_TAG = "YosypWater"

CYLINDER = "/Engine/BasicShapes/Cylinder"
CUBE = "/Engine/BasicShapes/Cube"
MI_STONE = "/Game/Materials/MI_Concrete"
MI_WOOD = "/Game/Materials/MI_Wood"
MI_ROOF = "/Game/Materials/MI_Roof"
MI_WATER = "/Game/Materials/MI_GlassBottle"
MI_METAL = "/Game/Materials/MI_MetalDark"

RING_RADIUS = 45.0      # cm
RING_HEIGHT = 80.0      # = fire_anims.py RIM
CLEAR_RADIUS = 140.0    # ring + the client standing next to it from any side
MIN_DISTANCE, MAX_DISTANCE = 400.0, 800.0
GROUND_LABELS = ("Ground", "District_Ground_East", "District_Ground_CellarSouth", "District_Ground_CellarNorth")

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def disable_collision(actor, comp):
    comp.set_collision_profile_name("NoCollision")
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    comp.set_editor_property("can_ever_affect_navigation", False)
    actor.set_actor_enable_collision(False)


def spawn_mesh(mesh, label, loc, scale, mat, collision=False, yaw=0.0, roll=0.0):
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), unreal.Rotator(roll=roll, pitch=0.0, yaw=yaw))
    if not actor:
        raise RuntimeError("cannot spawn " + label)
    actor.set_actor_label(label)
    actor.set_folder_path(FOLDER)
    comp = actor.static_mesh_component
    comp.set_static_mesh(unreal.load_asset(mesh))
    comp.set_material(0, unreal.load_asset(mat))
    if not collision:
        disable_collision(actor, comp)
    actor.set_actor_scale3d(unreal.Vector(*scale))
    return actor


def cylinder(label, loc, radius, height, mat, collision=False, roll=0.0, yaw=0.0):
    return spawn_mesh(CYLINDER, label, loc, (radius / 50.0, radius / 50.0, height / 100.0), mat, collision, yaw, roll)


def build_well(name, x, y, yaw):
    p = PREFIX + name
    ring = cylinder(p + "_Ring", (x, y, RING_HEIGHT * 0.5), RING_RADIUS, RING_HEIGHT, MI_STONE, collision=True)
    ring.set_editor_property("tags", [unreal.Name(WATER_TAG)])
    cylinder(p + "_Water", (x, y, RING_HEIGHT - 6.0), RING_RADIUS - 6.0, 2.0, MI_WATER)
    side = unreal.Vector(math.cos(math.radians(yaw + 90.0)), math.sin(math.radians(yaw + 90.0)), 0.0)
    for s, tag in ((1.0, "L"), (-1.0, "R")):
        cylinder("%s_Post%s" % (p, tag), (x + side.x * 55.0 * s, y + side.y * 55.0 * s, 100.0), 6.0, 200.0, MI_WOOD)
    cylinder(p + "_Crank", (x, y, 165.0), 5.0, 120.0, MI_WOOD, roll=90.0, yaw=yaw + 90.0)
    spawn_mesh(CUBE, p + "_Roof", (x, y, 205.0), (0.8, 1.4, 0.08), MI_ROOF, yaw=yaw)
    cylinder(p + "_Bucket", (x, y, 130.0), 11.0, 22.0, MI_METAL)


def blockers():
    """2D boxes (min_x, min_y, max_x, max_y) of everything a well must not stand on."""
    boxes = []
    for actor in actors.get_all_level_actors():
        label = actor.get_actor_label()
        if label in GROUND_LABELS or label.startswith(PREFIX):
            continue
        if isinstance(actor, (unreal.NavMeshBoundsVolume, unreal.RecastNavMesh)) or isinstance(actor, unreal.Volume):
            continue
        is_road = label.startswith("District_Road_")
        comp = actor.get_component_by_class(unreal.PrimitiveComponent)
        if comp is None:
            continue
        if not is_road and comp.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION and \
                not isinstance(actor, unreal.StaticMeshActor):
            continue
        origin, extent = actor.get_actor_bounds(False)
        if extent.x > 3000.0 or extent.y > 3000.0 or origin.z + extent.z < 1.0:
            continue        # terrain-size slabs and things under the ground (cellar)
        if not is_road and extent.z < 3.0 and origin.z < 5.0:
            continue        # flat pads and decals on the ground
        boxes.append((origin.x - extent.x, origin.y - extent.y, origin.x + extent.x, origin.y + extent.y))
    return boxes


def free(x, y, boxes):
    for x0, y0, x1, y1 in boxes:
        dx = max(x0 - x, 0.0, x - x1)
        dy = max(y0 - y, 0.0, y - y1)
        if dx * dx + dy * dy < CLEAR_RADIUS * CLEAR_RADIUS:
            return False
    return True


def main():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level.load_level(MAP):
        raise RuntimeError("cannot load " + MAP)
    for actor in actors.get_all_level_actors():
        if actor.get_actor_label().startswith(PREFIX):
            actors.destroy_actor(actor)
    homes = {}
    for actor in actors.get_all_level_actors():
        label = actor.get_actor_label()
        for name in CLIENTS:
            if label == "Client_" + name:
                homes[name] = actor.get_actor_location()
    boxes = blockers()
    placed = []
    for name in CLIENTS:
        home = homes.get(name)
        if home is None:
            raise RuntimeError("Client_%s not found on %s" % (name, MAP))
        spot = None
        distance = MIN_DISTANCE
        while spot is None and distance <= MAX_DISTANCE:
            for step in range(24):
                angle = math.radians(step * 15.0)
                x, y = home.x + math.cos(angle) * distance, home.y + math.sin(angle) * distance
                if free(x, y, boxes):
                    spot = (x, y)
                    break
            distance += 50.0
        if spot is None:
            raise RuntimeError("no free spot for a well near Client_%s" % name)
        yaw = math.degrees(math.atan2(home.y - spot[1], home.x - spot[0]))
        build_well(name, spot[0], spot[1], yaw)
        boxes.append((spot[0] - RING_RADIUS, spot[1] - RING_RADIUS, spot[0] + RING_RADIUS, spot[1] + RING_RADIUS))
        placed.append("%s at (%.0f, %.0f), %.0f cm from the client" % (name, spot[0], spot[1], math.hypot(spot[0] - home.x, spot[1] - home.y)))

    # Як і build_district_map.py / apply_terrain_material.py: недобудований NavMesh не зберігаємо, гра збудує його сама.
    for actor in actors.get_all_level_actors():
        if isinstance(actor, unreal.RecastNavMesh):
            actors.destroy_actor(actor)
    if not level.save_current_level():
        raise RuntimeError("save_current_level failed (git lfs lock Content/Maps/L_Prototype.umap?)")
    unreal.log("place_water_wells: " + "; ".join(placed))


if __name__ == "__main__":
    main()
