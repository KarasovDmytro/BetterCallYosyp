"""
Спільна анімація медової з перцем («Дим з вух», ефект EarSmoke) — «чайник»: A_<Name>_EarSmoke.

Одна анімація на весь ефект напою (DrinkEffectSeconds = 6 с, 180 кадрів, не цикл):
  0–12     — перець ударив: клієнт заціпенів, плечі вгору, очі округлилися (кістки eye_l/eye_r, якщо є);
  12–48    — закипає: обличчя червоніє від шиї до маківки (C++: HeatLevel), щоки надуваються (кістка head трохи
             більшає), кулаки стиснуті, дрібно труситься;
  48–138   — свистить, як чайник (JET_START…JET_END = 1.6…4.6 с): C++ б'є двома струменями пари з вух; клієнт
             затискає вуха долонями (у правій руці — його предмет), підстрибує на місці тричі;
  138–156  — «Фу-у-ух!» (EXHALE = 4.7 с): нахиляється вперед і видихає хмарку пари з рота (C++), руки падають;
  156–180  — відходить і стоїть, як у Idle (кадр 0 = кадр 180 = Idle на t = 0).

Часи мусять збігатися з AYosypClient: KettleJetStart, KettleJetEnd, KettleExhaleTime (Orders/YosypClientDrinkFx.cpp).
Персонаж дає Char: k — зріст / 1.75 м; stand(p) — стоїть, як в Idle на t = 0 (з предметом у правій руці).
Переходи — змішування поз з drunk_sleep_anims.pose_keys.
"""
import math
from mathutils import Vector

import drunk_sleep_anims as drunk

X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
FPS = 30
FRAMES = 180               # 6 с = DrinkEffectSeconds (Data/Balance.csv)
JET_START = 1.6            # с, AYosypClient::KettleJetStart
JET_END = 4.6              # с, AYosypClient::KettleJetEnd
EXHALE = 4.7               # с, AYosypClient::KettleExhaleTime
F_SHOCK = 12
F_JET = int(round(JET_START * FPS))        # 48
F_JET_END = int(round(JET_END * FPS))      # 138
F_EXHALE = int(round(EXHALE * FPS))        # 141
F_BACK = F_EXHALE + 15                     # 156
F_REST = FRAMES - 6
HOPS = (64, 88, 112)       # кадри, коли відштовхується (стрибок триває HOP_LEN кадрів)
HOP_LEN = 14
HOP_HEIGHT = 0.07          # м для 1.75 м

ANIMS = {"EarSmoke": dict(frames=FRAMES, loop=False)}


class Char:
    def __init__(self, k, stand):
        self.k, self.stand = k, stand


def _smooth(u):
    u = max(0.0, min(1.0, u))
    return u * u * (3 - 2 * u)


def _head_point(p, C, local):
    """Точка голови в поточній позі: від основи кістки head (метри для 1.75 м, множаться на k)."""
    upm = p.units_per_metre()
    base = p.rig.data.bones["head"].head_local / upm
    return p.follow("head", base + Vector(local) * C.k)


def _tense(p, C, amount, shake):
    """Заціпенів / закипає: плечі вгору, кулаки стиснуті вздовж тулуба, дрібно труситься."""
    k = C.k
    s = 0.010 * shake
    for sfx, sx in (("_l", 1), ("_r", -1)):
        sh = p.pos("upperarm" + sfx)
        elbow = Vector((sh.x + sx * 0.060 * k, sh.y + 0.010 * k, sh.z - 0.270 * k))
        wrist = Vector((sh.x + sx * (0.075 * k + s), sh.y - 0.050 * k, sh.z - 0.530 * k + 0.030 * k * amount))
        p.arm(sfx, elbow, wrist, wrist + Vector((sx * 0.010 * k, -0.030 * k, -0.090 * k)))
        p.rot("clavicle" + sfx, [(Y, -sx * 9.0 * amount)])
    p.rot("spine_03", [(X, -3.0 * amount), (Z, 2.0 * shake)])
    p.rot("neck_01", [(X, -6.0 * amount)])
    p.rot("head", [(X, -4.0 * amount + 2.0 * shake), (Z, 3.0 * shake)])


def pose_shock(p, C, frame):
    C.stand(p)
    _tense(p, C, 1.0, math.sin(frame * 2.3))


def _ears(p, C, f):
    """Долоні затискають вуха (лікті розведені); праву руку з предметом теж до вуха."""
    k = C.k
    for sfx, sx in (("_l", 1), ("_r", -1)):
        ear = _head_point(p, C, (sx * 0.112, 0.000, 0.110))
        sh = p.pos("upperarm" + sfx)
        wrist = ear + Vector((sx * 0.060 * k, 0.020 * k, -0.095 * k))
        hand = ear + Vector((sx * 0.025 * k, 0.000, 0.030 * k))
        elbow = Vector((sh.x + sx * 0.200 * k, sh.y + 0.020 * k, sh.z - 0.090 * k + 0.012 * k * math.sin(f * 0.9)))
        p.arm(sfx, elbow, wrist, hand)


def pose_jet(p, C, frame):
    """Свистить: вуха затиснуті, голова трясеться, плечі вгору."""
    C.stand(p)
    shake = math.sin(frame * 1.7)
    p.rot("spine_02", [(X, -3.0), (Z, 2.0 * shake)])
    p.rot("spine_03", [(X, -3.0)])
    p.rot("neck_01", [(X, -4.0)])
    p.rot("head", [(X, -6.0 + 3.0 * math.sin(frame * 0.8)), (Y, 6.0 * shake), (Z, 5.0 * math.sin(frame * 0.6))])
    for sfx, sx in (("_l", 1), ("_r", -1)):
        p.rot("clavicle" + sfx, [(Y, -sx * 10.0)])
    _ears(p, C, frame)


def pose_exhale(p, C, strength=1.0):
    """«Фу-у-ух!»: нахилився вперед, голова вперед, руки впали й відкинуті трохи назад."""
    C.stand(p)
    s = strength
    p.rot("spine_01", [(X, 10.0 * s)])
    p.rot("spine_02", [(X, 9.0 * s)])
    p.rot("spine_03", [(X, 6.0 * s)])
    p.rot("neck_01", [(X, -4.0 * s)])
    p.rot("head", [(X, -10.0 * s)])
    k = C.k
    for sfx, sx in (("_l", 1), ("_r", -1)):
        sh = p.pos("upperarm" + sfx)
        elbow = Vector((sh.x + sx * 0.050 * k, sh.y + 0.080 * k * s, sh.z - 0.270 * k))
        wrist = Vector((sh.x + sx * 0.090 * k, sh.y + 0.170 * k * s, sh.z - 0.520 * k))
        p.arm(sfx, elbow, wrist, wrist + Vector((sx * 0.010 * k, 0.040 * k * s, -0.090 * k)))


def head_puff(frame):
    """Наскільки надулися щоки (кістка head більшає), 0…1."""
    f = frame
    if f < F_SHOCK:
        return 0.0
    if f < F_JET:
        return _smooth((f - F_SHOCK) / float(F_JET - F_SHOCK))
    if f < F_EXHALE:
        return 1.0
    return max(0.0, 1.0 - _smooth((f - F_EXHALE) / 6.0))


def eye_scale(frame):
    f = frame
    if f < F_SHOCK:
        return 1.0 + 0.45 * _smooth(f / float(F_SHOCK))
    if f < F_EXHALE:
        return 1.45 + 0.10 * math.sin(f * 0.7)
    if f < F_BACK:
        return 0.55
    if f < F_REST:
        return 0.55 + 0.45 * _smooth((f - F_BACK) / float(F_REST - F_BACK))
    return 1.0


def hop(frame):
    """Висота підскоку (0…1) на кадрі."""
    for f0 in HOPS:
        if f0 <= frame <= f0 + HOP_LEN:
            return math.sin(math.pi * (frame - f0) / HOP_LEN)
    return 0.0


def pose(p, C, frame):
    f = frame
    keys = [(0, lambda: C.stand(p)), (F_SHOCK, lambda: pose_shock(p, C, f)), (F_JET - 8, lambda: pose_shock(p, C, f)),
            (F_JET, lambda: pose_jet(p, C, f)), (F_JET_END, lambda: pose_jet(p, C, f)),
            (F_EXHALE, lambda: pose_exhale(p, C)), (F_BACK, lambda: pose_exhale(p, C, 0.6)),
            (F_REST, lambda: C.stand(p)), (FRAMES, lambda: C.stand(p))]
    drunk.pose_keys(p, keys, f)
    h = hop(f)
    if h > 0.0:
        # увесь клієнт підлітає (ноги разом з тазом), коліна трохи підібрані
        p.move("pelvis", (0.0, 0.0, -0.004 + HOP_HEIGHT * C.k * h))
        for sd in ("l", "r"):
            p.rot("thigh_" + sd, [(X, -14.0 * h)])
            p.rot("calf_" + sd, [(X, 26.0 * h)])
            p.rot("foot_" + sd, [(X, -10.0 * h)])
    puff = head_puff(f)
    if puff > 0.0:
        sc = 1.0 + 0.06 * puff
        p.rig.pose.bones["head"].scale = (sc, sc, sc)
    s = eye_scale(f)
    p.eyes(s, forward=max(0.0, 0.010 * (s - 1.0)))


def build_into(p, C, prefix, actions, key_frame):
    """Додає дію <prefix>EarSmoke у actions; key_frame(f) ставить ключі всіх кісток на кадр f."""
    import bpy
    rig = p.rig
    act = bpy.data.actions.new(prefix + "EarSmoke")
    rig.animation_data.action = act
    for f in range(0, FRAMES + 1):
        p.clear()
        pose(p, C, f)
        key_frame(f + 1)
    act.use_fake_user = True
    actions["EarSmoke"] = act
