"""Builds the terrain material: grass and the road network in one world-space material, so roads have no slab seams.

Every pixel of the ground and of the road slabs computes the distance to the nearest road (rounded boxes from
MPC_YosypRoads, smooth-merged at junctions), so the same colour comes out on both sides of a slab border: ruts run on
through, junctions get rounded corners, dead ends fade out. The road positions are read from the map's
District_Road_* slabs and written into the collection's defaults (rerun after moving or adding road slabs; the test
BetterCallYosyp.Art.RoadNetwork fails when the collection no longer matches the map).

Imports Art/Textures/Ground/T_YosypGroundNoise.png (scripts/generate_ground_textures.py) and creates in
/Game/Materials/Ground/:
  MPC_YosypRoads             - Road0..7 = (centre x, centre y, half length, half width) cm, RoadDir0..7 = (dir x, dir y)
  M_YosypTerrain             - master; road styles: 0 dirt, 1 gravel, 2 old asphalt, 3 cobblestones
  MI_YosypTerrain_Asphalt    - the map's look: grass + old asphalt with cracks, patches, potholes, a dirt shoulder
Put it on the map with scripts/apply_terrain_material.py.

Run with the editor closed:  ./scripts/run-editor-python.sh scripts/make_terrain_material.py
Does not save the map: it only reads the road slabs.
"""
import math
import os

import unreal

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEX_SRC = os.path.join(REPO_ROOT, "Art", "Textures", "Ground", "T_YosypGroundNoise.png")

DEST = "/Game/Materials/Ground"
TEX_PATH = DEST + "/T_YosypGroundNoise"
MASTER_PATH = DEST + "/M_YosypTerrain"
MPC_PATH = DEST + "/MPC_YosypRoads"
MAP = "/Game/Maps/L_Prototype"
ROAD_PREFIX = "District_Road_"
MAX_ROADS = 8

assets = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary

SCALARS = {
    "Style": 0.0,            # 0 dirt, 1 gravel, 2 asphalt, 3 cobble
    "TileScale": 1.0,
    "ColorNoise": 0.09,
    "DryAmount": 0.55,
    "RutOffset": 85.0,       # cm from the road centre line (track ~1.7 m)
    "RutWidth": 30.0,        # cm
    "PuddleAmount": 0.5,
    "PebbleAmount": 0.5,
    "VergeWidth": 35.0,      # cm inside the road edge where grass tufts grow in
    "ShoulderWidth": 45.0,   # cm outside the edge: trodden, darker strip that frames the road
    "EdgeNoise": 25.0,       # cm, how ragged the road edge is
    "Fillet": 150.0,         # cm, rounding of junction corners
}
VECTORS = {
    "GrassDark": (0.06, 0.13, 0.035),
    "GrassLight": (0.22, 0.36, 0.08),
    "GrassDry": (0.42, 0.38, 0.13),
    "RoadDark": (0.12, 0.075, 0.04),
    "RoadLight": (0.30, 0.20, 0.11),
    "ShoulderColor": (0.20, 0.14, 0.08),
    "PuddleColor": (0.07, 0.06, 0.045),
}
# Chosen look: old asphalt (17.12.2026). The master keeps the other styles (Style 0 dirt, 1 gravel, 3 cobble):
# to try one, add an instance here with that Style and its colours.
INSTANCES = (
    ("MI_YosypTerrain_Asphalt", {"Style": 2.0, "VergeWidth": 0.0, "ShoulderWidth": 70.0, "EdgeNoise": 18.0, "RutWidth": 40.0},
     {"RoadDark": (0.03, 0.03, 0.032), "RoadLight": (0.10, 0.095, 0.09), "ShoulderColor": (0.21, 0.15, 0.09)}),
)

HLSL = r"""
#define N(uv) Texture2DSample(Noise, NoiseSampler, (uv))
#define HASH(c) frac(sin(dot((c), float2(12.9898, 78.233))) * 43758.5453)
float ts = max(TileScale, 0.05);
float2 P = WorldPos.xy;
float2 w = P / ts;

float4 n1 = N(w / 420.0);            // grain, 4 m
float4 n2 = N(w / 2600.0 + 0.37);    // big patches, 26 m
float4 n3 = N(w / 95.0 + 0.11);      // speckle, 1 m
float4 n4 = N(w / 1100.0 + 0.71);    // dry patches, 11 m

// ---- Grass (same look as MI_YosypGrass).
float patch = saturate(n2.g * 1.25 - 0.12 + (n1.r - 0.5) * 0.45);
float3 grass = lerp(GrassDark, GrassLight, patch);
float dry = smoothstep(0.58, 0.80, n4.g * 0.85 + n1.r * 0.25) * DryAmount;
grass = lerp(grass, GrassDry, dry);
grass += (float3(n1.b, n1.r, n3.g) - 0.5) * ColorNoise * float3(0.8, 1.0, 0.5);
grass *= 0.82 + 0.36 * n3.b;
grass = max(grass, 0.0);

// ---- Road network: signed distance to the road edge (cm, < 0 inside), smooth-merged at junctions.
float4 R[8] = { R0, R1, R2, R3, R4, R5, R6, R7 };
float4 Dr[8] = { D0, D1, D2, D3, D4, D5, D6, D7 };
float k = max(Fillet, 1.0);
float D = 100000.0;
float bestSd = 100000.0;
float2 rl = float2(0.0, 0.0);   // (along, across) of the nearest road, cm, across with meander
float rut = 0.0;
[loop] for (int i = 0; i < 8; ++i)
{
    if (R[i].w <= 0.0)
    {
        continue;
    }
    float2 dir = normalize(Dr[i].xy + float2(1e-5, 0.0));
    float2 nrm = float2(-dir.y, dir.x);
    float2 q = P - R[i].xy;
    float a = dot(q, dir);
    float b = dot(q, nrm);
    float2 e = abs(float2(a, b)) - R[i].zw;
    float sd = length(max(e, 0.0)) + min(max(e.x, e.y), 0.0);
    float h = saturate(0.5 + 0.5 * (D - sd) / k);
    D = lerp(D, sd, h) - k * h * (1.0 - h);
    // Ruts of this road meander a little and fade out over its last 3 m (dead ends, entries into a junction).
    float wob = (N(float2(a / 1800.0 + i * 0.13, 0.27 + i * 0.31)).g - 0.5) * 0.3 * R[i].w;
    float tc = b + wob;
    float ri = 1.0 - smoothstep(RutWidth * 0.25, RutWidth, abs(abs(tc) - RutOffset));
    ri *= saturate((R[i].z - abs(a)) / 300.0);
    rut = max(rut, ri);
    if (sd < bestSd)
    {
        bestSd = sd;
        rl = float2(a, tc);
    }
}

float edgeN = (n3.b * 0.6 + n1.r * 0.4 - 0.5) * EdgeNoise;
float De = D + edgeN;                                   // ragged edge
if (De > ShoulderWidth + 5.0)
{
    return float4(grass, 0.93);
}
float road = 1.0 - smoothstep(-3.0, 3.0, De);
float v = saturate(1.0 + De / max(VergeWidth, 1.0));    // 0 deep inside .. 1 at the edge

// Shoulder: trodden darker grass with bare patches, frames the road.
float sh = 1.0 - smoothstep(0.0, max(ShoulderWidth, 1.0), De);
float bare = smoothstep(0.45, 0.70, sh * 0.85 + (n3.r - 0.5) * 0.7);
float3 outside = lerp(grass, lerp(grass * 0.62, ShoulderColor * (0.85 + 0.3 * n3.g), bare), sh);
float outsideRough = 0.93;

float3 base = lerp(RoadDark, RoadLight, saturate(n1.g * 0.55 + n2.r * 0.45));
base *= 0.88 + 0.24 * n3.r;
float4 pn = N(w / 600.0 + 0.23);
float pebbleTh = 0.90 - 0.10 * PebbleAmount - 0.06 * n2.b;
float pebble = smoothstep(pebbleTh, pebbleTh + 0.025, pn.a) * smoothstep(0.25, 0.6, n1.g);
float3 pebbleCol = lerp(RoadDark * 1.7, float3(0.17, 0.165, 0.155), 0.5) * (0.75 + 0.45 * pn.r);
float pudN = N(float2(rl.x / 900.0, rl.y / 500.0) + 0.61).g;
float pudV = pudN * 0.85 + rut * 0.18 * pudN + PuddleAmount * 0.2 - 0.1;
float pud = smoothstep(0.65, 0.71, pudV);
float rim = smoothstep(0.58, 0.66, pudV) * (1.0 - pud);
float clump = n3.b * 0.45 + n1.r * 0.35 + N(float2(rl.x / 300.0, 0.53)).g * 0.2;

float3 c;
float rough;
if (Style < 0.5)
{
    // ---- Dirt road: dark ruts with tyre streaks, grassy hump, pebbles, puddles in the ruts, tufts at the edge.
    float streak = N(float2(rl.x / 160.0, rl.y / 30.0) + 0.5).r;
    c = lerp(base, base * (0.55 + 0.18 * streak), rut);
    float hump = (1.0 - smoothstep(15.0, 40.0, abs(rl.y))) * smoothstep(0.35, 0.65, n1.a * 0.5 + n3.b * 0.5);
    c = lerp(c, grass * 0.8, hump * 0.7);
    c = lerp(c, pebbleCol, pebble * 0.7 * (1.0 - rut * 0.8));
    c = lerp(c, PuddleColor + c * 0.25, pud);
    rough = lerp(0.9, 0.06, pud);
    c *= 1.0 - 0.3 * rim;
    rough = lerp(rough, 0.55, rim);
    float tuft = smoothstep(0.45, 0.75, v + (clump - 0.5) * 0.8);
    c = lerp(c, grass * 0.9, tuft);
    rough = lerp(rough, 0.93, tuft);
}
else if (Style < 1.5)
{
    // ---- Gravel: dense small stones, compacted lighter wheel tracks, loose darker stones at the edges.
    float fine = N(w / 35.0 + 0.41).b;
    float fine2 = N(w / 13.0 + 0.77).r;
    float loose = 1.0 - rut * 0.75;
    c = base * (0.85 + 0.3 * n3.g);
    c = lerp(c, lerp(RoadDark, RoadLight, 0.55) * (0.95 + 0.1 * n1.r), rut * 0.7);   // compacted fines in the tracks
    c = lerp(c, RoadDark * (0.6 + 0.7 * fine), smoothstep(0.52, 0.60, fine) * loose * 0.85);
    c = lerp(c, RoadLight * (0.9 + 0.3 * fine2), smoothstep(0.62, 0.70, fine2) * loose * 0.6);
    c = lerp(c, RoadDark * 0.6, (1.0 - smoothstep(0.30, 0.66, fine2)) * loose * 0.35);
    c = lerp(c, pebbleCol * 1.1, pebble);
    c = lerp(c, RoadDark * 0.8, smoothstep(0.55, 1.0, v) * 0.5);
    c = lerp(c, PuddleColor + c * 0.3, pud);
    rough = lerp(0.88, 0.08, pud);
    c *= 1.0 - 0.25 * rim;
    float tuft = smoothstep(0.65, 0.85, v + (clump - 0.5) * 0.6);
    c = lerp(c, grass * 0.9, tuft);
    rough = lerp(rough, 0.93, tuft);
}
else if (Style < 2.5)
{
    // ---- Old asphalt: aggregate, weathered patches, polished tracks, cracks, repair patches, potholes, crumbly edge.
    float agg = N(w / 25.0 + 0.19).r;
    c = lerp(RoadDark, RoadLight, saturate(n2.g * 0.8 + n1.g * 0.3 - 0.1));
    c *= 0.85 + 0.3 * agg;
    c = lerp(c, c * 0.8, rut * 0.6);
    // Repair patches: some cells of a 2.2 x 1.4 m grid get a darker, newer rectangle.
    float2 pg = P / float2(260.0, 170.0) + 0.37;
    float2 pc = floor(pg);
    float2 pf = abs(frac(pg) - 0.5) + (float2(n3.r, n3.g) - 0.5) * 0.06;
    float2 psz = 0.18 + 0.22 * float2(HASH(pc + 3.1), HASH(pc + 5.7));
    float patchOn = step(HASH(pc), 0.07) * (1.0 - step(psz.x, pf.x)) * (1.0 - step(psz.y, pf.y));
    c = lerp(c, RoadDark * (0.9 + 0.2 * agg), patchOn);
    // Cracks: contour lines of a noise, only in worn areas and not on patches.
    float crackN = abs(N(w / 700.0 + 0.17).r - 0.5);
    float crack2 = abs(N(w / 260.0 + 0.53).g - 0.5);
    float crack = (1.0 - smoothstep(0.004, 0.011, crackN)) * smoothstep(0.42, 0.62, n4.r);
    crack = max(crack, (1.0 - smoothstep(0.005, 0.012, crack2)) * smoothstep(0.6, 0.9, v + n3.r * 0.3));
    crack *= 1.0 - patchOn;
    c = lerp(c, RoadDark * 0.35, crack);
    // Potholes with water.
    float hole = smoothstep(0.71, 0.74, pudV - 0.01);
    float holeRim = smoothstep(0.66, 0.71, pudV - 0.01) * (1.0 - hole);
    c = lerp(c, RoadDark * 0.5, holeRim * 0.6);
    c = lerp(c, PuddleColor + c * 0.2, hole);
    rough = lerp(lerp(0.78, 0.6, rut), 0.05, hole);
    // Crumbly edge: broken pieces over the dirt shoulder.
    float crumble = smoothstep(0.55, 0.75, v * 0.9 + (n3.b - 0.5) * 0.9);
    c = lerp(c, ShoulderColor * (0.8 + 0.3 * n3.g), crumble);
    rough = lerp(rough, 0.92, crumble);
}
else
{
    // ---- Cobblestones: staggered rows (world grid, so junctions match), rounded stones, dirt or grass in the joints.
    float2 sz = float2(24.0, 17.0);
    float2 g = P / sz;
    float row = floor(g.y);
    g.x += 0.5 * fmod(abs(row), 2.0);
    float2 cell = floor(g);
    float hs = HASH(cell);
    float hs2 = HASH(cell + 7.31);
    float2 f = (frac(g) - 0.5) * sz;
    float2 m = abs(f) - (sz * 0.5 - 2.0 - 1.2 * hs2) + 4.0;
    float stoneSd = length(max(m, 0.0)) + min(max(m.x, m.y), 0.0) - 4.0;
    float stone = 1.0 - smoothstep(-0.8, 0.8, stoneSd);
    float missing = step(hs2, 0.03 + 0.05 * v);
    stone *= 1.0 - missing;
    float3 stoneCol = lerp(RoadDark, RoadLight, hs * 0.8 + n1.g * 0.2);
    stoneCol *= lerp(float3(1.0, 0.97, 0.93), float3(0.93, 0.96, 1.0), hs2) * (0.85 + 0.25 * n3.r);
    stoneCol = lerp(stoneCol, stoneCol * 1.15 + 0.015, rut * 0.6);           // polished in the tracks
    stoneCol *= 1.0 - 0.25 * smoothstep(-3.0, 0.0, stoneSd);                 // darker rounded rims
    float joint = smoothstep(0.35, 0.75, v + (n3.b - 0.5) * 0.7);            // grass in the joints near the edges
    float3 gap = lerp(ShoulderColor * 0.4, grass * 0.7, max(joint, smoothstep(0.62, 0.8, n1.r)));
    c = lerp(gap, stoneCol, stone);
    rough = lerp(0.95, lerp(0.7, 0.5, rut), stone);
    float hole = pud * missing;
    c = lerp(c, PuddleColor + c * 0.2, hole);
    rough = lerp(rough, 0.06, hole);
}

c = lerp(outside, c, road);
rough = lerp(outsideRough, rough, road);
return float4(max(c, 0.0), rough);
"""


def fail(msg):
    unreal.log_error("make_terrain_material: " + msg)
    raise RuntimeError(msg)


def import_texture():
    # Already imported (and committed: LFS keeps it read-only until locked) - use it as is.
    if assets.does_asset_exist(TEX_PATH):
        return unreal.load_asset(TEX_PATH)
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


def read_roads():
    """Road slabs of the map as (centre x, centre y, half length, half width, dir x, dir y), cm."""
    if not unreal.EditorLoadingAndSavingUtils.load_map(MAP):
        fail("cannot load " + MAP)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    roads = []
    for actor in actors:
        label = actor.get_actor_label()
        if not label.startswith(ROAD_PREFIX) or not isinstance(actor, unreal.StaticMeshActor):
            continue
        comp = actor.static_mesh_component
        mesh = comp.static_mesh
        if not mesh:
            continue
        box = mesh.get_bounding_box()
        scale = comp.get_world_scale()
        ext_x = (box.max.x - box.min.x) * 0.5 * abs(scale.x)
        ext_y = (box.max.y - box.min.y) * 0.5 * abs(scale.y)
        origin, _ = actor.get_actor_bounds(False)
        yaw = math.radians(actor.get_actor_rotation().yaw)
        if ext_x >= ext_y:
            d = (math.cos(yaw), math.sin(yaw))
            half_len, half_w = ext_x, ext_y
        else:
            d = (-math.sin(yaw), math.cos(yaw))
            half_len, half_w = ext_y, ext_x
        roads.append((label, origin.x, origin.y, half_len, half_w, d[0], d[1]))
        unreal.log("make_terrain_material: %s centre (%.0f, %.0f) %.0f x %.0f cm, dir (%.2f, %.2f)"
                   % (label, origin.x, origin.y, half_len * 2, half_w * 2, d[0], d[1]))
    roads.sort()
    if not roads:
        fail("no %s* slabs on %s" % (ROAD_PREFIX, MAP))
    if len(roads) > MAX_ROADS:
        fail("%d road slabs, the material supports %d" % (len(roads), MAX_ROADS))
    return roads


def build_collection(roads):
    mpc = unreal.load_asset(MPC_PATH) if assets.does_asset_exist(MPC_PATH) else asset_tools.create_asset(
        "MPC_YosypRoads", DEST, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    if not mpc:
        fail("cannot create " + MPC_PATH)
    params = []
    for i in range(MAX_ROADS):
        r = roads[i] if i < len(roads) else None
        road = unreal.CollectionVectorParameter()
        road.set_editor_property("parameter_name", "Road%d" % i)
        road.set_editor_property("default_value", unreal.LinearColor(r[1], r[2], r[3], r[4]) if r else unreal.LinearColor(0, 0, 0, 0))
        params.append(road)
    for i in range(MAX_ROADS):
        r = roads[i] if i < len(roads) else None
        dirp = unreal.CollectionVectorParameter()
        dirp.set_editor_property("parameter_name", "RoadDir%d" % i)
        dirp.set_editor_property("default_value", unreal.LinearColor(r[5], r[6], 0, 0) if r else unreal.LinearColor(1, 0, 0, 0))
        params.append(dirp)
    mpc.set_editor_property("vector_parameters", params)
    assets.save_asset(MPC_PATH, only_if_is_dirty=False)
    return mpc


def build_master(mpc, tex):
    mat = unreal.load_asset(MASTER_PATH) if assets.does_asset_exist(MASTER_PATH) else asset_tools.create_asset(
        "M_YosypTerrain", DEST, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        fail("cannot create " + MASTER_PATH)
    mel.delete_all_material_expressions(mat)

    custom = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -300, 0)
    custom.set_editor_property("code", HLSL)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    custom.set_editor_property("description", "YosypTerrain")

    sources = []
    noise = mel.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, -1200, -900)
    noise.set_editor_property("parameter_name", "Noise")
    noise.set_editor_property("texture", tex)
    noise.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    sources.append(("Noise", noise))
    sources.append(("WorldPos", mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1200, -780)))
    y = -700
    for prefix, pname in (("R", "Road"), ("D", "RoadDir")):
        for i in range(MAX_ROADS):
            p = mel.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -1200, y)
            p.set_editor_property("collection", mpc)
            p.set_editor_property("parameter_name", "%s%d" % (pname, i))
            sources.append(("%s%d" % (prefix, i), p))
            y += 60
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
    for ch, on in (("r", True), ("g", True), ("b", True), ("a", False)):
        rgb.set_editor_property(ch, on)
    alpha = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, 0, 80)
    for ch, on in (("r", False), ("g", False), ("b", False), ("a", True)):
        alpha.set_editor_property(ch, on)
    mel.connect_material_expressions(custom, "", rgb, "")
    mel.connect_material_expressions(custom, "", alpha, "")
    mel.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(alpha, "", unreal.MaterialProperty.MP_ROUGHNESS)

    mel.recompile_material(mat)
    assets.save_asset(MASTER_PATH, only_if_is_dirty=False)
    return mat


def build_instances(master):
    for name, scalars, vectors in INSTANCES:
        path = "%s/%s" % (DEST, name)
        mi = unreal.load_asset(path) if assets.does_asset_exist(path) else asset_tools.create_asset(
            name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        if not mi:
            fail("cannot create " + path)
        mel.set_material_instance_parent(mi, master)
        mel.clear_all_material_instance_parameters(mi)
        for param, value in scalars.items():
            mel.set_material_instance_scalar_parameter_value(mi, param, value)
        for param, rgb in vectors.items():
            mel.set_material_instance_vector_parameter_value(mi, param, unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        mel.update_material_instance(mi)
        assets.save_asset(path, only_if_is_dirty=False)


def main():
    tex = import_texture()
    roads = read_roads()
    mpc = build_collection(roads)
    master = build_master(mpc, tex)
    build_instances(master)
    unreal.log("make_terrain_material: done (%d roads, %d instances)" % (len(roads), len(INSTANCES)))


if __name__ == "__main__":
    main()
