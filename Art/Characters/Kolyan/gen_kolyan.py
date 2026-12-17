"""
Колян, тракторист (клієнт №2 з анімованих): генератор скриптів Sculta. Пише Kolyan_parts.sculta (окремі частини),
Kolyan.sculta (меш SK_Kolyan) і Kolyan_Wrench.sculta (газовий ключ окремим мешем) поруч із собою.

Система координат як у Сані, Параски й Михайла: метри, Z угору, обличчям до -Y, ліва сторона (_l) = +X,
pivot (0,0,0) між стопами. Зріст 1.85 м (верх кепки). A-поза 38°, кисті mitten.
Силует: здоровань із пузом і широкими плечима; синій робочий комбінезон (штани, нагрудник, лямки) поверх тільняшки
з закоченими рукавами, гумові чоботи, кепка з довгим козирком, неголений, червоний ніс. Смужки тільняшки, кишеня
нагрудника, плями мастила, щетина — у текстурі (bake_rig_export_fbx.py). Лямки й ґудзики лямок — окремі шматки меша,
що копіюють ваги з тіла.
Запуск: python gen_kolyan.py  (numpy, scipy)
"""
import numpy as np, math, os
from scipy.interpolate import PchipInterpolator as P

H = 1.85                       # зріст, м
TOP = 1.850                    # верх кепки в кресленні
K = H / TOP
HIP = (0.115, 0.86)            # кульшовий суглоб
LEG_TILT = 2.5
SHOULDER = (0.265, 1.47)       # плечовий суглоб
ARM_A = 38.0
ARM_LEN = 0.62                 # плече -> зап'ястя
SLEEVE = 0.36                  # рукав тільняшки закочено до середини передпліччя (від плеча)
HEAD_C = 1.600                 # центр голови в кресленні (деталі обличчя задано відносно нього)
HEAD_S = 1.10
CAP_TOP = 0.150                # верх кепки над HEAD_C у кресленні
HEAD_Z = TOP - CAP_TOP * HEAD_S  # центр голови після збільшення


def loft(ctrl, rings, segs):
    z = np.array([c[0] for c in ctrl]); rx = P(z, [c[1] for c in ctrl]); ry = P(z, [c[2] for c in ctrl])
    cy = P(z, [c[3] if len(c) > 3 else 0 for c in ctrl])
    zs = np.linspace(z[0], z[-1], rings)
    secs = ", ".join("(%.4f, ell(%.4f,%.4f,%d,%.4f))" % (zz, rx(zz), ry(zz), segs, cy(zz)) for zz in zs)
    return "loft([%s])" % secs


def profile(ctrl):
    z = np.array([c[0] for c in ctrl])
    return P(z, [c[1] for c in ctrl]), P(z, [c[2] for c in ctrl]), P(z, [c[3] if len(c) > 3 else 0 for c in ctrl])


def P3(p):
    return "(%.4f,%.4f,%.4f)" % p


L = []
w = L.append
w("# Колян-тракторист: A-поза, 1.85 м, Z-up, обличчям до -Y, pivot (0,0,0) між стопами.")
w("# Стилізований low-poly (як Саня, Параска й Михайло): комбінезон поверх тільняшки, кепка з козирком, ключ окремо.")
w("def ell(rx, ry, n=18, cy=0) = [(rx*cos(2*pi*i/n), cy + ry*sin(2*pi*i/n)) for i in range(n)]")
w("def fin(p) = p | scale(%.5f, %.5f, %.5f)" % (K, K, K))
w("def hd(p) = fin(p | move(0, 0, %.4f) | scale(%.4f, %.4f, %.4f) | move(0, 0, %.4f))" % (-HEAD_C, HEAD_S, HEAD_S, HEAD_S, HEAD_Z))
w("_skin = (0.86, 0.58, 0.46)")
w("_shirt = (0.92, 0.93, 0.95)")
w("_overall = (0.20, 0.30, 0.52)")
w("_boot = (0.10, 0.12, 0.10)")
w("_hair = (0.22, 0.16, 0.11)")
w("_cap = (0.55, 0.13, 0.10)")

# ------------------------------------------------------------------ ноги (штани комбінезона), таз, гумові чоботи
leg = [(-0.70, .060, .064), (-0.56, .068, .072), (-0.44, .086, .090), (-0.36, .088, .092), (-0.20, .102, .106),
       (0.0, .122, .124), (0.05, .120, .122)]
w("def leg(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(leg, 12, 14), HIP[0], HIP[1]))
w('legR = fin(leg(1, -%.1f)) | mat("overall", color=_overall)' % LEG_TILT)
w('legL = fin(leg(-1, %.1f)) | mat("overall", color=_overall)' % LEG_TILT)
pelvis = [(0.80, .232, .178, -.004), (0.88, .244, .188, -.012), (0.96, .248, .198, -.020), (1.02, .248, .206, -.026)]
w('pelvis = fin(%s) | mat("overall", color=_overall)' % loft(pelvis, 6, 24))
BOOT_X = HIP[0] + 0.80 * math.sin(math.radians(LEG_TILT))
boot = [(0.0, .080, .086, -.012), (0.08, .076, .082, -.006), (0.20, .080, .084, 0), (0.30, .090, .094, 0), (0.34, .094, .098, 0)]
w("def boot(s) = (%s | add(box(0.140, 0.250, 0.100, z0=0) | bevel(all, 0.040, segs=3) | move(0, -0.070, 0))) | move(s*%.3f, 0, 0)"
  % (loft(boot, 6, 14), BOOT_X))
w('bootR = fin(boot(1)) | mat("boots", color=_boot)')
w('bootL = fin(boot(-1)) | mat("boots", color=_boot)')

# ------------------------------------------------------------------ тулуб у тільняшці: широкі плечі, пузо
shirt = [(0.98, .236, .204, -.022), (1.06, .250, .236, -.052), (1.14, .254, .242, -.058), (1.22, .250, .224, -.042),
         (1.30, .254, .204, -.020), (1.38, .266, .188, -.002), (1.44, .262, .174, .004), (1.49, .228, .156, .008),
         (1.53, .162, .128, .008), (1.56, .092, .090, .006)]
w('torso = fin(%s) | mat("shirt", color=_shirt)' % loft(shirt, 16, 24))
srx, sry, scy = profile(shirt)

# комбінезон: пояс навколо тулуба й нагрудник спереду (рівний верхній край)
band = [(z, srx(z) + .014, sry(z) + .014, scy(z)) for z in (0.97, 1.02, 1.08, 1.12)]
w('waist = fin(%s) | mat("overall", color=_overall)' % loft(band, 5, 24))
bib = [(z, srx(z) + .012, sry(z) + .012, scy(z)) for z in (1.08, 1.14, 1.20, 1.26, 1.32, 1.37)]
w('bib = fin(%s | intersect(box(0.300, 0.40, 0.31, z0=1.07, at=(0, -0.20, 0)))) | mat("overall", color=_overall)' % loft(bib, 8, 32))


def front_y(x, z, off):
    """Передня поверхня тулуба (еліпс перерізу) в точці (x, z) креслення, з відступом off."""
    rx, ry, cy = srx(z) + off, sry(z) + off, scy(z)
    q = max(0.0, 1 - (x / rx) ** 2)
    return float(cy - ry * math.sqrt(q))


def back_y(x, z, off):
    rx, ry, cy = srx(z) + off, sry(z) + off, scy(z)
    q = max(0.0, 1 - (x / rx) ** 2)
    return float(cy + ry * math.sqrt(q))


# лямки: від кутів нагрудника через плечі вниз на спину до пояса (окремі шматки, ваги з тіла)
for nm, sx in (("R", 1), ("L", -1)):
    pts = [(sx * .118, front_y(.118, 1.36, .016), 1.36), (sx * .135, front_y(.135, 1.44, .018), 1.44),
           (sx * .150, front_y(.150, 1.50, .020) + 0.035, 1.515), (sx * .158, 0.012, 1.545),
           (sx * .150, back_y(.150, 1.50, .020) - 0.030, 1.515), (sx * .125, back_y(.125, 1.40, .016), 1.40),
           (sx * .095, back_y(.095, 1.24, .016), 1.24), (sx * .075, back_y(.075, 1.10, .020), 1.10)]
    w('strap%s = fin(tube([%s], r=0.0110)) | mat("strap", color=_overall)' % (nm, ", ".join(P3(p) for p in pts)))
    bz = 1.345
    w('strapbtn%s = fin(cyl(0.0140, 0.010, segs=12) | rot(90, 0, 0) | move(%.4f, %.4f, %.4f)) | mat("metal", color=(0.70,0.70,0.68), roughness=0.35)'
      % (nm, sx * 0.118, front_y(0.118, bz, .012) - 0.002, bz))

# ------------------------------------------------------------------ руки: рукав тільняшки до середини передпліччя, далі шкіра; кисті
sleeve = [(-SLEEVE - .015, .066, .066), (-SLEEVE, .074, .074), (-SLEEVE + .025, .070, .070), (-0.20, .074, .074),
          (-0.10, .082, .082), (0.00, .090, .090), (0.030, .086, .086), (0.055, .072, .072),
          (0.072, .052, .052), (0.084, .028, .028), (0.090, .010, .010)]
w("def sleeve(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(sleeve, 14, 14), SHOULDER[0], SHOULDER[1]))
w('sleeveR = fin(sleeve(1, -%.0f)) | mat("shirt", color=_shirt)' % ARM_A)
w('sleeveL = fin(sleeve(-1, %.0f)) | mat("shirt", color=_shirt)' % ARM_A)
fore = [(-ARM_LEN, .046, .046), (-ARM_LEN + .014, .056, .056), (-ARM_LEN + .060, .057, .057), (-SLEEVE + .010, .062, .062)]
w("def fore(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(fore, 6, 14), SHOULDER[0], SHOULDER[1]))
w('foreR = fin(fore(1, -%.0f)) | mat("skin", color=_skin)' % ARM_A)
w('foreL = fin(fore(-1, %.0f)) | mat("skin", color=_skin)' % ARM_A)
w("def hand(s, a) = (sphere(0.058, segs=14, rings=10) | scale(1.0, 0.60, 1.36) | move(0, 0, -0.086)\n"
  "  | add(sphere(0.026, segs=10, rings=8) | scale(1, 1, 1.6) | rot(0, -s*25, 0) | move(-s*0.060, -0.028, -0.070)))\n"
  "  | move(0, 0, -%.3f) | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (ARM_LEN - 0.006, SHOULDER[0], SHOULDER[1]))
w('handR = fin(hand(1, -%.0f)) | mat("skin", color=_skin)' % ARM_A)
w('handL = fin(hand(-1, %.0f)) | mat("skin", color=_skin)' % ARM_A)

# ------------------------------------------------------------------ шия, голова, обличчя
hc = HEAD_C
w('neck = fin(cyl(0.074, 0.15, segs=14, z0=1.46)) | mat("skin", color=_skin)')
w('head = hd(sphere(0.112, segs=24, rings=18) | scale(1.02, 1.0, 1.02) | move(0, 0, %.3f)\n'
  '  | add(sphere(0.104, segs=22, rings=14) | scale(1.10, 0.96, 0.90) | move(0, -0.006, %.3f))) | mat("face", color=_skin)' % (hc, hc - 0.064))
for nm, sx in (("R", 1), ("L", -1)):
    w('ear%s = hd(sphere(0.028, segs=10, rings=8) | scale(0.45, 0.80, 1.20) | move(%.3f, 0.004, %.3f)) | mat("face", color=_skin)' % (nm, sx * 0.113, hc - 0.010))
w('nose = hd(sphere(0.036, segs=14, rings=10) | scale(1.05, 1.05, 1.0) | move(0, -0.116, %.3f)) | mat("face", color=_skin)' % (hc - 0.022))
for nm, sx in (("R", 1), ("L", -1)):
    pts = [(sx * .068, -.094, hc + .028), (sx * .044, -.109, hc + .031), (sx * .014, -.113, hc + .024)]
    w('brow%s = hd(tube([%s], r=0.0125)) | mat("face_brow", color=_hair)' % (nm, ", ".join(P3(p) for p in pts)))


def face_y(x, z):
    """Передня поверхня голови (об'єднання сфери голови й щелепи) в точці (x, z) креслення."""
    ys = []
    for (cx, cy, cz), (rx, ry, rz) in (((0, 0, hc), (.112 * 1.02, .112, .112 * 1.02)),
                                       ((0, -.006, hc - .064), (.104 * 1.10, .104 * .96, .104 * .90))):
        q = 1 - (x / rx) ** 2 - ((z - cz) / rz) ** 2
        if q > 0:
            ys.append(cy - ry * math.sqrt(q))
    return min(ys) if ys else -0.06


# білки очей — окремі шматки меша (кістки eye_l/eye_r, хрінівка вирячує їх); зіниця й райдужка — у текстурі
EYE_X, EYE_Z, EYE_R = 0.040, hc + 0.007, 0.0130
for nm, sx in (("R", 1), ("L", -1)):
    ey = face_y(sx * EYE_X, EYE_Z) + 0.006
    w('eye%s = hd(sphere(%.4f, segs=14, rings=10) | scale(1.0, 0.62, 0.82) | move(%.4f, %.4f, %.4f)) | mat("face_eye", color=(0.95,0.94,0.90), roughness=0.3)'
      % (nm, EYE_R, sx * EYE_X, ey, EYE_Z))


# рот: широкий, ледь кривуватий (правий кутик вище)
pts = []
for x in (-0.028, -0.014, 0.0, 0.014, 0.028):
    z = hc - 0.074 + 0.005 * (x / 0.028) ** 2 + 0.002 * (x / 0.028)
    pts.append((x, face_y(x, z) - 0.001, z))
w('mouth = hd(tube([%s], r=0.0045)) | mat("face_mouth", color=(0.50,0.22,0.20))' % ", ".join(P3(p) for p in pts))

# ------------------------------------------------------------------ кепка з довгим козирком (бейсболка), ґудзик зверху
CL = 0.018                     # кепку підняли, щоб козирок не ховав брови
cap = [(hc + CL + .030, .112, .116, .004), (hc + CL + .054, .121, .125, 0.0), (hc + CL + .084, .119, .123, -.004),
       (hc + CL + .106, .100, .104, -.006), (hc + CL + .122, .060, .064, -.006), (hc + CAP_TOP, .012, .014, -.006)]
w('cap = hd(%s) | mat("cap", color=_cap)' % loft(cap, 10, 24))
w('capbutton = hd(sphere(0.012, segs=10, rings=6) | scale(1, 1, 0.6) | move(0, -0.006, %.3f)) | mat("cap", color=_cap)' % (hc + CAP_TOP))
vis = [(0.100 * math.cos(math.pi * i / 12), -0.118 * math.sin(math.pi * i / 12)) for i in range(13)]
w('visor = hd(extrude2d([%s], -0.008, 0.008) | bevel(all, 0.006) | rot(10, 0, 0) | move(0, -0.098, %.3f)) | mat("capvisor", color=_cap)'
  % (", ".join("(%.4f,%.4f)" % p for p in vis), hc + CL + 0.040))

D = os.path.dirname(os.path.abspath(__file__))
names = ("legR legL pelvis bootR bootL torso waist bib sleeveR sleeveL foreR foreL handR handL neck head earR earL nose "
         "browR browL mouth cap capbutton visor").split()
acc = "strapR strapL strapbtnR strapbtnL eyeR eyeL".split()
src = "\n".join(L) + "\n"
open(os.path.join(D, "Kolyan_parts.sculta"), "w", encoding="utf-8").write(src)
merged = src + "SK_Kolyan = union([" + ", ".join(names) + "]) | smooth(angle=50) | unwrap(angle=45, margin=0.01)\n" \
    + "\n".join('del("%s")' % n for n in names) + "\n" \
    + "\n".join("%s = %s | smooth(angle=50)" % (n, n) for n in acc) + "\n"
open(os.path.join(D, "Kolyan.sculta"), "w", encoding="utf-8").write(merged)

# ------------------------------------------------------------------ газовий ключ: півот у хваті, вісь +Z уздовж ключа (продовжує руку)
WRENCH_LEN = 0.44
wrench = [
    "# Газовий ключ Коляна: півот у хваті (середина кулака), вісь +Z — від хвату до губок.",
    "# Червона ручка, сталева голова з гачком-губкою й рифленою гайкою; торець ручки трохи виступає з кулака.",
    "_handle = cyl(0.0160, 0.36, segs=10, z0=-0.060) | scale(1.0, 0.75, 1.0)",
    "_neck = cyl(0.0130, 0.050, segs=10, z0=0.300)",
    "_nut = cyl(0.0240, 0.028, segs=12, z0=0.318)",
    "_jaw = box(0.026, 0.030, 0.110, z0=0.330) | move(0.012, 0, 0) | bevel(all, 0.004)",
    "_hook = box(0.060, 0.030, 0.026, z0=%.3f) | move(-0.012, 0, 0) | bevel(all, 0.004)" % (WRENCH_LEN - 0.026),
    'SM_Kolyan_Wrench = union([_handle | mat("handle", color=(0.66,0.09,0.06), roughness=0.6), '
    '_neck | mat("steel", color=(0.55,0.56,0.58), metallic=0.8, roughness=0.4), '
    '_nut | mat("steel_dark", color=(0.36,0.37,0.39), metallic=0.8, roughness=0.5), '
    '_jaw | mat("steel", color=(0.55,0.56,0.58), metallic=0.8, roughness=0.4), '
    '_hook | mat("steel", color=(0.55,0.56,0.58), metallic=0.8, roughness=0.4)]) | smooth(angle=40)',
]
open(os.path.join(D, "Kolyan_Wrench.sculta"), "w", encoding="utf-8").write("\n".join(wrench) + "\n")
print("HEAD_Z", round(HEAD_Z, 4), "BOOT_X", round(BOOT_X, 4), "written")
