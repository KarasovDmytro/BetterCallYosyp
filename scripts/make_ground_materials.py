"""Builds the ground materials: grass, dirt road (with roadside edges) and a standalone roadside mix.

Imports Art/Textures/Ground/T_YosypGroundNoise.png (scripts/generate_ground_textures.py) and creates in /Game/Materials/Ground/:
  M_YosypGround         - master material, world-aligned (no UV seams, tiles the same on any slab size)
  MI_YosypGrass         - Mode 0: grass with lighter/darker patches, colour noise, dry spots
  MI_YosypDirtRoad      - Mode 1: dirt road with two ruts, a grassy hump, pebbles and puddles; its long edges
                          fade into grass with a noisy border (the roadside), so no extra strips are needed.
                          Ruts run along the longer side of the object (works for X- and Y-long road slabs).
  MI_YosypRoadside      - Mode 2: patchy dirt-and-grass mix for separate verge strips or trodden yards.
Colours and sizes are material parameters: tune them in the instances, no need to rerun this script.

Run with the editor closed:  ./scripts/run-editor-python.sh scripts/make_ground_materials.py
Recreates the master and the instances each run (assets are new and owned by this script).
"""
import os

import unreal

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEX_SRC = os.path.join(REPO_ROOT, "Art", "Textures", "Ground", "T_YosypGroundNoise.png")
DEST = "/Game/Materials/Ground"
TEX_PATH = DEST + "/T_YosypGroundNoise"
MASTER_PATH = DEST + "/M_YosypGround"

assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary

# Parameter defaults (linear colours). Grass is close to the old flat MI_Grass, so the map keeps its mood.
SCALARS = {
    "Mode": 0.0,              # 0 grass, 1 dirt road, 2 roadside mix
    "TileScale": 1.0,         # >1 = larger features
    "ColorNoise": 0.09,       # strength of the hue jitter in grass
    "DryAmount": 0.55,        # how much of the grass turns yellow-dry in patches
    "RutOffset": 0.36,        # rut distance from the road centre, fraction of the half width
    "RutWidth": 0.16,
    "PuddleAmount": 0.5,      # 0 = dry road, 1 = many puddles
    "PebbleAmount": 0.5,
    "VergeWidth": 0.32,       # fraction of the half width at each road edge that fades into grass
}
VECTORS = {
    "GrassDark": (0.06, 0.13, 0.035),
    "GrassLight": (0.22, 0.36, 0.08),
    "GrassDry": (0.42, 0.38, 0.13),
    "DirtDark": (0.15, 0.095, 0.05),
    "DirtLight": (0.36, 0.25, 0.14),
    "PebbleColor": (0.26, 0.24, 0.21),
    "PuddleColor": (0.07, 0.06, 0.045),
}
INSTANCES = (
    ("MI_YosypGrass", {"Mode": 0.0}),
    ("MI_YosypDirtRoad", {"Mode": 1.0}),
    ("MI_YosypRoadside", {"Mode": 2.0}),
)

# HLSL of the Custom node. Units are centimetres; returns float4(base colour, roughness).
HLSL = r"""
#define N(uv) Texture2DSample(Noise, NoiseSampler, (uv))
float ts = max(TileScale, 0.05);
float2 w = WorldPos.xy / ts;

float4 n1 = N(w / 420.0);            // grain, 4 m
float4 n2 = N(w / 2600.0 + 0.37);    // big light/dark patches, 26 m
float4 n3 = N(w / 95.0 + 0.11);      // speckle, 1 m
float4 n4 = N(w / 1100.0 + 0.71);    // dry patches, 11 m

// ---- Grass: patches, colour noise, dry spots, blade speckle.
float patch = saturate(n2.g * 1.25 - 0.12 + (n1.r - 0.5) * 0.45);
float3 grass = lerp(GrassDark, GrassLight, patch);
float dry = smoothstep(0.58, 0.80, n4.g * 0.85 + n1.r * 0.25) * DryAmount;
grass = lerp(grass, GrassDry, dry);
grass += (float3(n1.b, n1.r, n3.g) - 0.5) * ColorNoise * float3(0.8, 1.0, 0.5);
grass *= 0.82 + 0.36 * n3.b;
grass = max(grass, 0.0);
if (Mode < 0.5)
{
    return float4(grass, 0.93);
}

// ---- Dirt base, shared by road and roadside.
float3 dirt = lerp(DirtDark, DirtLight, saturate(n1.g * 0.55 + n2.r * 0.45));
dirt *= 0.88 + 0.24 * n3.r;
float4 pn = N(w / 600.0 + 0.23);                                // cells ~15 cm: pebbles 2-5 cm
// Fewer, in loose clusters (n2), varied size and shade.
float pebbleTh = 0.90 - 0.10 * PebbleAmount - 0.06 * n2.b;
float pebble = smoothstep(pebbleTh, pebbleTh + 0.025, pn.a) * smoothstep(0.25, 0.6, n1.g);
float3 pebbleCol = PebbleColor * (0.7 + 0.5 * pn.r) * lerp(float3(1.0, 0.95, 0.9), float3(0.92, 0.95, 1.0), n3.g);

if (Mode > 1.5)
{
    // ---- Roadside mix: clumps of grass on trodden dirt.
    float mixv = smoothstep(0.50, 0.66, n1.r * 0.45 + n2.g * 0.30 + n3.b * 0.35);
    float3 c = lerp(dirt, grass, mixv);
    c = lerp(c, pebbleCol, pebble * (1.0 - mixv));
    return float4(c, lerp(0.92, 0.95, mixv));
}

// ---- Dirt road: road space (x along the road, t across it, -1..1).
float2 local = (WorldPos.xy - ObjPos.xy);
bool alongX = ObjBounds.x >= ObjBounds.y;
float along = (alongX ? local.x : local.y) / ts;
float halfW = max(0.5 * (alongX ? ObjBounds.y : ObjBounds.x), 1.0);
float t = (alongX ? local.y : local.x) / halfW;
float2 r = float2(along, t * halfW / ts);              // road-aligned centimetres

float wob = (N(float2(along / 1800.0, 0.27)).g - 0.5) * 0.16;   // ruts meander a little
float tc = t + wob;
float rutD = abs(abs(tc) - RutOffset);
float rut = 1.0 - smoothstep(RutWidth * 0.25, RutWidth, rutD);
float rutStreak = N(float2(r.x / 160.0, r.y / 30.0) + 0.5).r;    // tyre streaks along the ruts
dirt = lerp(dirt, dirt * (0.58 + 0.18 * rutStreak), rut);

// Grassy hump between the ruts.
float hump = (1.0 - smoothstep(0.06, 0.17, abs(tc))) * smoothstep(0.35, 0.65, n1.a * 0.5 + n3.b * 0.5);
dirt = lerp(dirt, grass * 0.85, hump * 0.75);

// Pebbles (fewer in the ruts, where wheels pushed them aside).
dirt = lerp(dirt, pebbleCol, pebble * (1.0 - rut * 0.8));

// Puddles: mostly in the ruts and in low spots.
float pudN = N(float2(r.x / 900.0, r.y / 500.0) + 0.61).g;
float pudV = pudN * 0.85 + rut * 0.18 * pudN + PuddleAmount * 0.2 - 0.1;
float pud = smoothstep(0.65, 0.71, pudV);
float3 c = lerp(dirt, PuddleColor + dirt * 0.25, pud);
float rough = lerp(0.9, 0.06, pud);
// Wet rim around puddles.
float rim = smoothstep(0.58, 0.66, pudV) * (1.0 - pud);
c *= 1.0 - 0.3 * rim;
rough = lerp(rough, 0.55, rim);

// Roadside: the outer edges fade into grass along a ragged border with tufts.
// v: 0 at the inner border of the verge, 1 at the road edge; grass grows in clumps, denser towards the edge.
float v = saturate((abs(t) - (1.0 - VergeWidth)) / max(VergeWidth, 0.01));
float clump = n3.b * 0.45 + n1.r * 0.35 + N(float2(r.x / 300.0, 0.53)).g * 0.2;
float verge = smoothstep(0.30, 0.70, v + (clump - 0.5) * 0.8);
c = lerp(c, grass, verge);
rough = lerp(rough, 0.93, verge);
return float4(c, rough);
"""


def fail(msg):
    unreal.log_error("make_ground_materials: " + msg)
    raise RuntimeError(msg)


def import_texture():
    if not os.path.exists(TEX_SRC):
        fail("missing %s: run scripts/generate_ground_textures.py first" % TEX_SRC)
    task = unreal.AssetImportTask()
    task.filename = TEX_SRC
    task.destination_path = DEST
    task.destination_name = "T_YosypGroundNoise"
    task.replace_existing = True
    task.automated = True
    task.save = False
    asset_tools.import_asset_tasks([task])
    tex = unreal.load_asset(TEX_PATH)
    if not tex:
        fail("texture import failed")
    tex.set_editor_property("srgb", False)  # masks, not colour
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP)
    tex.set_editor_property("address_y", unreal.TextureAddress.TA_WRAP)
    assets.save_asset(TEX_PATH, only_if_is_dirty=False)
    return tex


def build_master(tex):
    if assets.does_asset_exist(MASTER_PATH):
        mat = unreal.load_asset(MASTER_PATH)
    else:
        mat = asset_tools.create_asset("M_YosypGround", DEST, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        fail("cannot create " + MASTER_PATH)
    mel.delete_all_material_expressions(mat)

    custom = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 0)
    custom.set_editor_property("code", HLSL)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    custom.set_editor_property("description", "YosypGround")

    sources = []  # (input name, expression)
    noise = mel.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, -900, -600)
    noise.set_editor_property("parameter_name", "Noise")
    noise.set_editor_property("texture", tex)
    noise.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    sources.append(("Noise", noise))
    sources.append(("WorldPos", mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -900, -480)))
    sources.append(("ObjPos", mel.create_material_expression(mat, unreal.MaterialExpressionObjectPositionWS, -900, -400)))
    sources.append(("ObjBounds", mel.create_material_expression(mat, unreal.MaterialExpressionObjectBounds, -900, -320)))
    y = -240
    for name, value in SCALARS.items():
        p = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, y)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", value)
        sources.append((name, p))
        y += 70
    for name, rgb in VECTORS.items():
        p = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, y)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        sources.append((name, p))
        y += 110

    inputs = []
    for name, _ in sources:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", name)
        inputs.append(ci)
    custom.set_editor_property("inputs", inputs)
    for name, expr in sources:
        out = "RGB" if isinstance(expr, unreal.MaterialExpressionVectorParameter) else ""
        if not mel.connect_material_expressions(expr, out, custom, name):
            fail("cannot connect " + name)

    rgb = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, 0, -60)
    rgb.set_editor_property("r", True)
    rgb.set_editor_property("g", True)
    rgb.set_editor_property("b", True)
    rgb.set_editor_property("a", False)
    alpha = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, 0, 80)
    for ch in ("r", "g", "b"):
        alpha.set_editor_property(ch, False)
    alpha.set_editor_property("a", True)
    mel.connect_material_expressions(custom, "", rgb, "")
    mel.connect_material_expressions(custom, "", alpha, "")
    mel.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(alpha, "", unreal.MaterialProperty.MP_ROUGHNESS)

    mel.recompile_material(mat)
    assets.save_asset(MASTER_PATH, only_if_is_dirty=False)
    return mat


def build_instances(master):
    for name, overrides in INSTANCES:
        path = "%s/%s" % (DEST, name)
        mi = unreal.load_asset(path) if assets.does_asset_exist(path) else asset_tools.create_asset(
            name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        if not mi:
            fail("cannot create " + path)
        mel.set_material_instance_parent(mi, master)
        mel.clear_all_material_instance_parameters(mi)
        for param, value in overrides.items():
            mel.set_material_instance_scalar_parameter_value(mi, param, value)
        mel.update_material_instance(mi)
        assets.save_asset(path, only_if_is_dirty=False)


def main():
    tex = import_texture()
    master = build_master(tex)
    build_instances(master)
    unreal.log("make_ground_materials: done (%s + %d instances)" % (MASTER_PATH, len(INSTANCES)))


if __name__ == "__main__":
    main()
