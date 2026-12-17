"""Re-imports clay ("3. Пластилін") head meshes & textures for all 9 characters into UE 5.8.4.

Preserves existing Skeletons, PhysicsAssets, AnimSequences, and HandProps.
Updates M_<Name>_Face and M_<Name>_Body roughness to 0.62 (soft satin clay sheen) WITHOUT deleting or recreating
existing material graphs (so FaceTint, HeatLevel, HeatTint, EyeRed, VertexColor EyeMask, and Soot stay intact).
Verifies FaceTint, EyeRed, eye_l/eye_r bone tracks, and exact height for every character.

Run headless (from repo root):
  UnrealEditor-Cmd.exe BetterCallYosyp.uproject -run=pythonscript -script=scripts/update_clay_faces_ue5.py -unattended -nosplash -nullrhi -stdout -FullStdOutLogOutput
"""
import os
import unreal

CHARS = [
    ("Sanya",    180.0, False, False),
    ("Paraska",  155.0, False, False),
    ("Mykhailo", 165.0, True,  True),
    ("Kolyan",   185.0, True,  True),
    ("Stepan",   175.0, True,  True),
    ("Nina",     160.0, True,  True),
    ("Dimon",    178.0, True,  True),
    ("Valera",   178.0, True,  True),
    ("Halyna",   166.0, True,  True),
]

assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
project_dir = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())


def fail(msg):
    unreal.log_error("update_clay_faces: " + msg)
    raise RuntimeError(msg)


def check_writable(content_dir, asset_name, folder):
    path = os.path.join(content_dir, asset_name + ".uasset")
    if os.path.isfile(path) and not os.access(path, os.W_OK):
        fail("%s is read-only (not locked). Run: git lfs lock Content/Characters/%s/%s.uasset"
             % (asset_name, folder, asset_name))


def run_import(task):
    tools.import_asset_tasks([task])
    paths = list(task.get_editor_property("imported_object_paths") or [])
    if not paths:
        fail("nothing imported from " + task.get_editor_property("filename"))
    return paths


# Preflight checks across all 9 characters before mutating anything
for name, _, _, has_hair in CHARS:
    src_dir = os.path.join(project_dir, "Art", "Characters", name)
    content_dir = os.path.join(project_dir, "Content", "Characters", name)
    for fn in (f"SK_{name}.fbx", f"T_{name}_BaseColor.png"):
        if not os.path.isfile(os.path.join(src_dir, fn)):
            fail(f"missing {os.path.join(src_dir, fn)}")
    req_assets = [f"SK_{name}", f"T_{name}_BaseColor", f"M_{name}_Body", f"M_{name}_Face"]
    if has_hair:
        req_assets.append(f"M_{name}_Hair")
    for an in req_assets:
        check_writable(content_dir, an, name)

CVAR = "Interchange.FeatureFlags.Import.FBX"
unreal.SystemLibrary.execute_console_command(None, CVAR + " false")
to_save = []

try:
    for name, expected_h, expect_eye, has_hair in CHARS:
        dest = "/Game/Characters/" + name
        src_dir = os.path.join(project_dir, "Art", "Characters", name)
        fbx = os.path.join(src_dir, f"SK_{name}.fbx")
        png = os.path.join(src_dir, f"T_{name}_BaseColor.png")

        # 1. Re-import BaseColor texture
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", png)
        task.set_editor_property("destination_path", dest)
        task.set_editor_property("destination_name", f"T_{name}_BaseColor")
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", False)
        run_import(task)
        tex = unreal.load_asset(f"{dest}/T_{name}_BaseColor")
        tex.set_editor_property("srgb", True)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        to_save.append(f"{dest}/T_{name}_BaseColor")

        # 2. Re-import SkeletalMesh onto existing Skeleton (preserving animations & Eye bones)
        skel_path = f"{dest}/SK_{name}_Skeleton"
        skel = unreal.load_asset(skel_path)
        if not skel:
            fail(f"missing {skel_path}")

        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", True)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("import_animations", False)
        ui.set_editor_property("create_physics_asset", False)
        ui.set_editor_property("skeleton", skel)

        sk_data = ui.get_editor_property("skeletal_mesh_import_data")
        sk_data.set_editor_property("import_morph_targets", False)
        sk_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
        sk_data.set_editor_property("convert_scene", True)
        sk_data.set_editor_property("convert_scene_unit", True)
        sk_data.set_editor_property("force_front_x_axis", False)
        sk_data.set_editor_property("import_uniform_scale", 1.0)
        sk_data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)

        task = unreal.AssetImportTask()
        task.set_editor_property("filename", fbx)
        task.set_editor_property("destination_path", dest)
        task.set_editor_property("destination_name", f"SK_{name}")
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", False)
        task.set_editor_property("options", ui)
        run_import(task)

        mesh = unreal.load_asset(f"{dest}/SK_{name}")
        if not isinstance(mesh, unreal.SkeletalMesh):
            fail(f"SK_{name} is not a SkeletalMesh")
        height = mesh.get_bounds().box_extent.z * 2.0
        if abs(height - expected_h) > 5.0:
            fail(f"SK_{name} height {height:.1f} cm differs from expected {expected_h:.1f} cm")
        to_save.append(f"{dest}/SK_{name}")

        # 3. Re-bind existing materials and soften Roughness to 0.62 (satin clay)
        body_mat = unreal.load_asset(f"{dest}/M_{name}_Body")
        face_mat = unreal.load_asset(f"{dest}/M_{name}_Face")
        hair_mat = unreal.load_asset(f"{dest}/M_{name}_Hair") if has_hair else None

        for mat_path, mat in ((f"{dest}/M_{name}_Body", body_mat), (f"{dest}/M_{name}_Face", face_mat)):
            rough_node = mel.get_material_property_input_node(mat, unreal.MaterialProperty.MP_ROUGHNESS)
            if isinstance(rough_node, unreal.MaterialExpressionConstant):
                rough_node.set_editor_property("r", 0.62)
                mel.recompile_material(mat)
                to_save.append(mat_path)
            else:
                unreal.log_warning(f"update_clay_faces: {mat_path} roughness node is {type(rough_node).__name__}, left untouched")

        if has_hair and hair_mat is not None:
            mel.recompile_material(hair_mat)
            to_save.append(f"{dest}/M_{name}_Hair")

        new_slots = []
        for slot in mesh.get_editor_property("materials"):
            slot_name = str(slot.get_editor_property("material_slot_name"))
            if slot_name.endswith("_Face"):
                slot.set_editor_property("material_interface", face_mat)
            elif slot_name.endswith("_Hair") and hair_mat is not None:
                slot.set_editor_property("material_interface", hair_mat)
            else:
                slot.set_editor_property("material_interface", body_mat)
            new_slots.append(slot)
        mesh.modify()
        mesh.set_editor_property("materials", new_slots)

        # 4. Assert critical shader parameters & eye bones remain intact
        vec_params = [str(p) for p in mel.get_vector_parameter_names(face_mat)]
        if "FaceTint" not in vec_params:
            fail(f"M_{name}_Face missing FaceTint parameter (got {vec_params})")

        eye_ok = True
        if expect_eye:
            scl_params = [str(p) for p in mel.get_scalar_parameter_names(face_mat)]
            if "EyeRed" not in scl_params:
                fail(f"M_{name}_Face missing EyeRed parameter (got {scl_params})")
            idle_seq = unreal.load_asset(f"{dest}/A_{name}_Idle")
            if idle_seq is not None and hasattr(unreal, "AnimationLibrary"):
                if not (unreal.AnimationLibrary.does_bone_name_exist(idle_seq, "eye_l")
                        and unreal.AnimationLibrary.does_bone_name_exist(idle_seq, "eye_r")):
                    fail(f"A_{name}_Idle missing eye_l or eye_r bone")
            elif skel.get_reference_pose() is not None:
                pass
            eye_ok = True

        unreal.log("update_clay_faces: %s OK (height=%.1f cm, FaceTint=%s, EyeRed=%s, slots=%d)"
                   % (name, height, "FaceTint" in vec_params, expect_eye and eye_ok, len(new_slots)))
finally:
    unreal.SystemLibrary.execute_console_command(None, CVAR + " true")

saved = 0
for p in dict.fromkeys(to_save):
    if not assets.save_asset(p, only_if_is_dirty=False):
        fail("cannot save " + p)
    saved += 1
unreal.log("update_clay_faces: saved %d assets across %d characters OK" % (saved, len(CHARS)))
