"""Generates the tileable noise texture for the ground materials (grass, dirt road, roadside).

Output: Art/Textures/Ground/T_YosypGroundNoise.png, 1024x1024 RGBA, linear masks (not colour):
  R - fine fbm noise (colour noise, dirt grain, edge wobble)
  G - soft blobby fbm (light/dark patches, puddle shapes)
  B - high-frequency speckle (grass blades, dirt crumbs)
  A - cellular spots (pebbles, dry grass patches)
Colours live in the material (M_YosypTerrain parameters), so the look is tuned without regenerating.

Deterministic (fixed seed). Needs numpy + Pillow:
  uv run --with numpy --with pillow python scripts/generate_ground_textures.py
Then import and build the material: ./scripts/run-editor-python.sh scripts/make_terrain_material.py
"""
import os

import numpy as np
from PIL import Image

SIZE = 1024
SEED = 1701
REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(REPO_ROOT, "Art", "Textures", "Ground")


def value_noise(rng, freq, size=SIZE):
    """Tileable smooth value noise in [0, 1] with `freq` cells per tile."""
    grid = rng.uniform(0.0, 1.0, size=(freq, freq)).astype(np.float32)
    coords = np.arange(size, dtype=np.float32) / size * freq
    i0 = np.floor(coords).astype(np.int32) % freq
    i1 = (i0 + 1) % freq
    f = coords - np.floor(coords)
    f = f * f * (3.0 - 2.0 * f)
    top = grid[np.ix_(i0, i0)] * (1.0 - f[None, :]) + grid[np.ix_(i0, i1)] * f[None, :]
    bot = grid[np.ix_(i1, i0)] * (1.0 - f[None, :]) + grid[np.ix_(i1, i1)] * f[None, :]
    return top * (1.0 - f[:, None]) + bot * f[:, None]


def fbm(rng, octaves, weights):
    acc = sum(w * value_noise(rng, o) for o, w in zip(octaves, weights))
    return normalize(acc)


def normalize(a):
    a = a - a.min()
    return a / max(1e-6, float(a.max()))


def worley_spots(rng, cells, size=SIZE):
    """Tileable cellular noise: 1 at feature points, falling to 0 between them (pebbles / patches)."""
    pts = (np.stack(np.meshgrid(np.arange(cells), np.arange(cells), indexing="ij"), -1)
           + rng.uniform(0.1, 0.9, size=(cells, cells, 2))) / cells  # (cells, cells, 2) in [0,1)
    pts = pts.reshape(-1, 2).astype(np.float32)
    radius = rng.uniform(0.35, 1.0, size=len(pts)).astype(np.float32)
    ys, xs = np.meshgrid(np.arange(size, dtype=np.float32) / size, np.arange(size, dtype=np.float32) / size, indexing="ij")
    best = np.full((size, size), 10.0, dtype=np.float32)
    for (py, px), r in zip(pts, radius):
        dy = np.abs(ys - py)
        dx = np.abs(xs - px)
        dy = np.minimum(dy, 1.0 - dy)
        dx = np.minimum(dx, 1.0 - dx)
        best = np.minimum(best, np.sqrt(dx * dx + dy * dy) * cells / r)
    return np.clip(1.0 - best, 0.0, 1.0)


def main():
    rng = np.random.default_rng(SEED)
    r = fbm(rng, (8, 16, 32, 64, 128), (0.30, 0.26, 0.20, 0.14, 0.10))
    g = fbm(rng, (3, 6, 12, 24), (0.45, 0.30, 0.17, 0.08))
    speck = fbm(rng, (128, 256, 512), (0.5, 0.3, 0.2))
    b = normalize(np.clip((speck - 0.5) * 2.2 + 0.5, 0.0, 1.0))
    a = worley_spots(rng, 40)

    rgba = np.stack([r, g, b, a], -1)
    img = Image.fromarray((rgba * 255.0 + 0.5).astype(np.uint8))
    os.makedirs(OUT_DIR, exist_ok=True)
    out = os.path.join(OUT_DIR, "T_YosypGroundNoise.png")
    img.save(out, optimize=True)
    print("wrote", out)


if __name__ == "__main__":
    main()
