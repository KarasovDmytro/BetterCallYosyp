"""
Гопак (ефект горілки з салом) для анімованих клієнтів: спільна поза в Blender 5.x на скелеті UE5 Mannequin.
Викликається з anim_<name>.py: pose(p, t, k) на кожен кадр циклу (t = 0…1), p — Poser персонажа
(rot, move, aim, arm, pos, length, leg_ik, як у Stepan/anim_stepan.py).

Цикл FRAMES кадрів (5 с), як у сценічному гопаку:
  0.00–0.40  присядка: таз низько, ноги по черзі викидаються вперед (3 рази кожна), руки розкинуті вгору,
             корпус крутиться за ногою;
  0.40–0.66  підвівся й тупцює: коліна по черзі високо, ліва рука в боки, предмет у правій крутиться над головою;
  0.66–0.72  присів, руки відведені назад — набирає розгін;
  0.72–0.84  стрибок-розніжка: таз злітає, прямі ноги розходяться в боки, руки вгору;
  0.84–1.00  приземлився в широку присядку, руки в боки, і знову в присядку.
Числа задано для Степана (175 см) і множаться на k = зріст / 1.75. Обличчя в -Y, ліва сторона +X, угору +Z.
Пил у грі (AYosypClient::TickDrinkFx) летить, коли викинута чи піднята нога тупає вниз, і кільцем — на приземленні.
"""
import math
from mathutils import Vector

FRAMES = 150
X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)

SPINE = ("s1x", "s1z", "s2x", "s2y", "s3x", "nx", "hx", "hy", "hz", "prx", "pry", "prz")


def _sm(u):
    u = max(0.0, min(1.0, u))
    return u * u * (3 - 2 * u)


def _base(**kw):
    st = {k: 0.0 for k in SPINE}
    st.update(kw)
    return st


def _mirror(v, s):
    return Vector((v[0] * s, v[1], v[2]))


def _arms(right, left):
    """right/left: (плече, передпліччя, кисть) — напрямки; left задається для лівої руки (x > 0 — назовні)."""
    return {"arm_r": tuple(Vector(d) for d in right), "arm_l": tuple(Vector(d) for d in left)}


class _Ctx:
    """Виміри персонажа в позі спокою (кульшові суглоби, довжина ноги) і масштаб."""

    def __init__(self, p, k):
        self.k = k
        self.hip = {sd: p.pos("thigh_" + sd) for sd in ("l", "r")}
        self.leg = p.length("thigh_l") + p.length("calf_l")


def _foot(ankle, toe, pole):
    return (Vector(ankle), Vector(toe), Vector(pole))


def _squat(c, ph):
    """Присядка з викиданням ніг; ph — фаза (ціле число — обидві ноги в присядці)."""
    k, a = c.k, 2 * math.pi * ph
    kl = max(0.0, math.sin(a)) ** 0.8
    kr = max(0.0, -math.sin(a)) ** 0.8
    st = _base(s1x=-6.0, s1z=8.0 * math.sin(a), s2x=-3.0, s2y=-4.0 * math.sin(a), s3x=-2.0, nx=3.0,
               hx=-6.0 + 5.0 * math.sin(2 * a), hz=-8.0 * math.sin(a), prz=6.0 * math.sin(a))
    st["pel"] = Vector((0.015 * math.sin(a), 0.02, -(0.235 + 0.03 * math.cos(2 * a)))) * k
    for sd, s, kk in (("l", 1, kl), ("r", -1, kr)):
        squat = Vector((s * 0.165, -0.055, 0.095)) * k
        kick = Vector((s * 0.150, -0.585, 0.340)) * k
        ankle = squat.lerp(kick, kk)
        toe = (ankle + Vector((0, -0.125, -0.055)) * k).lerp(ankle + Vector((0, -0.115, 0.065)) * k, kk)
        st["leg_" + sd] = _foot(ankle, toe, (s * 0.5, -1.0, 0.2))
    b = 0.15 * math.sin(2 * a)
    st.update(_arms(((-1.0, -0.05, 0.55 + b), (-0.9, -0.10, 0.95 + b), (-0.6, -0.10, 1.0)),
                    ((1.0, -0.05, 0.55 - b), (0.9, -0.10, 0.95 - b), (0.6, -0.10, 1.0))))
    return st


def _stamp(c, ph):
    """Стоїть і тупцює: коліна по черзі високо, ліва рука в боки, предмет крутиться над головою."""
    k, a = c.k, 2 * math.pi * ph
    sa = math.sin(a)
    kl = max(0.0, sa) ** 1.5
    kr = max(0.0, -sa) ** 1.5
    st = _base(s1x=2.0, s1z=-6.0 * sa, s2y=6.0 * sa, nx=2.0, hx=-4.0 + 3.0 * math.sin(2 * a), hz=10.0 * sa,
               hy=-5.0 * sa, pry=-5.0 * sa, prz=6.0 * sa)
    st["pel"] = Vector((0.03 * sa, 0.0, -0.03 - 0.025 * (1 - abs(sa)))) * k
    for sd, s, kk in (("l", 1, kl), ("r", -1, kr)):
        ankle = Vector((s * 0.150, -0.020, 0.090)).lerp(Vector((s * 0.160, -0.200, 0.380)), kk) * k
        toe = ankle + Vector((0, -0.110, -0.060 - 0.040 * kk)) * k
        st["leg_" + sd] = _foot(ankle, toe, (s * 0.2, -1.0, 0.3))
    tw = 4 * math.pi * ph
    lo = (0.25 + 0.45 * math.cos(tw), -0.10 + 0.45 * math.sin(tw), 1.0)
    st.update(_arms(((-0.55, -0.10, 0.85), lo, lo),
                    ((1.0, 0.30, -0.70), (-0.60, -0.30, -0.50), (-0.60, -0.20, -0.40))))
    return st


def _crouch(c):
    """Набирає розгін перед стрибком: глибоко присів, корпус уперед, руки відведені назад."""
    k = c.k
    st = _base(s1x=18.0, s2x=8.0, s3x=4.0, nx=-8.0, hx=-6.0)
    st["pel"] = Vector((0.0, 0.02, -0.33)) * k
    for sd, s in (("l", 1), ("r", -1)):
        ankle = Vector((s * 0.170, -0.040, 0.090)) * k
        st["leg_" + sd] = _foot(ankle, ankle + Vector((0, -0.125, -0.055)) * k, (s * 0.4, -1.0, 0.2))
    st.update(_arms(((-0.25, 0.70, -0.75), (-0.20, 0.90, -0.40), (-0.20, 0.90, -0.40)),
                    ((0.25, 0.70, -0.75), (0.20, 0.90, -0.40), (0.20, 0.90, -0.40))))
    return st


def _split(c):
    """Вершина стрибка: прямі ноги розійшлися в боки й угору, руки вгору, голова задерта."""
    k = c.k
    st = _base(s1x=-8.0, s2x=-4.0, s3x=-2.0, nx=-4.0, hx=-10.0)
    st["pel"] = Vector((0.0, 0.04, 0.38)) * k
    for sd, s in (("l", 1), ("r", -1)):
        d = Vector((s * 0.93, -0.28, 0.25)).normalized()
        hip = c.hip[sd] + st["pel"]
        ankle = hip + d * c.leg * 0.97
        st["leg_" + sd] = _foot(ankle, ankle + d * 0.12 * k, (0.0, -0.4, 1.0))
    st.update(_arms(((-0.55, -0.10, 0.85), (-0.45, -0.12, 0.90), (-0.45, -0.12, 0.90)),
                    ((0.55, -0.10, 0.85), (0.45, -0.12, 0.90), (0.45, -0.12, 0.90))))
    return st


def _land(c):
    """Приземлився в широку присядку, руки в боки на рівні плечей."""
    k = c.k
    st = _base(s1x=12.0, s2x=4.0, nx=-4.0, hx=-2.0)
    st["pel"] = Vector((0.0, 0.0, -0.30)) * k
    for sd, s in (("l", 1), ("r", -1)):
        ankle = Vector((s * 0.200, -0.050, 0.090)) * k
        st["leg_" + sd] = _foot(ankle, ankle + Vector((0, -0.125, -0.055)) * k, (s * 0.6, -1.0, 0.2))
    st.update(_arms(((-1.0, -0.10, 0.15), (-1.0, -0.15, 0.20), (-1.0, -0.15, 0.20)),
                    ((1.0, -0.10, 0.15), (1.0, -0.15, 0.20), (1.0, -0.15, 0.20))))
    return st


def _blend(a, b, u):
    out = {}
    for key, va in a.items():
        vb = b[key]
        if isinstance(va, tuple):
            out[key] = tuple(x.lerp(y, u) for x, y in zip(va, vb))
        elif isinstance(va, Vector):
            out[key] = va.lerp(vb, u)
        else:
            out[key] = va + (vb - va) * u
    return out


def state(c, t):
    if t < 0.40:
        return _squat(c, t / 0.40 * 3.0)
    if t < 0.46:
        return _blend(_squat(c, 0.0), _stamp(c, 0.0), _sm((t - 0.40) / 0.06))
    if t < 0.66:
        return _stamp(c, (t - 0.46) / 0.20 * 2.0)
    if t < 0.72:
        return _blend(_stamp(c, 0.0), _crouch(c), _sm((t - 0.66) / 0.05))
    if t < 0.84:
        u = (t - 0.72) / 0.12
        return _blend(_crouch(c), _split(c), math.sin(math.pi * u) ** 0.8)
    if t < 0.90:
        return _blend(_crouch(c), _land(c), _sm((t - 0.84) / 0.04))
    return _blend(_land(c), _squat(c, 0.0), _sm((t - 0.90) / 0.10))


def _arm(p, sfx, dirs):
    up, lo, hand = (d.normalized() for d in dirs)
    s = p.pos("upperarm" + sfx)
    e = s + up * 0.30
    w = e + lo * 0.28
    p.arm(sfx, e, w, w + hand * 0.10)


def apply(p, st):
    p.move("pelvis", st["pel"])
    p.rot("pelvis", [(X, st["prx"]), (Y, st["pry"]), (Z, st["prz"])])
    p.rot("spine_01", [(X, st["s1x"]), (Z, st["s1z"])])
    p.rot("spine_02", [(X, st["s2x"]), (Y, st["s2y"])])
    p.rot("spine_03", [(X, st["s3x"])])
    p.rot("neck_01", [(X, st["nx"])])
    p.rot("head", [(X, st["hx"]), (Y, st["hy"]), (Z, st["hz"])])
    for sd in ("l", "r"):
        ankle, toe, pole = st["leg_" + sd]
        p.leg_ik(sd, ankle, pole, toe)
    _arm(p, "_r", st["arm_r"])
    _arm(p, "_l", st["arm_l"])


def pose(p, t, k=1.0):
    """Поза гопака в момент t (0…1) циклу; викликати після p.clear()."""
    c = _Ctx(p, k)
    apply(p, state(c, t))
