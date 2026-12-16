"""
Анімації Сані ключами в Blender 5.x на скелеті з bake_rig_export_fbx.py (імена UE5 Mannequin).
Викликається з bake_rig_export_fbx.py після експорту SK_Sanya.fbx; кожна анімація йде окремим FBX
(лише скелет, без меша): A_Sanya_<Name>.fbx поруч із SK_Sanya.fbx. Анімації на місці, без root motion.

Повороти задаються у «світових» осях персонажа відносно пози спокою батька:
  обличчя в -Y, ліва сторона +X, вгору +Z. Тож:
  X- : стегно/плече/лікоть уперед;  X+ : коліно згинається (гомілка назад), корпус і голова нахиляються вперед;
  Z+ : поворот (голова/корпус) уліво;  Y+ : ліва рука опускається / корпус хилиться вліво (для правої руки навпаки).
"""
import math
import bpy
from mathutils import Quaternion, Vector

FPS = 30

LEG = 0.75        # м, від кульшового суглоба до щиколотки (1.80 м зросту)
WALK_SWING = 24.0                    # градуси розмаху стегна вперед/назад (симетрично)
RUN_FWD, RUN_BACK = 44.0, 22.0       # біг: стегно виноситься далеко вперед (коліно вгору), назад — менше


def cycle_speed(swing, frames, back=None):
    """Швидкість (см/с), за якої ступні не ковзають: два кроки по LEG*(sin(вперед)+sin(назад)) за цикл."""
    back = swing if back is None else back
    stride = LEG * (math.sin(math.radians(swing)) + math.sin(math.radians(back)))
    return 2 * stride / (frames / FPS) * 100.0


# Довжина циклу (кадри); speed — швидкість руху, під яку зроблено цикл (у грі play rate = швидкість / speed).
ANIMS = {
    "Idle":       dict(frames=72, loop=True),
    "Walk":       dict(frames=24, loop=True, speed=cycle_speed(WALK_SWING, 24)),
    "Run":        dict(frames=14, loop=True, speed=cycle_speed(RUN_FWD, 14, RUN_BACK)),
    "Attack":     dict(frames=21, loop=False),
    "Stunned":    dict(frames=48, loop=True),
    "Suspicious": dict(frames=90, loop=True),
    "Hit":        dict(frames=24, loop=False),
}

ARM_DOWN = 20.0   # наскільки опустити руки з A-пози 38°, щоб висіли вздовж пуза


def _rest_q(rig, name):
    return rig.data.bones[name].matrix_local.to_quaternion()


def _world_q(rots):
    """rots: [(вісь, градуси), ...] у порядку застосування."""
    q = Quaternion()
    for axis, deg in rots:
        q = Quaternion(Vector(axis).normalized(), math.radians(deg)) @ q
    return q


X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)


class Poser:
    def __init__(self, rig):
        self.rig = rig
        self.rest = {b.name: _rest_q(rig, b.name) for b in rig.data.bones}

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
        """Зсув кістки в метрах у просторі персонажа."""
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
        q = cur.rotation_difference(want)
        m = mw @ pb.matrix
        loc = m.to_translation()
        rot = (q @ m.to_quaternion()).to_matrix().to_4x4()
        rot.translation = loc
        pb.matrix = mw.inverted() @ rot

    def key(self, frame):
        for pb in self.rig.pose.bones:
            if pb.name == "root":
                continue
            pb.keyframe_insert("rotation_quaternion", frame=frame)
            pb.keyframe_insert("location", frame=frame)


def arms_base(p, l_extra=(), r_extra=(), l_elbow=-8.0, r_elbow=-8.0, down=ARM_DOWN):
    p.rot("upperarm_l", [(Y, down)] + list(l_extra))
    p.rot("upperarm_r", [(Y, -down)] + list(r_extra))
    p.rot("lowerarm_l", [(X, l_elbow)])
    p.rot("lowerarm_r", [(X, r_elbow)])


# ------------------------------------------------------------------ пози за фазою t (0..1)
def pose_idle(p, t):
    s = math.sin(2 * math.pi * t)
    p.rot("spine_01", [(X, 1.0 + 1.2 * s)])
    p.rot("spine_03", [(X, -1.2 * s)])                      # груди піднімаються на вдиху
    p.rot("neck_01", [(X, 0.8 * s)])
    p.rot("head", [(Z, 4.0 * math.sin(2 * math.pi * t + 0.6)), (X, -1.5)])
    p.move("pelvis", (0, 0, -0.004 * (1 - math.cos(2 * math.pi * t)) / 2))
    arms_base(p, l_extra=[(Y, 1.5 * s)], r_extra=[(Y, -1.5 * s)], l_elbow=-10, r_elbow=-10)
    for sd in ("l", "r"):
        p.rot("thigh_" + sd, [(X, -2.0)])
        p.rot("calf_" + sd, [(X, 4.0)])
        p.rot("foot_" + sd, [(X, -2.0)])


def _legs_cycle(p, t, swing, knee_swing, knee_stance, lift_foot):
    for sd, ph in (("l", 0.0), ("r", math.pi)):
        a = 2 * math.pi * t + ph
        thigh = -swing * math.cos(a)                          # cos=1: нога попереду
        knee = knee_stance + knee_swing * max(0.0, -math.sin(a))   # згин під час перенесення ноги вперед
        p.rot("thigh_" + sd, [(X, thigh)])
        p.rot("calf_" + sd, [(X, knee)])
        p.rot("foot_" + sd, [(X, -lift_foot * max(0.0, math.cos(a)) - 0.35 * (thigh + knee) * 0.5)])


def pose_walk(p, t):
    a = 2 * math.pi * t
    _legs_cycle(p, t, swing=WALK_SWING, knee_swing=34.0, knee_stance=5.0, lift_foot=6.0)
    p.move("pelvis", (0.014 * math.sin(a), 0, -0.010 * math.cos(2 * a) - 0.006))
    p.rot("pelvis", [(Z, -4.0 * math.cos(a))])
    p.rot("spine_01", [(X, 3.0)])
    p.rot("spine_03", [(Z, 6.0 * math.cos(a))])               # плечі назустріч тазу
    p.rot("head", [(Z, -2.0 * math.cos(a)), (X, -2.0)])
    arms_base(p, l_extra=[(X, 18.0 * math.cos(a))], r_extra=[(X, -18.0 * math.cos(a))],
              l_elbow=-12 - 8 * max(0, -math.cos(a)), r_elbow=-12 - 8 * max(0, math.cos(a)))


def _bump(a, centre, width):
    """Плавний горб 0..1 з вершиною у фазі centre (радіани), ширина width; циклічний."""
    d = (a - centre + math.pi) % (2 * math.pi) - math.pi
    return math.cos(0.5 * math.pi * d / width) ** 2 if abs(d) < width else 0.0


def pose_run(p, t):
    """Важкий «чоловічий» біг дільничного: корпус уперед, коліно виноситься вгору, руки зігнуті під 90°
    і ходять уперед-назад уздовж тіла (не розлітаються в боки), таз майже не виляє."""
    a = 2 * math.pi * t
    for sd, ph in (("l", 0.0), ("r", math.pi)):
        b = a + ph
        # під час перенесення (b у (pi, 2pi)) стегно випереджає фазу: коліно йде вперед-угору одразу,
        # а не п'ята закидається назад при вертикальному стегні («дівчачий» біг)
        c = math.cos(b - 0.35 * math.sin(b))                  # 1: нога попереду (контакт), -1: позаду (відштовх)
        thigh = -(RUN_FWD if c > 0 else RUN_BACK) * c
        # найбільший згин коліна, коли стегно вже винесене вперед; перед контактом нога випрямляється
        knee = 12.0 + 82.0 * _bump(b, 1.68 * math.pi, 0.45 * math.pi) + 14.0 * _bump(b, 0.35 * math.pi, 0.35 * math.pi)
        p.rot("thigh_" + sd, [(X, thigh)])
        p.rot("calf_" + sd, [(X, knee)])
        # відштовх носком позаду, ступня рівна на контакті
        p.rot("foot_" + sd, [(X, 22.0 * _bump(b, 0.9 * math.pi, 0.4 * math.pi) - 0.3 * (thigh + knee) * 0.5)])
    p.move("pelvis", (0.004 * math.sin(a), 0, -0.03 * math.cos(2 * a) - 0.035))
    p.rot("pelvis", [(Z, -4.0 * math.cos(a))])
    p.rot("spine_01", [(X, 11.0)])
    p.rot("spine_02", [(X, 5.0)])
    p.rot("spine_03", [(Z, 5.0 * math.cos(a))])              # плечі трохи назустріч тазу, без вихляння
    p.rot("neck_01", [(X, -9.0)])
    p.rot("head", [(X, -6.0)])
    # руки притиснуті (down: з A-пози майже до тулуба), лікті під ~90°, розмах уперед більший, ніж назад;
    # уперед кулак іде до низу грудей, назад лікоть трохи розгинається
    for sd, sgn in (("l", 1.0), ("r", -1.0)):
        c = -math.cos(a) * sgn                                # 1: рука попереду (ліва — коли ліва нога позаду)
        sh = -(36.0 if c > 0 else 30.0) * c
        el = -84.0 - 4.0 * max(0.0, c) + 10.0 * max(0.0, -c)
        down = ARM_DOWN + 14.0
        p.rot("upperarm_" + sd, [(Y, down * sgn), (X, sh)])
        # згин ліктя навколо горизонтальної осі X (знімаємо нахил плеча), інакше кисть заходить перед пузо
        p.rot("lowerarm_" + sd, [(Y, down * sgn), (X, el), (Y, -down * sgn)])


# Удар дубинкою правою рукою: замах угору-назад, різкий удар уперед-вниз, повернення.
ATTACK_KEYS = [
    # кадр, плече_r (X), лікоть_r, поворот корпусу (Z), нахил (X), голова (X)
    (0, 0.0, -8.0, 0.0, 0.0, 0.0),
    (7, -165.0, -70.0, -18.0, -6.0, -6.0),
    (9, -170.0, -80.0, -20.0, -7.0, -6.0),
    (12, -45.0, -5.0, 18.0, 14.0, 10.0),
    (15, -35.0, -10.0, 14.0, 10.0, 6.0),
    (21, 0.0, -8.0, 0.0, 0.0, 0.0),
]


def pose_attack(p, frame):
    ks = ATTACK_KEYS
    for (f0, *v0), (f1, *v1) in zip(ks, ks[1:]):
        if f0 <= frame <= f1:
            u = (frame - f0) / (f1 - f0)
            u = u * u * (3 - 2 * u)
            sh, el, tw, lean, hd = [a + (b - a) * u for a, b in zip(v0, v1)]
            break
    p.rot("spine_01", [(X, lean * 0.5)])
    p.rot("spine_03", [(Z, tw), (X, lean * 0.5)])
    p.rot("head", [(X, hd), (Z, -tw * 0.5)])
    arms_base(p, r_extra=[(X, sh)], r_elbow=el, l_extra=[(X, -tw * 0.6)], l_elbow=-20)
    p.rot("thigh_r", [(X, 6.0)])
    p.rot("thigh_l", [(X, -10.0)])                          # ліва нога трохи вперед для упору
    p.rot("calf_l", [(X, 10.0)])
    p.rot("calf_r", [(X, 8.0)])
    p.move("pelvis", (0, 0, -0.012 * min(1.0, lean / 14.0) if lean > 0 else 0.0))


def pose_stunned(p, t):
    a = 2 * math.pi * t
    p.move("pelvis", (0.02 * math.sin(a), 0, -0.035))
    p.rot("pelvis", [(Y, 3.0 * math.sin(a))])
    p.rot("spine_01", [(Y, 7.0 * math.sin(a)), (X, 5.0 * math.cos(a) + 4.0)])
    p.rot("spine_03", [(Y, 4.0 * math.sin(a - 0.6))])
    p.rot("neck_01", [(Y, -6.0 * math.sin(a - 1.0))])
    p.rot("head", [(Y, -8.0 * math.sin(a - 1.4)), (X, 6.0 + 4.0 * math.cos(2 * a))])
    arms_base(p, l_extra=[(X, 10.0 * math.sin(a - 0.8))], r_extra=[(X, -10.0 * math.sin(a - 0.8))],
              l_elbow=-4, r_elbow=-4, down=ARM_DOWN + 8)
    for sd, ph in (("l", 0.0), ("r", math.pi)):
        p.rot("thigh_" + sd, [(X, -14.0 + 3.0 * math.sin(a + ph))])
        p.rot("calf_" + sd, [(X, 24.0)])
        p.rot("foot_" + sd, [(X, -10.0)])


def pose_suspicious(p, t):
    a = 2 * math.pi * t
    # Нахилився вперед, гладить вуса ЛІВОЮ рукою (у правій дубинка на hand_r), голова повільно оглядає.
    p.rot("spine_01", [(X, 6.0)])
    p.rot("spine_02", [(X, 5.0)])
    p.rot("neck_01", [(X, -8.0)])
    p.rot("head", [(Z, 14.0 * math.sin(a)), (X, -4.0), (Y, -4.0 * math.sin(a))])
    # дзеркало колишньої пози правої руки (X -> -X: повороти навколо Y і Z міняють знак):
    # зап'ястя під вусами, долоня гладить вуса туди-сюди; права рука з дубинкою спокійно висить
    arms_base(p, l_extra=[(Z, -120.0), (Y, -30.0), (X, -80.0 + 4.0 * math.sin(2 * a))], l_elbow=-150.0,
              r_extra=[(X, 4.0)], r_elbow=-14)
    p.aim("hand_l", (-0.02 - 0.03 * math.sin(2 * a), -0.25, 1.53))
    p.move("pelvis", (0, 0.01, -0.006 * (1 - math.cos(2 * a)) / 2))
    for sd in ("l", "r"):
        p.rot("thigh_" + sd, [(X, -4.0)])
        p.rot("calf_" + sd, [(X, 8.0)])
        p.rot("foot_" + sd, [(X, -4.0)])


# Отримав удар від Йосипа (раз, ще не оглушений): голова відкидається, корпус назад, руки розлітаються,
# півкроку назад — і знову рівно. Ключі: (кадр, нахил корпусу (− назад), голова X, поворот, присід м, розмах рук).
HIT_KEYS = [
    (0, 0.0, -1.5, 0.0, 0.000, 0.0),
    (3, -14.0, -24.0, 12.0, 0.015, 26.0),
    (9, -8.0, -10.0, 7.0, 0.030, 16.0),
    (16, 4.0, 4.0, -3.0, 0.015, 6.0),
    (24, 0.0, -1.5, 0.0, 0.000, 0.0),
]


def pose_hit(p, frame):
    ks = HIT_KEYS
    lean, hd, tw, drop, flail = ks[-1][1:]
    for (f0, *v0), (f1, *v1) in zip(ks, ks[1:]):
        if f0 <= frame <= f1:
            u = (frame - f0) / (f1 - f0)
            u = u * u * (3 - 2 * u)
            lean, hd, tw, drop, flail = [a + (b - a) * u for a, b in zip(v0, v1)]
            break
    k = drop / 0.03
    p.rot("spine_01", [(X, lean * 0.5)])
    p.rot("spine_03", [(X, lean * 0.5), (Z, tw)])
    p.rot("neck_01", [(X, hd * 0.3)])
    p.rot("head", [(X, hd * 0.7), (Z, -tw * 0.5)])
    # руки розлітаються в боки (ліва вгору = −Y, права — +Y), дубинка в правій лишається в руці
    arms_base(p, l_extra=[(Y, -flail)], r_extra=[(Y, flail)], l_elbow=-10 - 0.5 * flail, r_elbow=-10 - 0.5 * flail)
    p.move("pelvis", (0, 0.04 * k, -drop))                  # півкроку назад (спина — +Y)
    p.rot("thigh_l", [(X, -4.0 - 6.0 * k)])
    p.rot("thigh_r", [(X, 8.0 * k)])
    p.rot("calf_l", [(X, 6.0 + 10.0 * k)])
    p.rot("calf_r", [(X, 6.0 + 14.0 * k)])
    p.rot("foot_l", [(X, -2.0 - 4.0 * k)])
    p.rot("foot_r", [(X, -2.0 - 6.0 * k)])


POSES = dict(Idle=pose_idle, Walk=pose_walk, Run=pose_run, Stunned=pose_stunned, Suspicious=pose_suspicious)


def build(rig):
    """Створює дії A_Sanya_<Name>; повертає {Name: action}."""
    p = Poser(rig)
    if rig.animation_data is None:
        rig.animation_data_create()
    actions = {}
    for name, cfg in ANIMS.items():
        act = bpy.data.actions.new("A_Sanya_" + name)
        rig.animation_data.action = act
        n = cfg["frames"]
        for f in range(0, n + 1):
            p.clear()
            if name == "Attack":
                pose_attack(p, f)
            elif name == "Hit":
                pose_hit(p, f)
            else:
                POSES[name](p, (f / n) % 1.0)
            p.key(f + 1)                                     # кадри 1..n+1; для циклу останній = перший
        act.use_fake_user = True
        actions[name] = act
    rig.animation_data.action = None
    p.clear()
    return actions


def export(rig, actions, out_dir, fbx_kwargs):
    """Кожна дія — окремий FBX (лише скелет). fbx_kwargs: ті самі осі й масштаб, що й для SK_Sanya.fbx."""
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
        path = os.path.join(out_dir, "A_Sanya_%s.fbx" % name)
        kw = dict(fbx_kwargs)
        kw.update(filepath=path, object_types={"ARMATURE"}, bake_anim=True, bake_anim_use_all_actions=False,
                  bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True,
                  bake_anim_step=1.0, bake_anim_simplify_factor=0.0, embed_textures=False, path_mode="AUTO")
        bpy.ops.export_scene.fbx(**{k: v for k, v in kw.items() if k in props})
        files.append(path)
        speed = ANIMS[name].get("speed")
        print("ANIM", name, ANIMS[name]["frames"], "frames", ("speed %.0f cm/s" % speed) if speed else "",
              "->", path, os.path.getsize(path), "bytes")
    rig.animation_data.action = None
    return files
