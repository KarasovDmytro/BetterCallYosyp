"""
Анімації Валери, працівника місцевого заводу, ключами в Blender 5.x на скелеті з bake_rig_export_fbx.py.
Викликається з bake_rig_export_fbx.py після експорту SK_Valera.fbx; кожна анімація — окремий FBX (лише скелет):
A_Valera_<Name>.fbx поруч із SK_Valera.fbx. Усі на місці, без root motion. Шаблон — Stepan/anim_stepan.py.

Валера — кремезний, запальний заводчанин у касці зі слюсарним молотком у правій руці (SM_Valera_Hammer на hand_r):
  Idle     — стоїть у міцній стійці, злегка підкидає молоток і поправляє жовту каску лівою рукою;
  Talk     — заводський торг: рубає повітря лівою рукою, сперечається, молоток ритмічно похитується;
  Angry    — розлютився (цикл): бойова стійка «бичком», молоток занесений високо вправо, лівий кулак уперед;
  Attack   — важкий удар молотком з-за плеча вперед-униз (раз);
  Hit      — отримав удар (раз): відкидається назад, каска підскакує й сідає назад;
  Hopak    — ефект горілки з салом (цикл, 5 с): Shared/hopak_anims.py;
  RedEyes  — хрінівка (Shared/khrin_anims.py, 6 с, раз): очі на лоба (eye_l/eye_r), тримає лоб/каску, сльози, «Апчхи!»;
  Woozy, SitDown, Sit, LieDown, Sleep, GetUp, Shuffle, Wall* — «синька» від самогону (Shared/drunk_sleep_anims.py);
  Boil, FireBreath, PanicRun, Dunk, Walk — перцівка (Shared/fire_anims.py, каска підлітає на кістці cap).
"""
import math
import os
import sys
import bpy
from mathutils import Quaternion, Vector

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Shared"))
import drunk_sleep_anims as drunk  # noqa: E402
import fire_anims as fire  # noqa: E402
import hopak_anims as hopak  # noqa: E402
import khrin_anims as khrin  # noqa: E402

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
HAMMER_GRIP = 0.10        # хват від зап'ястя вздовж передпліччя
HAMMER_LEN = 0.36         # від хвату до кінця обуха (Valera_Hammer.sculta)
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
        if name not in self.rig.pose.bones:
            return
        R = self.rest[name]
        self.rig.pose.bones[name].rotation_quaternion = R.inverted() @ _world_q(rots) @ R

    @staticmethod
    def units_per_metre():
        """Сцену переведено в сантиметри (1 одиниця = 1 см)."""
        return 1.0 / bpy.context.scene.unit_settings.scale_length

    def move(self, name, offset):
        if name not in self.rig.pose.bones:
            return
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
        """Вирячити очі: масштаб білків і висунути вперед (-Y), метри."""
        for name in EYE_BONES:
            if name in self.rig.pose.bones:
                self.rig.pose.bones[name].scale = (scale, scale, scale)
                self.move(name, (0, -forward, 0))

    def key(self, frame):
        # Масштаб ключуємо завжди, щоб вирячені очі з RedEyes не переходили в інші FBX.
        for pb in self.rig.pose.bones:
            if pb.name == "root":
                continue
            pb.keyframe_insert("rotation_quaternion", frame=frame)
            pb.keyframe_insert("location", frame=frame)
            pb.keyframe_insert("scale", frame=frame)


def _lerp(a, b, u):
    return tuple(x + (y - x) * u for x, y in zip(a, b))


def _smooth(u):
    u = max(0.0, min(1.0, u))
    return u * u * (3 - 2 * u)


def _keyed(keys, frame):
    for k0, k1 in zip(keys, keys[1:]):
        if k0[0] <= frame <= k1[0]:
            u = _smooth((frame - k0[0]) / (k1[0] - k0[0]))
            return [(_lerp(a, b, u) if isinstance(a, tuple) else a + (b - a) * u) for a, b in zip(k0[1:], k1[1:])]
    return list(keys[-1][1:])


def legs_stand(p, shift=0.0, wide=0.0):
    """Кремезна стійка: ширша постановка ніг і перенесення ваги."""
    p.move("pelvis", (0.014 * shift, 0, -0.008 - 0.006 * abs(shift)))
    p.rot("pelvis", [(Y, -1.6 * shift)])
    for sd, s in (("l", 1), ("r", -1)):
        bend = 4.0 + 3.0 * max(0.0, -shift * s)
        p.rot("thigh_" + sd, [(X, -bend), (Y, 1.6 * shift + s * wide)])
        p.rot("calf_" + sd, [(X, 2 * bend)])
        p.rot("foot_" + sd, [(X, -bend), (Y, -1.6 * shift - s * wide)])


def sturdy_torso(p, breath=0.0, extra=0.0):
    """Трохи нахилена вперед впевнена постава заводчанина."""
    p.rot("spine_01", [(X, 0.5 + extra * 0.4 + 0.6 * breath)])
    p.rot("spine_02", [(X, 2.0 + extra * 0.35)])
    p.rot("spine_03", [(X, 3.0 + extra * 0.25 - 0.8 * breath)])
    p.rot("neck_01", [(X, 3.0)])


# Руки у спокої та ключові пози
R_REST = ((-0.310, 0.020, 1.135), (-0.345, -0.025, 0.845), (-0.350, -0.035, 0.725))
L_REST = ((0.310, 0.020, 1.135), (0.345, -0.025, 0.845), (0.350, -0.035, 0.725))
L_HIP = ((0.420, 0.040, 1.160), (0.270, -0.060, 0.995), (0.220, -0.075, 0.955))
L_FIST = ((0.335, -0.115, 1.195), (0.220, -0.405, 1.310), (0.195, -0.480, 1.345))


def r_rest(t, swing=1.0):
    """Молоток у правій руці легенько погойдується."""
    s = 0.028 * swing * math.sin(2 * math.pi * t)
    e, w, h = R_REST
    return e, (w[0], w[1] + s, w[2]), (h[0], h[1] + 1.3 * s, h[2])


# ------------------------------------------------------------------ пози
def pose_idle(p, t):
    a = 2 * math.pi * t
    breath = math.sin(2 * a)
    shift = 0.6 * math.sin(a)
    legs_stand(p, shift)
    sturdy_torso(p, breath)
    look = math.sin(a) ** 3
    p.rot("head", [(Z, 15.0 * look), (X, -2.0 + 1.8 * math.sin(3 * a)), (Y, -2.5 * look)])

    # Права рука: у першій половині трохи підкидає/погойдує молоток
    f = t * 120
    e_r, w_r, h_r = r_rest(t, swing=0.7)
    if 12 <= f <= 44:
        heft = math.sin(math.pi * (f - 12) / 32.0)
        w_r = (w_r[0], w_r[1] - 0.06 * heft, w_r[2] + 0.08 * heft)
        h_r = (h_r[0], h_r[1] - 0.09 * heft, h_r[2] + 0.11 * heft)
    p.arm("_r", e_r, w_r, h_r)

    # Ліва рука: спокій -> піднімається й поправляє козирок каски -> назад
    hat_tgt = p.follow("head", (0.045, -0.170, 1.655))
    l_hat = ((0.350, -0.160, 1.240), tuple(hat_tgt + Vector((0.120, -0.025, -0.015))), tuple(hat_tgt))
    keys = [(0, *L_REST), (52, *L_REST), (64, *l_hat), (84, *l_hat), (98, *L_REST), (120, *L_REST)]
    e_l, w_l, h_l = _keyed(keys, f)
    if 62 <= f <= 88:
        nudge = math.sin(math.pi * (f - 62) / 26.0)
        p.rot("cap", [(X, -5.0 * nudge), (Z, 4.0 * nudge)])
    p.arm("_l", e_l, w_l, h_l)


def pose_talk(p, t):
    """Заводський торг: сперечається, активно жестикулює лівою рукою, молоток ритмічно похитується."""
    a = 2 * math.pi * t
    legs_stand(p, 0.35 * math.sin(a), wide=1.5)
    sturdy_torso(p, 0.0, extra=3.0)
    p.rot("spine_01", [(X, 1.0), (Z, 5.0 * math.sin(a))])
    nod = math.sin(4 * a)
    p.rot("head", [(X, -2.0 + 5.0 * nod), (Y, -6.0 * math.sin(a)), (Z, -8.0 * math.sin(a + 0.8))])
    p.arm("_r", *r_rest(t, swing=1.2))
    g = 0.5 - 0.5 * math.cos(2 * a)
    side = math.sin(a)
    wrist = (0.265 + 0.085 * side, -0.405 - 0.055 * g, 1.175 + 0.145 * g)
    elbow = (0.335, -0.085, 1.155 + 0.025 * g)
    hand = (wrist[0] + 0.03 + 0.04 * side, wrist[1] - 0.12, wrist[2] + 0.06 + 0.04 * g)
    p.arm("_l", elbow, wrist, hand)
    p.rot("clavicle_l", [(Y, 5.0 * g)])


def angry_r(t):
    """Права рука з молотком занесена високо й похитується перед ударом."""
    sh = math.sin(2 * math.pi * 3 * t)
    elbow = (-0.435, -0.095, 1.565 + 0.022 * sh)
    wrist = (-0.455, -0.335, 1.780 + 0.055 * sh)
    return elbow, wrist, (wrist[0] - 0.01, wrist[1] - 0.090, wrist[2] + 0.080)


def angry_l(t):
    sh = math.sin(2 * math.pi * 3 * t + 1.2)
    e, w, h = L_FIST
    return e, (w[0], w[1] - 0.022 * sh, w[2] + 0.022 * sh), (h[0], h[1] - 0.032 * sh, h[2] + 0.022 * sh)


def angry_body(p, t, lean=6.0, head_x=-7.0, head_z=0.0, drop=0.0):
    legs_stand(p, 0.0, wide=2.5)
    if drop:
        p.move("pelvis", (0, 0, -drop))
    sturdy_torso(p, 0.0, extra=lean)
    p.rot("head", [(X, head_x), (Z, head_z + 5.0 * math.sin(2 * math.pi * 3 * t))])


def pose_angry(p, t):
    angry_body(p, t)
    p.arm("_r", *angry_r(t))
    p.arm("_l", *angry_l(t))


_A0 = angry_r(0.0)
_L0 = angry_l(0.0)
ATTACK_R = [
    (0, *_A0),
    (9, (-0.370, 0.075, 1.665), (-0.335, 0.145, 1.960), (-0.330, 0.180, 2.060)),     # замах молотком угору-назад
    (14, (-0.335, -0.265, 1.380), (-0.315, -0.575, 1.220), (-0.310, -0.665, 1.160)),  # удар прямо вперед-униз
    (18, (-0.335, -0.265, 1.360), (-0.315, -0.560, 1.175), (-0.310, -0.650, 1.110)),
    (30, *_A0),
]
ATTACK_BODY = [(0, 6.0, -7.0), (9, -4.0, -14.0), (14, 20.0, -3.0), (18, 17.0, -3.0), (30, 6.0, -7.0)]


def pose_attack(p, frame):
    lean, hx = _keyed(ATTACK_BODY, frame)
    angry_body(p, 0.0, lean=lean, head_x=hx)
    p.arm("_r", *_keyed(ATTACK_R, frame))
    p.arm("_l", *_keyed([(0, *_L0), (9, *L_HIP), (18, *L_HIP), (30, *_L0)], frame))


HIT_R = [
    (0, *_A0),
    (4, (-0.435, 0.055, 1.305), (-0.595, 0.000, 1.155), (-0.640, -0.010, 1.090)),
    (12, (-0.405, 0.040, 1.280), (-0.540, -0.045, 1.060), (-0.575, -0.055, 0.995)),
    (24, (-0.365, -0.045, 1.425), (-0.325, -0.195, 1.635), (-0.320, -0.230, 1.725)),
    (36, *_A0),
]
HIT_L = [
    (0, *_L0),
    (4, (0.435, 0.000, 1.270), (0.570, -0.055, 1.120), (0.615, -0.065, 1.050)),
    (12, (0.405, 0.020, 1.240), (0.515, -0.065, 1.040), (0.550, -0.075, 0.975)),
    (24, *_L0),
    (36, *_L0),
]
HIT_BODY = [
    (0, 6.0, -7.0, 0.0, 0.0),
    (4, -14.0, -30.0, 16.0, 0.024),
    (12, -7.0, -11.0, -10.0, 0.032),
    (20, 5.0, 0.0, 8.0, 0.010),
    (28, 7.0, -6.0, -4.0, 0.0),
    (36, 6.0, -7.0, 0.0, 0.0),
]


def pose_hit(p, frame):
    lean, hx, hz, drop = _keyed(HIT_BODY, frame)
    angry_body(p, 0.0, lean=lean, head_x=hx, head_z=hz, drop=drop)
    if 2 <= frame <= 16:
        p.move("pelvis", (0, 0.032 * math.sin(math.pi * (frame - 2) / 14), -drop))
    # Каска підстрибує при ударі й сідає назад
    if 2 <= frame <= 20:
        jolt = math.sin(math.pi * (frame - 2) / 18.0)
        p.move("cap", (0, 0.012 * jolt, 0.038 * jolt))
        p.rot("cap", [(X, -15.0 * jolt), (Z, 6.0 * jolt)])
    p.arm("_r", *_keyed(HIT_R, frame))
    p.arm("_l", *_keyed(HIT_L, frame))


def pose_hopak(p, t):
    hopak.pose(p, t, 1.78 / 1.75)


def pose_red_eyes(p, t):
    """Жест хрінівки (Shared/khrin_anims.py керує очима й чихом): лівою рукою притримує лоб/каску, похитується."""
    a = 2 * math.pi * t
    sway = math.sin(a)
    legs_stand(p, 0.8 * sway)
    p.rot("spine_01", [(X, -4.0), (Y, 3.0 * sway)])
    p.rot("spine_02", [(X, -3.0)])
    p.rot("spine_03", [(X, -2.0 + 2.0 * math.sin(2 * a))])
    p.rot("neck_01", [(X, -6.0)])
    p.rot("head", [(X, -14.0 + 4.0 * math.sin(2 * a)), (Y, 6.0 * sway), (Z, 8.0 * math.sin(a + 0.7))])
    fore = p.follow("head", (0.0, -0.155, 1.655))
    p.arm("_l", (0.330, -0.220, 1.460), fore + Vector((0.115, 0.030, 0.020)), fore + Vector((-0.060, 0.000, 0.010)))
    e, w, h = R_REST
    out = 0.07 + 0.03 * math.sin(2 * a)
    p.arm("_r", (e[0] - 0.02, e[1], e[2]), (w[0] - out, w[1] - 0.03, w[2] + 0.05),
          (h[0] - out - 0.02, h[1] - 0.03, h[2] + 0.04))


def _right_stand(p, t, fwd):
    e, w, h = r_rest(t)
    p.arm("_r", (e[0], e[1] - fwd, e[2]), (w[0], w[1] - fwd, w[2]), (h[0], h[1] - fwd, h[2]))


DRUNK = drunk.Char(k=1.08, butt=0.090, lie_z=0.57, prop_len=HAMMER_LEN, right_stand=_right_stand, arm_out=0.085)
KHRIN = khrin.Char(k=1.78 / 1.75, stand=lambda p: pose_idle(p, 0.0), gesture=pose_red_eyes)

POSES = dict(Idle=pose_idle, Talk=pose_talk, Angry=pose_angry, Hopak=pose_hopak)
ONCE = dict(Attack=pose_attack, Hit=pose_hit)


def build(rig):
    """Створює дії A_Valera_<Name>; повертає {Name: action}."""
    p = Poser(rig)
    if rig.animation_data is None:
        rig.animation_data_create()
    actions = {}
    for name, cfg in ANIMS.items():
        act = bpy.data.actions.new("A_Valera_" + name)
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
    drunk.build_into(p, DRUNK, "A_Valera_", actions, p.key)
    fire.build_into(p, DRUNK, "A_Valera_", actions, p.key)
    khrin.build_into(p, KHRIN, "A_Valera_", actions, p.key)
    # перевірка положення обуха молотка в Idle
    p.clear()
    legs_stand(p, 0.0)
    sturdy_torso(p)
    p.arm("_r", *R_REST)
    d = (p.pos("hand_r") - p.pos("lowerarm_r")).normalized()
    tip = p.pos("hand_r") + d * (HAMMER_GRIP + HAMMER_LEN)
    print("HAMMER tip (m): x=%.3f y=%.3f z=%.3f" % (tip.x, tip.y, tip.z))
    rig.animation_data.action = None
    p.clear()
    return actions


def export(rig, actions, out_dir, fbx_kwargs):
    """Кожна дія — окремий FBX (лише скелет). fbx_kwargs: ті самі осі й масштаб, що й для SK_Valera.fbx."""
    sc = bpy.context.scene
    sc.render.fps = FPS
    for o in bpy.data.objects:
        o.select_set(o is rig)
    bpy.context.view_layer.objects.active = rig
    props = set(bpy.ops.export_scene.fbx.get_rna_type().properties.keys())
    files = []
    for name, act in actions.items():
        rig.animation_data.action = act
        frames = (ANIMS.get(name) or drunk.ANIMS.get(name) or khrin.ANIMS.get(name) or fire.ANIMS[name])["frames"]
        sc.frame_start, sc.frame_end = 1, frames + 1
        path = os.path.join(out_dir, "A_Valera_%s.fbx" % name)
        kw = dict(fbx_kwargs)
        kw.update(
            filepath=path,
            object_types={"ARMATURE"},
            bake_anim=True,
            bake_anim_use_all_actions=False,
            bake_anim_use_nla_strips=False,
            bake_anim_force_startend_keying=True,
            bake_anim_step=1.0,
            bake_anim_simplify_factor=0.0,
            embed_textures=False,
            path_mode="AUTO",
        )
        bpy.ops.export_scene.fbx(**{k: v for k, v in kw.items() if k in props})
        files.append(path)
        print("ANIM", name, frames, "frames", "->", path, os.path.getsize(path), "bytes")
    rig.animation_data.action = None
    return files
