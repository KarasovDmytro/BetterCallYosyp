"""Puts the terrain material (scripts/make_terrain_material.py) on L_Prototype's ground and road slabs.

The ground slabs draw the grass and the whole road network themselves, so the road slabs get the same material and
are hidden (their collision stays: the player, the police and the navmesh still use them). A hidden slab no longer
shows its 2 cm side face as a dark line along the road edge.

Writes Content/Maps/L_Prototype.umap: lock it first (git lfs lock), editor closed:
  ./scripts/run-editor-python.sh scripts/apply_terrain_material.py
Re-run after scripts/build_district_map.py rebuilds the slabs (and re-run make_terrain_material.py if roads moved).
Running it twice changes nothing.
"""
import unreal

MAP = "/Game/Maps/L_Prototype"
TERRAIN = "/Game/Materials/Ground/MI_YosypTerrain_Asphalt"
GROUND_LABELS = ("Ground", "District_Ground_East", "District_Ground_CellarSouth", "District_Ground_CellarNorth")
ROAD_PREFIX = "District_Road_"


def main():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level.load_level(MAP):
        raise RuntimeError("cannot load " + MAP)
    terrain = unreal.load_asset(TERRAIN)
    if not terrain:
        raise RuntimeError("missing %s: run scripts/make_terrain_material.py first" % TERRAIN)

    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    changed, missing = [], set(GROUND_LABELS)
    for actor in actors.get_all_level_actors():
        label = actor.get_actor_label()
        is_road = label.startswith(ROAD_PREFIX)
        if label not in GROUND_LABELS and not is_road:
            continue
        missing.discard(label)
        comp = actor.get_component_by_class(unreal.StaticMeshComponent)
        if not comp:
            continue
        dirty = False
        if comp.get_material(0) != terrain:
            comp.set_material(0, terrain)
            dirty = True
        if is_road and comp.is_visible():
            comp.set_visibility(False)
            dirty = True
        if dirty:
            changed.append(label)

    for label in sorted(missing):
        unreal.log_warning("apply_terrain_material: actor %s not found on the map" % label)
    if changed:
        # Редактор, відкривши карту, починає будувати NavMesh і не встигає: збережені недобудовані тайли гра потім
        # не перебудовує (RuntimeGeneration=Dynamic), і патрульні лишаються без шляху. Тому, як і build_district_map.py,
        # прибираємо RecastNavMesh перед збереженням: гра створить і збудує його сама за NavMeshBoundsVolume.
        for actor in actors.get_all_level_actors():
            if isinstance(actor, unreal.RecastNavMesh):
                actors.destroy_actor(actor)
        level.save_current_level()
    unreal.log("apply_terrain_material: changed %d: %s" % (len(changed), ", ".join(changed)))


if __name__ == "__main__":
    main()
