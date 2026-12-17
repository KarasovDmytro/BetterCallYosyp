"""
Степан, водій маршрутки (клієнт №3 з анімованих): генератор скриптів Sculta. Пише Stepan_parts.sculta (окремі частини),
Stepan.sculta (меш SK_Stepan) і Stepan_Bag.sculta (барсетка окремим мешем) поруч із собою.

Система координат як у Сані, Параски, Михайла й Коляна: метри, Z угору, обличчям до -Y, ліва сторона (_l) = +X,
pivot (0,0,0) між стопами. Зріст 1.75 м (верх кашкета). A-поза 38°, кисті mitten.
Силует: худорлявий, трохи сутулий; чорна шкірянка до стегон поверх сірого светра з горлом, темні штани, гострі чорні
черевики, шкіряний кашкет, пишні чорні вуса. Розстебнутий перед шкірянки (видно светр), блискавки, кишені, візерунок
светра, бакенбарди, золотий зуб — у текстурі (bake_rig_export_fbx.py).
Очі — окремі шматки меша з білками (не злиті з головою): на них окремі кістки eye_l/eye_r, хрінівка вирячує їх.
Запуск: python gen_stepan.py  (numpy, scipy)
"""
import numpy as np, math, os
from scipy.interpolate import PchipInterpolator as P

H = 1.75                       # зріст, м
TOP = 1.750                    # верх кашкета в кресленні
K = H / TOP
HIP = (0.105, 0.82)            # кульшовий суглоб
LEG_TILT = 2.5
SHOULDER = (0.235, 1.40)       # плечовий суглоб
ARM_A = 38.0
ARM_LEN = 0.59                 # плече -> зап'ястя
HEAD_C = 1.600                 # центр голови в кресленні (деталі обличчя задано відносно нього)
HEAD_S = 1.08
CAP_TOP = 0.128                # верх кашкета над HEAD_C у кресленні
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
w("# Степан, водій маршрутки: A-поза, 1.75 м, Z-up, обличчям до -Y, pivot (0,0,0) між стопами.")
w("# Стилізований low-poly (як Саня, Параска, Михайло й Колян): шкірянка поверх светра, кашкет, вуса, барсетка окремо.")
w("def ell(rx, ry, n=18, cy=0) = [(rx*cos(2*pi*i/n), cy + ry*sin(2*pi*i/n)) for i in range(n)]")
w("def fin(p) = p | scale(%.5f, %.5f, %.5f)" % (K, K, K))
w("def hd(p) = fin(p | move(0, 0, %.4f) | scale(%.4f, %.4f, %.4f) | move(0, 0, %.4f))" % (-HEAD_C, HEAD_S, HEAD_S, HEAD_S, HEAD_Z))
w("_skin = (0.84, 0.60, 0.48)")
w("_jacket = (0.10, 0.09, 0.09)")
w("_sweater = (0.46, 0.50, 0.56)")
w("_pants = (0.20, 0.20, 0.23)")
w("_shoe = (0.05, 0.05, 0.05)")
w("_hair = (0.06, 0.05, 0.05)")
w("_cap = (0.20, 0.13, 0.08)")

# ------------------------------------------------------------------ ноги (штани), таз, гострі черевики
leg = [(-0.70, .052, .056), (-0.56, .058, .062), (-0.42, .068, .072), (-0.34, .070, .074), (-0.18, .084, .088),
       (0.0, .102, .104), (0.05, .100, .102)]
w("def leg(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(leg, 12, 14), HIP[0], HIP[1]))
w('legR = fin(leg(1, -%.1f)) | mat("pants", color=_pants)' % LEG_TILT)
w('legL = fin(leg(-1, %.1f)) | mat("pants", color=_pants)' % LEG_TILT)
pelvis = [(0.76, .196, .148, -.002), (0.84, .204, .154, -.006), (0.92, .200, .156, -.010), (0.97, .196, .158, -.012)]
w('pelvis = fin(%s) | mat("pants", color=_pants)' % loft(pelvis, 6, 24))
SHOE_X = HIP[0] + 0.76 * math.sin(math.radians(LEG_TILT))
shoe = [(0.0, .060, .070, -.010), (0.06, .056, .064, -.004), (0.11, .060, .062, 0), (0.14, .058, .060, 0)]
w("def shoe(s) = (%s | add(box(0.110, 0.270, 0.075, z0=0) | bevel(all, 0.034, segs=3) | scale(1.0, 1.0, 1.0) | move(0, -0.080, 0))"
  "\n  | add(sphere(0.050, segs=12, rings=8) | scale(1.0, 1.6, 0.62) | move(0, -0.170, 0.030))) | move(s*%.3f, 0, 0)"
  % (loft(shoe, 5, 14), SHOE_X))
w('shoeR = fin(shoe(1)) | mat("shoes", color=_shoe, roughness=0.35)')
w('shoeL = fin(shoe(-1)) | mat("shoes", color=_shoe, roughness=0.35)')

# ------------------------------------------------------------------ тулуб у шкірянці (до стегон): худий, трохи сутулий, невелике пузце
jacket = [(0.80, .212, .164, -.006), (0.86, .206, .166, -.012), (0.94, .200, .172, -.020), (1.02, .202, .168, -.018),
          (1.10, .210, .160, -.010), (1.18, .222, .156, 0.000), (1.26, .230, .154, .006), (1.32, .238, .150, .010),
          (1.38, .240, .142, .014), (1.425, .212, .128, .016), (1.455, .150, .108, .016), (1.478, .086, .080, .014)]
w('torso = fin(%s) | mat("jacket", color=_jacket, roughness=0.4)' % loft(jacket, 16, 24))
jrx, jry, jcy = profile(jacket)
# комір шкірянки: широкий відкладний «хомут» навколо шиї
collar = [(1.405, .168, .126, .014), (1.432, .142, .112, .016), (1.462, .112, .096, .016), (1.488, .098, .088, .014)]
w('collar = fin(%s) | mat("jacket", color=_jacket, roughness=0.4)' % loft(collar, 5, 22))
# горло светра й шия
w('turtleneck = fin(cyl(0.068, 0.060, segs=16, z0=1.440) | move(0, 0.004, 0)) | mat("sweater", color=_sweater)')
w('neck = fin(cyl(0.056, 0.13, segs=14, z0=1.40)) | mat("skin", color=_skin)')

# ------------------------------------------------------------------ руки: рукав шкірянки до зап'ястя (з манжетом), кисті
sleeve = [(-ARM_LEN + .004, .046, .046), (-ARM_LEN + .014, .054, .054), (-ARM_LEN + .040, .055, .055), (-0.30, .060, .060),
          (-0.15, .066, .066), (0.00, .070, .070), (0.025, .066, .066), (0.045, .054, .054),
          (0.060, .036, .036), (0.068, .012, .012)]
w("def sleeve(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(sleeve, 16, 14), SHOULDER[0], SHOULDER[1]))
w('sleeveR = fin(sleeve(1, -%.0f)) | mat("jacket", color=_jacket, roughness=0.4)' % ARM_A)
w('sleeveL = fin(sleeve(-1, %.0f)) | mat("jacket", color=_jacket, roughness=0.4)' % ARM_A)
w("def hand(s, a) = (sphere(0.052, segs=14, rings=10) | scale(1.0, 0.60, 1.36) | move(0, 0, -0.078)\n"
  "  | add(sphere(0.024, segs=10, rings=8) | scale(1, 1, 1.6) | rot(0, -s*25, 0) | move(-s*0.054, -0.026, -0.064)))\n"
  "  | move(0, 0, -%.3f) | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (ARM_LEN - 0.006, SHOULDER[0], SHOULDER[1]))
w('handR = fin(hand(1, -%.0f)) | mat("skin", color=_skin)' % ARM_A)
w('handL = fin(hand(-1, %.0f)) | mat("skin", color=_skin)' % ARM_A)

# ------------------------------------------------------------------ голова, обличчя
hc = HEAD_C
HR = 0.106                     # радіус черепа
w('head = hd(sphere(%.3f, segs=24, rings=18) | scale(0.98, 1.0, 1.04) | move(0, 0, %.3f)\n'
  '  | add(sphere(0.094, segs=22, rings=14) | scale(1.04, 1.0, 0.98) | move(0, -0.008, %.3f))) | mat("face", color=_skin)' % (HR, hc, hc - 0.066))
for nm, sx in (("R", 1), ("L", -1)):
    w('ear%s = hd(sphere(0.027, segs=10, rings=8) | scale(0.45, 0.80, 1.25) | move(%.3f, 0.004, %.3f)) | mat("face", color=_skin)' % (nm, sx * 0.104, hc - 0.012))
# довгий ніс з горбинкою
w('nose = hd(sphere(0.030, segs=14, rings=10) | scale(0.85, 1.25, 1.25) | move(0, -0.112, %.3f)) | mat("face", color=_skin)' % (hc - 0.026))


def face_y(x, z):
    """Передня поверхня голови (об'єднання сфери голови й щелепи) в точці (x, z) креслення."""
    ys = []
    for (cx, cy, cz), (rx, ry, rz) in (((0, 0, hc), (HR * .98, HR, HR * 1.04)),
                                       ((0, -.008, hc - .066), (.094 * 1.04, .094, .094 * .98))):
        q = 1 - (x / rx) ** 2 - ((z - cz) / rz) ** 2
        if q > 0:
            ys.append(cy - ry * math.sqrt(q))
    return min(ys) if ys else -0.06


EYE_X, EYE_Z, EYE_R = 0.038, hc + 0.014, 0.0150
for nm, sx in (("R", 1), ("L", -1)):
    # білки ока — окремий шматок меша (кістка eye_*); зіниця — у текстурі
    ey = face_y(sx * EYE_X, EYE_Z) + 0.006
    w('eye%s = hd(sphere(%.4f, segs=14, rings=10) | scale(1.0, 0.62, 0.82) | move(%.4f, %.4f, %.4f)) | mat("face_eye", color=(0.95,0.94,0.90), roughness=0.3)'
      % (nm, EYE_R, sx * EYE_X, ey, EYE_Z))
    pts = [(sx * .066, face_y(.066, hc + .036) - .004, hc + .036), (sx * .040, face_y(.040, hc + .042) - .006, hc + .042),
           (sx * .012, face_y(.012, hc + .036) - .006, hc + .036)]
    w('brow%s = hd(tube([%s], r=0.0120)) | mat("face_brow", color=_hair)' % (nm, ", ".join(P3(p) for p in pts)))

# пишні вуса: густа «підкова» від носа до кутиків рота, кінчики трохи звисають
for nm, sx in (("R", 1), ("L", -1)):
    pts = []
    for t in (0.0, 0.2, 0.42, 0.64, 0.84, 1.0):
        x = sx * (0.004 + 0.052 * t)
        z = hc - 0.056 - 0.034 * t ** 1.8
        pts.append((x, face_y(x, z) - 0.009 + 0.004 * t, z))
    w('stache%s = hd(tube([%s], r=0.0145) | add(sphere(0.019, segs=12, rings=8) | scale(1.3, 0.8, 0.8) | move(%.4f, %.4f, %.4f))) | mat("stache", color=_hair)'
      % (nm, ", ".join(P3(p) for p in pts), sx * 0.020, face_y(sx * 0.020, hc - 0.058) - 0.011, hc - 0.058))
# нижня губа під вусами
pts = []
for x in (-0.018, -0.009, 0.0, 0.009, 0.018):
    z = hc - 0.088
    pts.append((x, face_y(x, z) - 0.001, z))
w('mouth = hd(tube([%s], r=0.0045)) | mat("face_mouth", color=(0.50,0.24,0.22))' % ", ".join(P3(p) for p in pts))

# ------------------------------------------------------------------ шкіряний кашкет: низька плеската тулія, з'їхала наперед, короткий козирок
CL = 0.020
cap = [(hc + CL + .030, .104, .108, .004), (hc + CL + .050, .114, .120, -.004), (hc + CL + .072, .114, .124, -.016),
       (hc + CL + .090, .096, .110, -.022), (hc + CL + .101, .058, .070, -.020), (hc + CAP_TOP, .012, .014, -.016)]
w('cap = hd(%s) | mat("cap", color=_cap, roughness=0.45)' % loft(cap, 10, 24))
w('capbutton = hd(sphere(0.010, segs=10, rings=6) | scale(1, 1, 0.6) | move(0, -0.016, %.3f)) | mat("cap", color=_cap, roughness=0.45)' % (hc + CAP_TOP))
vis = [(0.088 * math.cos(math.pi * i / 12), -0.080 * math.sin(math.pi * i / 12)) for i in range(13)]
w('visor = hd(extrude2d([%s], -0.006, 0.006) | bevel(all, 0.005) | rot(16, 0, 0) | move(0, -0.100, %.3f)) | mat("capvisor", color=_cap, roughness=0.45)'
  % (", ".join("(%.4f,%.4f)" % p for p in vis), hc + CL + 0.038))

D = os.path.dirname(os.path.abspath(__file__))
names = ("legR legL pelvis shoeR shoeL torso collar turtleneck neck sleeveR sleeveL handR handL head earR earL nose "
         "browR browL stacheR stacheL mouth cap capbutton visor").split()
acc = "eyeR eyeL".split()
src = "\n".join(L) + "\n"
open(os.path.join(D, "Stepan_parts.sculta"), "w", encoding="utf-8").write(src)
merged = src + "SK_Stepan = union([" + ", ".join(names) + "]) | smooth(angle=50) | unwrap(angle=45, margin=0.01)\n" \
    + "\n".join('del("%s")' % n for n in names) + "\n" \
    + "\n".join("%s = %s | smooth(angle=50)" % (n, n) for n in acc) + "\n"
open(os.path.join(D, "Stepan.sculta"), "w", encoding="utf-8").write(merged)

# ------------------------------------------------------------------ барсетка: півот у хваті, вісь +Z уздовж руки (звисає з кулака)
bag = [
    "# Барсетка Степана: півот у хваті (середина кулака), вісь +Z — від хвату вниз уздовж руки.",
    "# Ремінець на зап'ясті, коричнева шкіряна сумочка з блискавкою й ключами від маршрутки на кільці.",
    "_strapA = tube([(-0.012,0,-0.030), (-0.030,0,0.030), (-0.060,0,0.072)], r=0.0055)",
    "_strapB = tube([(0.012,0,-0.030), (0.030,0,0.030), (0.060,0,0.072)], r=0.0055)",
    "_body = box(0.200, 0.055, 0.135, z0=0.070) | bevel(all, 0.018, segs=2)",
    "_zip = box(0.190, 0.058, 0.010, z0=0.086)",
    "_ring = sphere(0.012, segs=10, rings=6) | scale(1, 0.4, 1) | move(0.080, 0, 0.214)",
    "_key = box(0.012, 0.006, 0.050, z0=0.218) | move(0.080, 0, 0) | bevel(all, 0.002)",
    'SM_Stepan_Bag = union([_strapA | mat("strap", color=(0.16,0.10,0.06), roughness=0.5), '
    '_strapB | mat("strap", color=(0.16,0.10,0.06), roughness=0.5), '
    '_body | mat("leather", color=(0.30,0.18,0.10), roughness=0.45), '
    '_zip | mat("zip", color=(0.72,0.66,0.40), metallic=0.8, roughness=0.35), '
    '_ring | mat("steel", color=(0.62,0.63,0.65), metallic=0.8, roughness=0.35), '
    '_key | mat("steel", color=(0.62,0.63,0.65), metallic=0.8, roughness=0.35)]) | smooth(angle=40)',
]
open(os.path.join(D, "Stepan_Bag.sculta"), "w", encoding="utf-8").write("\n".join(bag) + "\n")
print("HEAD_Z", round(HEAD_Z, 4), "SHOE_X", round(SHOE_X, 4), "EYE_Y", round(face_y(EYE_X, EYE_Z), 4), "written")
