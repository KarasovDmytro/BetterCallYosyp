"""Downloads free CC0 / Public Domain audio assets and converts them to 16-bit 44.1 kHz mono PCM WAVs in Art/Audio/.

Downloads & extracted archives are cached in Saved/AudioCache/ (gitignored).
Writes Art/Audio/CREDITS.md with exact source URLs and licenses.

Run:
  python scripts/fetch_cc0_audio.py
"""
import math
import os
import re
import sys
import urllib.parse
import urllib.request
import wave
import zipfile

import av
import numpy as np
import py7zr
import soundfile as sf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from generate_audio import gen_fermenter_loop

TARGET_SR = 44100
REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CACHE_DIR = os.path.join(REPO_ROOT, "Saved", "AudioCache")
OUT_DIR = os.path.join(REPO_ROOT, "Art", "Audio")
UA = {"User-Agent": "BetterCallYosypAudioFetch/1.0 (https://github.com/KarasovDmytro/BetterCallYosyp)"}

SOURCES = {
    "kenney_step_0": {
        "url": "https://raw.githubusercontent.com/Boyquotes/kenney-impact-sounds-for-godot/main/addons/kenney%20impact%20sounds/footstep_concrete_000.ogg",
        "license": "CC0 1.0 (Kenney Impact Sounds)",
        "page": "https://kenney.nl/assets/impact-sounds",
    },
    "kenney_step_1": {
        "url": "https://raw.githubusercontent.com/Boyquotes/kenney-impact-sounds-for-godot/main/addons/kenney%20impact%20sounds/footstep_concrete_001.ogg",
        "license": "CC0 1.0 (Kenney Impact Sounds)",
        "page": "https://kenney.nl/assets/impact-sounds",
    },
    "kenney_step_2": {
        "url": "https://raw.githubusercontent.com/Boyquotes/kenney-impact-sounds-for-godot/main/addons/kenney%20impact%20sounds/footstep_concrete_002.ogg",
        "license": "CC0 1.0 (Kenney Impact Sounds)",
        "page": "https://kenney.nl/assets/impact-sounds",
    },
    "kenney_step_3": {
        "url": "https://raw.githubusercontent.com/Boyquotes/kenney-impact-sounds-for-godot/main/addons/kenney%20impact%20sounds/footstep_concrete_003.ogg",
        "license": "CC0 1.0 (Kenney Impact Sounds)",
        "page": "https://kenney.nl/assets/impact-sounds",
    },
    "procedural_fermenter": {
        "url": "",
        "license": "Project original (CC0)",
        "page": "scripts/generate_audio.py",
    },
    "fantozzi_footsteps": {
        "url": "https://opengameart.org/sites/default/files/Fantozzi-footsteps.7z",
        "license": "CC0 1.0 (Fantozzi's Footsteps - OpenGameArt)",
        "page": "https://opengameart.org/content/fantozzis-footsteps-grasssand-stone",
    },
    "footsteps_pack": {
        "url": "https://opengameart.org/sites/default/files/footsteps.zip",
        "license": "CC0 1.0 (Footsteps leather/cloth/armor - OpenGameArt)",
        "page": "https://opengameart.org/content/footsteps-leather-cloth-armor",
    },
    "water_splash": {
        "url": "https://opengameart.org/sites/default/files/water-splash-slime-sfx.zip",
        "license": "CC0 1.0 (40 CC0 water/splash SFX - OpenGameArt)",
        "page": "https://opengameart.org/content/40-cc0-water-splash-slime-sfx",
    },
    "pouring_bottles": {
        "url": "https://upload.wikimedia.org/wikipedia/commons/3/30/Pouring_water_bottles.ogg",
        "license": "Public Domain (Wikimedia Commons)",
        "page": "https://commons.wikimedia.org/wiki/File:Pouring_water_bottles.ogg",
    },
    "pouring_wine": {
        "url": "https://upload.wikimedia.org/wikipedia/commons/7/7f/Pouring_wine.ogg",
        "license": "Public Domain (Wikimedia Commons)",
        "page": "https://commons.wikimedia.org/wiki/File:Pouring_wine.ogg",
    },
    "clink1": {
        "url": "https://opengameart.org/sites/default/files/clink1_0.wav",
        "license": "CC0 1.0 (Metal Impact Sounds - OpenGameArt)",
        "page": "https://opengameart.org/content/metal-impact-sounds",
    },
    "clink2": {
        "url": "https://opengameart.org/sites/default/files/clink2.wav",
        "license": "CC0 1.0 (Metal Impact Sounds - OpenGameArt)",
        "page": "https://opengameart.org/content/metal-impact-sounds",
    },
    "bong1": {
        "url": "https://opengameart.org/sites/default/files/bong1.wav",
        "license": "CC0 1.0 (Metal Impact Sounds - OpenGameArt)",
        "page": "https://opengameart.org/content/metal-impact-sounds",
    },
    "cash_register": {
        "url": "https://upload.wikimedia.org/wikipedia/commons/7/70/Cash_register.ogg",
        "license": "Public Domain (Wikimedia Commons)",
        "page": "https://commons.wikimedia.org/wiki/File:Cash_register.ogg",
    },
    "error_sfx": {
        "url": "https://opengameart.org/sites/default/files/error.ogg",
        "license": "CC0 1.0 (Error - OpenGameArt)",
        "page": "https://opengameart.org/content/error",
    },
    "air_whoosh": {
        "url": "https://opengameart.org/sites/default/files/whoosh2_0.wav",
        "license": "CC0 1.0 (Air Whoosh - OpenGameArt)",
        "page": "https://opengameart.org/content/air-whoosh",
    },
    "swoshes": {
        "url": "https://opengameart.org/sites/default/files/swoshes.7z",
        "license": "CC0 1.0 (Swishes/Whooshes by qubodup/Blender Foundation - OpenGameArt)",
        "page": "https://opengameart.org/content/swish-bamboo-stick-weapon-swhoshes",
    },
    "hits_punches": {
        "url": "https://opengameart.org/sites/default/files/independent_nu_ljudbank-hits_and_punches.7z",
        "license": "CC0 1.0 (37 hits/punches by Independent.nu - OpenGameArt)",
        "page": "https://opengameart.org/content/37-hitspunches",
    },
    "impacts_starninjas": {
        "url": "https://opengameart.org/sites/default/files/impact_-_starninjas.zip",
        "license": "CC0 1.0 (10 impact sounds - OpenGameArt)",
        "page": "https://opengameart.org/content/10-impactshield-blocks",
    },
    "whistle": {
        "url": "https://upload.wikimedia.org/wikipedia/commons/7/7d/218318_splicesound_referee-whistle-blow-gymnasium.wav",
        "license": "CC0 1.0 (splicesound via Wikimedia Commons)",
        "page": "https://commons.wikimedia.org/wiki/File:218318_splicesound_referee-whistle-blow-gymnasium.wav",
    },
    "bubbles_loop": {
        "url": "https://opengameart.org/sites/default/files/bubbles-loop1-amp.wav",
        "license": "CC0 1.0 (Bubble Sound Effects - OpenGameArt)",
        "page": "https://opengameart.org/content/bubble-sound-effects",
    },
    "boiling_cover": {
        "url": "https://opengameart.org/sites/default/files/cooking_with_cover_01.ogg",
        "license": "CC0 1.0 (Boiling Water Loops - OpenGameArt)",
        "page": "https://opengameart.org/content/boiling-water-loops",
    },
    "police_siren": {
        "url": "https://upload.wikimedia.org/wikipedia/commons/a/ae/American_police_siren_i.ogg",
        "license": "Public Domain (Wikimedia Commons)",
        "page": "https://commons.wikimedia.org/wiki/File:American_police_siren_i.ogg",
    },
    "crowded_pub": {
        "url": "https://opengameart.org/sites/default/files/crowded_pub_2025_1.ogg",
        "license": "CC0 1.0 (Crowded Pub - OpenGameArt)",
        "page": "https://opengameart.org/content/crowded-pub",
    },
    "mall_crowd": {
        "url": "https://upload.wikimedia.org/wikipedia/commons/d/d5/Shopping_mall_less_crowded.ogg",
        "license": "Public Domain (Wikimedia Commons)",
        "page": "https://commons.wikimedia.org/wiki/File:Shopping_mall_less_crowded.ogg",
    },
    "village_birds": {
        "url": "https://upload.wikimedia.org/wikipedia/commons/5/5b/Breeze_birds_and_geese.ogg",
        "license": "Public Domain (Wikimedia Commons)",
        "page": "https://commons.wikimedia.org/wiki/File:Breeze_birds_and_geese.ogg",
    },
    "tavern_music": {
        "url": "https://opengameart.org/sites/default/files/Tavern.ogg",
        "license": "CC0 1.0 (Tavern folk track - OpenGameArt)",
        "page": "https://opengameart.org/content/tavern-0",
    },
}


def download(key):
    info = SOURCES[key]
    url = info["url"]
    name = urllib.parse.unquote(os.path.basename(urllib.parse.urlparse(url).path))
    dest = os.path.join(CACHE_DIR, name)
    if os.path.exists(dest) and os.path.getsize(dest) > 0:
        return dest
    print("downloading %s -> %s" % (url, name))
    req = urllib.request.Request(url, headers=UA)
    with urllib.request.urlopen(req, timeout=60) as resp:
        data = resp.read()
    with open(dest, "wb") as f:
        f.write(data)
    return dest


def extract_archive(archive_path, folder_name):
    out_dir = os.path.join(CACHE_DIR, folder_name)
    marker = os.path.join(out_dir, ".extracted")
    if os.path.exists(marker):
        return collect_audio_files(out_dir)
    os.makedirs(out_dir, exist_ok=True)
    if archive_path.lower().endswith(".zip"):
        with zipfile.ZipFile(archive_path, "r") as zf:
            zf.extractall(out_dir)
    elif archive_path.lower().endswith(".7z"):
        with py7zr.SevenZipFile(archive_path, mode="r") as sz:
            sz.extractall(path=out_dir)
    else:
        raise ValueError("Unsupported archive: " + archive_path)
    with open(marker, "w", encoding="utf-8") as f:
        f.write("ok\n")
    return collect_audio_files(out_dir)


def collect_audio_files(root):
    found = []
    for dirpath, _, filenames in os.walk(root):
        for fn in sorted(filenames):
            if fn.lower().endswith((".wav", ".ogg", ".flac", ".mp3")) and not fn.startswith("._"):
                found.append(os.path.join(dirpath, fn))
    return sorted(found)


def load_mono(path):
    try:
        data, sr = sf.read(path, dtype="float32", always_2d=True)
        mono = data.mean(axis=1)
        if sr != TARGET_SR and len(mono) > 1:
            n_out = int(round(len(mono) * TARGET_SR / sr))
            x_old = np.linspace(0.0, 1.0, len(mono), dtype=np.float64)
            x_new = np.linspace(0.0, 1.0, n_out, dtype=np.float64)
            mono = np.interp(x_new, x_old, mono.astype(np.float64)).astype(np.float32)
        return mono
    except Exception:
        resampler = av.AudioResampler(format="flt", layout="mono", rate=TARGET_SR)
        chunks = []
        with av.open(path) as container:
            for frame in container.decode(audio=0):
                for resampled in resampler.resample(frame):
                    chunks.append(resampled.to_ndarray().reshape(-1).astype(np.float32))
            for resampled in resampler.resample(None):
                chunks.append(resampled.to_ndarray().reshape(-1).astype(np.float32))
        if not chunks:
            raise RuntimeError("PyAV decoded 0 audio samples from " + path)
        return np.concatenate(chunks)


def trim_silence(arr, threshold_ratio=0.025, pad_pre_s=0.004, pad_post_s=0.03):
    peak = float(np.max(np.abs(arr))) if len(arr) else 0.0
    if peak < 1e-6:
        return arr
    thresh = peak * threshold_ratio
    idx = np.where(np.abs(arr) >= thresh)[0]
    if len(idx) == 0:
        return arr
    start = max(0, int(idx[0]) - int(pad_pre_s * TARGET_SR))
    end = min(len(arr), int(idx[-1]) + int(pad_post_s * TARGET_SR))
    return arr[start:end].copy()


def apply_fades(arr, fade_in_s=0.003, fade_out_s=0.02):
    out = arr.copy()
    fi = min(len(out) // 3, int(fade_in_s * TARGET_SR))
    fo = min(len(out) // 2, int(fade_out_s * TARGET_SR))
    if fi > 1:
        out[:fi] *= np.linspace(0.0, 1.0, fi, dtype=np.float32)
    if fo > 1:
        out[-fo:] *= np.linspace(1.0, 0.0, fo, dtype=np.float32)
    return out


def make_seamless_loop(arr, target_s, xfade_s=0.5, start_s=0.0):
    s_idx = min(max(0, int(start_s * TARGET_SR)), max(0, len(arr) - TARGET_SR))
    seg = arr[s_idx:]
    xf = int(xfade_s * TARGET_SR)
    n = int(target_s * TARGET_SR)
    # Repeat segment smoothly if shorter than n + xf
    while len(seg) < n + xf:
        seg = np.concatenate([seg, seg])
    head = seg[:n].copy()
    tail = seg[n : n + xf]
    t = np.linspace(0.0, 0.5 * math.pi, xf, dtype=np.float32)
    head[:xf] = head[:xf] * np.sin(t) + tail * np.cos(t)
    return head


def lowpass_one_pole(arr, cutoff_hz):
    rc = 1.0 / (2.0 * math.pi * cutoff_hz)
    dt = 1.0 / TARGET_SR
    a = float(dt / (rc + dt))
    out = np.empty_like(arr)
    prev = 0.0
    for i in range(len(arr)):
        prev = prev + a * (float(arr[i]) - prev)
        out[i] = prev
    return out


def best_energy_window(arr, window_s):
    win = int(window_s * TARGET_SR)
    if len(arr) <= win:
        return arr
    # Find loudest contiguous window avoiding near-silent edges
    step = max(1, TARGET_SR // 10)
    best_i = 0
    best_e = -1.0
    for i in range(0, len(arr) - win + 1, step):
        e = float(np.mean(arr[i : i + win] ** 2))
        if e > best_e:
            best_e = e
            best_i = i
    return arr[best_i : best_i + win].copy()


def normalize_and_write(filename, samples, peak_target=0.88):
    arr = np.asarray(samples, dtype=np.float32)
    # Remove DC offset
    if len(arr) > 0:
        arr = arr - float(np.mean(arr))
    peak = float(np.max(np.abs(arr))) if len(arr) else 0.0
    if peak < 1e-5:
        raise RuntimeError("%s is silent!" % filename)
    arr = arr * (peak_target / peak)
    rms = float(np.sqrt(np.mean(arr ** 2)))
    if rms < 0.005:
        raise RuntimeError("%s RMS too low (%.5f)" % (filename, rms))
    pcm = np.clip(arr * 32767.0, -32768.0, 32767.0).astype("<i2")
    out_path = os.path.join(OUT_DIR, filename)
    with wave.open(out_path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(TARGET_SR)
        wf.writeframes(pcm.tobytes())
    dur = len(arr) / TARGET_SR
    print("wrote %-24s %5.2fs  peak=%.2f  rms=%.3f" % (filename, dur, float(np.max(np.abs(arr))), rms))
    return dur, rms


def pick_files(candidates, preferred_regexes, count=1, max_dur=2.5):
    picked = []
    for rx in preferred_regexes:
        pat = re.compile(rx, re.I)
        for p in candidates:
            if p in picked:
                continue
            if pat.search(os.path.basename(p)):
                arr = load_mono(p)
                if 0.04 <= len(arr) / TARGET_SR <= max_dur:
                    picked.append(p)
                    if len(picked) >= count:
                        return picked
    for p in candidates:
        if p in picked:
            continue
        arr = load_mono(p)
        if 0.04 <= len(arr) / TARGET_SR <= max_dur:
            picked.append(p)
            if len(picked) >= count:
                return picked
    return picked


def main():
    os.makedirs(CACHE_DIR, exist_ok=True)
    os.makedirs(OUT_DIR, exist_ok=True)

    credits = []

    def add_credit(out_name, source_key, detail):
        src = SOURCES[source_key]
        credits.append((out_name, detail, src["license"], src["page"]))

    # 1. Footsteps (4 classic dry concrete footsteps from Kenney Impact Sounds CC0)
    for idx in range(4):
        src_key = "kenney_step_%d" % idx
        out_name = "SFX_Footstep.wav" if idx == 0 else ("SFX_Footstep%d.wav" % (idx + 1))
        arr = trim_silence(load_mono(download(src_key)), threshold_ratio=0.02, pad_pre_s=0.002, pad_post_s=0.03)
        arr = apply_fades(arr, fade_in_s=0.001, fade_out_s=0.02)
        normalize_and_write(out_name, arr, peak_target=0.86)
        add_credit(out_name, src_key, "footstep_concrete_00%d.ogg" % idx)

    # 2. FermentStart (liquid splash / pour)
    try:
        splash_files = extract_archive(download("water_splash"), "water_splash")
        print("water_splash candidates (%d): %s" % (len(splash_files), [os.path.basename(x) for x in splash_files[:12]]))
        splash_pick = pick_files(splash_files, [r"splash|water|pour|plop"], count=1, max_dur=2.0)
        arr = trim_silence(load_mono(splash_pick[0]), threshold_ratio=0.03, pad_pre_s=0.003, pad_post_s=0.05)
        arr = apply_fades(arr[: int(1.1 * TARGET_SR)], 0.004, 0.04)
        normalize_and_write("SFX_FermentStart.wav", arr)
        add_credit("SFX_FermentStart.wav", "water_splash", os.path.basename(splash_pick[0]))
    except Exception as exc:
        print("water_splash fallback (%s)" % exc)
        arr = best_energy_window(load_mono(download("pouring_bottles")), 0.9)
        arr = apply_fades(arr, 0.02, 0.08)
        normalize_and_write("SFX_FermentStart.wav", arr)
        add_credit("SFX_FermentStart.wav", "pouring_bottles", "Pouring_water_bottles.ogg excerpt")

    # 3. BottleFill (real bottle liquid pouring)
    wine_raw = trim_silence(load_mono(download("pouring_wine")), threshold_ratio=0.025)
    wine_seg = best_energy_window(wine_raw, 1.15)
    wine_seg = apply_fades(wine_seg, 0.03, 0.10)
    normalize_and_write("SFX_BottleFill.wav", wine_seg)
    add_credit("SFX_BottleFill.wav", "pouring_wine", "Pouring_wine.ogg 1.15s pouring excerpt")

    # 4. Repair (double real metallic clink)
    c1 = trim_silence(load_mono(download("clink1")), threshold_ratio=0.03, pad_pre_s=0.002, pad_post_s=0.04)[: int(0.32 * TARGET_SR)]
    c2 = trim_silence(load_mono(download("clink2")), threshold_ratio=0.03, pad_pre_s=0.002, pad_post_s=0.06)[: int(0.42 * TARGET_SR)]
    gap = np.zeros(int(0.05 * TARGET_SR), dtype=np.float32)
    repair = apply_fades(np.concatenate([c1 / max(1e-4, float(np.max(np.abs(c1)))), gap, c2 / max(1e-4, float(np.max(np.abs(c2))))]), 0.002, 0.04)
    normalize_and_write("SFX_Repair.wav", repair)
    add_credit("SFX_Repair.wav", "clink1", "clink1_0.wav + clink2.wav")

    # 5. Cash (real cash register)
    cash = trim_silence(load_mono(download("cash_register")), threshold_ratio=0.025, pad_pre_s=0.003, pad_post_s=0.05)
    cash = apply_fades(cash[: int(1.6 * TARGET_SR)], 0.003, 0.05)
    normalize_and_write("SFX_Cash.wav", cash)
    add_credit("SFX_Cash.wav", "cash_register", "Cash_register.ogg")

    # 6. Error
    err = trim_silence(load_mono(download("error_sfx")), threshold_ratio=0.025, pad_pre_s=0.003, pad_post_s=0.04)
    err = apply_fades(err[: int(0.8 * TARGET_SR)], 0.003, 0.03)
    normalize_and_write("SFX_Error.wav", err)
    add_credit("SFX_Error.wav", "error_sfx", "error.ogg")

    # 7. PunchSwing (clean real CC0 air whoosh without clipping)
    swosh_files = extract_archive(download("swoshes"), "swoshes")
    swosh_pick = pick_files(swosh_files, [r"swosh-06\.flac$", r"swosh-05\.flac$", r"swosh"], count=1, max_dur=0.6)
    whoosh = trim_silence(load_mono(swosh_pick[0]), threshold_ratio=0.02, pad_pre_s=0.006, pad_post_s=0.03)
    whoosh = apply_fades(whoosh[: int(0.35 * TARGET_SR)], 0.008, 0.035)
    normalize_and_write("SFX_PunchSwing.wav", whoosh, peak_target=0.80)
    add_credit("SFX_PunchSwing.wav", "swoshes", os.path.basename(swosh_pick[0]))

    # 8. PunchHit & EquipmentPlace
    hits_files = extract_archive(download("hits_punches"), "hits_punches")
    print("hits_punches candidates (%d): %s" % (len(hits_files), [os.path.basename(x) for x in hits_files[:10]]))
    hit_pick = pick_files(hits_files, [r"punch|hit|slap|0[123]"], count=1, max_dur=1.2)
    hit_arr = trim_silence(load_mono(hit_pick[0]), threshold_ratio=0.03, pad_pre_s=0.002, pad_post_s=0.04)
    hit_arr = apply_fades(hit_arr[: int(0.45 * TARGET_SR)], 0.001, 0.03)
    normalize_and_write("SFX_PunchHit.wav", hit_arr)
    add_credit("SFX_PunchHit.wav", "hits_punches", os.path.basename(hit_pick[0]))

    impacts_files = extract_archive(download("impacts_starninjas"), "impacts_starninjas")
    print("impacts_starninjas candidates (%d): %s" % (len(impacts_files), [os.path.basename(x) for x in impacts_files[:10]]))
    place_pick = pick_files(impacts_files, [r"wood|thud|shield|impact"], count=1, max_dur=1.5)
    place_arr = trim_silence(load_mono(place_pick[0]), threshold_ratio=0.03, pad_pre_s=0.002, pad_post_s=0.05)
    place_arr = apply_fades(place_arr[: int(0.55 * TARGET_SR)], 0.002, 0.04)
    normalize_and_write("SFX_EquipmentPlace.wav", place_arr)
    add_credit("SFX_EquipmentPlace.wav", "impacts_starninjas", os.path.basename(place_pick[0]))

    # 9. PoliceWhistle
    whistle_raw = trim_silence(load_mono(download("whistle")), threshold_ratio=0.03, pad_pre_s=0.004, pad_post_s=0.04)
    whistle = apply_fades(whistle_raw[: int(1.05 * TARGET_SR)], 0.005, 0.08)
    normalize_and_write("SFX_PoliceWhistle.wav", whistle)
    add_credit("SFX_PoliceWhistle.wav", "whistle", "218318_splicesound_referee-whistle-blow-gymnasium.wav")

    # 10. PoliceStun
    bong = trim_silence(load_mono(download("bong1")), threshold_ratio=0.025, pad_pre_s=0.002, pad_post_s=0.05)
    bong = apply_fades(bong[: int(0.95 * TARGET_SR)], 0.002, 0.06)
    normalize_and_write("SFX_PoliceStun.wav", bong)
    add_credit("SFX_PoliceStun.wav", "bong1", "bong1.wav")

    # 11. AMB_FermenterLoop (restored warm mash bubbling loop from generate_audio.py)
    ferm_loop = np.asarray(gen_fermenter_loop(), dtype=np.float32)
    normalize_and_write("AMB_FermenterLoop.wav", ferm_loop, peak_target=0.80)
    add_credit("AMB_FermenterLoop.wav", "procedural_fermenter", "Procedural mash bubbling loop (scripts/generate_audio.py)")

    # 12. AMB_StillLoop (real boiling/simmering pot loop)
    boil = load_mono(download("boiling_cover"))
    still_loop = make_seamless_loop(boil, target_s=6.0, xfade_s=0.45, start_s=0.2)
    normalize_and_write("AMB_StillLoop.wav", still_loop, peak_target=0.78)
    add_credit("AMB_StillLoop.wav", "boiling_cover", "cooking_with_cover_01.ogg")

    # 13. AMB_PoliceSirenLoop (real police siren)
    siren = trim_silence(load_mono(download("police_siren")), threshold_ratio=0.03)
    siren_loop = make_seamless_loop(siren, target_s=4.5, xfade_s=0.40, start_s=0.2)
    normalize_and_write("AMB_PoliceSirenLoop.wav", siren_loop, peak_target=0.75)
    add_credit("AMB_PoliceSirenLoop.wav", "police_siren", "American_police_siren_i.ogg")

    # 14. AMB_MarketLoop (real crowd chatter)
    try:
        crowd = load_mono(download("crowded_pub"))
        src_key, detail = "crowded_pub", "crowded_pub_2025_1.ogg 10s excerpt"
    except Exception as exc:
        print("crowded_pub fallback (%s)" % exc)
        crowd = load_mono(download("mall_crowd"))
        src_key, detail = "mall_crowd", "Shopping_mall_less_crowded.ogg 10s excerpt"
    crowd_mid = crowd[int(2.0 * TARGET_SR) :] if len(crowd) > int(14.0 * TARGET_SR) else crowd
    market_loop = make_seamless_loop(crowd_mid, target_s=10.0, xfade_s=0.75, start_s=0.0)
    normalize_and_write("AMB_MarketLoop.wav", market_loop, peak_target=0.78)
    add_credit("AMB_MarketLoop.wav", src_key, detail)

    # 15. AMB_VillageLoop (real breeze, birds & geese!)
    village = load_mono(download("village_birds"))
    v_start = 2.0 if len(village) > int(16.0 * TARGET_SR) else 0.0
    village_loop = make_seamless_loop(village, target_s=12.0, xfade_s=0.80, start_s=v_start)
    normalize_and_write("AMB_VillageLoop.wav", village_loop, peak_target=0.75)
    add_credit("AMB_VillageLoop.wav", "village_birds", "Breeze_birds_and_geese.ogg 12s excerpt")

    # 16. AMB_ClubLoop (real tavern music, gently muffled for outside-club playback)
    tavern = load_mono(download("tavern_music"))
    t_start = 4.0 if len(tavern) > int(20.0 * TARGET_SR) else 0.0
    club_loop = make_seamless_loop(tavern, target_s=14.0, xfade_s=0.80, start_s=t_start)
    club_loop = lowpass_one_pole(club_loop, 700.0)
    # Re-ensure exact seamless crossfade after lowpass filter settle
    club_loop = make_seamless_loop(club_loop, target_s=14.0, xfade_s=0.50, start_s=0.0)
    normalize_and_write("AMB_ClubLoop.wav", club_loop, peak_target=0.75)
    add_credit("AMB_ClubLoop.wav", "tavern_music", "Tavern.ogg (low-passed outside-club mix)")

    # Write CREDITS.md
    credits_path = os.path.join(OUT_DIR, "CREDITS.md")
    lines = [
        "# Audio Credits (CC0 / Public Domain)",
        "",
        "All `.wav` files in `Art/Audio/` were downloaded/converted from free CC0 / Public Domain sources via `scripts/fetch_cc0_audio.py`.",
        "",
        "| Asset | Source File | License | Origin |",
        "| --- | --- | --- | --- |",
    ]
    for out_name, detail, lic, page in credits:
        lines.append("| `%s` | %s | %s | %s |" % (out_name, detail, lic, page))
    with open(credits_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print("DONE: %d audio files + CREDITS.md" % len(credits))


if __name__ == "__main__":
    main()
