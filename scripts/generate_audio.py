"""Generates clean starter 16-bit 44.1 kHz mono PCM WAV sound effects and seamless loops.

Outputs go to Art/Audio/*.wav (17 files total: 11 one-shot SFX + 6 seamless AMB loops).
Run with standard Python 3:
  python scripts/generate_audio.py
"""
import math
import os
import random
import struct
import wave

SAMPLE_RATE = 44100
REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(REPO_ROOT, "Art", "Audio")


def write_wav(filename, samples):
    path = os.path.join(OUT_DIR, filename)
    peak = max((abs(s) for s in samples), default=1.0)
    scale = 0.88 / peak if peak > 0.88 else 1.0
    pcm = bytearray()
    for s in samples:
        v = max(-1.0, min(1.0, s * scale))
        pcm.extend(struct.pack("<h", int(v * 32767.0)))
    with wave.open(path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(bytes(pcm))
    return path, len(samples) / SAMPLE_RATE


def one_pole_lp(samples, cutoff_hz):
    rc = 1.0 / (2.0 * math.pi * max(1.0, cutoff_hz))
    dt = 1.0 / SAMPLE_RATE
    alpha = dt / (rc + dt)
    out = [0.0] * len(samples)
    prev = 0.0
    for i, x in enumerate(samples):
        prev = prev + alpha * (x - prev)
        out[i] = prev
    return out


def one_pole_hp(samples, cutoff_hz):
    lp = one_pole_lp(samples, cutoff_hz)
    return [x - y for x, y in zip(samples, lp)]


def fade_edges(samples, fade_in_s=0.004, fade_out_s=0.015):
    n = len(samples)
    fi = min(n, int(fade_in_s * SAMPLE_RATE))
    fo = min(n, int(fade_out_s * SAMPLE_RATE))
    out = list(samples)
    for i in range(fi):
        out[i] *= i / max(1, fi)
    for i in range(fo):
        out[n - 1 - i] *= i / max(1, fo)
    return out


def make_loop_crossfade(raw, target_seconds, xfade_s=0.35):
    """Creates a seamless loop of exact target_seconds by equal-power crossfading tail over head."""
    n = int(round(target_seconds * SAMPLE_RATE))
    xf = min(n // 3, int(round(xfade_s * SAMPLE_RATE)), max(1, len(raw) - n))
    out = list(raw[:n])
    for i in range(xf):
        t = i / max(1, xf)
        fade_in = math.sin(0.5 * math.pi * t)
        fade_out = math.cos(0.5 * math.pi * t)
        out[i] = raw[i] * fade_in + raw[n + i] * fade_out
    return out


def gen_footstep():
    rng = random.Random(101)
    n = int(0.18 * SAMPLE_RATE)
    noise = [rng.uniform(-1.0, 1.0) for _ in range(n)]
    gravel = one_pole_hp(one_pole_lp(noise, 1400.0), 280.0)
    out = []
    for i in range(n):
        t = i / SAMPLE_RATE
        thud = math.sin(2.0 * math.pi * (95.0 - 45.0 * min(1.0, t / 0.08)) * t) * math.exp(-t * 32.0)
        crunch = gravel[i] * math.exp(-t * 24.0) * (0.45 + 0.55 * min(1.0, t / 0.015))
        out.append(0.55 * thud + 0.45 * crunch)
    return fade_edges(out, 0.002, 0.025)


def gen_ferment_start():
    rng = random.Random(102)
    n = int(0.75 * SAMPLE_RATE)
    noise = one_pole_lp([rng.uniform(-1.0, 1.0) for _ in range(n)], 900.0)
    out = [0.0] * n
    # Muted wooden barrel tap at t=0.02
    for i in range(n):
        t = i / SAMPLE_RATE
        if t >= 0.01:
            dt = t - 0.01
            out[i] += 0.42 * math.sin(2.0 * math.pi * (175.0 * math.exp(-dt * 12.0)) * dt) * math.exp(-dt * 26.0)
        env = math.sin(math.pi * min(1.0, t / 0.72)) ** 0.7
        out[i] += 0.25 * noise[i] * env
    # 5 liquid glugs
    for k, start in enumerate((0.08, 0.19, 0.31, 0.45, 0.58)):
        s_idx = int(start * SAMPLE_RATE)
        dur = int(0.09 * SAMPLE_RATE)
        f0 = 240.0 + k * 22.0
        for j in range(min(dur, n - s_idx)):
            dt = j / SAMPLE_RATE
            freq = f0 + 180.0 * (dt / 0.09)
            amp = math.sin(math.pi * dt / 0.09) * 0.36
            out[s_idx + j] += amp * math.sin(2.0 * math.pi * freq * dt)
    return fade_edges(out, 0.005, 0.04)


def gen_bottle_fill():
    n = int(0.65 * SAMPLE_RATE)
    out = [0.0] * n
    # Rising pitch bottle fill glugs (Pitch goes up as bottle fills)
    glugs = ((0.03, 280.0), (0.13, 350.0), (0.23, 440.0), (0.33, 560.0), (0.43, 700.0))
    for start, f0 in glugs:
        s_idx = int(start * SAMPLE_RATE)
        dur = int(0.085 * SAMPLE_RATE)
        for j in range(min(dur, n - s_idx)):
            dt = j / SAMPLE_RATE
            freq = f0 + 120.0 * (dt / 0.085)
            amp = math.sin(math.pi * dt / 0.085) * 0.32
            out[s_idx + j] += amp * math.sin(2.0 * math.pi * freq * dt)
    # Crisp glass clink at t=0.49
    clink_idx = int(0.49 * SAMPLE_RATE)
    for j in range(n - clink_idx):
        dt = j / SAMPLE_RATE
        clink = (
            0.35 * math.sin(2.0 * math.pi * 2380.0 * dt) * math.exp(-dt * 24.0)
            + 0.22 * math.sin(2.0 * math.pi * 3640.0 * dt) * math.exp(-dt * 30.0)
        )
        out[clink_idx + j] += clink
    return fade_edges(out, 0.004, 0.03)


def gen_repair():
    n = int(0.55 * SAMPLE_RATE)
    out = [0.0] * n
    for start, base_f in ((0.02, 1180.0), (0.21, 1460.0)):
        idx = int(start * SAMPLE_RATE)
        for j in range(n - idx):
            dt = j / SAMPLE_RATE
            sig = (
                0.45 * math.sin(2.0 * math.pi * base_f * dt) * math.exp(-dt * 18.0)
                + 0.28 * math.sin(2.0 * math.pi * (base_f * 1.62) * dt) * math.exp(-dt * 24.0)
                + 0.25 * math.sin(2.0 * math.pi * 260.0 * dt) * math.exp(-dt * 45.0)
            )
            out[idx + j] += sig
    return fade_edges(out, 0.002, 0.03)


def gen_cash():
    n = int(0.45 * SAMPLE_RATE)
    out = [0.0] * n
    for start, f1, f2 in ((0.01, 1760.0, 2640.0), (0.11, 2093.0, 3136.0)):
        idx = int(start * SAMPLE_RATE)
        for j in range(n - idx):
            dt = j / SAMPLE_RATE
            sig = (
                0.45 * math.sin(2.0 * math.pi * f1 * dt) * math.exp(-dt * 13.0)
                + 0.30 * math.sin(2.0 * math.pi * f2 * dt) * math.exp(-dt * 18.0)
            )
            out[idx + j] += sig
    return fade_edges(out, 0.002, 0.03)


def gen_error():
    n = int(0.25 * SAMPLE_RATE)
    out = [0.0] * n
    for start, f0 in ((0.01, 210.0), (0.10, 155.0)):
        idx = int(start * SAMPLE_RATE)
        for j in range(min(int(0.11 * SAMPLE_RATE), n - idx)):
            dt = j / SAMPLE_RATE
            sig = (
                0.55 * math.sin(2.0 * math.pi * f0 * dt)
                + 0.20 * math.sin(2.0 * math.pi * (f0 * 2.0) * dt)
            ) * math.exp(-dt * 28.0)
            out[idx + j] += sig
    return fade_edges(out, 0.003, 0.025)


def gen_punch_swing():
    rng = random.Random(107)
    n = int(0.20 * SAMPLE_RATE)
    noise = one_pole_hp(one_pole_lp([rng.uniform(-1.0, 1.0) for _ in range(n)], 1800.0), 320.0)
    out = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.sin(math.pi * min(1.0, t / 0.19)) ** 1.4
        tonal = 0.22 * math.sin(2.0 * math.pi * (280.0 - 150.0 * (t / 0.20)) * t)
        out.append((0.78 * noise[i] + tonal) * env)
    return fade_edges(out, 0.005, 0.02)


def gen_punch_hit():
    rng = random.Random(108)
    n = int(0.25 * SAMPLE_RATE)
    slap_noise = one_pole_hp(one_pole_lp([rng.uniform(-1.0, 1.0) for _ in range(n)], 2400.0), 400.0)
    out = []
    for i in range(n):
        t = i / SAMPLE_RATE
        body = math.sin(2.0 * math.pi * (135.0 * math.exp(-t * 16.0) + 45.0) * t) * math.exp(-t * 22.0)
        slap = slap_noise[i] * math.exp(-t * 36.0)
        out.append(0.68 * body + 0.50 * slap)
    return fade_edges(out, 0.001, 0.03)


def gen_police_whistle():
    n = int(0.85 * SAMPLE_RATE)
    out = []
    phase = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        attack = min(1.0, t / 0.035)
        release = min(1.0, max(0.0, (0.85 - t) / 0.09))
        # Pea-whistle trill at 28 Hz modulating carrier ~2550 Hz
        trill = math.sin(2.0 * math.pi * 28.0 * t)
        freq = 2520.0 + 185.0 * trill
        phase += 2.0 * math.pi * freq / SAMPLE_RATE
        amp_mod = 0.78 + 0.22 * math.sin(2.0 * math.pi * 28.0 * t + 0.6)
        tone = math.sin(phase) + 0.18 * math.sin(2.0 * phase)
        out.append(0.45 * tone * attack * release * amp_mod)
    return fade_edges(out, 0.004, 0.03)


def gen_police_stun():
    n = int(0.55 * SAMPLE_RATE)
    out = []
    phase = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        # Hollow comedic descending bonk + gentle dizzy ring
        bonk_f = 340.0 * math.exp(-t * 8.0) + 120.0
        phase += 2.0 * math.pi * bonk_f / SAMPLE_RATE
        bonk = 0.55 * math.sin(phase) * math.exp(-t * 10.0)
        ring = 0.22 * math.sin(2.0 * math.pi * (880.0 + 28.0 * math.sin(2.0 * math.pi * 7.0 * t)) * t) * math.exp(-t * 4.5)
        out.append(bonk + ring)
    return fade_edges(out, 0.002, 0.04)


def gen_equipment_place():
    rng = random.Random(111)
    n = int(0.28 * SAMPLE_RATE)
    dust = one_pole_lp([rng.uniform(-1.0, 1.0) for _ in range(n)], 750.0)
    out = []
    for i in range(n):
        t = i / SAMPLE_RATE
        thump = math.sin(2.0 * math.pi * (120.0 * math.exp(-t * 14.0) + 52.0) * t) * math.exp(-t * 18.0)
        wood = 0.30 * math.sin(2.0 * math.pi * 265.0 * t) * math.exp(-t * 26.0)
        out.append(0.60 * thump + wood + 0.25 * dust[i] * math.exp(-t * 24.0))
    return fade_edges(out, 0.002, 0.03)


def gen_fermenter_loop():
    rng = random.Random(201)
    dur_s = 4.0
    xfade_s = 0.35
    total = int((dur_s + xfade_s) * SAMPLE_RATE)
    raw = [0.0] * total
    bed = one_pole_lp([rng.uniform(-1.0, 1.0) for _ in range(total)], 240.0)
    for i in range(total):
        t = i / SAMPLE_RATE
        raw[i] = 0.16 * bed[i] + 0.05 * math.sin(2.0 * math.pi * 78.0 * t)
    t_cur = 0.04
    while t_cur < dur_s + xfade_s - 0.12:
        start = int(t_cur * SAMPLE_RATE)
        b_dur = rng.uniform(0.055, 0.11)
        b_len = int(b_dur * SAMPLE_RATE)
        f0 = rng.uniform(190.0, 380.0)
        f1 = f0 * rng.uniform(1.6, 2.3)
        amp = rng.uniform(0.18, 0.38)
        ph = 0.0
        for j in range(min(b_len, total - start)):
            u = j / max(1, b_len)
            freq = f0 + (f1 - f0) * (u ** 1.3)
            ph += 2.0 * math.pi * freq / SAMPLE_RATE
            raw[start + j] += amp * math.sin(math.pi * u) * math.sin(ph)
        t_cur += rng.uniform(0.14, 0.34)
    return make_loop_crossfade(raw, dur_s, xfade_s)


def gen_still_loop():
    rng = random.Random(202)
    dur_s = 4.0
    xfade_s = 0.35
    total = int((dur_s + xfade_s) * SAMPLE_RATE)
    noise = [rng.uniform(-1.0, 1.0) for _ in range(total)]
    simmer = one_pole_hp(one_pole_lp(noise, 1100.0), 180.0)
    raw = [0.0] * total
    for i in range(total):
        t = i / SAMPLE_RATE
        hum = 0.10 * math.sin(2.0 * math.pi * 110.0 * t) + 0.06 * math.sin(2.0 * math.pi * 165.0 * t)
        mod = 0.78 + 0.22 * math.sin(2.0 * math.pi * 0.75 * t)
        raw[i] = 0.38 * simmer[i] * mod + hum
    t_cur = 0.12
    while t_cur < dur_s + xfade_s - 0.10:
        start = int(t_cur * SAMPLE_RATE)
        d_len = int(0.055 * SAMPLE_RATE)
        f0 = rng.uniform(920.0, 1280.0)
        for j in range(min(d_len, total - start)):
            dt = j / SAMPLE_RATE
            env = math.sin(math.pi * j / d_len) * math.exp(-dt * 18.0)
            raw[start + j] += 0.22 * env * math.sin(2.0 * math.pi * (f0 + 420.0 * dt / 0.055) * dt)
        t_cur += rng.uniform(0.26, 0.52)
    return make_loop_crossfade(raw, dur_s, xfade_s)


def gen_police_siren_loop():
    dur_s = 2.0
    xfade_s = 0.20
    total = int((dur_s + xfade_s) * SAMPLE_RATE)
    raw = [0.0] * total
    phase = 0.0
    # Two-tone comedic patrol siren: 1.0 s cycle (hi-lo-hi-lo twice in 2.0 s)
    for i in range(total):
        t = i / SAMPLE_RATE
        cycle_u = (t % 1.0)
        # Smoothly glide between 640 Hz and 860 Hz
        blend = 0.5 - 0.5 * math.cos(2.0 * math.pi * cycle_u)
        freq = 640.0 + 220.0 * blend
        phase += 2.0 * math.pi * freq / SAMPLE_RATE
        tone = math.sin(phase) + 0.16 * math.sin(2.0 * phase)
        raw[i] = 0.32 * tone
    return make_loop_crossfade(raw, dur_s, xfade_s)


def gen_market_loop():
    rng = random.Random(204)
    dur_s = 6.0
    xfade_s = 0.45
    total = int((dur_s + xfade_s) * SAMPLE_RATE)
    n1 = one_pole_hp(one_pole_lp([rng.uniform(-1.0, 1.0) for _ in range(total)], 950.0), 180.0)
    n2 = one_pole_hp(one_pole_lp([rng.uniform(-1.0, 1.0) for _ in range(total)], 520.0), 110.0)
    raw = [0.0] * total
    for i in range(total):
        t = i / SAMPLE_RATE
        swell1 = 0.65 + 0.35 * math.sin(2.0 * math.pi * 0.33 * t)
        swell2 = 0.65 + 0.35 * math.sin(2.0 * math.pi * 0.50 * t + 1.3)
        raw[i] = 0.45 * n1[i] * swell1 + 0.35 * n2[i] * swell2
    # Add occasional soft distant crate clink / rooster crow suggestion
    for t_ev in (1.1, 3.4, 4.9):
        idx = int(t_ev * SAMPLE_RATE)
        for j in range(min(int(0.14 * SAMPLE_RATE), total - idx)):
            dt = j / SAMPLE_RATE
            raw[idx + j] += 0.12 * math.sin(2.0 * math.pi * 1120.0 * dt) * math.exp(-dt * 20.0)
    return make_loop_crossfade(raw, dur_s, xfade_s)


def gen_village_loop():
    rng = random.Random(205)
    dur_s = 8.0
    xfade_s = 0.50
    total = int((dur_s + xfade_s) * SAMPLE_RATE)
    breeze = one_pole_lp([rng.uniform(-1.0, 1.0) for _ in range(total)], 340.0)
    rustle = one_pole_hp(one_pole_lp([rng.uniform(-1.0, 1.0) for _ in range(total)], 1400.0), 400.0)
    raw = [0.0] * total
    for i in range(total):
        t = i / SAMPLE_RATE
        gust = 0.60 + 0.40 * math.sin(2.0 * math.pi * 0.125 * t)
        raw[i] = 0.55 * breeze[i] * gust + 0.15 * rustle[i] * (gust ** 2)
    # Soft distant bird chirps
    for start in (1.2, 1.45, 3.8, 6.1, 6.32):
        idx = int(start * SAMPLE_RATE)
        c_len = int(0.08 * SAMPLE_RATE)
        f_base = rng.uniform(2200.0, 2900.0)
        for j in range(min(c_len, total - idx)):
            u = j / max(1, c_len)
            freq = f_base + 550.0 * math.sin(math.pi * u)
            raw[idx + j] += 0.12 * math.sin(math.pi * u) * math.sin(2.0 * math.pi * freq * (j / SAMPLE_RATE))
    return make_loop_crossfade(raw, dur_s, xfade_s)


def gen_club_loop():
    # 6.4 s = 12 beats at 112.5 BPM (beat = 0.5333 s -> muffled village club bass + polka chords)
    dur_s = 6.4
    xfade_s = 0.25
    total = int((dur_s + xfade_s) * SAMPLE_RATE)
    raw = [0.0] * total
    beat_s = 6.4 / 12.0
    chords = (
        (110.0, 220.0, 261.63, 329.63),  # Am
        (146.83, 293.66, 349.23, 440.0), # Dm
        (82.41, 164.81, 246.94, 329.63), # E
        (110.0, 220.0, 261.63, 329.63),  # Am
    )
    for i in range(total):
        t = i / SAMPLE_RATE
        beat_idx = int(t / beat_s)
        u = (t % beat_s) / beat_s
        bar_idx = (beat_idx // 2) % len(chords)
        bass_f, c1, c2, c3 = chords[bar_idx]
        if beat_idx % 2 == 0:
            # Muffled kick + bass pulse ("ум")
            kick = math.sin(2.0 * math.pi * (85.0 * math.exp(-u * 14.0) + 42.0) * (u * beat_s)) * math.exp(-u * 11.0)
            bass = math.sin(2.0 * math.pi * bass_f * t) * math.exp(-u * 5.0)
            raw[i] = 0.45 * kick + 0.35 * bass
        else:
            # Off-beat accordion chord ("ца-ца")
            env = math.sin(math.pi * min(1.0, u / 0.75)) * math.exp(-u * 3.5)
            chord = (
                math.sin(2.0 * math.pi * c1 * t)
                + 0.8 * math.sin(2.0 * math.pi * c2 * t)
                + 0.7 * math.sin(2.0 * math.pi * c3 * t)
            ) / 2.5
            raw[i] = 0.38 * chord * env
    # Low-pass so it sounds like music coming from inside the club building
    raw = one_pole_lp(raw, 520.0)
    return make_loop_crossfade(raw, dur_s, xfade_s)


GENERATORS = (
    ("SFX_Footstep.wav", gen_footstep),
    ("SFX_FermentStart.wav", gen_ferment_start),
    ("SFX_BottleFill.wav", gen_bottle_fill),
    ("SFX_Repair.wav", gen_repair),
    ("SFX_Cash.wav", gen_cash),
    ("SFX_Error.wav", gen_error),
    ("SFX_PunchSwing.wav", gen_punch_swing),
    ("SFX_PunchHit.wav", gen_punch_hit),
    ("SFX_PoliceWhistle.wav", gen_police_whistle),
    ("SFX_PoliceStun.wav", gen_police_stun),
    ("SFX_EquipmentPlace.wav", gen_equipment_place),
    ("AMB_FermenterLoop.wav", gen_fermenter_loop),
    ("AMB_StillLoop.wav", gen_still_loop),
    ("AMB_PoliceSirenLoop.wav", gen_police_siren_loop),
    ("AMB_MarketLoop.wav", gen_market_loop),
    ("AMB_VillageLoop.wav", gen_village_loop),
    ("AMB_ClubLoop.wav", gen_club_loop),
)


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    for filename, fn in GENERATORS:
        samples = fn()
        path, sec = write_wav(filename, samples)
        print("generated %-24s %.2fs (%d bytes)" % (filename, sec, os.path.getsize(path)))


if __name__ == "__main__":
    main()
