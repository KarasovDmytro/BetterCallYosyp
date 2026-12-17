"""Generates 512x512 procedural PNG textures for the weathered starting Shack in Art/Textures/.

Uses only numpy and Pillow (deterministic RNG).
Run:
  python scripts/generate_textures.py
"""
import os
import numpy as np
from PIL import Image

SIZE = 512
REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(REPO_ROOT, "Art", "Textures")


def tileable_fbm(rng, size=SIZE, octaves=(4, 8, 16, 32, 64), weights=(0.40, 0.28, 0.16, 0.10, 0.06)):
    """Generates smooth multi-octave tileable 2D value noise in [0, 1]."""
    acc = np.zeros((size, size), dtype=np.float32)
    ys = np.arange(size, dtype=np.float32) / size
    xs = np.arange(size, dtype=np.float32) / size
    for freq, w in zip(octaves, weights):
        grid = rng.uniform(0.0, 1.0, size=(freq, freq)).astype(np.float32)
        gx = xs * freq
        gy = ys * freq
        x0 = np.floor(gx).astype(np.int32) % freq
        y0 = np.floor(gy).astype(np.int32) % freq
        x1 = (x0 + 1) % freq
        y1 = (y0 + 1) % freq
        fx = (gx - np.floor(gx))
        fy = (gy - np.floor(gy))
        fx = fx * fx * (3.0 - 2.0 * fx)
        fy = fy * fy * (3.0 - 2.0 * fy)
        top = grid[np.ix_(y0, x0)] * (1.0 - fx[None, :]) + grid[np.ix_(y0, x1)] * fx[None, :]
        bot = grid[np.ix_(y1, x0)] * (1.0 - fx[None, :]) + grid[np.ix_(y1, x1)] * fx[None, :]
        acc += w * (top * (1.0 - fy[:, None]) + bot * fy[:, None])
    acc = (acc - acc.min()) / max(1e-6, float(acc.max() - acc.min()))
    return acc


def gen_wall_weathered():
    rng = np.random.default_rng(1001)
    n_broad = tileable_fbm(rng, octaves=(4, 8, 16, 32), weights=(0.45, 0.30, 0.15, 0.10))
    n_fine = tileable_fbm(rng, octaves=(16, 32, 64, 128), weights=(0.35, 0.30, 0.20, 0.15))

    y = np.linspace(0.0, 1.0, SIZE, dtype=np.float32)[:, None]
    x = np.linspace(0.0, 1.0, SIZE, dtype=np.float32)[None, :]

    # Base aged warm-grey rural whitewash plaster.
    img = np.zeros((SIZE, SIZE, 3), dtype=np.float32)
    base = np.array([0.69, 0.66, 0.58], dtype=np.float32)
    img[:] = base[None, None, :] * (0.86 + 0.24 * n_broad[:, :, None]) + (n_fine[:, :, None] - 0.5) * 0.08

    # Subtle vertical water-leak streaks from top (V=0).
    streak_1d = rng.uniform(0.0, 1.0, size=64).astype(np.float32)
    xs_idx = (np.arange(SIZE) * 64 / SIZE)
    s0 = np.floor(xs_idx).astype(np.int32) % 64
    s1 = (s0 + 1) % 64
    sf = xs_idx - np.floor(xs_idx)
    streaks = (streak_1d[s0] * (1.0 - sf) + streak_1d[s1] * sf)[None, :]
    leak_mask = np.clip((streaks - 0.55) * 2.2, 0.0, 1.0) * np.exp(-y * 3.8)
    img -= leak_mask[:, :, None] * np.array([0.16, 0.15, 0.12], dtype=np.float32)

    # Damp/grime gradient along bottom (V=1) + organic greenish-brown mold/damp stains.
    bottom_damp = np.clip((y - 0.58) / 0.42, 0.0, 1.0) ** 1.35 * (0.55 + 0.45 * n_broad)
    stain_mask = np.clip((n_broad - 0.66) * 3.2, 0.0, 1.0) * (0.35 + 0.65 * y)
    damp_total = np.clip(bottom_damp * 0.72 + stain_mask * 0.48, 0.0, 0.85)
    damp_col = np.array([0.31, 0.33, 0.24], dtype=np.float32)
    img = img * (1.0 - damp_total[:, :, None]) + damp_col[None, None, :] * damp_total[:, :, None]

    # Exposed worn clay/brick peeling patches.
    peel = np.clip((n_broad * 0.65 + n_fine * 0.35 - 0.74) * 8.0, 0.0, 1.0)
    clay_col = np.array([0.46, 0.27, 0.19], dtype=np.float32)
    img = img * (1.0 - peel[:, :, None] * 0.85) + clay_col[None, None, :] * (peel[:, :, None] * 0.85)

    # Jagged plaster cracks.
    for _ in range(14):
        cx = float(rng.uniform(0.08, 0.92))
        cy = float(rng.uniform(0.10, 0.90))
        ang = float(rng.uniform(0.0, 2.0 * np.pi))
        steps = int(rng.integers(35, 95))
        for _s in range(steps):
            ang += float(rng.normal(0.0, 0.25))
            cx = (cx + 0.0045 * np.cos(ang)) % 1.0
            cy = np.clip(cy + 0.0045 * np.sin(ang), 0.01, 0.99)
            px = int(cx * (SIZE - 1))
            py = int(cy * (SIZE - 1))
            img[max(0, py - 1) : min(SIZE, py + 2), max(0, px - 1) : min(SIZE, px + 2)] *= 0.48

    return np.clip(img * 255.0, 0, 255).astype(np.uint8)


def gen_floor_old_wood():
    rng = np.random.default_rng(1002)
    n_grain = tileable_fbm(rng, octaves=(4, 16, 64, 128), weights=(0.30, 0.30, 0.25, 0.15))
    n_wear = tileable_fbm(rng, octaves=(4, 8, 16), weights=(0.55, 0.30, 0.15))

    # Elongate grain horizontally along planks.
    grain_stretched = np.roll(n_grain, 2, axis=1) * 0.5 + n_grain * 0.5
    plank_count = 8
    plank_h = SIZE // plank_count
    img = np.zeros((SIZE, SIZE, 3), dtype=np.float32)

    for p in range(plank_count):
        y0 = p * plank_h
        y1 = SIZE if p == plank_count - 1 else (p + 1) * plank_h
        tint = np.array([
            rng.uniform(0.32, 0.43),
            rng.uniform(0.21, 0.29),
            rng.uniform(0.12, 0.18),
        ], dtype=np.float32)
        shift_x = int(rng.integers(0, SIZE))
        g = np.roll(grain_stretched[y0:y1, :], shift_x, axis=1)
        plank = tint[None, None, :] * (0.76 + 0.44 * g[:, :, None])
        # Horizontal seam at plank edge.
        plank[:2, :, :] *= 0.32
        plank[-2:, :, :] *= 0.45
        # Staggered vertical plank joint & iron nail dots.
        joint_x = (int(p * 173 + rng.integers(40, 120))) % SIZE
        for dx in range(-1, 2):
            plank[:, (joint_x + dx) % SIZE, :] *= 0.35
        for ny_off in (int((y1 - y0) * 0.28), int((y1 - y0) * 0.72)):
            for nx in ((joint_x - 10) % SIZE, (joint_x + 10) % SIZE):
                plank[max(0, ny_off - 2) : ny_off + 2, max(0, nx - 2) : min(SIZE, nx + 2)] = [0.10, 0.10, 0.11]
        img[y0:y1, :, :] = plank

    # Dusty/scuffed floor wear.
    scuff = np.clip((n_wear - 0.55) * 1.9, 0.0, 0.55)
    dust_col = np.array([0.24, 0.22, 0.18], dtype=np.float32)
    img = img * (1.0 - scuff[:, :, None]) + dust_col[None, None, :] * scuff[:, :, None]
    return np.clip(img * 255.0, 0, 255).astype(np.uint8)


def gen_rug_worn():
    rng = np.random.default_rng(1003)
    n_wear = tileable_fbm(rng, octaves=(4, 8, 16, 32), weights=(0.45, 0.30, 0.15, 0.10))
    coords = np.linspace(0.0, 1.0, SIZE, dtype=np.float32)
    y, x = np.meshgrid(coords, coords, indexing="ij")

    # Woven thread micro-texture.
    weave = 0.90 + 0.10 * np.sin(np.arange(SIZE)[:, None] * 1.6) * np.cos(np.arange(SIZE)[None, :] * 1.6)
    cream = np.array([0.58, 0.52, 0.42], dtype=np.float32)
    burgundy = np.array([0.44, 0.14, 0.13], dtype=np.float32)
    ochre = np.array([0.58, 0.40, 0.15], dtype=np.float32)
    olive = np.array([0.25, 0.31, 0.19], dtype=np.float32)

    img = np.ones((SIZE, SIZE, 3), dtype=np.float32) * cream[None, None, :]

    # Border & traditional village runner stripes.
    border = (np.abs(y - 0.5) > 0.42) | (np.abs(x - 0.5) > 0.43)
    inner_band = (np.abs(y - 0.5) > 0.33) & (np.abs(y - 0.5) <= 0.39)
    mid_band = (np.abs(y - 0.5) > 0.16) & (np.abs(y - 0.5) <= 0.22)
    center_medallion = (np.abs(x - 0.5) * 1.1 + np.abs(y - 0.5) * 1.3) < 0.24

    img[border] = burgundy
    img[inner_band] = olive
    img[mid_band] = ochre
    img[center_medallion] = burgundy

    # Diamond folk motif along middle bands.
    diamonds = ((np.abs((x * 10.0) % 1.0 - 0.5) + np.abs((y * 10.0) % 1.0 - 0.5)) < 0.28) & (np.abs(y - 0.5) < 0.30) & (~center_medallion)
    img[diamonds] = ochre

    # Heavy center foot-traffic fading + grime speckles.
    center_fade = np.exp(-((x - 0.5) ** 2 / 0.10 + (y - 0.5) ** 2 / 0.14)) * 0.42
    wear_mask = np.clip(center_fade + (n_wear - 0.5) * 0.35, 0.0, 0.65)
    worn_col = np.array([0.36, 0.33, 0.27], dtype=np.float32)
    img = img * weave[:, :, None] * (1.0 - wear_mask[:, :, None]) + worn_col[None, None, :] * wear_mask[:, :, None]
    return np.clip(img * 255.0, 0, 255).astype(np.uint8)


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    specs = (
        ("T_ShackWallWeathered.png", gen_wall_weathered),
        ("T_ShackFloorOldWood.png", gen_floor_old_wood),
        ("T_ShackRugWorn.png", gen_rug_worn),
    )
    for fn, gen in specs:
        arr = gen()
        path = os.path.join(OUT_DIR, fn)
        Image.fromarray(arr, mode="RGB").save(path)
        print("generated %-26s %dx%d (%d bytes)" % (fn, SIZE, SIZE, os.path.getsize(path)))


if __name__ == "__main__":
    main()
