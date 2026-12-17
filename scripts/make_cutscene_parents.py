"""Textures for Yosyp's parents in the prologue cutscene, recoloured from Paraska and Kolyan.

The parents have no models of their own yet, so the cutscene borrows Paraska's and Kolyan's meshes. To keep players
from mistaking them for the vendor and the client, their clothes get other colours (skin stays as is):
  mama  (Paraska): red headscarf and trim -> dark blue, brown coat -> grey-green;
  tato  (Kolyan):  blue overalls and stripes -> brown, red cap -> dark grey; his hair becomes grey (T_CutsceneTatoHair).

Two steps:
  uv run -q --with numpy --with pillow python scripts/make_cutscene_parents.py -> Art/Textures/Cutscene/*.png
  ./scripts/run-editor-python.sh scripts/make_cutscene_parents.py            -> /Game/Cutscene/T_Cutscene*
The cutscene (World/YosypPrologueCutscene.cpp) puts them on the bodies with a dynamic material instance.

The textures follow the UV layout of the source models: when T_Paraska_BaseColor or T_Kolyan_BaseColor changes (a
regenerated model), rerun both steps, or the parents' clothes come out as scrambled patches.
"""
import os

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(REPO, "Art", "Characters")
OUT = os.path.join(REPO, "Art", "Textures", "Cutscene")
DEST = "/Game/Cutscene"


def hsv(rgb):
    import numpy as np
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    mx, mn = rgb.max(-1), rgb.min(-1)
    d = mx - mn + 1e-6
    h = np.where(mx == r, ((g - b) / d) % 6, np.where(mx == g, (b - r) / d + 2, (r - g) / d + 4)) * 60.0
    s = np.where(mx > 0, (mx - mn) / (mx + 1e-6), 0)
    return h, s, mx


def recolor(rgb, mask, target, keep_shading=True):
    """Paints the masked pixels with the target colour, keeping their brightness pattern (embroidery, folds)."""
    import numpy as np
    _, _, v = hsv(rgb)
    ref = np.median(v[mask]) if mask.any() else 1.0
    shade = np.clip(v / max(ref, 1e-3), 0.55, 1.45)[..., None] if keep_shading else 1.0
    out = rgb.copy()
    out[mask] = np.clip(np.array(target)[None, :] * shade[mask], 0, 1)
    return out


def make_pngs():
    import numpy as np
    from PIL import Image
    os.makedirs(OUT, exist_ok=True)

    rgb = np.asarray(Image.open(os.path.join(SRC, "Paraska", "T_Paraska_BaseColor.png")).convert("RGB")) / 255.0
    h, s, v = hsv(rgb)
    skin = (h > 10) & (h < 40) & (s < 0.55) & (v > 0.72)
    red = ((h < 12) | (h > 340)) & (s > 0.45) & (v > 0.25) & ~skin
    brown = (h >= 12) & (h < 45) & (s > 0.35) & (v > 0.18) & (v < 0.72) & ~skin
    rgb = recolor(rgb, red, (0.16, 0.24, 0.48))
    rgb = recolor(rgb, brown, (0.30, 0.34, 0.30))
    Image.fromarray((rgb * 255).astype("uint8")).save(os.path.join(OUT, "T_CutsceneMama_BaseColor.png"))

    rgb = np.asarray(Image.open(os.path.join(SRC, "Kolyan", "T_Kolyan_BaseColor.png")).convert("RGB")) / 255.0
    h, s, v = hsv(rgb)
    blue = (h > 190) & (h < 250) & (s > 0.3)
    red = ((h < 12) | (h > 340)) & (s > 0.45) & (v > 0.25)
    rgb = recolor(rgb, blue, (0.40, 0.28, 0.17))
    rgb = recolor(rgb, red, (0.24, 0.25, 0.25))
    Image.fromarray((rgb * 255).astype("uint8")).save(os.path.join(OUT, "T_CutsceneTato_BaseColor.png"))

    Image.new("RGB", (16, 16), (150, 148, 142)).save(os.path.join(OUT, "T_CutsceneTatoHair.png"))
    print("make_cutscene_parents: textures in", OUT)


def import_pngs():
    import glob
    import unreal
    tasks = []
    for png in sorted(glob.glob(os.path.join(OUT, "*.png"))):
        task = unreal.AssetImportTask()
        task.filename = png
        task.destination_path = DEST
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for task in tasks:
        for path in task.imported_object_paths:
            tex = unreal.load_asset(path)
            tex.set_editor_property("srgb", True)
            unreal.EditorAssetLibrary.save_loaded_asset(tex)
            unreal.log("make_cutscene_parents: " + path)


try:
    import unreal  # noqa: F401
except ImportError:
    make_pngs()
else:
    import_pngs()
