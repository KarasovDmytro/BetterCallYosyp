"""
Спільна анімація хрінівки для клієнтів з кістками очей (Степан, Ніна, дід Михайло, Колян): A_<Name>_RedEyes.

Одна анімація на весь ефект напою (DrinkEffectSeconds = 6 с, 180 кадрів, не цикл):
  0–7      — хрінівка вдарила: очі вилазять з орбіт (кістки eye_l/eye_r, масштаб до 2.6 і назад до 2.1, уперед до 3 см);
  7–104    — «очі на лоба»: жест персонажа (gesture — його pose_red_eyes: Степан тримається за лоба, Ніна
             обмахується долонею…), очі пульсують; C++ пускає сльози фонтанчиками;
  104–138  — набирає повітря: «А… а-а… а-а-а…» — голова й груди сіпаються вгору трьома ривками, очі мружаться,
             ліва рука пальцем під носом;
  138      — «А-А-АПЧХИ-И-И!» (SNEEZE_AT = 4.6 с = AYosypClient::SneezeTime): тулуб і голова смикаються вперед,
             долоня на носі, очі заплющені, кашкет / зачіска (кістка cap) підлітає;
  141–180  — відходить і стоїть, як у Idle (кадр 0 = кадр 180 = Idle на t = 0).

Чих у C++ (Orders/YosypClientDrinkFx.cpp) — бризки з носа, Йосипа в конусі відкидає й застилає очі сльозами,
тож SNEEZE_AT і WINDUP мусять збігатися з AYosypClient::SneezeTime / SneezeWindupSeconds.

Персонаж дає Char: k — зріст / 1.75 м; stand(p) — стоїть, як в Idle на t = 0 (з предметом у правій руці);
gesture(p, t) — його цикл «очі на лоба» (t 0…1 за 2 с). Переходи — змішування поз з drunk_sleep_anims
(тулуб через slerp, руки й ноги через точки суглобів).
"""
import math
from mathutils import Vector

import drunk_sleep_anims as drunk

X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
FPS = 30
FRAMES = 180               # 6 с = DrinkEffectSeconds (Data/Balance.csv)
SNEEZE_AT = 4.6            # с, AYosypClient::SneezeTime
WINDUP = 1.0               # с, AYosypClient::SneezeWindupSeconds
GESTURE_CYCLE = 60         # кадрів на один цикл жесту
F_POP = 7
F_SNEEZE = int(round(SNEEZE_AT * FPS))     # 138
F_WIND = F_SNEEZE - int(round(WINDUP * FPS)) - 4   # 104: трохи раніше за репліку «А… а-а…»
F_HOLD = F_SNEEZE + 3
F_BACK = F_SNEEZE + 12
F_REST = FRAMES - 8

ANIMS = {"RedEyes": dict(frames=FRAMES, loop=False)}


class Char:
    def __init__(self, k, stand, gesture):
        self.k, self.stand, self.gesture = k, stand, gesture


def _smooth(u):
    u = max(0.0, min(1.0, u))
    return u * u * (3 - 2 * u)


def _nose(p, C):
    """Ніс у поточній позі: від основи кістки head уперед і вгору (масштаб за зростом)."""
    upm = p.units_per_metre()
    base = p.rig.data.bones["head"].head_local / upm
    return p.follow("head", base + Vector((0.0, -0.118 * C.k, 0.100 * C.k)))


def _left_to_nose(p, C, cover):
    """Ліва рука біля носа: cover 0 — пальцем під носом (стримує чих), 1 — долонею затуляє ніс і рот."""
    k = C.k
    sh = p.pos("upperarm_l")
    nose = _nose(p, C)
    wrist = nose + Vector((0.075 * k - 0.035 * k * cover, -0.055 * k, -0.045 * k - 0.030 * k * cover))
    hand = wrist + Vector((-0.085 * k, -0.010 * k, 0.010 * k + 0.050 * k * cover))
    elbow = Vector((sh.x + 0.070 * k, (sh.y + wrist.y) * 0.5 - 0.030 * k, (sh.z + wrist.z) * 0.5 - 0.200 * k))
    p.arm("_l", elbow, wrist, hand)


def pose_windup(p, C, frame):
    """Набирає повітря трьома ривками «а… а-а… а-а-а…»: груди й голова назад-угору, палець під носом."""
    C.stand(p)
    depth = _smooth((frame - F_WIND) / float(F_SNEEZE - F_WIND))
    jerk = 0.18 * max(0.0, math.sin(math.pi * ((frame - F_WIND) % 11) / 11.0)) if frame < F_SNEEZE else 0.0
    d = min(1.15, depth + jerk)
    p.rot("spine_01", [(X, -5.0 * d)])
    p.rot("spine_02", [(X, -7.0 * d)])
    p.rot("spine_03", [(X, -5.0 * d)])
    p.rot("neck_01", [(X, -9.0 * d)])
    p.rot("head", [(X, -24.0 * d), (Z, 5.0 * d), (Y, -4.0 * d)])
    _left_to_nose(p, C, 0.0)


def pose_sneeze(p, C, strength=1.0):
    """«АПЧХИ!»: тулуб і голова смикаються вперед-униз, долоня затуляє ніс."""
    C.stand(p)
    s = strength
    p.rot("spine_01", [(X, 14.0 * s)])
    p.rot("spine_02", [(X, 10.0 * s)])
    p.rot("spine_03", [(X, 7.0 * s)])
    p.rot("neck_01", [(X, 8.0 * s)])
    p.rot("head", [(X, 24.0 * s), (Z, -5.0 * s)])
    _left_to_nose(p, C, 1.0)


def eye_scale(frame):
    """Масштаб білків: вилазять (2.1), пульсують біля 1.7, мружаться перед чихом, заплющені в чих, назад до 1."""
    f = frame
    if f < F_POP:
        return 1.0 + 1.6 * _smooth(f / float(F_POP))
    if f < F_POP + 8:
        return 2.6 - 0.5 * _smooth((f - F_POP) / 8.0)
    if f < F_WIND:
        return 2.1 + 0.3 * (0.5 + 0.5 * math.sin(4 * 2 * math.pi * (f - F_POP - 8) / GESTURE_CYCLE))
    if f < F_SNEEZE:
        return 2.1 - 1.35 * _smooth((f - F_WIND) / float(F_SNEEZE - F_WIND))
    if f < F_BACK:
        return 0.45
    if f < F_REST:
        return 0.45 + 0.55 * _smooth((f - F_BACK) / float(F_REST - F_BACK))
    return 1.0


def cap_lift(frame):
    """Наскільки підлітає кашкет / зачіска від чиху (0…1)."""
    if F_SNEEZE <= frame <= F_SNEEZE + 22:
        return math.sin(math.pi * (frame - F_SNEEZE) / 22.0)
    return 0.0


def pose(p, C, frame):
    f = frame

    def gesture():
        C.gesture(p, ((f - F_POP) / float(GESTURE_CYCLE)) % 1.0)

    keys = [(0, lambda: C.stand(p)), (F_POP, gesture), (F_WIND, gesture),
            (F_SNEEZE - 10, lambda: pose_windup(p, C, f)), (F_SNEEZE, lambda: pose_windup(p, C, f)),
            (F_HOLD, lambda: pose_sneeze(p, C)), (F_BACK, lambda: pose_sneeze(p, C, 0.55)),
            (F_REST, lambda: C.stand(p)), (FRAMES, lambda: C.stand(p))]
    drunk.pose_keys(p, keys, f)
    s = eye_scale(f)
    p.eyes(s, forward=max(0.0, 0.020 * (s - 1.0)))      # вилазять з орбіт аж за окуляри
    lift = cap_lift(f)
    if "cap" in p.rig.pose.bones and lift > 0.0:
        p.move("cap", (0.0, 0.03 * C.k * lift, 0.12 * C.k * lift))
        p.rot("cap", [(X, -18.0 * lift), (Z, 10.0 * lift)])


def build_into(p, C, prefix, actions, key_frame):
    """Додає дію <prefix>RedEyes у actions; key_frame(f) ставить ключі всіх кісток на кадр f."""
    import bpy
    rig = p.rig
    act = bpy.data.actions.new(prefix + "RedEyes")
    rig.animation_data.action = act
    for f in range(0, FRAMES + 1):
        p.clear()
        pose(p, C, f)
        key_frame(f + 1)
    act.use_fake_user = True
    actions["RedEyes"] = act
