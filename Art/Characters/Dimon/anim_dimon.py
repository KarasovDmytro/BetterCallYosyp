"""
Анімації Дімона, студента, ключами в Blender 5.x на скелеті з bake_rig_export_fbx.py (імена UE5 Mannequin).
Викликається з bake_rig_export_fbx.py після експорту SK_Dimon.fbx; кожна анімація — окремий FBX (лише скелет):
A_Dimon_<Name>.fbx поруч із SK_Dimon.fbx. Усі на місці, без root motion. Шаблон — Stepan/anim_stepan.py.

Дімон — спокійний клієнт уночі біля клубу: банка енергетика в правій руці (SM_Dimon_Can на hand_r; банка в C++
продовжує передпліччя, кришка — від кулака назовні), ліва рука в кишені олімпійки. Креслення Дімона — у пропорціях
Степана, збільшених у K = 1.78 / 1.75 разів, тож пози Степана беруться з множенням точок на K (A()).
  Idle     — похитується й кивує в такт музиці з клубу, раз за цикл відпиває з банки (голова назад);
  Talk     — торг: ліва рука долонею вгору «ну, по чому?», кивує;
  Angry    — вдарили — розлютився (цикл): банка піднята для замаху, лівий кулак уперед;
  Attack   — удар банкою згори (раз);
  Hit      — отримав удар (раз): голова назад, руки розлетілися;
  Hopak    — ефект горілки з салом (цикл, 5 с): Shared/hopak_anims.py;
  RedEyes  — хрінівка (Shared/khrin_anims.py, 6 с, раз): очі на лоба, обмахує рот долонею, «Апчхи!»;
  EarSmoke — медова з перцем (Shared/kettle_anims.py, 6 с, раз): «чайник» — щоки надуваються, затискає вуха,
             підстрибує, поки з вух б'є пара, і видихає «Фу-у-ух!»;
  Woozy, SitDown, Sit, LieDown, Sleep, GetUp, Wall* — «синька» від самогону: Shared/drunk_sleep_anims.py.
  Boil, FireBreath, PanicRun, Dunk, Walk — перцівка: Shared/fire_anims.py.

Руки й ноги ставляться через aim()/leg_ik(): кістка повертається так, щоб її кінець дивився на точку (метри, простір
персонажа: обличчя в -Y, ліва сторона +X, угору +Z). Повороти rot() — у «світових» осях відносно пози спокою батька:
  X- : стегно/плече вперед;  X+ : коліно згинається, корпус і голова нахиляються вперед;  Z+ : поворот уліво.
"""
import math
import os
import sys
import bpy
from mathutils import Quaternion, Vector

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Shared"))
import drunk_sleep_anims as drunk  # noqa: E402  («синька» від самогону)
import fire_anims as fire  # noqa: E402  (перцівка)
import hopak_anims as hopak  # noqa: E402  (гопак)
import khrin_anims as khrin  # noqa: E402  (хрінівка: очі на лоба, сльози, «Апчхи!»)
import kettle_anims as kettle  # noqa: E402  (медова з перцем: «чайник», пара з вух)

FPS = 30

ANIMS = {
    "Idle":    dict(frames=120, loop=True),
    "Talk":    dict(frames=72, loop=True),
    "Angry":   dict(frames=48, loop=True),
    "Attack":  dict(frames=30, loop=False),
    "Hit":     dict(frames=36, loop=False),
    "Hopak":   dict(frames=hopak.FRAMES, loop=True),
}

X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
K = 1.78 / 1.75            # Дімон відносно креслення Степана
CAN_GRIP = 0.10           # хват від зап'ястя вздовж передпліччя (AYosypClient: Hand + ArmDirection * 10 см)
CAN_LEN = 0.086           # від хвату до кришки банки (Dimon_Can.sculta)
EYE_BONES = ("eye_l", "eye_r")


def _world_q(rots):
    q = Quaternion()
    for axis, deg in rots:
        q = Quaternion(Vector(axis).normalized(), math.radians(deg)) @ q
    return q


class Poser:
    def __init__(self, rig):
        self.rig = rig
        self.rest = {b.name: b.matrix_local.to_quaternion() for b in rig.data.bones}

    def clear(self):
        for pb in self.rig.pose.bones:
            pb.rotation_mode = "QUATERNION"
            pb.rotation_quaternion = Quaternion()
            pb.location = (0, 0, 0)
            pb.scale = (1, 1, 1)

    def rot(self, name, rots):
        R = self.rest[name]
        self.rig.pose.bones[name].rotation_quaternion = R.inverted() @ _world_q(rots) @ R

    @staticmethod
    def units_per_metre():
        """Сцену перед експортом переведено в сантиметри (bake_rig_export_fbx.py, крок 5b): 1 одиниця = 1 см."""
        return 1.0 / bpy.context.scene.unit_settings.scale_length

    def move(self, name, offset):
        R = self.rest[name]
        self.rig.pose.bones[name].location = R.inverted() @ (Vector(offset) * self.units_per_metre())

    def aim(self, name, target):
        """Повернути кістку так, щоб її кінець дивився на точку target (метри, простір персонажа)."""
        bpy.context.view_layer.update()
        pb = self.rig.pose.bones[name]
        mw = self.rig.matrix_world
        head = mw @ pb.head
        cur = (mw @ pb.tail) - head
        want = Vector(target) * self.units_per_metre() - head
        if want.length < 1e-6:
            return
        q = cur.rotation_difference(want)
        m = mw @ pb.matrix
        loc = m.to_translation()
        rot = (q @ m.to_quaternion()).to_matrix().to_4x4()
        rot.translation = loc
        pb.matrix = mw.inverted() @ rot

    def arm(self, sfx, elbow, wrist, hand):
        """Рука трьома точками: лікоть, зап'ястя, куди дивиться кисть."""
        self.aim("upperarm" + sfx, elbow)
        self.aim("lowerarm" + sfx, wrist)
        self.aim("hand" + sfx, hand)

    def pos(self, name, tail=False):
        """Положення голови (або кінця) кістки в позі, метри, простір персонажа."""
        bpy.context.view_layer.update()
        pb = self.rig.pose.bones[name]
        return (self.rig.matrix_world @ (pb.tail if tail else pb.head)) / self.units_per_metre()

    def follow(self, name, rest_point):
        """Де зараз точка rest_point (метри, поза спокою), що рухається разом із кісткою name."""
        bpy.context.view_layer.update()
        pb = self.rig.pose.bones[name]
        u = self.units_per_metre()
        m = self.rig.matrix_world @ pb.matrix @ self.rig.data.bones[name].matrix_local.inverted()
        return (m @ (Vector(rest_point) * u)) / u

    def length(self, name):
        return self.rig.data.bones[name].length / self.units_per_metre()

    def leg_ik(self, sd, ankle, pole, toe=None):
        """Нога на дві кістки: стопа (кістка foot) у точці ankle, коліно в бік pole, носок — на toe."""
        H = self.pos("thigh_" + sd)
        T = Vector(ankle)
        l1, l2 = self.length("thigh_" + sd), self.length("calf_" + sd)
        d = max(1e-4, min((T - H).length, l1 + l2 - 1e-4))
        u = (T - H).normalized()
        a = (l1 * l1 - l2 * l2 + d * d) / (2 * d)
        h = math.sqrt(max(0.0, l1 * l1 - a * a))
        pv = Vector(pole)
        pv = (pv - u * pv.dot(u)).normalized()
        self.aim("thigh_" + sd, H + u * a + pv * h)
        self.aim("calf_" + sd, T)
        self.aim("foot_" + sd, toe if toe is not None else T + Vector((0, -0.105, -0.050)))

    def eyes(self, scale, forward=0.0):
        """Вирячити очі: масштаб білків і висунути вперед (-Y), метри. Без кісток очей нічого не робить."""
        for name in EYE_BONES:
            if name in self.rig.pose.bones:
                self.rig.pose.bones[name].scale = (scale, scale, scale)
                self.move(name, (0, -forward, 0))

    def key(self, frame):
        # Масштаб ключуємо теж: інакше вирячені в RedEyes очі лишилися б такими в усіх інших FBX (кістки без кривих
        # беруть поточне значення).
        for pb in self.rig.pose.bones:
            if pb.name == "root":
                continue
            pb.keyframe_insert("rotation_quaternion", frame=frame)
            pb.keyframe_insert("location", frame=frame)
            pb.keyframe_insert("scale", frame=frame)


def kv(pt):
    return tuple(c * K for c in pt)


def A(p, sfx, e, w, h):
    """Рука за точками креслення Степана (множаться на K)."""
    p.arm(sfx, kv(e), kv(w), kv(h))


def _lerp(a, b, u):
    return tuple(x + (y - x) * u for x, y in zip(a, b))


def _smooth(u):
    return u * u * (3 - 2 * u)


def _keyed(keys, frame):
    """keys: [(кадр, значення...)], значення — числа або кортежі; плавна інтерполяція між ключами."""
    for k0, k1 in zip(keys, keys[1:]):
        if k0[0] <= frame <= k1[0]:
            u = _smooth((frame - k0[0]) / (k1[0] - k0[0]))
            return [(_lerp(a, b, u) if isinstance(a, tuple) else a + (b - a) * u) for a, b in zip(k0[1:], k1[1:])]
    return list(keys[-1][1:])


def _dz(pts, dz):
    return tuple((q[0], q[1], q[2] - dz) for q in pts)


def legs_stand(p, shift=0.0):
    """shift > 0: вага на лівій нозі (таз зміщено вліво, права нога трохи зігнута)."""
    p.move("pelvis", (0.012 * shift, 0, -0.004 - 0.004 * abs(shift)))
    p.rot("pelvis", [(Y, -1.5 * shift)])
    for sd, s in (("l", 1), ("r", -1)):
        bend = 3.0 + 3.0 * max(0.0, -shift * s)
        p.rot("thigh_" + sd, [(X, -bend), (Y, 1.5 * shift)])
        p.rot("calf_" + sd, [(X, 2 * bend)])
        p.rot("foot_" + sd, [(X, -bend), (Y, -1.5 * shift)])


def slouch(p, breath=0.0, extra=0.0):
    """Розхлябаний студент: плечі вперед, голова трохи висунута."""
    p.rot("spine_01", [(X, -1.0 + extra * 0.4 + 0.5 * breath)])
    p.rot("spine_02", [(X, 3.0 + extra * 0.3)])
    p.rot("spine_03", [(X, 5.0 + extra * 0.3 - 1.0 * breath)])
    p.rot("neck_01", [(X, 6.0)])


# Права рука з банкою: лікоть зігнутий, передпліччя горизонтально вперед (-Y), банка стоїть вертикально кришкою вгору
R_REST = ((-0.295, 0.015, 1.120), (-0.255, -0.265, 1.105), (-0.240, -0.375, 1.105))
# ліва рука в кишені олімпійки; кулак на стегні; кулак уперед
L_POCKET = ((0.315, 0.030, 1.120), (0.210, -0.110, 0.935), (0.160, -0.135, 0.880))
L_HIP = ((0.420, 0.050, 1.135), (0.270, -0.050, 0.975), (0.225, -0.060, 0.935))
L_FIST = ((0.320, -0.110, 1.175), (0.215, -0.390, 1.290), (0.195, -0.465, 1.325))
MOUTH = (0.0, -0.118, 1.535)      # рот у кресленні Степана (для ковтка з банки)
CAN_LOCAL_UP = (0.0, 1.0, 0.0)    # вісь кришки в локальних координатах SM_Dimon_Can (після rot(-90, 0, 0))


def _can_lid(p):
    """Світова позиція кришки банки на поточній позі руки (відтворює AttachHandProp)."""
    d = (p.pos("hand_r") - p.pos("lowerarm_r")).normalized()
    q = Vector((0.0, 0.0, 1.0)).rotation_difference(d)
    can_up = q @ Vector(CAN_LOCAL_UP)
    grip = p.pos("hand_r") + d * ((CAN_GRIP - 0.015) * K)
    return grip + can_up * (CAN_LEN * K)


def r_rest(t, swing=1.0):
    """Банка в руці злегка погойдується в такт музиці."""
    s = 0.018 * swing * math.sin(2 * math.pi * t)
    e, w, h = R_REST
    return e, (w[0], w[1], w[2] + s), (h[0], h[1], h[2] + 1.2 * s)


def r_sip(u):
    """Права рука піднімає вертикальну банку кришкою до рота (u 0…1)."""
    d = Vector((0.55, -0.38, 0.74)).normalized()
    wrist = Vector((-0.075, -0.220, 1.430))
    hand = wrist + d * 0.10
    elbow = Vector((-0.285, -0.110, 1.190))
    e0, w0, h0 = R_REST
    return _lerp(e0, tuple(elbow), u), _lerp(w0, tuple(wrist), u), _lerp(h0, tuple(hand), u)


# ------------------------------------------------------------------ пози
def pose_idle(p, t):
    a = 2 * math.pi * t
    breath = math.sin(2 * a)
    shift = 0.6 * math.sin(a)
    legs_stand(p, shift)
    slouch(p, breath)
    beat = math.sin(8 * a)                                   # кивок у такт: 8 ударів за цикл (4 с)
    p.rot("head", [(X, -2.0 + 5.0 * beat), (Z, 6.0 * math.sin(a)), (Y, -3.0 * math.sin(a))])
    p.rot("spine_03", [(Y, 2.0 * math.sin(4 * a))])
    A(p, "_l", *L_POCKET)
    # ковток з банки на 54–84 кадрі: рука вгору, голова назад
    f = t * 120
    u = _keyed([(0, 0.0), (52, 0.0), (62, 1.0), (78, 1.0), (88, 0.0), (120, 0.0)], f)[0]
    if u > 0.0:
        p.rot("head", [(X, -2.0 + 5.0 * beat * (1 - u) - 16.0 * u), (Z, 6.0 * math.sin(a) * (1 - u))])
        e, w, h = (Vector(kv(q)) for q in r_sip(u))
        p.arm("_r", e, w, h)
        # доводимо кришку вертикальної банки точно до рота
        for _ in range(4):
            lid = _can_lid(p)
            err = (p.follow("head", Vector(kv(MOUTH))) + Vector((0, -0.014, 0.004)) - lid) * u
            e, w, h = e + err * 0.5, w + err, h + err
            p.arm("_r", e, w, h)
    else:
        A(p, "_r", *r_rest(t))


def pose_talk(p, t):
    a = 2 * math.pi * t
    legs_stand(p, 0.3 * math.sin(a))
    slouch(p, 0.0, extra=2.0)
    p.rot("spine_01", [(X, -1.0), (Z, 4.0)])
    nod = math.sin(4 * a)
    p.rot("head", [(X, -2.0 + 5.0 * nod), (Y, -5.0 * math.sin(a)), (Z, -6.0 * math.sin(a + 1.0))])
    A(p, "_r", *r_rest(t, swing=0.5))
    g = 0.5 - 0.5 * math.cos(2 * a)
    side = math.sin(a)
    wrist = (0.270 + 0.070 * side, -0.390 - 0.045 * g, 1.155 + 0.130 * g)
    elbow = (0.320, -0.075, 1.135 + 0.020 * g)
    hand = (wrist[0] + 0.03 + 0.03 * side, wrist[1] - 0.12, wrist[2] + 0.06 + 0.04 * g)
    A(p, "_l", elbow, wrist, hand)
    p.rot("clavicle_l", [(Y, 4.0 * g)])


def angry_r(t):
    """Права рука з банкою, занесеною для удару (уздовж передпліччя вперед-угору), трясе нею."""
    sh = math.sin(2 * math.pi * 3 * t)
    elbow = (-0.430, -0.090, 1.535 + 0.020 * sh)
    wrist = (-0.450, -0.330, 1.740 + 0.055 * sh)
    return elbow, wrist, (wrist[0] - 0.01, wrist[1] - 0.085, wrist[2] + 0.075)


def angry_l(t):
    sh = math.sin(2 * math.pi * 3 * t + 1.2)
    e, w, h = L_FIST
    return e, (w[0], w[1] - 0.02 * sh, w[2] + 0.02 * sh), (h[0], h[1] - 0.03 * sh, h[2] + 0.02 * sh)


def angry_body(p, t, lean=5.0, head_x=-8.0, head_z=0.0, drop=0.0):
    legs_stand(p, 0.0)
    if drop:
        p.move("pelvis", (0, 0, -drop))
    slouch(p, 0.0, extra=lean)
    p.rot("head", [(X, head_x), (Z, head_z + 5.0 * math.sin(2 * math.pi * 3 * t))])


def pose_angry(p, t):
    angry_body(p, t)
    A(p, "_r", *angry_r(t))
    A(p, "_l", *angry_l(t))


_A0 = angry_r(0.0)
_L0 = angry_l(0.0)
ATTACK_R = [
    (0, *_A0),
    (9, (-0.360, 0.065, 1.635), (-0.305, 0.130, 1.930), (-0.295, 0.160, 2.030)),    # замах: банка вгору-назад
    (14, (-0.320, -0.255, 1.360), (-0.270, -0.550, 1.210), (-0.260, -0.635, 1.155)),  # удар уперед-униз
    (18, (-0.320, -0.255, 1.345), (-0.270, -0.540, 1.165), (-0.260, -0.625, 1.100)),
    (30, *_A0),
]
ATTACK_BODY = [(0, 5.0, -8.0), (9, -4.0, -14.0), (14, 18.0, -4.0), (18, 16.0, -4.0), (30, 5.0, -8.0)]


def pose_attack(p, frame):
    lean, hx = _keyed(ATTACK_BODY, frame)
    angry_body(p, 0.0, lean=lean, head_x=hx)
    A(p, "_r", *_keyed(ATTACK_R, frame))
    A(p, "_l", *_keyed([(0, *_L0), (9, *L_HIP), (18, *L_HIP), (30, *_L0)], frame))


HIT_R = [
    (0, *_A0),
    (4, (-0.430, 0.055, 1.285), (-0.590, 0.000, 1.135), (-0.635, -0.010, 1.070)),
    (12, (-0.400, 0.040, 1.260), (-0.535, -0.045, 1.040), (-0.570, -0.055, 0.975)),
    (24, (-0.360, -0.045, 1.400), (-0.320, -0.190, 1.610), (-0.315, -0.225, 1.700)),
    (36, *_A0),
]
HIT_L = [
    (0, *_L0),
    (4, (0.430, 0.000, 1.250), (0.565, -0.055, 1.100), (0.610, -0.065, 1.030)),
    (12, (0.400, 0.020, 1.220), (0.510, -0.065, 1.020), (0.545, -0.075, 0.955)),
    (24, *_L0),
    (36, *_L0),
]
HIT_BODY = [(0, 5.0, -8.0, 0.0, 0.0), (4, -14.0, -32.0, 16.0, 0.024), (12, -7.0, -12.0, -10.0, 0.033),
            (20, 5.0, 0.0, 8.0, 0.011), (28, 6.0, -7.0, -4.0, 0.0), (36, 5.0, -8.0, 0.0, 0.0)]


def pose_hit(p, frame):
    lean, hx, hz, drop = _keyed(HIT_BODY, frame)
    angry_body(p, 0.0, lean=lean, head_x=hx, head_z=hz, drop=drop)
    if 2 <= frame <= 16:
        p.move("pelvis", (0, 0.033 * math.sin(math.pi * (frame - 2) / 14), -drop))
    A(p, "_r", *_keyed(HIT_R, frame))
    A(p, "_l", *_keyed(HIT_L, frame))


def pose_hopak(p, t):
    hopak.pose(p, t, K)


def pose_red_eyes(p, t):
    """Хрінівка вдарила: очі вирячені (пульсують), лівою долонею обмахує рот («пече!»), голова відкинута;
    банка в правій руці відставлена вбік."""
    a = 2 * math.pi * t
    sway = math.sin(a)
    legs_stand(p, 0.8 * sway)
    p.rot("spine_01", [(X, -3.0), (Y, 3.0 * sway)])
    p.rot("spine_02", [(X, -3.0)])
    p.rot("neck_01", [(X, -5.0)])
    p.rot("head", [(X, -12.0 + 4.0 * math.sin(2 * a)), (Y, 5.0 * sway), (Z, 6.0 * math.sin(a + 0.7))])
    pulse = 0.5 + 0.5 * math.sin(4 * a)
    p.eyes(1.55 + 0.25 * pulse, forward=0.008 + 0.006 * pulse)
    mouth = p.follow("head", Vector(kv(MOUTH)))
    fan = math.sin(6 * a)
    wrist = mouth + Vector((0.120 * K + 0.035 * K * fan, -0.120 * K, -0.060 * K))
    p.arm("_l", Vector(kv((0.330, -0.120, 1.200))), wrist, wrist + Vector((-0.050 * K, -0.030 * K, 0.085 * K)))
    e, w, h = R_REST
    out = 0.07 + 0.03 * math.sin(2 * a)
    A(p, "_r", (e[0] - 0.02, e[1], e[2]), (w[0] - out, w[1] - 0.03, w[2] + 0.05), (h[0] - out - 0.02, h[1] - 0.03, h[2] + 0.04))


def _right_stand(p, t, fwd):
    e, w, h = r_rest(t)
    A(p, "_r", (e[0], e[1] - fwd / K, e[2]), (w[0], w[1] - fwd / K, w[2]), (h[0], h[1] - fwd / K, h[2]))


DRUNK = drunk.Char(k=1.78 / 1.65, butt=0.085, lie_z=0.55, prop_len=CAN_LEN, right_stand=_right_stand, arm_out=0.07)

POSES = dict(Idle=pose_idle, Talk=pose_talk, Angry=pose_angry, Hopak=pose_hopak)
KHRIN = khrin.Char(k=K, stand=lambda p: pose_idle(p, 0.0), gesture=pose_red_eyes)
KETTLE = kettle.Char(k=K, stand=lambda p: pose_idle(p, 0.0))
ONCE = dict(Attack=pose_attack, Hit=pose_hit)


def build(rig):
    """Створює дії A_Dimon_<Name>; повертає {Name: action}."""
    p = Poser(rig)
    if rig.animation_data is None:
        rig.animation_data_create()
    actions = {}
    for name, cfg in ANIMS.items():
        act = bpy.data.actions.new("A_Dimon_" + name)
        rig.animation_data.action = act
        n = cfg["frames"]
        for f in range(0, n + 1):
            p.clear()
            if name in ONCE:
                ONCE[name](p, f)
            else:
                POSES[name](p, (f / n) % 1.0)
            p.key(f + 1)                                     # кадри 1..n+1; для циклу останній = перший
        act.use_fake_user = True
        actions[name] = act
    drunk.build_into(p, DRUNK, "A_Dimon_", actions, p.key)
    fire.build_into(p, DRUNK, "A_Dimon_", actions, p.key)
    khrin.build_into(p, KHRIN, "A_Dimon_", actions, p.key)
    kettle.build_into(p, KETTLE, "A_Dimon_", actions, p.key)
    # перевірка: де кришка банки, коли відпиває в Idle (має бути біля рота)
    p.clear()
    pose_idle(p, 70 / 120.0)
    lid = _can_lid(p)
    mouth = p.follow("head", Vector(kv(MOUTH)))
    print("CAN lid (m): x=%.3f y=%.3f z=%.3f, mouth x=%.3f y=%.3f z=%.3f, gap %.3f" % (lid.x, lid.y, lid.z, mouth.x, mouth.y, mouth.z, (lid - mouth).length))
    rig.animation_data.action = None
    p.clear()
    return actions


def export(rig, actions, out_dir, fbx_kwargs):
    """Кожна дія — окремий FBX (лише скелет). fbx_kwargs: ті самі осі й масштаб, що й для SK_Dimon.fbx."""
    sc = bpy.context.scene
    sc.render.fps = FPS
    for o in bpy.data.objects:
        o.select_set(o is rig)
    bpy.context.view_layer.objects.active = rig
    props = set(bpy.ops.export_scene.fbx.get_rna_type().properties.keys())
    files = []
    for name, act in actions.items():
        rig.animation_data.action = act
        frames = (ANIMS.get(name) or drunk.ANIMS.get(name) or drunk.COUNTER_ANIMS.get(name) or khrin.ANIMS.get(name)
                  or kettle.ANIMS.get(name) or fire.ANIMS[name])["frames"]
        sc.frame_start, sc.frame_end = 1, frames + 1
        path = os.path.join(out_dir, "A_Dimon_%s.fbx" % name)
        kw = dict(fbx_kwargs)
        kw.update(filepath=path, object_types={"ARMATURE"}, bake_anim=True, bake_anim_use_all_actions=False,
                  bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True,
                  bake_anim_step=1.0, bake_anim_simplify_factor=0.0, embed_textures=False, path_mode="AUTO")
        bpy.ops.export_scene.fbx(**{k: v for k, v in kw.items() if k in props})
        files.append(path)
        print("ANIM", name, frames, "frames", "->", path, os.path.getsize(path), "bytes")
    rig.animation_data.action = None
    return files
