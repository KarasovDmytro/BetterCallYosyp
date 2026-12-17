"""
Валера, працівник місцевого заводу (клієнт): генератор скриптів Sculta.
Пише Valera_parts.sculta (окремі частини), Valera.sculta (меш SK_Valera) і Valera_Hammer.sculta
(слюсарний молоток окремим мешем) поруч із собою.

Система координат як у Сані, Параски, Михайла, Коляна й Степана:
метри, Z угору, обличчям до -Y, ліва сторона (_l) = +X, права (_r) = -X,
pivot (0,0,0) між стопами. Зріст 1.78 м (верх ребра каски). A-поза 38°, кисті mitten.

Силует: кремезний, широкоплечий заводчанин; жовта захисна каска з верхнім ребром і козирком (окрема кістка cap),
темно-сіро-зелена робоча куртка-роба з закоченими до середини передпліччя рукавами й манжетами (помаранчева кокетка,
світловідбивні смуги, кишені й плями мастила — у текстурі), робочі штани, масивні черевики зі сталевими носками,
хмурі густі рудувато-каштанові брови, пишні вуса-щітка, щетина й мазут на щоці.
Очі — окремі шматки меша з білками (не злиті з головою): на них окремі кістки eye_l/eye_r під хрінівку.
Запуск: python gen_valera.py  (numpy, scipy)
"""
import numpy as np
import math
import os
from scipy.interpolate import PchipInterpolator as P

H = 1.78                       # зріст, м
TOP = 1.780                    # верх каски в кресленні
K = H / TOP
HIP = (0.110, 0.84)            # кульшовий суглоб
LEG_TILT = 2.5
SHOULDER = (0.238, 1.43)       # плечовий суглоб (плавний перехід у рукав)
ARM_A = 38.0
ARM_LEN = 0.60                 # плече -> зап'ястя
SLEEVE = 0.34                  # рукав роби закочено до середини передпліччя
HEAD_C = 1.595                 # центр голови в кресленні
HEAD_S = 1.08
CAP_TOP = 0.168                # верх ребра каски над HEAD_C у кресленні
HEAD_Z = TOP - CAP_TOP * HEAD_S


def loft(ctrl, rings, segs):
    z = np.array([c[0] for c in ctrl])
    rx = P(z, [c[1] for c in ctrl])
    ry = P(z, [c[2] for c in ctrl])
    cy = P(z, [c[3] if len(c) > 3 else 0 for c in ctrl])
    zs = np.linspace(z[0], z[-1], rings)
    secs = ", ".join("(%.4f, ell(%.4f,%.4f,%d,%.4f))" % (zz, rx(zz), ry(zz), segs, cy(zz)) for zz in zs)
    return "loft([%s])" % secs


def P3(p):
    return "(%.4f,%.4f,%.4f)" % p


L = []
w = L.append
w("# Валера, працівник місцевого заводу: A-поза, 1.78 м, Z-up, обличчям до -Y, pivot (0,0,0) між стопами.")
w("# Стилізований low-poly: каска, роба з закоченими рукавами, масивні черевики, молоток окремо.")
w("def ell(rx, ry, n=18, cy=0) = [(rx*cos(2*pi*i/n), cy + ry*sin(2*pi*i/n)) for i in range(n)]")
w("def fin(p) = p | scale(%.5f, %.5f, %.5f)" % (K, K, K))
w("def hd(p) = fin(p | move(0, 0, %.4f) | scale(%.4f, %.4f, %.4f) | move(0, 0, %.4f))" % (-HEAD_C, HEAD_S, HEAD_S, HEAD_S, HEAD_Z))

w("_skin = (0.87, 0.64, 0.52)")
w("_jacket = (0.17, 0.23, 0.24)")
w("_shirt = (0.76, 0.77, 0.74)")
w("_pants = (0.15, 0.16, 0.18)")
w("_boot = (0.11, 0.09, 0.07)")
w("_hair = (0.32, 0.16, 0.09)")
w("_cap = (0.96, 0.80, 0.08)")

# ------------------------------------------------------------------ ноги (робочі штани), таз, масивні черевики
leg = [(-0.72, .058, .062), (-0.58, .066, .070), (-0.44, .080, .084), (-0.36, .082, .086),
       (-0.20, .096, .100), (0.0, .114, .116), (0.05, .112, .114)]
w("def leg(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(leg, 12, 14), HIP[0], HIP[1]))
w('legR = fin(leg(1, -%.1f)) | mat("pants", color=_pants)' % LEG_TILT)
w('legL = fin(leg(-1, %.1f)) | mat("pants", color=_pants)' % LEG_TILT)

pelvis = [(0.78, .218, .166, -.002), (0.86, .228, .174, -.008), (0.94, .228, .178, -.014), (1.00, .226, .182, -.016)]
w('pelvis = fin(%s) | mat("pants", color=_pants)' % loft(pelvis, 6, 24))

BOOT_X = HIP[0] + 0.78 * math.sin(math.radians(LEG_TILT))
boot = [(0.0, .070, .076, -.012), (0.07, .066, .072, -.006), (0.14, .072, .074, 0.0), (0.19, .074, .076, 0.0)]
w("def boot(s) = (%s | add(box(0.128, 0.275, 0.092, z0=0) | bevel(all, 0.036, segs=2) | move(0, -0.078, 0))\n"
  "  | add(sphere(0.056, segs=10, rings=8) | scale(1.04, 1.35, 0.78) | move(0, -0.172, 0.042))) | move(s*%.3f, 0, 0)"
  % (loft(boot, 5, 12), BOOT_X))
w('bootR = fin(boot(1)) | mat("boots", color=_boot, roughness=0.55)')
w('bootL = fin(boot(-1)) | mat("boots", color=_boot, roughness=0.55)')

# ------------------------------------------------------------------ тулуб у робочій куртці: кремезний, широкі плечі
jacket = [(0.81, .232, .180, -.008), (0.88, .228, .188, -.018), (0.96, .224, .192, -.024), (1.04, .226, .186, -.018),
          (1.12, .232, .180, -.010), (1.20, .240, .174, -.002), (1.28, .250, .168, .004), (1.36, .258, .158, .008),
          (1.42, .256, .148, .012), (1.46, .224, .134, .014), (1.495, .158, .114, .014), (1.515, .092, .086, .012)]
w('torso = fin(%s) | mat("jacket", color=_jacket, roughness=0.65)' % loft(jacket, 16, 24))

# комір куртки, майка біля горла й міцна шия
collar = [(1.435, .170, .130, .012), (1.465, .142, .114, .014), (1.498, .112, .098, .014), (1.522, .100, .090, .012)]
w('collar = fin(%s) | mat("jacket", color=_jacket, roughness=0.65)' % loft(collar, 5, 22))
w('undershirt = fin(cyl(0.078, 0.062, segs=16, z0=1.460) | move(0, 0.002, 0)) | mat("shirt", color=_shirt)')
w('neck = fin(cyl(0.068, 0.140, segs=14, z0=1.430)) | mat("skin", color=_skin)')

# ------------------------------------------------------------------ руки: закочений рукав із манжетою, передпліччя, кисті
sleeve = [(-SLEEVE - .012, .062, .062), (-SLEEVE, .072, .072), (-SLEEVE + .026, .068, .068), (-0.20, .072, .072),
          (-0.10, .078, .078), (0.00, .084, .084), (0.028, .076, .076), (0.050, .060, .060),
          (0.066, .040, .040), (0.078, .016, .016), (0.084, .008, .008)]
w("def sleeve(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(sleeve, 14, 14), SHOULDER[0], SHOULDER[1]))
w('sleeveR = fin(sleeve(1, -%.0f)) | mat("jacket", color=_jacket, roughness=0.65)' % ARM_A)
w('sleeveL = fin(sleeve(-1, %.0f)) | mat("jacket", color=_jacket, roughness=0.65)' % ARM_A)

fore = [(-ARM_LEN - 0.012, .044, .044), (-ARM_LEN + .014, .052, .052), (-ARM_LEN + .058, .055, .055), (-SLEEVE + .010, .059, .059)]
w("def fore(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(fore, 6, 14), SHOULDER[0], SHOULDER[1]))
w('foreR = fin(fore(1, -%.0f)) | mat("skin", color=_skin)' % ARM_A)
w('foreL = fin(fore(-1, %.0f)) | mat("skin", color=_skin)' % ARM_A)

w("def hand(s, a) = (sphere(0.056, segs=12, rings=8) | scale(1.0, 0.60, 1.36) | move(0, 0, -0.078)\n"
  "  | add(sphere(0.025, segs=10, rings=8) | scale(1, 1, 1.6) | rot(0, -s*25, 0) | move(-s*0.058, -0.027, -0.064)))\n"
  "  | move(0, 0, -%.3f) | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (ARM_LEN - 0.008, SHOULDER[0], SHOULDER[1]))
w('handR = fin(hand(1, -%.0f)) | mat("skin", color=_skin)' % ARM_A)
w('handL = fin(hand(-1, %.0f)) | mat("skin", color=_skin)' % ARM_A)

# ------------------------------------------------------------------ голова, обличчя
hc = HEAD_C
HR = 0.109                     # радіус черепа
w('head = hd(sphere(%.3f, segs=22, rings=16) | scale(1.01, 1.0, 1.02) | move(0, 0, %.3f)\n'
  '  | add(sphere(0.100, segs=20, rings=12) | scale(1.08, 0.98, 0.92) | move(0, -0.006, %.3f))) | mat("face", color=_skin)' % (HR, hc, hc - 0.064))
for nm, sx in (("R", 1), ("L", -1)):
    w('ear%s = hd(sphere(0.027, segs=10, rings=8) | scale(0.45, 0.80, 1.22) | move(%.3f, 0.004, %.3f)) | mat("face", color=_skin)' % (nm, sx * 0.109, hc - 0.010))
# картопляний ніс заводчанина
w('nose = hd(sphere(0.033, segs=12, rings=8) | scale(1.04, 1.12, 1.02) | move(0, -0.114, %.3f)) | mat("face", color=_skin)' % (hc - 0.022))


def face_y(x, z):
    """Передня поверхня голови (об'єднання сфери голови й щелепи) в точці (x, z) креслення."""
    ys = []
    for (cx, cy, cz), (rx, ry, rz) in (((0, 0, hc), (HR * 1.01, HR, HR * 1.02)),
                                       ((0, -.006, hc - .064), (.100 * 1.08, .100 * .98, .100 * .92))):
        q = 1 - (x / rx) ** 2 - ((z - cz) / rz) ** 2
        if q > 0:
            ys.append(cy - ry * math.sqrt(q))
    return min(ys) if ys else -0.06


EYE_X, EYE_Z, EYE_R = 0.039, hc + 0.013, 0.0148
for nm, sx in (("R", 1), ("L", -1)):
    # білки ока — окремий шматок меша (кістка eye_*); зіниця — у текстурі
    ey = face_y(sx * EYE_X, EYE_Z) + 0.0055
    w('eye%s = hd(sphere(%.4f, segs=14, rings=10) | scale(1.0, 0.62, 0.82) | move(%.4f, %.4f, %.4f)) | mat("face_eye", color=(0.95,0.94,0.90), roughness=0.3)'
      % (nm, EYE_R, sx * EYE_X, ey, EYE_Z))
    # хмурі густі брови, зведені до перенісся
    pts = [(sx * .068, face_y(.068, hc + .035) - .004, hc + .035),
           (sx * .042, face_y(.042, hc + .036) - .006, hc + .036),
           (sx * .012, face_y(.012, hc + .027) - .006, hc + .027)]
    w('brow%s = hd(tube([%s], r=0.0130)) | mat("face_brow", color=_hair)' % (nm, ", ".join(P3(p) for p in pts)))

# пишні густі вуса-щітка
for nm, sx in (("R", 1), ("L", -1)):
    pts = []
    for t in (0.0, 0.25, 0.50, 0.75, 1.0):
        x = sx * (0.003 + 0.048 * t)
        z = hc - 0.052 - 0.016 * t ** 1.5
        pts.append((x, face_y(x, z) - 0.009 + 0.003 * t, z))
    w('stache%s = hd(tube([%s], r=0.0155) | add(sphere(0.020, segs=10, rings=6) | scale(1.3, 0.85, 0.82) | move(%.4f, %.4f, %.4f))) | mat("stache", color=_hair)'
      % (nm, ", ".join(P3(p) for p in pts), sx * 0.019, face_y(sx * 0.019, hc - 0.053) - 0.011, hc - 0.053))

# суворий рот (кутики трохи вниз)
pts = []
for x in (-0.022, -0.011, 0.0, 0.011, 0.022):
    z = hc - 0.080 - 0.005 * (x / 0.022) ** 2
    pts.append((x, face_y(x, z) - 0.001, z))
w('mouth = hd(tube([%s], r=0.0046)) | mat("face_mouth", color=(0.50,0.23,0.21))' % ", ".join(P3(p) for p in pts))

# ------------------------------------------------------------------ жовта захисна каска: купол, ребро жорсткості й козирок
CL = 0.020
cap = [(hc + CL + .026, .114, .120, .003), (hc + CL + .044, .122, .128, .001), (hc + CL + .074, .120, .126, -.002),
       (hc + CL + .104, .102, .108, -.004), (hc + CL + .124, .064, .070, -.004), (hc + CAP_TOP - 0.012, .016, .018, -.004)]
w('cap = hd(%s) | mat("cap", color=_cap, roughness=0.32)' % loft(cap, 10, 24))
# поздовжнє ребро жорсткості на маківці каски
w('capridge = hd(box(0.036, 0.190, 0.030, z0=%.4f) | bevel(all, 0.010, segs=2) | move(0, -0.004, 0)) | mat("cap", color=_cap, roughness=0.32)'
  % (hc + CAP_TOP - 0.032))
# козирок і круговий відбійний бортик каски
vis = [(0.118 * math.cos(math.pi * i / 12), -0.095 * math.sin(math.pi * i / 12)) for i in range(13)]
w('visor = hd(extrude2d([%s], -0.007, 0.007) | bevel(all, 0.005) | rot(10, 0, 0) | move(0, -0.098, %.3f)) | mat("capvisor", color=_cap, roughness=0.32)'
  % (", ".join("(%.4f,%.4f)" % p for p in vis), hc + CL + 0.032))
w('caprim = hd(torus(0.118, 0.009, segs=24, rings=8) | scale(1.0, 1.05, 0.75) | move(0, 0.003, %.3f)) | mat("capvisor", color=_cap, roughness=0.32)'
  % (hc + CL + 0.030))

D = os.path.dirname(os.path.abspath(__file__))
names = ("legR legL pelvis bootR bootL torso collar undershirt neck sleeveR sleeveL foreR foreL handR handL "
         "head earR earL nose browR browL stacheR stacheL mouth cap capridge visor caprim").split()
acc = "eyeR eyeL".split()
src = "\n".join(L) + "\n"
open(os.path.join(D, "Valera_parts.sculta"), "w", encoding="utf-8").write(src)
merged = src + "SK_Valera = union([" + ", ".join(names) + "]) | smooth(angle=50) | unwrap(angle=45, margin=0.01)\n" \
    + "\n".join('del("%s")' % n for n in names) + "\n" \
    + "\n".join("%s = %s | smooth(angle=50)" % (n, n) for n in acc) + "\n"
open(os.path.join(D, "Valera.sculta"), "w", encoding="utf-8").write(merged)

# ------------------------------------------------------------------ слюсарний молоток: півот у хваті, вісь +Z уздовж ручки
HAMMER_LEN = 0.38
hammer = [
    "# Слюсарний молоток Валери: півот у хваті (середина кулака), вісь +Z — уздовж ручки до обуха.",
    "# Дерев'яна точена ручка, чорна гумова обмотка біля хвату, сталевий бойок з клиновим задником.",
    "_handle = cyl(0.0160, 0.37, segs=12, z0=-0.065) | scale(0.84, 1.08, 1.0)",
    "_grip = cyl(0.0185, 0.135, segs=12, z0=-0.058) | scale(0.86, 1.10, 1.0)",
    "_collar = box(0.034, 0.042, 0.024, z0=0.292) | bevel(all, 0.004)",
    "_head_mid = box(0.038, 0.072, 0.042, z0=0.314) | bevel(all, 0.004)",
    "_face_front = box(0.036, 0.032, 0.039, z0=0.315) | move(0, -0.048, 0) | bevel(all, 0.003)",
    "_peen_back = loft([(0.315, [(-0.018, 0.034), (0.018, 0.034), (0.018, 0.062), (-0.018, 0.062)]),"
    " (0.335, [(-0.017, 0.034), (0.017, 0.034), (0.017, 0.082), (-0.017, 0.082)]),"
    " (0.354, [(-0.018, 0.034), (0.018, 0.034), (0.018, 0.062), (-0.018, 0.062)])])",
    'SM_Valera_Hammer = union([_handle | mat("wood", color=(0.56,0.36,0.18), roughness=0.68), '
    '_grip | mat("grip", color=(0.10,0.10,0.11), roughness=0.75), '
    '_collar | mat("steel_dark", color=(0.24,0.25,0.27), metallic=0.82, roughness=0.48), '
    '_head_mid | mat("steel_dark", color=(0.24,0.25,0.27), metallic=0.82, roughness=0.48), '
    '_face_front | mat("steel", color=(0.64,0.66,0.68), metallic=0.88, roughness=0.28), '
    '_peen_back | mat("steel", color=(0.64,0.66,0.68), metallic=0.88, roughness=0.28)]) | smooth(angle=40)',
]
open(os.path.join(D, "Valera_Hammer.sculta"), "w", encoding="utf-8").write("\n".join(hammer) + "\n")
print("HEAD_Z", round(HEAD_Z, 4), "BOOT_X", round(BOOT_X, 4), "EYE_Y", round(face_y(EYE_X, EYE_Z), 4), "written")
