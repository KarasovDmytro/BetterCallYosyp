"""
Спільні анімації «синьки» від самогону для клієнтів (дід Михайло, Колян): клієнт синіє, каже «Фух, щось мені вчунок
поганенько стало…», задкує до лавки позаду, сідає, лягає на неї й засинає. Послідовністю керує AYosypClient
(Orders/YosypClient.cpp): шукає лавку, сам пересуває актора, грає ці анімації й зсуває меш на висоту справжньої лавки.

  Woozy   — стоїть, хитається, переступає, ліва рука на лобі (цикл);
  Shuffle — те саме, але дрібними кроками назад, SHUFFLE_STEP за крок (цикл); задом наперед — дрібні кроки вперед;
  SitDown — сідає на лавку (раз): починає стоячи над стопами на STEP попереду точки актора, закінчує сидячи над нею;
  Sit     — сидить, куняє: голова повільно падає й смикається вгору (цикл);
  LieDown — лягає на лавку на спину, головою вліво (+X персонажа) (раз);
  Sleep   — спить на лавці, хропе: дихає животом, ліва рука звисає до підлоги (цикл);
  GetUp   — встає (раз): лежачи -> сидячи -> стоячи над стопами на STEP попереду, як на початку SitDown.

Без лавки, біля стіни («Фух… піду я перепочину»): те саме на землі, спиною до стіни (стіна — WALL_GAP позаду таза):
  WallSitDown — з присяду сідає на землю, коліна вгору, стопи на WALL_STEP попереду таза (раз);
  WallSit     — сидить, прихилившись до стіни, лікоть на коліні, куняє (цикл);
  WallLieDown — сповзає й лягає на землю вздовж стіни, головою вліво (раз);
  WallSleep   — спить на землі (цикл);
  WallGetUp   — встає й стоїть над стопами на WALL_STEP попереду, як на початку WallSitDown (раз).

На високому прилавку за спиною (лише персонажі, що передають counter=True у build_into; Ніна):
  CounterSitDown — спершись лівою рукою на прилавок позаду, підстрибує й сідає на край, ноги звисають (раз);
  CounterSit     — сидить на краю, бовтає ногами, куняє (цикл);
  CounterLieDown — лягає вздовж прилавка, головою вліво (раз);
  CounterSleep   — спить на прилавку, ліва рука звисає (цикл);
  CounterGetUp   — сідає, зісковзує на підлогу й стоїть над стопами на STEP попереду (раз).
Верх прилавка в анімаціях — COUNTER (AYosypClient: AnimCounterHeight = 100 см); C++ зсуває меш на різницю зі справжнім.

Перечепився через виступ позаду (лише персонажі, що передають trip=True у build_into; Степан біля зупинки):
  TripFall    — задкуючи, чіпляє п'ятою виступ (край — TRIP_EDGE позаду точки актора, висота LEDGE), махає руками,
                падає назад і сідає на виступ, спершись руками, ноги — на землі попереду (раз);
  TripSit     — сидить на краю виступу, згорбився, лікті на колінах, куняє (цикл);
  TripLieDown — відкидається на спину на виступ, головою назад (+Y), ноги звисають з краю на землю (раз);
  TripSleep   — спить на спині, хропе, ліва рука розкинута (цикл);
  TripGetUp   — сідає, підводиться й стоїть над точкою актора, як на початку TripFall (раз).
Висота виступу в анімаціях — LEDGE (AYosypClient: AnimTripLedgeHeight = 8 см); C++ зсуває меш на різницю зі справжнім.

Домовленості з C++ (AYosypClient): верх лавки в анімаціях — SEAT над підлогою; таз сидячи й лежачи — над точкою актора;
стоячи на початку SitDown і в кінці GetUp тіло зсунуте на STEP уперед (-Y персонажа). Лежить уздовж лавки вліво (+X).

Пози: кожна — функція, що ставить кістки; переходи — змішування двох поз: тулуб (таз, хребет, голова, ключиці) через
slerp поворотів, руки й ноги — через точки суглобів у просторі персонажа, на які кістки знову наводяться aim().
"""
import math
from mathutils import Vector

X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)
SEAT = 0.45      # верх лавки над підлогою, м (AYosypClient: BenchSeatHeight = 45 см)
STEP = 0.36      # наскільки стопи сидячого попереду таза, м (AYosypClient: SitStepForward = 36 см)
SHUFFLE_STEP = 0.12    # довжина дрібного кроку назад, м
WALL_STEP = 0.50   # біля стіни: стопи сидячого на землі попереду таза, м (AYosypClient: WallStepForward = 50 см)
WALL_GAP = 0.40    # від таза сидячого до стіни позаду, м (AYosypClient: WallSitGap = 40 см)
SHUFFLE_FRAMES = 16    # два кроки за цикл: швидкість 2 * 0.12 м / (16 / 30 с) = 45 см/с (AYosypClient: DrunkWalkSpeed)
COUNTER = 1.00    # верх прилавка над підлогою, м (AYosypClient: AnimCounterHeight = 100 см)
EDGE = 0.22       # від таза сидячого до переднього краю сидіння, м (AYosypClient::FindBench: Front + 22 см)
LEDGE = 0.08      # висота виступу, через який перечіпляється, м (AYosypClient: AnimTripLedgeHeight = 8 см; підлога зупинки)
TRIP_EDGE = 0.10  # край виступу позаду точки актора, коли чіпляє його п'ятою, м (AYosypClient: TripHeelGap = 10 см)
TRIP_BACK = 0.40  # таз сидячого на виступі позаду точки актора, м
TRIP_STEP = 0.46  # стопи сидячого на виступі попереду таза, м

ANIMS = {
    "Woozy":   dict(frames=60, loop=True),
    "Shuffle": dict(frames=SHUFFLE_FRAMES, loop=True),
    "SitDown": dict(frames=40, loop=False),
    "Sit":     dict(frames=90, loop=True),
    "LieDown": dict(frames=45, loop=False),
    "Sleep":   dict(frames=90, loop=True),
    "GetUp":   dict(frames=50, loop=False),
    "WallSitDown": dict(frames=50, loop=False),
    "WallSit":     dict(frames=90, loop=True),
    "WallLieDown": dict(frames=50, loop=False),
    "WallSleep":   dict(frames=90, loop=True),
    "WallGetUp":   dict(frames=60, loop=False),
}

COUNTER_ANIMS = {
    "CounterSitDown": dict(frames=50, loop=False),
    "CounterSit":     dict(frames=90, loop=True),
    "CounterLieDown": dict(frames=45, loop=False),
    "CounterSleep":   dict(frames=90, loop=True),
    "CounterGetUp":   dict(frames=56, loop=False),
}

TRIP_ANIMS = {
    "TripFall":    dict(frames=54, loop=False),
    "TripSit":     dict(frames=90, loop=True),
    "TripLieDown": dict(frames=40, loop=False),
    "TripSleep":   dict(frames=90, loop=True),
    "TripGetUp":   dict(frames=60, loop=False),
}

TORSO = ["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "head", "clavicle_l", "clavicle_r", "ball_l", "ball_r"]
LIMBS = [("upperarm_l", "lowerarm_l", "hand_l"), ("upperarm_r", "lowerarm_r", "hand_r"),
         ("thigh_l", "calf_l", "foot_l"), ("thigh_r", "calf_r", "foot_r")]


class Char:
    """Числа персонажа.
    k        — масштаб відносно Михайла (165 см);
    butt     — від кульшового суглоба до сидіння, м;
    lie_z    — висота таза (кістки pelvis) лежачи на лавці, м;
    prop_len — довжина предмета в правій руці від хвату (ціпок 0.73, ключ 0.44);
    right_stand(p, t, fwd) — права рука стоячи (fwd: тіло зсунуте вперед на стільки метрів)."""

    def __init__(self, k, butt, lie_z, prop_len, right_stand, arm_out=0.07):
        self.k, self.butt, self.lie_z, self.prop_len, self.right_stand = k, butt, lie_z, prop_len, right_stand
        self.arm_out = arm_out    # наскільки права рука лежачи відведена від боку, м (пузо Коляна ширше)
        self.ankle = None     # стопа в позі спокою (заповнює measure)
        self.drop = None      # наскільки опускається таз, щоб сісти

    def measure(self, p):
        p.clear()
        a = p.pos("foot_l")
        self.ankle = (a.x, a.z)
        self.hip_z = p.pos("thigh_l").z
        self.pelvis_z = p.pos("pelvis").z
        self.drop = self.hip_z - (SEAT + self.butt)
        self.ground_drop = self.hip_z - self.butt     # сісти на землю
        self.rise = COUNTER + self.butt - self.hip_z  # вилізти на прилавок


def _smooth(u):
    u = max(0.0, min(1.0, u))
    return u * u * (3 - 2 * u)


def floor_prop_arm(p, elbow, out, prop_len, grip=0.10):
    """Права рука тримає предмет, що продовжує передпліччя, і ставить його кінець на підлогу (як cane_arm Михайла)."""
    p.aim("upperarm_r", elbow)
    E = p.pos("lowerarm_r")
    reach = p.length("lowerarm_r") + grip + prop_len
    dz = -max(0.2, min(1.0, E.z / reach))
    hor = Vector((out[0], out[1], 0.0)).normalized() * math.sqrt(1.0 - dz * dz)
    d = Vector((hor.x, hor.y, dz))
    p.aim("lowerarm_r", E + d)
    p.aim("hand_r", p.pos("hand_r") + d)


# ------------------------------------------------------------------ ключові пози
def pose_woozy(p, C, t, fwd=0.0, shuffle=False):
    k = C.k
    a = 2 * math.pi * t
    sway = math.sin(a)
    if shuffle:
        # таз перевалюється на опорну ногу й підскакує на кожному кроці
        p.move("pelvis", (0.030 * math.sin(a), -fwd, -0.020 - 0.012 * math.cos(4 * math.pi * t)))
    else:
        p.move("pelvis", (0.025 * sway, -fwd, -0.012 - 0.010 * abs(math.sin(2 * a))))
    p.rot("pelvis", [(Y, -4.0 * sway)])
    p.rot("spine_01", [(X, 6.0), (Y, 2.0 * sway)])
    p.rot("spine_02", [(X, 4.0), (Y, 3.0 * sway)])
    p.rot("spine_03", [(X, 4.0), (Y, 2.0 * sway)])
    p.rot("neck_01", [(X, 6.0)])
    p.rot("head", [(X, 10.0 + 6.0 * math.sin(2 * a + 1.0)), (Y, -9.0 * sway), (Z, 8.0 * math.sin(a + 0.7))])
    for sd, s, ph in (("l", 1, 0.0), ("r", -1, 0.5)):
        if shuffle:
            # дрібні кроки назад: опорна стопа «їде» під тілом уперед (тіло йде назад), винесена — назад, з підйомом
            u = (t + ph) % 1.0
            h = SHUFFLE_STEP * 0.5
            if u < 0.5:
                y, lift = h - 2 * h * (u / 0.5), 0.0
            else:
                w = (u - 0.5) / 0.5
                y, lift = -h + 2 * h * (w * w * (3 - 2 * w)), 0.070 * math.sin(math.pi * w)
            ankle = Vector((s * C.ankle[0], -fwd + y, C.ankle[1] + lift))
            toe = ankle + Vector((0, -0.105 * k, -0.050 + lift * 0.6))
        else:
            lift = 0.030 * max(0.0, s * math.sin(a))               # переступає з ноги на ногу
            ankle = Vector((s * C.ankle[0], -fwd + 0.010 * s * math.sin(a), C.ankle[1] + lift))
            toe = ankle + Vector((0, -0.105 * k, -0.050 + lift * 0.5))
        p.leg_ik(sd, ankle, (s * 0.15, -1.0, 0.0), toe)
    # ліва долоня на лобі
    hp = p.pos("head")
    fh = hp + Vector((0.01, -0.105 * k, 0.140 * k))
    w = 0.010 * math.sin(2 * a)
    p.arm("_l", hp + Vector((0.230 * k, -0.150 * k, -0.110 * k)), fh + Vector((0.060 * k + w, -0.030 * k, -0.010)),
          fh + Vector((-0.050 * k + w, -0.040 * k, 0.005)))
    C.right_stand(p, t, fwd)


def pose_mid(p, C):
    """Посередині сідання: таз назад-униз, корпус уперед для рівноваги, руки вперед."""
    k = C.k
    p.move("pelvis", (0, -STEP * 0.45, -C.drop * 0.65))
    p.rot("pelvis", [(X, 18.0)])
    p.rot("spine_01", [(X, 14.0)])
    p.rot("spine_02", [(X, 6.0)])
    p.rot("neck_01", [(X, -6.0)])
    p.rot("head", [(X, -10.0)])
    for sd, s in (("l", 1), ("r", -1)):
        ankle = Vector((s * (C.ankle[0] + 0.03), -STEP, C.ankle[1]))
        p.leg_ik(sd, ankle, (s * 0.3, -1.0, 0.3))
    sh = p.pos("upperarm_l")
    p.arm("_l", sh + Vector((0.06 * k, -0.20 * k, -0.12 * k)), sh + Vector((0.04 * k, -0.42 * k, -0.14 * k)),
          sh + Vector((0.03 * k, -0.52 * k, -0.15 * k)))
    shr = p.pos("upperarm_r")
    floor_prop_arm(p, shr + Vector((-0.05 * k, -0.18 * k, -0.18 * k)), (-0.2, -1.0), C.prop_len)


def pose_sit(p, C, t):
    k = C.k
    a = 2 * math.pi * t
    breath = math.sin(2 * a)
    # куняє: голова повільно падає на груди, потім смикається вгору
    nod = _nod(t)
    p.move("pelvis", (0, 0, -C.drop))
    p.rot("pelvis", [(X, -10.0)])
    p.rot("spine_01", [(X, 12.0 + 1.5 * breath), (Y, 2.0 * math.sin(a))])
    p.rot("spine_02", [(X, 8.0)])
    p.rot("spine_03", [(X, 6.0 - 1.0 * breath)])
    p.rot("neck_01", [(X, 6.0)])
    p.rot("head", [(X, nod), (Z, 6.0 * math.sin(a)), (Y, -5.0)])
    for sd, s in (("l", 1), ("r", -1)):
        ankle = Vector((s * (C.ankle[0] + 0.03), -STEP, C.ankle[1]))
        p.leg_ik(sd, ankle, (s * 0.3, -1.0, 0.3))
    # ліва рука на коліні
    knee, sh = p.pos("calf_l"), p.pos("upperarm_l")
    wr = knee + Vector((0.01, 0.050 * k, 0.070 * k))
    p.arm("_l", Vector((knee.x + 0.12 * k, (sh.y + knee.y) * 0.5 + 0.06 * k, (sh.z + knee.z) * 0.5 + 0.02)), wr,
          wr + Vector((-0.02, -0.10 * k, -0.03 * k)))
    # права: лікоть на стегні, предмет кінцем у підлогу перед стопами
    kr = p.pos("calf_r")
    floor_prop_arm(p, kr + Vector((-0.04 * k, 0.15 * k, 0.12 * k)), (-0.15, -1.0), C.prop_len)


def pose_lie(p, C, t, seat=SEAT):
    """seat — висота, на якій лежить (лавка SEAT або земля 0)."""
    k = C.k
    a = 2 * math.pi * t
    breath = math.sin(2 * a)
    snore = max(0.0, breath)
    # на спину, головою вліво (+X): верх тіла -> +X, перед -> +Z
    p.move("pelvis", (0, 0, C.lie_z - (SEAT - seat) - C.pelvis_z))
    p.rot("pelvis", [(Y, 90.0), (X, -90.0)])
    p.rot("spine_01", [(X, -2.0 - 2.5 * breath)])              # живіт піднімається
    p.rot("spine_02", [(X, -1.0 * breath)])
    p.rot("neck_01", [(X, 14.0)])
    p.rot("head", [(X, 6.0 - 4.0 * snore), (Z, 38.0 + 2.0 * math.sin(a))])  # повернув голову до Йосипа, хропе
    # ліве коліно підняте, права нога прямо на лавці
    p.rot("thigh_l", [(X, -48.0), (Y, -6.0)])
    p.rot("calf_l", [(X, 88.0)])
    p.rot("foot_l", [(X, -30.0)])
    p.rot("thigh_r", [(X, -6.0), (Y, 4.0)])
    p.rot("calf_r", [(X, 8.0)])
    p.rot("foot_r", [(X, 20.0)])
    # права рука лежить уздовж тіла збоку (спина лавки, +Y), предмет — уздовж ноги до ступні, назовні від тіла
    sh = p.pos("upperarm_r")
    side = sh.y + C.arm_out * k                                 # трохи назовні від боку (у Коляна — від пуза)
    zl = max(seat + 0.05, sh.z - 0.06)
    el = Vector((sh.x - 0.26 * k, side, zl + 0.02))
    wr = Vector((sh.x - 0.52 * k, side + 0.02, zl))
    p.arm("_r", el, wr, wr + Vector((-0.10, 0.0, -0.005)))
    sl = p.pos("upperarm_l")
    sw = 0.020 * math.sin(a)
    low = max(0.0, seat - SEAT)     # на прилавку рука звисає не до підлоги, а на довжину руки
    if seat < 0.2:
        # на землі: ліва рука розкинута вбік по землі, ледь ворушиться
        p.arm("_l", Vector((sl.x - 0.06, sl.y - 0.22 * k, seat + 0.07)), Vector((sl.x - 0.02 + sw, sl.y - 0.44 * k, seat + 0.05)),
              Vector((sl.x + 0.02 + sw, sl.y - 0.54 * k, seat + 0.04)))
        return
    # ліва звисає з лавки до підлоги, ледь гойдається
    p.arm("_l", Vector((sl.x - 0.02 + sw * 0.5, sl.y - 0.10 * k, sl.z - 0.24 * k)),
          Vector((sl.x - 0.04 + sw, sl.y - 0.15 * k, 0.11 + low)), Vector((sl.x - 0.05 + sw, sl.y - 0.17 * k, 0.02 + low)))


def counter_prop_arm(p, C, lift=0.0):
    """Права рука з предметом на прилавку: долоня на правому стегні біля коліна, предмет звисає збоку від коліна.
    Через p.arm (лікоть, зап'ястя, долоня), а не aim: aim не тримає обертання, і плече перекручувалося, як рушник."""
    k = C.k
    sh, knee = p.pos("upperarm_r"), p.pos("calf_r")
    wr = knee + Vector((-0.05 * k, 0.07 * k, 0.06 * k + lift))
    elbow = Vector((knee.x - 0.12 * k, (sh.y + knee.y) * 0.5 + 0.06 * k, (sh.z + knee.z) * 0.5 + 0.02 + lift))
    p.arm("_r", elbow, wr, wr + Vector((-0.02, -0.02 * k, -0.10 * k)))


def counter_legs(p, C, t):
    """Сидить на краю: стегна вперед над краєм, гомілки звисають і бовтаються."""
    for sd, s, ph in (("l", 1, 0.0), ("r", -1, math.pi)):
        hip = p.pos("thigh_" + sd)
        lt, lc = p.length("thigh_" + sd), p.length("calf_" + sd)
        knee = hip + Vector((s * 0.02, -lt * 0.96, -0.04))
        swing = math.sin(2 * math.pi * t + ph)
        ankle = knee + Vector((s * 0.01, -0.05 + 0.07 * swing, -lc * 0.97))
        p.leg_ik(sd, ankle, (s * 0.15, -1.0, 0.25))


def pose_counter_sit(p, C, t):
    """Сидить на краю прилавка (таз на висоті COUNTER + butt), бовтає ногами, куняє; ліва рука на коліні."""
    k = C.k
    a = 2 * math.pi * t
    breath = math.sin(2 * a)
    nod = 4.0 + 30.0 * _smooth(t / 0.70) if t < 0.70 else 34.0 - 36.0 * _smooth((t - 0.70) / 0.06) if t < 0.76 \
        else -2.0 + 6.0 * _smooth((t - 0.76) / 0.24)
    p.move("pelvis", (0, 0, C.rise))
    p.rot("pelvis", [(X, -8.0)])
    p.rot("spine_01", [(X, 12.0 + 1.5 * breath), (Y, 2.0 * math.sin(a))])
    p.rot("spine_02", [(X, 8.0)])
    p.rot("spine_03", [(X, 6.0 - 1.0 * breath)])
    p.rot("neck_01", [(X, 6.0)])
    p.rot("head", [(X, nod), (Z, 6.0 * math.sin(a)), (Y, -5.0)])
    counter_legs(p, C, 2 * t)
    knee, sh = p.pos("calf_l"), p.pos("upperarm_l")
    wr = knee + Vector((0.01, 0.050 * k, 0.070 * k))
    p.arm("_l", Vector((knee.x + 0.12 * k, (sh.y + knee.y) * 0.5 + 0.06 * k, (sh.z + knee.z) * 0.5 + 0.02)), wr,
          wr + Vector((-0.02, -0.10 * k, -0.03 * k)))
    counter_prop_arm(p, C)


def _left_on_counter(p, C, y):
    """Ліва долоня спирається на прилавок (верх COUNTER) збоку від таза, на y від точки актора."""
    k = C.k
    sh = p.pos("upperarm_l")
    wr = Vector((sh.x + 0.06 * k, y, COUNTER + 0.035))
    elbow = Vector((sh.x + 0.10 * k, (sh.y + wr.y) * 0.5 + 0.08 * k, (sh.z + wr.z) * 0.5 + 0.02))
    p.arm("_l", elbow, wr, wr + Vector((0.0, -0.09 * k, -0.01)))


def pose_counter_crouch(p, C):
    """Стоїть спиною до прилавка, присіла, ліва долоня позаду на прилавку — зараз підстрибне."""
    p.move("pelvis", (0, -STEP * 0.80, -0.10 * C.k))
    p.rot("pelvis", [(X, 14.0)])
    p.rot("spine_01", [(X, 10.0)])
    p.rot("spine_02", [(X, 4.0)])
    p.rot("neck_01", [(X, -6.0)])
    p.rot("head", [(X, -8.0)])
    for sd, s in (("l", 1), ("r", -1)):
        ankle = Vector((s * (C.ankle[0] + 0.03), -STEP, C.ankle[1]))
        p.leg_ik(sd, ankle, (s * 0.3, -1.0, 0.3))
    _left_on_counter(p, C, -EDGE + 0.05)
    counter_prop_arm(p, C, lift=0.05)


def pose_counter_hop(p, C):
    """У стрибку: таз уже над краєм прилавка, коліна підібрані, ліва рука тисне на прилавок."""
    p.move("pelvis", (0, -0.10, C.rise + 0.04))
    p.rot("pelvis", [(X, 4.0)])
    p.rot("spine_01", [(X, 14.0)])
    p.rot("spine_02", [(X, 6.0)])
    p.rot("neck_01", [(X, -4.0)])
    p.rot("head", [(X, -10.0)])
    for sd, s in (("l", 1), ("r", -1)):
        hip = p.pos("thigh_" + sd)
        ankle = Vector((s * (C.ankle[0] + 0.02), hip.y - 0.30, COUNTER - 0.32))
        p.leg_ik(sd, ankle, (s * 0.2, -1.0, 0.5))
    _left_on_counter(p, C, -0.02)
    counter_prop_arm(p, C, lift=0.03)


def pose_wall_mid(p, C):
    """Посередині сідання на землю: глибокий присід, таз назад-униз, корпус уперед, ліва рука тягнеться до землі."""
    k = C.k
    p.move("pelvis", (0, -WALL_STEP * 0.55, -C.ground_drop * 0.55))
    p.rot("pelvis", [(X, 24.0)])
    p.rot("spine_01", [(X, 16.0)])
    p.rot("spine_02", [(X, 8.0)])
    p.rot("neck_01", [(X, -8.0)])
    p.rot("head", [(X, -14.0)])
    for sd, s in (("l", 1), ("r", -1)):
        ankle = Vector((s * (C.ankle[0] + 0.04), -WALL_STEP, C.ankle[1]))
        p.leg_ik(sd, ankle, (s * 0.35, -1.0, 0.4))
    sh = p.pos("upperarm_l")
    p.arm("_l", sh + Vector((0.10 * k, -0.10 * k, -0.22 * k)), sh + Vector((0.14 * k, -0.12 * k, -0.46 * k)),
          sh + Vector((0.15 * k, -0.14 * k, -0.56 * k)))
    shr = p.pos("upperarm_r")
    floor_prop_arm(p, shr + Vector((-0.08 * k, -0.12 * k, -0.20 * k)), (-0.3, -1.0), C.prop_len)


def pose_wall_sit(p, C, t):
    """Сидить на землі, прихилившись спиною до стіни (позаду, +Y), коліна вгору, куняє."""
    k = C.k
    a = 2 * math.pi * t
    breath = math.sin(2 * a)
    nod = 4.0 + 30.0 * _smooth(t / 0.70) if t < 0.70 else 34.0 - 36.0 * _smooth((t - 0.70) / 0.06) if t < 0.76 \
        else -2.0 + 6.0 * _smooth((t - 0.76) / 0.24)
    p.move("pelvis", (0, 0, -C.ground_drop))
    p.rot("pelvis", [(X, -24.0)])                                 # відкинувся спиною на стіну
    p.rot("spine_01", [(X, 6.0 + 1.5 * breath), (Y, 2.0 * math.sin(a))])
    p.rot("spine_02", [(X, 3.0)])
    p.rot("spine_03", [(X, 2.0 - 1.0 * breath)])
    p.rot("neck_01", [(X, 10.0)])
    p.rot("head", [(X, nod), (Z, 6.0 * math.sin(a)), (Y, -6.0)])
    for sd, s in (("l", 1), ("r", -1)):
        ankle = Vector((s * (C.ankle[0] + 0.06), -WALL_STEP, C.ankle[1]))
        p.leg_ik(sd, ankle, (s * 0.25, -0.5, 1.0))               # коліна вгору
    # ліва: лікоть на коліні, кисть звисає
    knee, sh = p.pos("calf_l"), p.pos("upperarm_l")
    el = knee + Vector((0.03 * k, 0.04 * k, 0.05 * k))
    wr = el + Vector((-0.04 * k, -0.20 * k, -0.06 * k))
    p.arm("_l", el, wr, wr + Vector((0.0, -0.06 * k, -0.08 * k)))
    # права: рука на землі біля стегна, предмет лежить кінцем на землі
    shr = p.pos("upperarm_r")
    floor_prop_arm(p, shr + Vector((-0.10 * k, -0.06 * k, -0.24 * k)), (-0.5, -1.0), C.prop_len)


def _nod(t):
    return 4.0 + 30.0 * _smooth(t / 0.70) if t < 0.70 else 34.0 - 36.0 * _smooth((t - 0.70) / 0.06) if t < 0.76 \
        else -2.0 + 6.0 * _smooth((t - 0.76) / 0.24)


def _trip_legs(p, C, y, pole=(0.25, -0.5, 1.0), spread=0.07):
    """Стопи на землі на y (простір персонажа), коліна вгору."""
    for sd, s in (("l", 1), ("r", -1)):
        p.leg_ik(sd, Vector((s * (C.ankle[0] + spread), y, C.ankle[1])), (s * pole[0], pole[1], pole[2]))


def pose_trip_catch(p, C):
    """Задкуючи, п'ятою зачепив край виступу: ліва стопа вперлася носком угору, тіло валиться назад, руки злітають."""
    k = C.k
    p.move("pelvis", (0.02, 0.08, -0.07))
    p.rot("pelvis", [(X, -14.0), (Y, 4.0)])
    p.rot("spine_01", [(X, -8.0)])
    p.rot("spine_02", [(X, -4.0)])
    p.rot("neck_01", [(X, 10.0)])
    p.rot("head", [(X, 16.0), (Z, -6.0)])                       # голова вперед: тіло падає, а він дивиться на ноги
    la = Vector((C.ankle[0], TRIP_EDGE - 0.07, C.ankle[1] + 0.01))
    p.leg_ik("l", la, (0.15, -1.0, 0.0), la + Vector((0, -0.08 * k, 0.07)))      # носок угору
    ra = Vector((-C.ankle[0] - 0.02, -0.06, C.ankle[1] + 0.05))
    p.leg_ik("r", ra, (-0.15, -1.0, 0.2), ra + Vector((0, -0.10 * k, -0.02)))
    sh, shr = p.pos("upperarm_l"), p.pos("upperarm_r")
    p.arm("_l", sh + Vector((0.20 * k, -0.06 * k, 0.12 * k)), sh + Vector((0.36 * k, -0.14 * k, 0.32 * k)),
          sh + Vector((0.42 * k, -0.18 * k, 0.42 * k)))
    p.arm("_r", shr + Vector((-0.20 * k, -0.10 * k, 0.10 * k)), shr + Vector((-0.38 * k, -0.20 * k, 0.26 * k)),
          shr + Vector((-0.44 * k, -0.26 * k, 0.34 * k)))


def pose_trip_wave(p, C):
    """Махає руками, як млин, щоб устояти: корпус відкинутий, права нога злетіла вперед."""
    k = C.k
    p.move("pelvis", (-0.02, 0.16, -0.20 * k))
    p.rot("pelvis", [(X, -26.0), (Y, -5.0)])
    p.rot("spine_01", [(X, -10.0)])
    p.rot("spine_02", [(X, -6.0)])
    p.rot("neck_01", [(X, 18.0)])
    p.rot("head", [(X, 20.0), (Z, 8.0)])
    la = Vector((C.ankle[0] + 0.02, TRIP_EDGE - 0.08, C.ankle[1] + 0.02))
    p.leg_ik("l", la, (0.15, -1.0, 0.3), la + Vector((0, -0.07 * k, 0.08)))
    ra = Vector((-C.ankle[0] - 0.04, -0.20 * k, 0.30 * k))
    p.leg_ik("r", ra, (-0.10, -0.6, 1.0), ra + Vector((0, -0.08 * k, 0.07)))
    sh, shr = p.pos("upperarm_l"), p.pos("upperarm_r")
    p.arm("_l", sh + Vector((0.16 * k, -0.20 * k, 0.16 * k)), sh + Vector((0.22 * k, -0.42 * k, 0.30 * k)),
          sh + Vector((0.24 * k, -0.52 * k, 0.34 * k)))
    p.arm("_r", shr + Vector((-0.22 * k, 0.04 * k, 0.16 * k)), shr + Vector((-0.30 * k, 0.10 * k, 0.40 * k)),
          shr + Vector((-0.32 * k, 0.12 * k, 0.50 * k)))


def pose_trip_drop(p, C):
    """Летить назад: таз майже на виступі, ноги задерлися вперед, руки позаду ловлять опору."""
    k = C.k
    p.move("pelvis", (0, TRIP_BACK - 0.04, -C.ground_drop + LEDGE + 0.08))
    p.rot("pelvis", [(X, -42.0)])
    p.rot("spine_01", [(X, 6.0)])
    p.rot("spine_02", [(X, 6.0)])
    p.rot("neck_01", [(X, 20.0)])
    p.rot("head", [(X, 18.0)])
    for sd, s, y, z in (("l", 1, TRIP_BACK - 0.48, 0.22), ("r", -1, TRIP_BACK - 0.44, 0.32)):
        a = Vector((s * (C.ankle[0] + 0.05), y, z * k))
        p.leg_ik(sd, a, (s * 0.2, -0.5, 1.0), a + Vector((0, -0.08 * k, 0.06)))
    for sfx, s in (("_l", 1), ("_r", -1)):
        sh = p.pos("upperarm" + sfx)
        wr = Vector((sh.x + s * 0.10 * k, sh.y + 0.26 * k, LEDGE + 0.16))
        p.arm(sfx, Vector((sh.x + s * 0.10 * k, sh.y + 0.18 * k, (sh.z + wr.z) * 0.5 + 0.02)), wr, wr + Vector((s * 0.02, 0.06, -0.08)))


def pose_trip_prop(p, C, t=0.0):
    """Гепнувся: сидить на краю виступу, відкинувшись на руки позаду, ноги попереду; трусить головою (t — 0…1)."""
    k = C.k
    p.move("pelvis", (0, TRIP_BACK, -C.ground_drop + LEDGE))
    p.rot("pelvis", [(X, -30.0)])
    p.rot("spine_01", [(X, 4.0)])
    p.rot("spine_02", [(X, 4.0)])
    p.rot("neck_01", [(X, 14.0)])
    p.rot("head", [(X, 6.0), (Z, 14.0 * math.sin(2 * math.pi * 2 * t))])
    _trip_legs(p, C, TRIP_BACK - TRIP_STEP - 0.06, pole=(0.25, -0.4, 1.0))
    for sfx, s in (("_l", 1), ("_r", -1)):
        sh = p.pos("upperarm" + sfx)
        wr = Vector((sh.x + s * 0.12 * k, sh.y + 0.24 * k, LEDGE + 0.04))
        p.arm(sfx, Vector((sh.x + s * 0.12 * k, sh.y + 0.16 * k, (sh.z + wr.z) * 0.5 + 0.03)), wr, wr + Vector((s * 0.02, 0.07, -0.02)))


def pose_trip_sit(p, C, t):
    """Сидить на краю виступу, згорбився, лікті на колінах, куняє."""
    k = C.k
    a = 2 * math.pi * t
    breath = math.sin(2 * a)
    p.move("pelvis", (0, TRIP_BACK, -C.ground_drop + LEDGE))
    p.rot("pelvis", [(X, -6.0)])
    p.rot("spine_01", [(X, 16.0 + 1.5 * breath), (Y, 2.0 * math.sin(a))])
    p.rot("spine_02", [(X, 12.0)])
    p.rot("spine_03", [(X, 8.0 - 1.0 * breath)])
    p.rot("neck_01", [(X, 4.0)])
    p.rot("head", [(X, _nod(t)), (Z, 6.0 * math.sin(a)), (Y, -5.0)])
    _trip_legs(p, C, TRIP_BACK - TRIP_STEP)
    knee = p.pos("calf_l")
    el = knee + Vector((0.03 * k, 0.03 * k, 0.05 * k))
    wr = el + Vector((-0.06 * k, -0.20 * k, -0.04 * k))
    p.arm("_l", el, wr, wr + Vector((0.0, -0.06 * k, -0.08 * k)))
    kr = p.pos("calf_r")
    floor_prop_arm(p, kr + Vector((-0.03 * k, 0.03 * k, 0.05 * k)), (-0.15, -1.0), C.prop_len)


def pose_trip_mid(p, C):
    """Підводиться: таз над стопами, корпус уперед, долоні на колінах."""
    k = C.k
    p.move("pelvis", (0, 0.10, -C.ground_drop * 0.55))
    p.rot("pelvis", [(X, 26.0)])
    p.rot("spine_01", [(X, 16.0)])
    p.rot("spine_02", [(X, 8.0)])
    p.rot("neck_01", [(X, -8.0)])
    p.rot("head", [(X, -14.0)])
    _trip_legs(p, C, -0.02, pole=(0.35, -1.0, 0.4), spread=0.04)
    knee = p.pos("calf_l")
    sh = p.pos("upperarm_l")
    wr = knee + Vector((0.01, -0.02 * k, 0.06 * k))
    p.arm("_l", Vector((sh.x + 0.08 * k, (sh.y + wr.y) * 0.5, (sh.z + wr.z) * 0.5)), wr, wr + Vector((0, -0.10 * k, -0.04)))
    kr = p.pos("calf_r")
    floor_prop_arm(p, kr + Vector((-0.06 * k, 0.12 * k, 0.16 * k)), (-0.2, -1.0), C.prop_len)


def pose_trip_lie(p, C, t):
    """Лежить на спині на виступі головою назад (+Y), ноги з краю на землі, коліна вгору; хропе."""
    k = C.k
    a = 2 * math.pi * t
    breath = math.sin(2 * a)
    snore = max(0.0, breath)
    p.move("pelvis", (0, TRIP_BACK + 0.06, C.lie_z - SEAT + LEDGE - C.pelvis_z))
    p.rot("pelvis", [(X, -90.0)])                                  # верх тіла -> +Y, перед -> +Z
    p.rot("spine_01", [(X, -2.0 - 2.5 * breath)])
    p.rot("spine_02", [(X, -1.0 * breath)])
    p.rot("neck_01", [(X, 10.0)])
    p.rot("head", [(X, 4.0 - 5.0 * snore), (Z, -32.0 + 2.0 * math.sin(a))])
    _trip_legs(p, C, TRIP_BACK - TRIP_STEP - 0.02, pole=(0.3, -0.2, 1.0))
    # права (з предметом) — уздовж тіла на виступі, предмет лежить біля стегна
    sh = p.pos("upperarm_r")
    z = LEDGE + 0.05
    el = Vector((sh.x - C.arm_out * k, sh.y - 0.26 * k, z + 0.02))
    wr = Vector((sh.x - C.arm_out * k - 0.02, sh.y - 0.52 * k, z))
    p.arm("_r", el, wr, wr + Vector((0.0, -0.10, -0.005)))
    # ліва — розкинута вбік по виступу, ледь ворушиться
    sl = p.pos("upperarm_l")
    sw = 0.020 * math.sin(a)
    p.arm("_l", Vector((sl.x + 0.24 * k, sl.y + 0.04, z + 0.02)), Vector((sl.x + 0.46 * k, sl.y + 0.10 + sw, z)),
          Vector((sl.x + 0.56 * k, sl.y + 0.13 + sw, z - 0.01)))


# ------------------------------------------------------------------ змішування
def snap(p):
    s = {}
    for n in TORSO:
        pb = p.rig.pose.bones[n]
        s[n] = (pb.rotation_quaternion.copy(), pb.location.copy())
    for chain in LIMBS:
        s[chain] = [p.pos(chain[1]), p.pos(chain[2]), p.pos(chain[2], tail=True)]
    return s


def apply_blend(p, A, B, u):
    p.clear()
    for n in TORSO:
        (qa, la), (qb, lb) = A[n], B[n]
        pb = p.rig.pose.bones[n]
        pb.rotation_quaternion = qa.slerp(qb, u)
        pb.location = la.lerp(lb, u)
    for chain in LIMBS:
        for bone, a_pt, b_pt in zip(chain, A[chain], B[chain]):
            p.aim(bone, a_pt.lerp(b_pt, u))


def _posed(p, fn):
    p.clear()
    fn()
    return snap(p)


def pose_keys(p, keys, frame):
    """keys: [(кадр, функція пози)]; плавно між сусідніми."""
    for (f0, a), (f1, b) in zip(keys, keys[1:]):
        if f0 <= frame <= f1:
            u = _smooth((frame - f0) / float(f1 - f0))
            if u <= 0.0:
                p.clear(); a(); return
            if u >= 1.0:
                p.clear(); b(); return
            apply_blend(p, _posed(p, a), _posed(p, b), u)
            return
    p.clear()
    keys[-1][1]()


def build_into(p, C, prefix, actions, key_frame, counter=False, trip=False):
    """Додає дії <prefix><Name> у actions; key_frame(f) ставить ключі всіх кісток на кадр f.
    counter=True — ще й Counter* (вилазить спати на високий прилавок); trip=True — ще й Trip* (перечепився через виступ)."""
    import bpy
    C.measure(p)
    rig = p.rig
    todo = dict(ANIMS)
    if counter:
        todo.update(COUNTER_ANIMS)
    if trip:
        todo.update(TRIP_ANIMS)
    for name, cfg in todo.items():
        act = bpy.data.actions.new(prefix + name)
        rig.animation_data.action = act
        n = cfg["frames"]
        for f in range(0, n + 1):
            p.clear()
            if name == "Woozy":
                pose_woozy(p, C, (f / n) % 1.0)
            elif name == "Shuffle":
                pose_woozy(p, C, (f / n) % 1.0, shuffle=True)
            elif name == "Sit":
                pose_sit(p, C, (f / n) % 1.0)
            elif name == "Sleep":
                pose_lie(p, C, (f / n) % 1.0)
            elif name == "SitDown":
                pose_keys(p, [(0, lambda: pose_woozy(p, C, 0.0, STEP)), (18, lambda: pose_mid(p, C)),
                              (40, lambda: pose_sit(p, C, 0.0))], f)
            elif name == "LieDown":
                pose_keys(p, [(0, lambda: pose_sit(p, C, 0.0)), (45, lambda: pose_lie(p, C, 0.0))], f)
            elif name == "WallSit":
                pose_wall_sit(p, C, (f / n) % 1.0)
            elif name == "WallSleep":
                pose_lie(p, C, (f / n) % 1.0, seat=0.0)
            elif name == "WallSitDown":
                pose_keys(p, [(0, lambda: pose_woozy(p, C, 0.0, WALL_STEP)), (24, lambda: pose_wall_mid(p, C)),
                              (50, lambda: pose_wall_sit(p, C, 0.0))], f)
            elif name == "WallLieDown":
                pose_keys(p, [(0, lambda: pose_wall_sit(p, C, 0.0)), (50, lambda: pose_lie(p, C, 0.0, seat=0.0))], f)
            elif name == "WallGetUp":
                pose_keys(p, [(0, lambda: pose_lie(p, C, 0.0, seat=0.0)), (22, lambda: pose_wall_sit(p, C, 0.76)),
                              (40, lambda: pose_wall_mid(p, C)), (60, lambda: pose_woozy(p, C, 0.0, WALL_STEP))], f)
            elif name == "GetUp":
                pose_keys(p, [(0, lambda: pose_lie(p, C, 0.0)), (22, lambda: pose_sit(p, C, 0.76)),
                              (36, lambda: pose_mid(p, C)), (50, lambda: pose_woozy(p, C, 0.0, STEP))], f)
            elif name == "CounterSit":
                pose_counter_sit(p, C, (f / n) % 1.0)
            elif name == "CounterSleep":
                pose_lie(p, C, (f / n) % 1.0, seat=COUNTER)
            elif name == "CounterSitDown":
                pose_keys(p, [(0, lambda: pose_woozy(p, C, 0.0, STEP)), (16, lambda: pose_counter_crouch(p, C)),
                              (22, lambda: pose_counter_crouch(p, C)), (32, lambda: pose_counter_hop(p, C)),
                              (50, lambda: pose_counter_sit(p, C, 0.0))], f)
            elif name == "CounterLieDown":
                pose_keys(p, [(0, lambda: pose_counter_sit(p, C, 0.0)), (45, lambda: pose_lie(p, C, 0.0, seat=COUNTER))], f)
            elif name == "CounterGetUp":
                pose_keys(p, [(0, lambda: pose_lie(p, C, 0.0, seat=COUNTER)), (20, lambda: pose_counter_sit(p, C, 0.76)),
                              (32, lambda: pose_counter_hop(p, C)), (42, lambda: pose_counter_crouch(p, C)),
                              (56, lambda: pose_woozy(p, C, 0.0, STEP))], f)
            elif name == "TripFall":
                pose_keys(p, [(0, lambda: pose_woozy(p, C, 0.0, shuffle=True)), (8, lambda: pose_trip_catch(p, C)),
                              (16, lambda: pose_trip_wave(p, C)), (22, lambda: pose_trip_catch(p, C)),
                              (28, lambda: pose_trip_wave(p, C)), (35, lambda: pose_trip_drop(p, C)),
                              (40, lambda: pose_trip_prop(p, C, 0.0)), (42, lambda: pose_trip_prop(p, C, 0.0))], f) \
                    if f <= 42 else pose_keys(p, [(42, lambda: pose_trip_prop(p, C, (f - 42) / 24.0)),
                                                  (54, lambda: pose_trip_sit(p, C, 0.0))], f)
            elif name == "TripSit":
                pose_trip_sit(p, C, (f / n) % 1.0)
            elif name == "TripLieDown":
                pose_keys(p, [(0, lambda: pose_trip_sit(p, C, 0.0)), (14, lambda: pose_trip_prop(p, C, 0.0)),
                              (40, lambda: pose_trip_lie(p, C, 0.0))], f)
            elif name == "TripSleep":
                pose_trip_lie(p, C, (f / n) % 1.0)
            elif name == "TripGetUp":
                pose_keys(p, [(0, lambda: pose_trip_lie(p, C, 0.0)), (22, lambda: pose_trip_sit(p, C, 0.76)),
                              (40, lambda: pose_trip_mid(p, C)), (60, lambda: pose_woozy(p, C, 0.0))], f)
            key_frame(f + 1)
        act.use_fake_user = True
        actions[name] = act
    print("DRUNK drop %.3f m, ankle x %.3f z %.3f, lie pelvis %.3f" % (C.drop, C.ankle[0], C.ankle[1], C.lie_z))
