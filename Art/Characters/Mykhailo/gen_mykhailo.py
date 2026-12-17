"""
Дід Михайло (пілот №3): генератор скриптів Sculta. Пише Mykhailo_parts.sculta (окремі частини), Mykhailo.sculta
(меш SK_Mykhailo) і Mykhailo_Cane.sculta (ціпок окремим мешем) поруч із собою.

Система координат як у Сані й Параски: метри, Z угору, обличчям до -Y, ліва сторона (_l) = +X, pivot (0,0,0) між стопами.
Зріст 1.65 м (верх кепки). A-поза 38°, кисті mitten. Силует (K31): кепка-восьмиклинка, пишні вуса, жилет поверх сорочки.
Сорочка — вишиванка: вишивка на комірі й пазусі в текстурі (bake_rig_export_fbx.py), вишиті манжети — окремими кільцями.
Запуск: python gen_mykhailo.py  (numpy, scipy)
"""
import numpy as np, math, os
from scipy.interpolate import PchipInterpolator as P

H = 1.65                       # зріст, м
TOP = 1.650                    # верх кепки в кресленні
K = H / TOP
HIP = (0.094, 0.74)            # кульшовий суглоб
LEG_TILT = 2.0
SHOULDER = (0.200, 1.29)       # плечовий суглоб
ARM_A = 38.0
ARM_LEN = 0.52                 # плече -> зап'ястя
HEAD_C = 1.400                 # центр голови в кресленні (деталі обличчя задано відносно нього)
HEAD_S = 1.12                  # стилізовано велика голова
CAP_TOP = 0.168                # верх кепки над HEAD_C у кресленні
HEAD_Z = TOP - CAP_TOP * HEAD_S  # центр голови після збільшення


def loft(ctrl, rings, segs):
    z = np.array([c[0] for c in ctrl]); rx = P(z, [c[1] for c in ctrl]); ry = P(z, [c[2] for c in ctrl])
    cy = P(z, [c[3] if len(c) > 3 else 0 for c in ctrl])
    zs = np.linspace(z[0], z[-1], rings)
    secs = ", ".join("(%.4f, ell(%.4f,%.4f,%d,%.4f))" % (zz, rx(zz), ry(zz), segs, cy(zz)) for zz in zs)
    return "loft([%s])" % secs


def P3(p):
    return "(%.4f,%.4f,%.4f)" % p


L = []
w = L.append
w("# Дід Михайло: A-поза, 1.65 м, Z-up, обличчям до -Y, pivot (0,0,0) між стопами.")
w("# Стилізований low-poly (як Саня й Параска): кепка-восьмиклинка, пишні вуса, жилет поверх вишиванки, ціпок окремо.")
w("def ell(rx, ry, n=18, cy=0) = [(rx*cos(2*pi*i/n), cy + ry*sin(2*pi*i/n)) for i in range(n)]")
w("def fin(p) = p | scale(%.5f, %.5f, %.5f)" % (K, K, K))
w("def hd(p) = fin(p | move(0, 0, %.4f) | scale(%.4f, %.4f, %.4f) | move(0, 0, %.4f))" % (-HEAD_C, HEAD_S, HEAD_S, HEAD_S, HEAD_Z))
w("_skin = (0.84, 0.62, 0.50)")
w("_shirt = (0.93, 0.91, 0.86)")
w("_vest = (0.25, 0.20, 0.16)")
w("_trou = (0.30, 0.30, 0.33)")
w("_grey = (0.80, 0.79, 0.76)")

# ------------------------------------------------------------------ ноги, таз, чоботи
leg = [(-0.68, .056, .060), (-0.56, .062, .066), (-0.40, .072, .076), (-0.34, .073, .077), (-0.20, .086, .090), (0.0, .104, .106), (0.04, .102, .104)]
w("def leg(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(leg, 12, 14), HIP[0], HIP[1]))
w('legR = fin(leg(1, -%.1f)) | mat("trousers", color=_trou)' % LEG_TILT)
w('legL = fin(leg(-1, %.1f)) | mat("trousers", color=_trou)' % LEG_TILT)
pelvis = [(0.70, .184, .146, 0), (0.78, .198, .156, -.005), (0.86, .206, .166, -.012), (0.92, .208, .170, -.016)]
w('pelvis = fin(%s) | mat("trousers", color=_trou)' % loft(pelvis, 5, 24))
boot = [(0.0, .066, .070, -.01), (0.07, .062, .066, -.005), (0.15, .057, .061, 0), (0.21, .058, .062, 0)]
w("def boot(s) = (%s | add(box(0.112, 0.215, 0.085, z0=0) | bevel(all, 0.034, segs=3) | move(0, -0.060, 0))) | move(s*0.120, 0, 0)" % loft(boot, 5, 14))
w('bootR = fin(boot(1)) | mat("boots", color=(0.12,0.08,0.06))')
w('bootL = fin(boot(-1)) | mat("boots", color=(0.12,0.08,0.06))')

# ------------------------------------------------------------------ сорочка (тулуб) і жилет з V-вирізом
shirt = [(0.84, .204, .170, -.016), (0.92, .218, .192, -.032), (1.00, .224, .200, -.040), (1.08, .222, .190, -.030),
         (1.16, .214, .170, -.012), (1.22, .210, .158, 0), (1.27, .200, .146, .005), (1.315, .176, .132, .008), (1.35, .132, .110, .008), (1.38, .074, .074, .006)]
w('torso = fin(%s) | mat("shirt", color=_shirt)' % loft(shirt, 16, 24))
vest = [(z, rx + .013, ry + .013, cy) for z, rx, ry, cy in shirt if 0.84 <= z <= 1.315]
vest[0] = (0.845,) + vest[0][1:]
w('_vneck = extrude2d([(-0.082,1.36),(0.082,1.36),(0,1.08)], -0.4, 0.4) | rot(90, 0, 0) | intersect(box(0.5, 0.3, 0.6, at=(0, -0.2, 1.2)))')
w('vest = fin(%s | cut(_vneck)) | mat("vest", color=_vest)' % loft(vest, 10, 24))

# ------------------------------------------------------------------ руки (рукави сорочки) і кисті
arm = [(-ARM_LEN, .038, .038), (-ARM_LEN + .012, .048, .048), (-ARM_LEN + .050, .047, .047), (-0.30, .051, .051),
       (-0.20, .057, .057), (-0.10, .065, .065), (0.00, .073, .073), (0.030, .069, .069), (0.050, .059, .059),
       (0.066, .043, .043), (0.076, .024, .024), (0.082, .008, .008)]
w("def arm(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(arm, 14, 14), SHOULDER[0], SHOULDER[1]))
w('armR = fin(arm(1, -%.0f)) | mat("shirt", color=_shirt)' % ARM_A)
w('armL = fin(arm(-1, %.0f)) | mat("shirt", color=_shirt)' % ARM_A)
w("def hand(s, a) = (sphere(0.047, segs=14, rings=10) | scale(1.0, 0.58, 1.40) | move(0, 0, -0.072)\n"
  "  | add(sphere(0.021, segs=10, rings=8) | scale(1, 1, 1.6) | rot(0, -s*25, 0) | move(-s*0.049, -0.023, -0.058)))\n"
  "  | move(0, 0, -%.3f) | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (ARM_LEN - 0.005, SHOULDER[0], SHOULDER[1]))
w('handR = fin(hand(1, -%.0f)) | mat("skin", color=_skin)' % ARM_A)
w('handL = fin(hand(-1, %.0f)) | mat("skin", color=_skin)' % ARM_A)

# ------------------------------------------------------------------ шия, голова, обличчя
hc = HEAD_C
w('neck = fin(cyl(0.056, 0.13, segs=14, z0=1.29)) | mat("skin", color=_skin)')
w('head = hd(sphere(0.112, segs=24, rings=18) | scale(1.0, 1.0, 1.04) | move(0, 0, %.3f)\n'
  '  | add(sphere(0.096, segs=22, rings=14) | scale(1.08, 0.98, 0.92) | move(0, -0.010, %.3f))) | mat("face", color=_skin)' % (hc, hc - 0.068))
for nm, sx in (("R", 1), ("L", -1)):
    w('ear%s = hd(sphere(0.026, segs=10, rings=8) | scale(0.45, 0.80, 1.20) | move(%.3f, 0.004, %.3f)) | mat("face", color=_skin)' % (nm, sx * 0.111, hc - 0.012))
w('nose = hd(sphere(0.032, segs=14, rings=10) | scale(1.0, 1.10, 1.05) | move(0, -0.114, %.3f)) | mat("face", color=_skin)' % (hc - 0.020))
for nm, sx in (("R", 1), ("L", -1)):
    pts = [(sx * .070, -.092, hc + .028), (sx * .046, -.108, hc + .037), (sx * .018, -.113, hc + .032)]
    w('brow%s = hd(tube([%s], r=0.0110)) | mat("face_brow", color=_grey)' % (nm, ", ".join(P3(p) for p in pts)))


def face_y(x, z):
    """Передня поверхня голови (об'єднання сфери голови й щелепи) в точці (x, z) креслення."""
    ys = []
    for (cx, cy, cz), (rx, ry, rz) in (((0, 0, hc), (.112, .112, .112 * 1.04)), ((0, -.010, hc - .068), (.096 * 1.08, .096 * .98, .096 * .92))):
        q = 1 - (x / rx) ** 2 - ((z - cz) / rz) ** 2
        if q > 0:
            ys.append(cy - ry * math.sqrt(q))
    return min(ys) if ys else -0.06


# білки очей — окремі шматки меша (кістки eye_l/eye_r, хрінівка вирячує їх); зіниця й райдужка — у текстурі
EYE_X, EYE_Z, EYE_R = 0.040, hc + 0.010, 0.0135
for nm, sx in (("R", 1), ("L", -1)):
    ey = face_y(sx * EYE_X, EYE_Z) + 0.006
    w('eye%s = hd(sphere(%.4f, segs=14, rings=10) | scale(1.0, 0.62, 0.82) | move(%.4f, %.4f, %.4f)) | mat("face_eye", color=(0.95,0.94,0.90), roughness=0.3)'
      % (nm, EYE_R, sx * EYE_X, ey, EYE_Z))


# пишні вуса: дві звислі «підкови» від носа до кутиків щелепи, товщі біля носа
for nm, sx in (("R", 1), ("L", -1)):
    pts = []
    for t in (0.0, 0.18, 0.38, 0.58, 0.78, 1.0):
        x = sx * (0.004 + 0.068 * t)
        z = hc - 0.052 - 0.050 * t ** 1.6
        pts.append((x, face_y(x, z) - 0.010 + 0.006 * t, z))
    w('stache%s = hd(tube([%s], r=0.0165) | add(sphere(0.022, segs=12, rings=8) | scale(1.25, 0.8, 0.8) | move(%.4f, %.4f, %.4f))) | mat("stache", color=_grey)'
      % (nm, ", ".join(P3(p) for p in pts), sx * 0.022, face_y(sx * 0.022, hc - 0.054) - 0.012, hc - 0.054))
# нижня губа під вусами й підборіддя
pts = []
for x in (-0.020, -0.010, 0.0, 0.010, 0.020):
    z = hc - 0.094
    pts.append((x, face_y(x, z) - 0.001, z))
w('mouth = hd(tube([%s], r=0.0050)) | mat("face_mouth", color=(0.52,0.24,0.22))' % ", ".join(P3(p) for p in pts))

# ------------------------------------------------------------------ кепка-восьмиклинка: стрічка, пласкі широкі «клини» з нахилом уперед, ґудзик, короткий козирок
CL = 0.016                     # кепку підняли, щоб брови не ховалися під стрічкою
cap = [(hc + CL + .028, .112, .117, .006), (hc + CL + .055, .124, .128, 0.0), (hc + CL + .085, .152, .158, -.012), (hc + CL + .110, .166, .172, -.022),
       (hc + CL + .128, .155, .160, -.026), (hc + CL + .142, .110, .114, -.026), (hc + CAP_TOP, .030, .032, -.026)]
w('cap = hd(%s) | mat("cap", color=(0.45,0.40,0.32))' % loft(cap, 12, 24))
w('capbutton = hd(sphere(0.013, segs=10, rings=6) | scale(1, 1, 0.6) | move(0, -0.026, %.3f)) | mat("cap", color=(0.45,0.40,0.32))' % (hc + CAP_TOP))
vis = [(0.104 * math.cos(math.pi * i / 12), -0.074 * math.sin(math.pi * i / 12)) for i in range(13)]
w('visor = hd(extrude2d([%s], -0.006, 0.006) | bevel(all, 0.004) | rot(14, 0, 0) | move(0, -0.098, %.3f)) | mat("capvisor", color=(0.22,0.20,0.18))'
  % (", ".join("(%.4f,%.4f)" % p for p in vis), hc + CL + 0.040))

# ------------------------------------------------------------------ вишиті манжети сорочки: червоні кільця біля зап'ясть (окремі шматки)
w("def stitch(s, a) = cyl(0.0490, 0.010, segs=14, z0=%.3f) | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (-ARM_LEN + 0.020, SHOULDER[0], SHOULDER[1]))
w('stitchR = fin(stitch(1, -%.0f)) | mat("cuffstitch", color=(0.70,0.05,0.05))' % ARM_A)
w('stitchL = fin(stitch(-1, %.0f)) | mat("cuffstitch", color=(0.70,0.05,0.05))' % ARM_A)

D = os.path.dirname(os.path.abspath(__file__))
names = ("legR legL pelvis bootR bootL torso vest armR armL handR handL neck head earR earL nose "
         "browR browL stacheR stacheL mouth cap capbutton visor").split()
acc = "stitchR stitchL eyeR eyeL".split()
src = "\n".join(L) + "\n"
open(os.path.join(D, "Mykhailo_parts.sculta"), "w", encoding="utf-8").write(src)
merged = src + "SK_Mykhailo = union([" + ", ".join(names) + "]) | smooth(angle=50) | unwrap(angle=45, margin=0.01)\n" \
    + "\n".join('del("%s")' % n for n in names) + "\n" \
    + "\n".join("%s = %s | smooth(angle=50)" % (n, n) for n in acc) + "\n"
open(os.path.join(D, "Mykhailo.sculta"), "w", encoding="utf-8").write(merged)

# ------------------------------------------------------------------ ціпок: півот у хваті, вісь +Z уздовж ціпка (продовжує руку, як дубинка Сані)
cane = [
    "# Ціпок діда Михайла: півот у хваті (середина кулака), вісь +Z — від хвату до кінця ціпка.",
    "# Над кулаком — набалдашник (симетричний, щоб не залежати від повороту кисті), унизу — гумовий наконечник.",
    "_shaft = cyl(0.0125, 0.75, segs=10, z0=-0.05)",
    "_knob = sphere(0.027, segs=12, rings=8) | scale(1, 1, 0.85) | move(0, 0, -0.072) | add(cyl(0.017, 0.030, segs=10, z0=-0.062))",
    "_tip = cyl(0.016, 0.035, segs=10, z0=0.695)",
    'SM_Mykhailo_Cane = union([_shaft | mat("wood", color=(0.40,0.24,0.12), roughness=0.7), _knob | mat("wood_dark", color=(0.26,0.14,0.07), roughness=0.5), _tip | mat("rubber", color=(0.05,0.05,0.05))]) | smooth(angle=40)',
]
open(os.path.join(D, "Mykhailo_Cane.sculta"), "w", encoding="utf-8").write("\n".join(cane) + "\n")
print("HEAD_Z", round(HEAD_Z, 4), "written")
