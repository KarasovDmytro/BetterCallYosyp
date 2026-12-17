"""
Анімації діда Михайла ключами в Blender 5.x на скелеті з bake_rig_export_fbx.py (імена UE5 Mannequin).
Викликається з bake_rig_export_fbx.py після експорту SK_Mykhailo.fbx; кожна анімація — окремий FBX (лише скелет):
A_Mykhailo_<Name>.fbx поруч із SK_Mykhailo.fbx. Усі на місці, без root motion. Шаблон — Paraska/anim_paraska.py.

Михайло — клієнт: стоїть на своєму місці з ціпком у правій руці (SM_Mykhailo_Cane на hand_r).
  Idle   — спирається на ціпок, зрідка підкручує вуса лівою рукою, роззирається;
  Talk   — торг/розмова: спирається на ціпок, ліва рука пояснює долонею вгору, кивує;
  Angry  — агресія (цикл): погрожує піднятим ціпком, ліва рука в боки, голова вперед;
  Attack — удар ціпком згори (раз), починається й закінчується позою Angry;
  Hit    — отримав удар від Йосипа (раз): голова назад, похитнувся, знову Angry;
  Hopak  — ефект горілки з салом (цикл, 5 с): присядка з викиданням ніг, тупцювання, стрибок-розніжка (Shared/hopak_anims.py).
  RedEyes — хрінівка (Shared/khrin_anims.py, 6 с, раз): очі на лоба (кістки eye_l/eye_r), сльози, «Апчхи!» (кепка підлітає).
  Woozy, SitDown, Sit, LieDown, Sleep, GetUp — «синька» від самогону: Shared/drunk_sleep_anims.py.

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
import drunk_sleep_anims as drunk  # noqa: E402  (Woozy, SitDown, Sit, LieDown, Sleep, GetUp — «синька» від самогону)
import fire_anims as fire  # noqa: E402  (Boil, FireBreath, PanicRun, Dunk, Walk — перцівка)
import hopak_anims as hopak  # noqa: E402  (гопак)
import khrin_anims as khrin  # noqa: E402  (хрінівка: очі на лоба, сльози, «Апчхи!»)

FPS = 30

ANIMS = {
    "Idle":   dict(frames=96, loop=True),
    "Talk":   dict(frames=72, loop=True),
    "Angry":  dict(frames=48, loop=True),
    "Attack": dict(frames=30, loop=False),
    "Hit":    dict(frames=36, loop=False),
    "Hopak":  dict(frames=hopak.FRAMES, loop=True),
}

X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
CANE_GRIP = 0.10          # хват від зап'ястя вздовж передпліччя (AYosypClient/AYosypPolice: Hand + ArmDirection * 10 см)
CANE_LEN = 0.73           # від хвату до кінчика (Mykhailo_Cane.sculta: наконечник до z = 0.73)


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

    def cane_arm(self, elbow, out=(-0.45, -1.0)):
        """Права рука спирається на ціпок: плече дивиться на elbow, а передпліччя нахилене так, щоб кінчик ціпка
        стояв на підлозі. Ціпок у C++ (AttachHandProp) продовжує передпліччя: хват на 10 см за зап'ястям, кінчик
        ще на CANE_LEN далі (див. Mykhailo_Cane.sculta). out — куди (x, y) відведено кінчик від ліктя."""
        self.aim("upperarm_r", elbow)
        E = self.pos("lowerarm_r")
        reach = self.length("lowerarm_r") + CANE_GRIP + CANE_LEN
        dz = -max(0.2, min(1.0, E.z / reach))
        hor = Vector((out[0], out[1], 0.0)).normalized() * math.sqrt(1.0 - dz * dz)
        d = Vector((hor.x, hor.y, dz))
        self.aim("lowerarm_r", E + d)
        self.aim("hand_r", self.pos("hand_r") + d)
        return E + d * reach                                    # де кінчик ціпка (для перевірки)

    def follow(self, name, rest_point):
        """Де зараз точка rest_point (метри, поза спокою), що рухається разом із кісткою name."""
        bpy.context.view_layer.update()
        pb = self.rig.pose.bones[name]
        u = self.units_per_metre()
        m = self.rig.matrix_world @ pb.matrix @ self.rig.data.bones[name].matrix_local.inverted()
        return (m @ (Vector(rest_point) * u)) / u

    def eyes(self, scale, forward=0.0):
        """Вирячити очі: масштаб білків і висунути вперед (-Y), метри. Без кісток очей нічого не робить."""
        for name in EYE_BONES:
            if name in self.rig.pose.bones:
                self.rig.pose.bones[name].scale = (scale, scale, scale)
                self.move(name, (0, -forward, 0))

    def key(self, frame):
        for pb in self.rig.pose.bones:
            if pb.name == "root":
                continue
            pb.keyframe_insert("rotation_quaternion", frame=frame)
            pb.keyframe_insert("location", frame=frame)
            pb.keyframe_insert("scale", frame=frame)       # очі в RedEyes масштабуються: в інших анімаціях — 1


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


def legs_stand(p, shift=0.0):
    """shift > 0: вага на лівій нозі (таз зміщено вліво, права нога трохи зігнута)."""
    p.move("pelvis", (0.012 * shift, 0, -0.004 - 0.003 * abs(shift)))
    p.rot("pelvis", [(Y, -1.5 * shift)])
    for sd, s in (("l", 1), ("r", -1)):
        bend = 3.0 + 3.0 * max(0.0, -shift * s)
        p.rot("thigh_" + sd, [(X, -bend), (Y, 1.5 * shift)])
        p.rot("calf_" + sd, [(X, 2 * bend)])
        p.rot("foot_" + sd, [(X, -bend), (Y, -1.5 * shift)])


def old_back(p, breath=0.0, extra=0.0):
    """Старечо згорблена спина: корпус уперед, голова піднята, щоб дивитися перед собою."""
    p.rot("spine_01", [(X, 4.0 + extra * 0.5 + 0.8 * breath)])
    p.rot("spine_02", [(X, 3.0 + extra * 0.3)])
    p.rot("spine_03", [(X, 4.0 + extra * 0.2 - 1.0 * breath)])
    p.rot("neck_01", [(X, 6.0)])


# ліва рука: розслаблено біля стегна; у боки (кулак на поясі); біля вусів
L_REST = ((0.300, 0.020, 1.050), (0.270, -0.020, 0.820), (0.255, -0.030, 0.730))
L_HIP = ((0.380, 0.040, 1.060), (0.215, -0.050, 0.925), (0.170, -0.060, 0.890))
L_FRONT = ((0.300, -0.120, 1.080), (0.200, -0.320, 1.100), (0.150, -0.360, 1.160))
L_STACHE = ((0.250, -0.150, 1.120), (0.075, -0.230, 1.300), (0.020, -0.210, 1.390))
CANE_ELBOW = (-0.360, -0.050, 1.140)


# ------------------------------------------------------------------ пози
def pose_idle(p, t):
    a = 2 * math.pi * t
    breath = math.sin(2 * a)
    shift = 0.5 * math.sin(a)
    legs_stand(p, shift)
    old_back(p, breath)
    look = math.sin(a) ** 3
    p.rot("head", [(Z, 18.0 * look), (X, -8.0 + 2.0 * math.sin(3 * a)), (Y, -3.0 * look)])
    p.cane_arm(CANE_ELBOW)
    # ліва рука: спокій -> (вперед, щоб не пройти крізь живіт) -> вуса, підкручує -> назад
    f = t * 96
    keys = [(0, *L_REST), (44, *L_REST), (52, *L_FRONT), (58, *L_STACHE), (76, *L_STACHE), (84, *L_FRONT), (92, *L_REST), (96, *L_REST)]
    e, w, h = _keyed(keys, f)
    if 58 <= f <= 76:                                          # підкручує вус: кисть ходить колом
        k = 2 * math.pi * (f - 58) / 9.0
        w = (w[0] + 0.012 * math.cos(k), w[1], w[2] + 0.010 * math.sin(k))
        h = (h[0] + 0.020 * math.cos(k), h[1], h[2] + 0.016 * math.sin(k))
        p.rot("head", [(Z, 18.0 * look), (X, -14.0), (Y, 6.0)])  # задоволено підняв підборіддя
    p.arm("_l", e, w, h)


def pose_talk(p, t):
    a = 2 * math.pi * t
    legs_stand(p, 0.3 * math.sin(a))
    old_back(p, 0.0, extra=4.0)
    p.rot("spine_01", [(X, 6.0), (Z, 4.0)])                   # подався до Йосипа, ліве плече вперед
    nod = math.sin(4 * a)
    p.rot("head", [(X, -6.0 + 6.0 * nod), (Y, -5.0 * math.sin(a)), (Z, -6.0 * math.sin(a + 1.0))])
    p.cane_arm(CANE_ELBOW)
    g = 0.5 - 0.5 * math.cos(2 * a)
    side = math.sin(a)
    wrist = (0.21 + 0.08 * side, -0.34 - 0.05 * g, 1.10 + 0.14 * g)
    elbow = (0.265, -0.10, 1.08 + 0.02 * g)
    hand = (wrist[0] + 0.03 + 0.03 * side, wrist[1] - 0.12, wrist[2] + 0.06 + 0.04 * g)
    p.arm("_l", elbow, wrist, hand)
    p.rot("clavicle_l", [(Y, 4.0 * g)])


def angry_r(t):
    """Права рука з піднятим ціпком (ціпок іде вздовж передпліччя вперед-угору, на Йосипа), трясе ним тричі за цикл."""
    sh = math.sin(2 * math.pi * 3 * t)
    elbow = (-0.370, -0.100, 1.340 + 0.020 * sh)
    wrist = (-0.400, -0.310, 1.520 + 0.050 * sh)
    return elbow, wrist, (wrist[0] - 0.01, wrist[1] - 0.08, wrist[2] + 0.07)


def angry_body(p, t, lean=8.0, head_x=-14.0, head_z=0.0, drop=0.0):
    legs_stand(p, 0.0)
    if drop:
        p.move("pelvis", (0, 0, -drop))
    old_back(p, 0.0, extra=lean)
    p.rot("head", [(X, head_x), (Z, head_z + 6.0 * math.sin(2 * math.pi * 3 * t))])


def pose_angry(p, t):
    angry_body(p, t)
    p.arm("_r", *angry_r(t))
    p.arm("_l", *L_HIP)


# Удар ціпком згори: (кадр, лікоть, зап'ястя, кисть) правої руки й (кадр, нахил, голова X)
_A0 = angry_r(0.0)
ATTACK_R = [
    (0, *_A0),
    (8, (-0.300, 0.060, 1.460), (-0.260, 0.110, 1.700), (-0.255, 0.140, 1.800)),   # замах: ціпок угору-назад
    (13, (-0.280, -0.230, 1.250), (-0.240, -0.460, 1.110), (-0.235, -0.540, 1.060)),  # удар уперед-униз
    (17, (-0.280, -0.230, 1.230), (-0.240, -0.450, 1.060), (-0.235, -0.530, 1.000)),
    (30, *_A0),
]
ATTACK_BODY = [(0, 8.0, -14.0), (8, -2.0, -18.0), (13, 20.0, -6.0), (17, 18.0, -6.0), (30, 8.0, -14.0)]


def pose_attack(p, frame):
    lean, hx = _keyed(ATTACK_BODY, frame)
    angry_body(p, 0.0, lean=lean, head_x=hx)
    p.arm("_r", *_keyed(ATTACK_R, frame))
    p.arm("_l", *L_HIP)


# Отримав удар: голова назад, похитнувся, руки розлетілися, оговтався
HIT_R = [
    (0, *_A0),
    (4, (-0.400, 0.050, 1.200), (-0.560, 0.000, 1.060), (-0.600, -0.010, 1.000)),
    (12, (-0.380, 0.030, 1.180), (-0.500, -0.050, 0.980), (-0.530, -0.060, 0.910)),
    (24, (-0.320, -0.040, 1.300), (-0.290, -0.180, 1.460), (-0.285, -0.210, 1.550)),
    (36, *_A0),
]
HIT_L = [
    (0, *L_HIP),
    (4, (0.400, 0.000, 1.150), (0.530, -0.050, 1.010), (0.570, -0.060, 0.950)),
    (12, (0.380, 0.020, 1.120), (0.480, -0.060, 0.940), (0.510, -0.070, 0.870)),
    (24, *L_HIP),
    (36, *L_HIP),
]
# (кадр, нахил, голова X, голова Z, присів)
HIT_BODY = [(0, 8.0, -14.0, 0.0, 0.0), (4, -12.0, -32.0, 16.0, 0.020), (12, -6.0, -12.0, -10.0, 0.030),
            (20, 6.0, 0.0, 8.0, 0.010), (28, 9.0, -10.0, -4.0, 0.0), (36, 8.0, -14.0, 0.0, 0.0)]


def pose_hit(p, frame):
    lean, hx, hz, drop = _keyed(HIT_BODY, frame)
    angry_body(p, 0.0, lean=lean, head_x=hx, head_z=hz, drop=drop)
    if 2 <= frame <= 16:                                       # відкинуло назад
        p.move("pelvis", (0, 0.030 * math.sin(math.pi * (frame - 2) / 14), -drop))
    p.arm("_r", *_keyed(HIT_R, frame))
    p.arm("_l", *_keyed(HIT_L, frame))


def pose_hopak(p, t):
    hopak.pose(p, t, 1.65 / 1.75)


def pose_red_eyes(p, t):
    """Хрінівка вдарила в голову: дід хапається лівою долонею за лоба, голова відкинута, похитується на ціпку."""
    a = 2 * math.pi * t
    sway = math.sin(a)
    legs_stand(p, 0.8 * sway)
    p.rot("spine_01", [(X, -2.0), (Y, 3.0 * sway)])
    p.rot("spine_02", [(X, -2.0)])
    p.rot("spine_03", [(X, -1.0 + 2.0 * math.sin(2 * a))])
    p.rot("neck_01", [(X, -6.0)])
    p.rot("head", [(X, -16.0 + 4.0 * math.sin(2 * a)), (Y, 6.0 * sway), (Z, 8.0 * math.sin(a + 0.7))])
    fore = p.follow("head", (0.0, -0.138, 1.505))
    p.arm("_l", (0.300, -0.200, 1.250), fore + Vector((0.100, 0.030, 0.020)), fore + Vector((-0.060, 0.000, 0.010)))
    p.cane_arm(CANE_ELBOW)


def _right_stand(p, t, fwd):
    p.cane_arm((CANE_ELBOW[0], CANE_ELBOW[1] - fwd, CANE_ELBOW[2]))


DRUNK = drunk.Char(k=1.0, butt=0.09, lie_z=0.57, prop_len=CANE_LEN, right_stand=_right_stand)

POSES = dict(Idle=pose_idle, Talk=pose_talk, Angry=pose_angry, Hopak=pose_hopak)
KHRIN = khrin.Char(k=1.65 / 1.75, stand=lambda p: pose_idle(p, 0.0), gesture=pose_red_eyes)
ONCE = dict(Attack=pose_attack, Hit=pose_hit)


def build(rig):
    """Створює дії A_Mykhailo_<Name>; повертає {Name: action}."""
    p = Poser(rig)
    if rig.animation_data is None:
        rig.animation_data_create()
    actions = {}
    for name, cfg in ANIMS.items():
        act = bpy.data.actions.new("A_Mykhailo_" + name)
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
    drunk.build_into(p, DRUNK, "A_Mykhailo_", actions, p.key)
    fire.build_into(p, DRUNK, "A_Mykhailo_", actions, p.key)
    khrin.build_into(p, KHRIN, "A_Mykhailo_", actions, p.key)
    # перевірка: кінчик ціпка на підлозі в Idle
    p.clear()
    legs_stand(p, 0.0)
    old_back(p)
    tip = p.cane_arm(CANE_ELBOW)
    print("CANE tip (m): x=%.3f y=%.3f z=%.3f" % (tip.x, tip.y, tip.z))
    rig.animation_data.action = None
    p.clear()
    return actions


def export(rig, actions, out_dir, fbx_kwargs):
    """Кожна дія — окремий FBX (лише скелет). fbx_kwargs: ті самі осі й масштаб, що й для SK_Mykhailo.fbx."""
    import os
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
        path = os.path.join(out_dir, "A_Mykhailo_%s.fbx" % name)
        kw = dict(fbx_kwargs)
        kw.update(filepath=path, object_types={"ARMATURE"}, bake_anim=True, bake_anim_use_all_actions=False,
                  bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True,
                  bake_anim_step=1.0, bake_anim_simplify_factor=0.0, embed_textures=False, path_mode="AUTO")
        bpy.ops.export_scene.fbx(**{k: v for k, v in kw.items() if k in props})
        files.append(path)
        print("ANIM", name, frames, "frames", "->", path, os.path.getsize(path), "bytes")
    rig.animation_data.action = None
    return files
