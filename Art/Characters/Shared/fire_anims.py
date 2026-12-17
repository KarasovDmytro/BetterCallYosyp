"""
Спільні анімації перцівки для клієнтів (дід Михайло, Колян). Послідовністю керує AYosypClient
(Orders/YosypClientFire.cpp): червоніє «термометром» від шиї до маківки, пара з-під кашкета, кашкет підскакує, як
кришка самовара; видихає вогонь (обпалює вуса); з палаючою головою бігає вулицею, поки не побачить діжку з водою;
пірнає в неї головою, виринає мокрий, з парою; іде назад на своє місце.

  Boil      — «самовар» (раз): заціпеніє, плечі вгору, тремтить, стає навшпиньки; кашкет злітає й падає назад;
  FireBreath — вогонь з рота (раз): набирає повітря, відхилившись назад, і видихає вперед, нахилившись;
  PanicRun  — біг з палаючою головою (цикл): ліва долоня гасить маківку, правою махає предметом над головою;
  Dunk      — пірнає головою в діжку (раз): руки на край, голова вниз у воду, ногою дриґає, виринає й трусить головою;
  Walk      — звичайна ходьба (цикл): повертається на своє місце.

Домовленості з C++ (AYosypClient): усе на місці, без root motion; актор рухається сам.
  PanicRun: 2 кроки по RUN_STRIDE за PANIC_FRAMES кадрів -> PanicRunSpeed = 187.5 см/с;
  Walk:     2 кроки по WALK_STEP за WALK_FRAMES кадрів -> FireWalkSpeed = 64 см/с;
  Dunk:     край діжки на DUNK_GAP попереду точки актора (DunkStandGap = 30 см), край на висоті ~RIM (бочка 80 см).
Кашкет — окрема кістка `cap` (дочірня head, bake_rig_export_fbx.py): у Boil вона підлітає; в інших анімаціях у спокої.
"""
import math
from mathutils import Vector

import drunk_sleep_anims as drunk

X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
FPS = 30
RUN_STRIDE = 0.50       # м за крок
PANIC_FRAMES = 16       # два кроки: 2 * 0.50 м / (16 / 30 с) = 187.5 см/с (AYosypClient: PanicRunSpeed)
WALK_STEP = 0.32
WALK_FRAMES = 30        # два кроки: 2 * 0.32 м / (30 / 30 с) = 64 см/с (AYosypClient: FireWalkSpeed)
DUNK_GAP = 0.30         # край діжки попереду точки актора, м (AYosypClient: DunkStandGap)
RIM = 0.80              # висота краю діжки, м

ANIMS = {
    "Boil":       dict(frames=60, loop=False),
    "FireBreath": dict(frames=54, loop=False),
    "PanicRun":   dict(frames=PANIC_FRAMES, loop=True),
    "Dunk":       dict(frames=100, loop=False),
    "Walk":       dict(frames=WALK_FRAMES, loop=True),
}


def _smooth(u):
    u = max(0.0, min(1.0, u))
    return u * u * (3 - 2 * u)


def _keyed(keys, f):
    """keys: [(кадр, число)]; плавно між ключами."""
    for (f0, a), (f1, b) in zip(keys, keys[1:]):
        if f0 <= f <= f1:
            return a + (b - a) * _smooth((f - f0) / float(f1 - f0))
    return keys[-1][1] if f > keys[-1][0] else keys[0][1]


def _has(p, bone):
    return bone in p.rig.pose.bones


def stand_legs(p, C, rise=0.0):
    """Стопи на місці; rise > 0 — навшпиньки (п'ята піднята, носок на підлозі)."""
    k = C.k
    for sd, s in (("l", 1), ("r", -1)):
        ankle = Vector((s * C.ankle[0], 0.0, C.ankle[1] + rise))
        p.leg_ik(sd, ankle, (s * 0.10, -1.0, 0.0), ankle + Vector((0, -0.105 * k, -0.050 * k - rise)))


def torso(p, lean, head_x=0.0, twist=0.0, head_z=0.0):
    """Нахил уперед (+) / назад (-) по хребту, голова окремо."""
    p.rot("spine_01", [(X, lean * 0.40), (Z, twist * 0.5)])
    p.rot("spine_02", [(X, lean * 0.35), (Z, twist * 0.3)])
    p.rot("spine_03", [(X, lean * 0.25), (Z, twist * 0.2)])
    p.rot("neck_01", [(X, head_x * 0.4)])
    p.rot("head", [(X, head_x * 0.6), (Z, head_z)])


# ------------------------------------------------------------------ Boil: «самовар»
def pose_boil(p, C, f):
    k = C.k
    stiff = _keyed([(0, 0.0), (10, 1.0), (50, 1.0), (60, 0.0)], f)
    shake = stiff * math.sin(f * 2.3)
    rise = 0.035 * k * _keyed([(0, 0.0), (14, 0.0), (20, 1.0), (40, 1.0), (50, 0.0)], f)
    p.move("pelvis", (0.004 * shake, 0, rise))
    stand_legs(p, C, rise)
    torso(p, -3.0 * stiff + 1.5 * shake, head_x=-6.0 * stiff + 3.0 * shake, head_z=4.0 * shake)
    p.rot("clavicle_l", [(Y, -14.0 * stiff)])                  # плечі до вух
    p.rot("clavicle_r", [(Y, 14.0 * stiff)])
    # ліва рука — палицею вниз і трохи вбік, тремтить
    sh = p.pos("upperarm_l")
    o = 0.05 * k * stiff
    p.arm("_l", sh + Vector((0.05 * k + o * 0.5, 0.0, -0.26 * k)), sh + Vector((0.10 * k + o, -0.02 * k, -0.52 * k + 0.01 * shake)),
          sh + Vector((0.12 * k + o, -0.03 * k, -0.64 * k)))
    C.right_stand(p, 0.0, 0.0)
    if _has(p, "cap"):
        # кашкет — кришка самовара: злітає, крутиться, падає назад і ще раз підскакує
        up = k * _keyed([(0, 0.0), (20, 0.0), (26, 0.26), (31, 0.32), (39, 0.0), (43, 0.035), (47, 0.0)], f)
        tilt = _keyed([(0, 0.0), (20, 0.0), (28, -28.0), (36, 10.0), (39, 0.0), (43, 6.0), (47, 0.0)], f)
        spin = _keyed([(0, 0.0), (20, 0.0), (39, 360.0)], f)
        p.move("cap", (0, 0.02 * k * math.sin(math.pi * min(1.0, max(0.0, (f - 20) / 19.0))), up))
        p.rot("cap", [(Z, spin), (X, tilt)])


# ------------------------------------------------------------------ FireBreath
def _breath_arms(p, C, u, shake):
    """u: 0 — руки вільно, 1 — набрав повітря (руки в боки-вгору), 2 — видих (руки назад-униз)."""
    k = C.k
    for sfx, s in (("_l", 1), ("_r", -1)):
        sh = p.pos("upperarm" + sfx)
        rest = (Vector((s * 0.05 * k, 0.0, -0.26 * k)), Vector((s * 0.09 * k, -0.04 * k, -0.52 * k)))
        inh = (Vector((s * 0.22 * k, 0.08 * k, -0.06 * k)), Vector((s * 0.42 * k, 0.12 * k, 0.12 * k)))
        exh = (Vector((s * 0.08 * k, 0.20 * k, -0.20 * k)), Vector((s * 0.12 * k, 0.36 * k, -0.36 * k + 0.01 * shake)))
        if u <= 1.0:
            e, w = rest[0].lerp(inh[0], u), rest[1].lerp(inh[1], u)
        else:
            e, w = inh[0].lerp(exh[0], u - 1.0), inh[1].lerp(exh[1], u - 1.0)
        E, W = sh + e, sh + w
        p.arm(sfx, E, W, W + (W - E).normalized() * 0.10 * k)


def pose_breath(p, C, f):
    k = C.k
    lean = _keyed([(0, 0.0), (16, -16.0), (22, -18.0), (28, 24.0), (44, 24.0), (54, 0.0)], f)
    head = _keyed([(0, 0.0), (16, -22.0), (22, -24.0), (28, -22.0), (44, -20.0), (54, 0.0)], f)
    drop = 0.06 * k * _keyed([(0, 0.0), (22, 0.0), (28, 1.0), (44, 1.0), (54, 0.0)], f)
    back = _keyed([(0, 0.0), (16, -0.03), (22, -0.03), (28, 0.05), (44, 0.05), (54, 0.0)], f) * k
    arms = _keyed([(0, 0.0), (16, 1.0), (22, 1.0), (28, 2.0), (44, 2.0), (54, 0.0)], f) if f < 44 else \
        2.0 * (1.0 - _smooth((f - 44) / 10.0))
    shake = math.sin(f * 2.6) if 28 <= f <= 44 else 0.0
    p.move("pelvis", (0, back, -drop))
    p.rot("pelvis", [(X, lean * 0.15)])
    stand_legs(p, C)
    torso(p, lean * 0.85 + shake, head_x=head + 2.0 * shake, head_z=3.0 * shake)
    p.rot("clavicle_l", [(Y, -8.0 * min(1.0, arms))])
    p.rot("clavicle_r", [(Y, 8.0 * min(1.0, arms))])
    if arms > 1.0:
        _breath_arms(p, C, arms, shake)
    else:
        _breath_arms(p, C, arms, 0.0)


# ------------------------------------------------------------------ PanicRun
def pose_panic(p, C, t):
    k = C.k
    a = 2 * math.pi * t
    p.move("pelvis", (0, 0, -0.050 * k - 0.030 * k * math.cos(2 * a)))
    p.rot("pelvis", [(Z, 8.0 * math.sin(a))])
    torso(p, 12.0, head_x=-14.0, twist=-10.0 * math.sin(a), head_z=14.0 * math.sin(2 * a + 0.6))
    h = RUN_STRIDE * 0.40                                           # опорна стопа їде назад на 0.8 кроку
    for sd, s, ph in (("l", 1, 0.0), ("r", -1, 0.5)):
        u = (t + ph) % 1.0
        if u < 0.40:
            w = u / 0.40
            y, lift, toe_up = -h + 2 * h * w, 0.0, 0.0
        else:
            w = (u - 0.40) / 0.60
            y = h - 2 * h * _smooth(w) + 0.12 * k * math.sin(math.pi * w) * (1.0 - w)   # п'ята закидається назад
            lift, toe_up = 0.24 * k * math.sin(math.pi * w), 0.04 * k * math.sin(math.pi * w)
        ankle = Vector((s * C.ankle[0] * 0.9, y, C.ankle[1] + lift))
        p.leg_ik(sd, ankle, (s * 0.15, -1.0, 0.3), ankle + Vector((0, -0.105 * k, -0.050 * k + toe_up)))
    # ліва долоня плескає по палаючій маківці
    top = p.pos("head", tail=True)
    sh = p.pos("upperarm_l")
    pat = 0.06 * k * abs(math.sin(2 * a))
    wr = top + Vector((0.07 * k, -0.01 * k, 0.05 * k + pat))
    p.arm("_l", sh + Vector((0.24 * k, -0.02 * k, 0.14 * k)), wr, wr + Vector((-0.10 * k, -0.02 * k, 0.01)))
    # права махає предметом над головою
    shr = p.pos("upperarm_r")
    wave = math.sin(2 * a)
    er = shr + Vector((-0.20 * k, 0.02 * k, 0.16 * k))
    wrr = shr + Vector((-0.24 * k + 0.08 * k * wave, -0.06 * k, 0.42 * k))
    p.arm("_r", er, wrr, wrr + (wrr - er).normalized() * 0.10 * k)


# ------------------------------------------------------------------ Dunk
def pose_upright(p, C, f=0.0, shake=0.0):
    """Стоїть рівно, руки вільно; shake — трусить головою (мокрий)."""
    k = C.k
    stand_legs(p, C)
    hz = 28.0 * shake * math.sin(f * 1.6)
    torso(p, 4.0, head_x=-4.0, head_z=hz)
    for sfx, s in (("_l", 1), ("_r", -1)):
        sh = p.pos("upperarm" + sfx)
        o = 0.10 * k * shake
        E = sh + Vector((s * (0.06 * k + o), 0.0, -0.26 * k))
        W = sh + Vector((s * (0.10 * k + 2 * o), -0.05 * k, -0.50 * k + o))
        p.arm(sfx, E, W, W + (W - E).normalized() * 0.10 * k)


def pose_rim(p, C):
    """Схопився за край діжки обома руками, нахиляється."""
    k = C.k
    p.move("pelvis", (0, 0.05 * k, -0.02 * k))
    stand_legs(p, C)
    torso(p, 30.0, head_x=10.0)
    _hands_on_rim(p, C)


def _hands_on_rim(p, C):
    k = C.k
    sh = p.pos("upperarm_l")
    wr = Vector((0.20 * k, -DUNK_GAP - 0.02, RIM + 0.03))
    p.arm("_l", (sh + wr) * 0.5 + Vector((0.08 * k, 0.04 * k, 0.04 * k)), wr, wr + Vector((0.0, -0.10 * k, -0.02)))
    # права з предметом — убік і вгору, щоб не впустити його в діжку
    shr = p.pos("upperarm_r")
    er = shr + Vector((-0.24 * k, 0.06 * k, 0.04 * k))
    wrr = shr + Vector((-0.42 * k, 0.12 * k, 0.24 * k))
    p.arm("_r", er, wrr, wrr + (wrr - er).normalized() * 0.10 * k)


def pose_dunked(p, C, f=0.0, kick=0.0):
    """Голова в діжці: корпус горизонтально, голова донизу у воду; kick — дриґає лівою ногою."""
    k = C.k
    p.move("pelvis", (0, 0.10 * k, -0.03 * k))
    p.rot("pelvis", [(X, 48.0)])
    p.rot("spine_01", [(X, 16.0)])
    p.rot("spine_02", [(X, 16.0)])
    p.rot("spine_03", [(X, 10.0)])
    p.rot("neck_01", [(X, 40.0)])
    p.rot("head", [(X, 40.0), (Z, 10.0 * math.sin(f * 0.9))])     # булькає, крутить головою під водою
    for sd, s in (("l", 1), ("r", -1)):
        ankle = Vector((s * C.ankle[0], 0.0, C.ankle[1]))
        if sd == "l" and kick > 0.0:
            ankle = ankle + Vector((0.0, 0.26 * k * kick, 0.30 * k * kick * (0.8 + 0.2 * math.sin(f * 1.3))))
        p.leg_ik(sd, ankle, (s * 0.10, -1.0, 0.0), ankle + Vector((0, -0.105 * k, -0.050 * k)))
    _hands_on_rim(p, C)


def pose_dunk(p, C, f):
    kick = _keyed([(0, 0.0), (32, 0.0), (38, 1.0), (54, 1.0), (60, 0.0), (100, 0.0)], f)
    shake = _keyed([(0, 0.0), (72, 0.0), (76, 1.0), (88, 1.0), (94, 0.0), (100, 0.0)], f)
    drunk.pose_keys(p, [
        (0, lambda: pose_upright(p, C)),
        (12, lambda: pose_rim(p, C)),
        (24, lambda: pose_dunked(p, C, f, kick)),
        (64, lambda: pose_dunked(p, C, f, kick)),
        (74, lambda: pose_upright(p, C, f, shake)),
        (100, lambda: pose_upright(p, C, f, shake)),
    ], f)


# ------------------------------------------------------------------ Walk
def pose_walk(p, C, t):
    k = C.k
    a = 2 * math.pi * t
    p.move("pelvis", (0.010 * k * math.sin(a), 0, -0.010 * k - 0.010 * k * math.cos(2 * a)))
    p.rot("pelvis", [(Z, 4.0 * math.sin(a))])
    torso(p, 6.0, head_x=-4.0, twist=-4.0 * math.sin(a))
    h = WALK_STEP * 0.60                                             # опорна стопа їде назад на 1.2 кроку
    for sd, s, ph in (("l", 1, 0.0), ("r", -1, 0.5)):
        u = (t + ph) % 1.0
        if u < 0.60:
            y, lift = -h + 2 * h * (u / 0.60), 0.0
        else:
            w = (u - 0.60) / 0.40
            y, lift = h - 2 * h * _smooth(w), 0.07 * k * math.sin(math.pi * w)
        ankle = Vector((s * C.ankle[0], y, C.ankle[1] + lift))
        p.leg_ik(sd, ankle, (s * 0.10, -1.0, 0.1), ankle + Vector((0, -0.105 * k, -0.050 * k + lift * 0.4)))
    # ліва рука махає проти лівої ноги, права з предметом — трохи
    sh = p.pos("upperarm_l")
    sw = -math.sin(a)                                                # ліва нога вперед (t≈0.75) -> рука назад
    E = sh + Vector((0.05 * k, 0.06 * k * sw, -0.26 * k))
    W = sh + Vector((0.08 * k, -0.04 * k + 0.16 * k * sw, -0.50 * k))
    p.arm("_l", E, W, W + (W - E).normalized() * 0.10 * k)
    shr = p.pos("upperarm_r")
    drunk.floor_prop_arm(p, shr + Vector((-0.06 * k, -0.04 * k * sw, -0.24 * k)), (-0.3, -1.0), C.prop_len)


# ------------------------------------------------------------------ збірка
def build_into(p, C, prefix, actions, key_frame):
    """Додає дії <prefix><Name> у actions; key_frame(f) ставить ключі всіх кісток на кадр f."""
    import bpy
    C.measure(p)
    rig = p.rig
    for name, cfg in ANIMS.items():
        act = bpy.data.actions.new(prefix + name)
        rig.animation_data.action = act
        n = cfg["frames"]
        for f in range(0, n + 1):
            p.clear()
            if name == "Boil":
                pose_boil(p, C, f)
            elif name == "FireBreath":
                pose_breath(p, C, f)
            elif name == "PanicRun":
                pose_panic(p, C, (f / n) % 1.0)
            elif name == "Dunk":
                pose_dunk(p, C, f)
            elif name == "Walk":
                pose_walk(p, C, (f / n) % 1.0)
            key_frame(f + 1)
        act.use_fake_user = True
        actions[name] = act
    # перевірка для C++: де голова в діжці
    p.clear()
    pose_dunked(p, C)
    hd, top = p.pos("head"), p.pos("head", tail=True)
    print("FIRE dunk head (m): neck y=%.2f z=%.2f, top y=%.2f z=%.2f (діжка: y від %.2f до %.2f, край %.2f)"
          % (hd.y, hd.z, top.y, top.z, -DUNK_GAP, -DUNK_GAP - 0.46, RIM))
    p.clear()
