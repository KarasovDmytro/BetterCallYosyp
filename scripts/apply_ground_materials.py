"""Puts the ground materials (scripts/make_ground_materials.py) on L_Prototype's ground and road slabs.

Only touches the actors listed below, and only a slot that still has the old flat material (MI_Grass / MI_Asphalt),
so running it twice, or after someone picked another material by hand, changes nothing. MI_Grass on other actors
(cellar jars, the mound) stays.

Writes Content/Maps/L_Prototype.umap: lock it first (git lfs lock), editor closed:
  ./scripts/run-editor-python.sh scripts/apply_ground_materials.py
Re-run after scripts/build_district_map.py rebuilds the slabs.
"""
import unreal

MAP = "/Game/Maps/L_Prototype"
GRASS = "/Game/Materials/Ground/MI_YosypGrass"
ROAD = "/Game/Materials/Ground/MI_YosypDirtRoad"

# actor label -> (old material name, new material path)
TARGETS = {
    "Ground": ("MI_Grass", GRASS),
    "District_Ground_East": ("MI_Grass", GRASS),
    "District_Ground_CellarSouth": ("MI_Grass", GRASS),
    "District_Ground_CellarNorth": ("MI_Grass", GRASS),
    "District_Road_Central": ("MI_Asphalt", ROAD),
    "District_Road_MarketAve": ("MI_Asphalt", ROAD),
    "District_Road_ResidentialLane": ("MI_Asphalt", ROAD),
    "District_Road_EscapeAlley": ("MI_Asphalt", ROAD),
}


def main():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level.load_level(MAP):
        raise RuntimeError("cannot load " + MAP)
    materials = {path: unreal.load_asset(path) for path in (GRASS, ROAD)}
    for path, mat in materials.items():
        if not mat:
            raise RuntimeError("missing %s: run scripts/make_ground_materials.py first" % path)

    changed, already, missing = [], [], set(TARGETS)
    for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        label = actor.get_actor_label()
        if label not in TARGETS:
            continue
        missing.discard(label)
        old_name, new_path = TARGETS[label]
        comp = actor.get_component_by_class(unreal.StaticMeshComponent)
        current = comp.get_material(0) if comp else None
        current_name = current.get_name() if current else None
        if current_name == old_name:
            comp.set_material(0, materials[new_path])
            changed.append(label)
        else:
            already.append("%s (%s)" % (label, current_name))

    for label in sorted(missing):
        unreal.log_warning("apply_ground_materials: actor %s not found on the map" % label)
    if changed:
        # Редактор, відкривши карту, починає будувати NavMesh і не встигає: збережені недобудовані тайли гра потім
        # не перебудовує (RuntimeGeneration=Dynamic), і патрульні лишаються без шляху. Тому, як і build_district_map.py,
        # прибираємо RecastNavMesh перед збереженням: гра створить і збудує його сама за NavMeshBoundsVolume.
        actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        for actor in actors.get_all_level_actors():
            if isinstance(actor, unreal.RecastNavMesh):
                actors.destroy_actor(actor)
        level.save_current_level()
    unreal.log("apply_ground_materials: changed %d: %s" % (len(changed), ", ".join(changed)))
    unreal.log("apply_ground_materials: left as is %d: %s" % (len(already), ", ".join(already)))


if __name__ == "__main__":
    main()
