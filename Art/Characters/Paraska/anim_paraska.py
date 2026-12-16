"""
Анімації баби Параски ключами в Blender 5.x на скелеті з bake_rig_export_fbx.py (імена UE5 Mannequin).
Викликається з bake_rig_export_fbx.py після експорту SK_Paraska.fbx; кожна анімація — окремий FBX (лише скелет):
A_Paraska_<Name>.fbx поруч із SK_Paraska.fbx. Усі на місці, без root motion. Шаблон — Sanya/anim_sanya.py.

Параска стоїть за прилавком, тож анімації без ходьби:
  Idle  — руки складені на животі, дихає, переступає, роззирається;
  Talk  — торг/розмова: ліва рука на животі, права пояснює (долоня вгору), голова киває;
  Angry — обурення (раз): сплескує руками вгору, ляскає себе по боках, хитає головою.

Руки ставляться через aim(): кістка повертається так, щоб її кінець дивився на точку (метри, простір персонажа:
обличчя в -Y, ліва сторона +X, угору +Z). Повороти rot() — у «світових» осях відносно пози спокою батька:
  X- : стегно/плече вперед;  X+ : коліно згинається, корпус і голова нахиляються вперед;  Z+ : поворот уліво.
"""
import math
import bpy
from mathutils import Quaternion, Vector

FPS = 30

ANIMS = {
    "Idle":  dict(frames=96, loop=True),
    "Talk":  dict(frames=72, loop=True),
    "Angry": dict(frames=54, loop=False),
}

X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)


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

    def key(self, frame):
        for pb in self.rig.pose.bones:
            if pb.name == "root":
                continue
            pb.keyframe_insert("rotation_quaternion", frame=frame)
            pb.keyframe_insert("location", frame=frame)


def _lerp(a, b, u):
    return tuple(x + (y - x) * u for x, y in zip(a, b))


def _smooth(u):
    return u * u * (3 - 2 * u)


# Руки складені на животі (права під лівою); s = 1 для лівої руки (+X), -1 для правої.
def belly_arm(s, t=0.0, pat=0.0):
    up = 0.008 * pat
    elbow = (s * 0.262, -0.070, 0.975)
    wrist = (s * 0.075, -0.258, 0.915 + (0.012 if s > 0 else 0.0) + up)
    hand = (-s * 0.040, -0.272, 0.905 + (0.016 if s > 0 else 0.0) + up)
    return elbow, wrist, hand


def legs_stand(p, shift=0.0):
    """shift > 0: вага на лівій нозі (таз зміщено вліво, права нога трохи зігнута)."""
    p.move("pelvis", (0.012 * shift, 0, -0.004 - 0.003 * abs(shift)))
    p.rot("pelvis", [(Y, -1.5 * shift)])
    for sd, s in (("l", 1), ("r", -1)):
        bend = 3.0 + 3.0 * max(0.0, -shift * s)
        p.rot("thigh_" + sd, [(X, -bend), (Y, 1.5 * shift)])
        p.rot("calf_" + sd, [(X, 2 * bend)])
        p.rot("foot_" + sd, [(X, -bend), (Y, -1.5 * shift)])


# ------------------------------------------------------------------ пози за фазою t (0..1)
def pose_idle(p, t):
    a = 2 * math.pi * t
    breath = math.sin(2 * a)                                   # два вдихи за цикл
    shift = math.sin(a)                                        # переступає з ноги на ногу раз за цикл
    legs_stand(p, 0.8 * shift)
    p.rot("spine_01", [(X, 3.0 + 1.0 * breath), (Y, 1.5 * shift)])
    p.rot("spine_02", [(X, 2.0)])
    p.rot("spine_03", [(X, -1.2 * breath)])
    p.rot("neck_01", [(X, 3.0)])
    # роззирається: ліворуч, пауза, праворуч (плавно), трохи нахиляє голову
    look = math.sin(a) ** 3
    p.rot("head", [(Z, 22.0 * look), (X, -4.0 + 2.0 * math.sin(3 * a)), (Y, -4.0 * look)])
    pat = max(0.0, math.sin(4 * a + 1.0)) ** 4                  # зрідка поплескує себе по животу
    for s, sfx in ((1, "_l"), (-1, "_r")):
        p.arm(sfx, *belly_arm(s, t, pat if s > 0 else 0.0))


def pose_talk(p, t):
    a = 2 * math.pi * t
    legs_stand(p, 0.3 * math.sin(a))
    p.rot("spine_01", [(X, 6.0), (Z, -4.0)])                  # нахилилася до покупця, трохи довернулась правим плечем
    p.rot("spine_02", [(X, 3.0)])
    p.rot("spine_03", [(Z, -3.0 + 2.0 * math.sin(a))])
    p.rot("neck_01", [(X, 2.0)])
    nod = math.sin(4 * a)
    p.rot("head", [(X, -2.0 + 6.0 * nod), (Y, 6.0 * math.sin(a)), (Z, 6.0 * math.sin(a + 1.0))])
    p.arm("_l", *belly_arm(1))
    # права рука пояснює: зап'ястя ходить уперед-угору й убік, долоня вгору (кисть дивиться вперед-угору)
    g = 0.5 - 0.5 * math.cos(2 * a)                           # 0..1 двічі за цикл
    side = math.sin(a)
    wrist = (-0.21 - 0.08 * side, -0.33 - 0.05 * g, 1.02 + 0.15 * g)
    elbow = (-0.255, -0.10, 0.99 + 0.02 * g)
    hand = (wrist[0] - 0.03 - 0.03 * side, wrist[1] - 0.12, wrist[2] + 0.06 + 0.04 * g)
    p.arm("_r", elbow, wrist, hand)
    # плечем трохи знизує в такт
    p.rot("clavicle_r", [(Y, -4.0 * g)])


# Обурення: ключі (кадр, лікоть, зап'ястя, кисть) для лівої руки; права — дзеркально.
_BELLY = belly_arm(1)
ANGRY_ARM = [
    (0, *_BELLY),
    (9, (0.34, -0.06, 1.20), (0.31, -0.17, 1.44), (0.30, -0.20, 1.56)),     # руки вгору: «Та ти шо!»
    (15, (0.35, -0.05, 1.22), (0.33, -0.16, 1.46), (0.32, -0.18, 1.58)),
    (22, (0.30, 0.00, 1.00), (0.30, -0.07, 0.78), (0.30, -0.08, 0.66)),     # ляснула себе по боках
    (27, (0.30, 0.00, 1.01), (0.30, -0.06, 0.80), (0.30, -0.07, 0.68)),
    (40, (0.29, -0.03, 0.99), (0.24, -0.16, 0.84), (0.20, -0.20, 0.78)),
    (54, *_BELLY),
]
# (кадр, нахил корпусу X, голова X)
ANGRY_BODY = [(0, 3.0, -3.0), (9, -5.0, -12.0), (15, -6.0, -12.0), (22, 9.0, 8.0), (27, 7.0, 6.0), (40, 5.0, 2.0), (54, 3.0, -3.0)]


def _keyed(keys, frame):
    for k0, k1 in zip(keys, keys[1:]):
        if k0[0] <= frame <= k1[0]:
            u = _smooth((frame - k0[0]) / (k1[0] - k0[0]))
            return [(_lerp(a, b, u) if isinstance(a, tuple) else a + (b - a) * u) for a, b in zip(k0[1:], k1[1:])]
    return list(keys[-1][1:])


def pose_angry(p, frame):
    lean, head = _keyed(ANGRY_BODY, frame)
    legs_stand(p, 0.0)
    if 18 <= frame <= 30:                                       # присіла від ляпаса
        p.move("pelvis", (0, 0, -0.012 * math.sin(math.pi * (frame - 18) / 12)))
    p.rot("spine_01", [(X, lean * 0.6)])
    p.rot("spine_02", [(X, lean * 0.4)])
    # хитає головою «ну й ну» після ляпаса, затухаючи
    shake = 0.0
    if frame > 24:
        k = (frame - 24) / 30.0
        shake = 14.0 * math.sin(2 * math.pi * (frame - 24) / 10.0) * max(0.0, 1.0 - k)
    p.rot("head", [(X, head), (Z, shake)])
    elbow, wrist, hand = _keyed(ANGRY_ARM, frame)
    p.arm("_l", elbow, wrist, hand)
    mir = lambda v: (-v[0], v[1], v[2])
    # права рука — дзеркально, але для складених рук праву ставимо під ліву, як у belly_arm
    if frame <= 0 or frame >= 54:
        p.arm("_r", *belly_arm(-1))
    else:
        rb = belly_arm(-1)
        rk = [(f, rb[0], rb[1], rb[2]) if f in (0, 54) else (f, mir(e), mir(w), mir(h)) for f, e, w, h in ANGRY_ARM]
        p.arm("_r", *_keyed(rk, frame))


POSES = dict(Idle=pose_idle, Talk=pose_talk)


def build(rig):
    """Створює дії A_Paraska_<Name>; повертає {Name: action}."""
    p = Poser(rig)
    if rig.animation_data is None:
        rig.animation_data_create()
    actions = {}
    for name, cfg in ANIMS.items():
        act = bpy.data.actions.new("A_Paraska_" + name)
        rig.animation_data.action = act
        n = cfg["frames"]
        for f in range(0, n + 1):
            p.clear()
            if name == "Angry":
                pose_angry(p, f)
            else:
                POSES[name](p, (f / n) % 1.0)
            p.key(f + 1)                                     # кадри 1..n+1; для циклу останній = перший
        act.use_fake_user = True
        actions[name] = act
    rig.animation_data.action = None
    p.clear()
    return actions


def export(rig, actions, out_dir, fbx_kwargs):
    """Кожна дія — окремий FBX (лише скелет). fbx_kwargs: ті самі осі й масштаб, що й для SK_Paraska.fbx."""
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
        sc.frame_start, sc.frame_end = 1, ANIMS[name]["frames"] + 1
        path = os.path.join(out_dir, "A_Paraska_%s.fbx" % name)
        kw = dict(fbx_kwargs)
        kw.update(filepath=path, object_types={"ARMATURE"}, bake_anim=True, bake_anim_use_all_actions=False,
                  bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True,
                  bake_anim_step=1.0, bake_anim_simplify_factor=0.0, embed_textures=False, path_mode="AUTO")
        bpy.ops.export_scene.fbx(**{k: v for k, v in kw.items() if k in props})
        files.append(path)
        print("ANIM", name, ANIMS[name]["frames"], "frames", "->", path, os.path.getsize(path), "bytes")
    rig.animation_data.action = None
    return files
