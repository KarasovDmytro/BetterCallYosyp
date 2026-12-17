"""
Тітка Ніна, сусідка-пенсіонерка (клієнт): генератор скриптів Sculta. Пише Nina_parts.sculta (окремі частини),
Nina.sculta (меш SK_Nina) і Nina_Avoska.sculta (авоська з банкою окремим мешем) поруч із собою.

Система координат як у Сані, Параски, Михайла, Коляна й Степана: метри, Z угору, обличчям до -Y, ліва сторона (_l) = +X,
pivot (0,0,0) між стопами. Зріст 1.60 м (верх зачіски). A-поза 38°, кисті mitten.
Силует: пухкенька міська пенсіонерка; халат у квіточку до колін поверх гірчичної кофти (рукави кофти виглядають
з-під коротких рукавів халата), кучерява фіолетова хімзавивка, окуляри на ланцюжку, товсті колготи, капці.
Квіточки халата, ґудзики, кишені, хутро на капцях, рум'янець, помада, тіні на повіках — у текстурі (bake_rig_export_fbx.py).
Очі — окремі шматки меша з білками (не злиті з головою): на них окремі кістки eye_l/eye_r, хрінівка вирячує їх.
Зачіска — матеріал capperm: у перцівці вона, як кашкет, сидить на кістці cap і підскакує кришкою самовара.
Запуск: python gen_nina.py  (numpy, scipy)
"""
import numpy as np, math, os
from scipy.interpolate import PchipInterpolator as P

H = 1.60                       # зріст, м
TOP = 1.600                    # верх зачіски в кресленні
K = H / TOP
HIP = (0.098, 0.77)            # кульшовий суглоб
LEG_TILT = 3.0
SHOULDER = (0.218, 1.235)      # плечовий суглоб
ARM_A = 38.0
ARM_LEN = 0.50                 # плече -> зап'ястя
HEAD_C = 1.440                 # центр голови в кресленні (деталі обличчя задано відносно нього)
HEAD_S = 1.12
HAIR_TOP = 0.150               # верх зачіски над HEAD_C у кресленні
HEAD_Z = TOP - HAIR_TOP * HEAD_S  # центр голови після збільшення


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
w("# Тітка Ніна: A-поза, 1.60 м, Z-up, обличчям до -Y, pivot (0,0,0) між стопами.")
w("# Стилізований low-poly (як Параска): халат поверх кофти, хімзавивка, окуляри на ланцюжку, авоська окремо.")
w("def ell(rx, ry, n=18, cy=0) = [(rx*cos(2*pi*i/n), cy + ry*sin(2*pi*i/n)) for i in range(n)]")
w("def fin(p) = p | scale(%.5f, %.5f, %.5f)" % (K, K, K))
w("def hd(p) = fin(p | move(0, 0, %.4f) | scale(%.4f, %.4f, %.4f) | move(0, 0, %.4f))" % (-HEAD_C, HEAD_S, HEAD_S, HEAD_S, HEAD_Z))
w("_skin = (0.88, 0.66, 0.56)")
w("_robe = (0.30, 0.42, 0.68)")
w("_card = (0.72, 0.54, 0.20)")
w("_tights = (0.50, 0.38, 0.32)")
w("_slip = (0.50, 0.14, 0.18)")
w("_hair = (0.46, 0.18, 0.38)")

# ------------------------------------------------------------------ ноги в колготах (видно нижче халата), капці
leg = [(-0.70, .044, .048), (-0.62, .050, .054), (-0.50, .062, .066), (-0.38, .068, .072), (-0.24, .078, .082), (0.02, .090, .094)]
w("def leg(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(leg, 8, 14), HIP[0], HIP[1]))
w('legR = fin(leg(1, -%.1f)) | mat("tights", color=_tights)' % LEG_TILT)
w('legL = fin(leg(-1, %.1f)) | mat("tights", color=_tights)' % LEG_TILT)
SHOE_X = HIP[0] + 0.70 * math.sin(math.radians(LEG_TILT))
w("def slipper(s) = (box(0.108, 0.215, 0.070, z0=0) | bevel(all, 0.032, segs=3) | move(0, -0.050, 0)\n"
  "  | add(sphere(0.054, segs=12, rings=8) | scale(1.0, 1.25, 0.62) | move(0, -0.120, 0.030))) | move(s*%.3f, 0, 0)" % SHOE_X)
w('slipR = fin(slipper(1)) | mat("slippers", color=_slip)')
w('slipL = fin(slipper(-1)) | mat("slippers", color=_slip)')

# ------------------------------------------------------------------ халат: поділ до колін (трохи розширюється), пухкий тулуб
skirt = [(0.44, .232, .212, -.012), (0.52, .231, .211, -.014), (0.62, .231, .212, -.018), (0.72, .234, .214, -.022),
         (0.80, .238, .218, -.028)]
w('skirt = fin(%s) | mat("robe", color=_robe)' % loft(skirt, 7, 26))
robe = [(0.79, .238, .218, -.028), (0.86, .242, .226, -.036), (0.94, .243, .230, -.044), (1.01, .238, .222, -.038),
        (1.08, .232, .212, -.024), (1.14, .236, .202, -.010), (1.19, .240, .182, .002), (1.235, .228, .154, .008),
        (1.265, .180, .124, .010), (1.288, .112, .090, .010), (1.302, .070, .068, .008)]
w('torso = fin(%s) | mat("robe", color=_robe)' % loft(robe, 14, 26))
# відкладний комірець халата
collar = [(1.255, .140, .112, .006), (1.275, .122, .100, .008), (1.296, .096, .086, .008)]
w('collar = fin(%s) | mat("collar", color=(0.92,0.90,0.84))' % loft(collar, 4, 22))
w('neck = fin(cyl(0.050, 0.10, segs=14, z0=1.24)) | mat("skin", color=_skin)')

# ------------------------------------------------------------------ руки: короткий пишний рукав халата, під ним рукав кофти до зап'ястя
sleeve = [(-0.200, .074, .074), (-0.180, .082, .082), (-0.10, .084, .084), (0.00, .078, .078), (0.025, .072, .072),
          (0.045, .058, .058), (0.060, .038, .038), (0.068, .012, .012)]
w("def sleeve(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(sleeve, 9, 16), SHOULDER[0], SHOULDER[1]))
w('sleeveR = fin(sleeve(1, -%.0f)) | mat("robe", color=_robe)' % ARM_A)
w('sleeveL = fin(sleeve(-1, %.0f)) | mat("robe", color=_robe)' % ARM_A)
arm = [(-ARM_LEN, .040, .040), (-ARM_LEN + .014, .050, .050), (-ARM_LEN + .040, .052, .052), (-0.30, .058, .058),
       (-0.19, .064, .064)]
w("def arm(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(arm, 8, 14), SHOULDER[0], SHOULDER[1]))
w('armR = fin(arm(1, -%.0f)) | mat("cardigan", color=_card)' % ARM_A)
w('armL = fin(arm(-1, %.0f)) | mat("cardigan", color=_card)' % ARM_A)
w("def hand(s, a) = (sphere(0.046, segs=14, rings=10) | scale(1.0, 0.60, 1.36) | move(0, 0, -0.070)\n"
  "  | add(sphere(0.021, segs=10, rings=8) | scale(1, 1, 1.6) | rot(0, -s*25, 0) | move(-s*0.048, -0.023, -0.057)))\n"
  "  | move(0, 0, -%.3f) | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (ARM_LEN - 0.005, SHOULDER[0], SHOULDER[1]))
w('handR = fin(hand(1, -%.0f)) | mat("skin", color=_skin)' % ARM_A)
w('handL = fin(hand(-1, %.0f)) | mat("skin", color=_skin)' % ARM_A)

# ------------------------------------------------------------------ голова, обличчя
hc = HEAD_C
HR = 0.108
w('head = hd(sphere(%.3f, segs=24, rings=18) | scale(1.0, 1.0, 1.02) | move(0, 0, %.3f)\n'
  '  | add(sphere(0.096, segs=22, rings=14) | scale(1.06, 0.98, 0.92) | move(0, -0.010, %.3f))) | mat("face", color=_skin)' % (HR, hc, hc - 0.066))
for nm, sx in (("R", 1), ("L", -1)):
    w('cheek%s = hd(sphere(0.034, segs=14, rings=10) | scale(1.0, 0.75, 0.85) | move(%.3f, -0.068, %.3f)) | mat("face", color=_skin)' % (nm, sx * 0.050, hc - 0.040))
w('nose = hd(sphere(0.024, segs=14, rings=10) | scale(1.0, 1.05, 0.95) | move(0, -0.112, %.3f)) | mat("face", color=_skin)' % (hc - 0.024))


def face_y(x, z):
    """Передня поверхня голови (сфера черепа, щелепа й щоки) в точці (x, z) креслення."""
    ys = []
    for (cx, cy, cz), (rx, ry, rz) in (((0, 0, hc), (HR, HR, HR * 1.02)),
                                       ((0, -.010, hc - .066), (.096 * 1.06, .096 * .98, .096 * .92))):
        q = 1 - ((x - cx) / rx) ** 2 - ((z - cz) / rz) ** 2
        if q > 0:
            ys.append(cy - ry * math.sqrt(q))
    return min(ys) if ys else -0.06


EYE_X, EYE_Z, EYE_R = 0.036, hc + 0.012, 0.0145
for nm, sx in (("R", 1), ("L", -1)):
    ey = face_y(sx * EYE_X, EYE_Z) + 0.006
    w('eye%s = hd(sphere(%.4f, segs=14, rings=10) | scale(1.0, 0.62, 0.82) | move(%.4f, %.4f, %.4f)) | mat("face_eye", color=(0.95,0.94,0.90), roughness=0.3)'
      % (nm, EYE_R, sx * EYE_X, ey, EYE_Z))
    # тонкі підведені брови дугою
    pts = [(sx * .062, face_y(.062, hc + .036) - .003, hc + .036), (sx * .040, face_y(.040, hc + .046) - .004, hc + .046),
           (sx * .016, face_y(.016, hc + .040) - .004, hc + .040)]
    w('brow%s = hd(tube([%s], r=0.0055)) | mat("face_brow", color=(0.28,0.16,0.14))' % (nm, ", ".join(P3(p) for p in pts)))
# губи з помадою: невелика дуга з опущеними кутиками
pts = []
for x in (-0.024, -0.012, 0.0, 0.012, 0.024):
    z = hc - 0.074 + 0.005 * (abs(x) / 0.024) ** 2
    pts.append((x, face_y(x, z) - 0.001, z))
w('mouth = hd(tube([%s], r=0.0058)) | mat("face_mouth", color=(0.72,0.16,0.24))' % ", ".join(P3(p) for p in pts))

# ------------------------------------------------------------------ хімзавивка: пишна «шапка» з кучерів, обличчя відкрите
SH_C, SH_R = (0.0, 0.010, hc + 0.024), 0.118
SH_SC = (1.10, 1.06, 0.98)
curls = []
def _curl(az, el, r):
    a, e = math.radians(az), math.radians(el)
    d = (math.sin(a) * math.cos(e), -math.cos(a) * math.cos(e), math.sin(e))   # az = 0 — спереду (-Y)
    c = tuple(SH_C[i] + d[i] * SH_R * SH_SC[i] * 0.96 for i in range(3))
    curls.append("sphere(%.4f, segs=8, rings=6) | move(%.4f, %.4f, %.4f)" % (r, *c))
_curl(0, 72, 0.027)                                    # маківка (невисоко: верх зачіски = TOP)
for az in range(0, 360, 45):
    _curl(az, 52, 0.042)
for az in range(-150, 151, 30):
    if abs(az) >= 60:
        _curl(az, 12, 0.040)
for az in (-28, 0, 28):
    _curl(az, 30, 0.036)                                  # чубчик над лобом
w('_shell = sphere(%.3f, segs=18, rings=12) | scale(%.2f, %.2f, %.2f) | move(%.4f, %.4f, %.4f)' % ((SH_R,) + SH_SC + SH_C))
w('_hole = sphere(0.104, segs=18, rings=12) | scale(0.92, 1.0, 1.08) | move(0, -0.120, %.3f)' % (hc - 0.026))
w('perm = hd(union([_shell, %s]) | cut(_hole)) | mat("capperm", color=_hair)' % ", ".join(curls))

# ------------------------------------------------------------------ окуляри на ланцюжку (окремі шматки: union різав би обличчя)
GZ = EYE_Z - 0.002
for nm, sx in (("R", 1), ("L", -1)):
    gy = face_y(sx * EYE_X, GZ) - 0.016
    w('rim%s = hd(torus(0.0230, 0.0026, segs=18, rings=6) | rot(90, 0, 0) | move(%.4f, %.4f, %.4f)) | mat("glasses", color=(0.62,0.48,0.22), metallic=0.6, roughness=0.35)'
      % (nm, sx * EYE_X, gy, GZ))
    # дужка до вуха під зачіскою
    w('temple%s = hd(tube([(%.4f,%.4f,%.4f), (%.4f,%.4f,%.4f), (%.4f,%.4f,%.4f)], r=0.0024)) | mat("glasses", color=(0.62,0.48,0.22), metallic=0.6, roughness=0.35)'
      % (nm, sx * (EYE_X + 0.023), gy + 0.002, GZ, sx * 0.100, gy + 0.040, GZ + 0.002, sx * 0.108, 0.010, GZ - 0.004))
gyb = face_y(0.0, GZ + 0.004) - 0.016
w('bridge = hd(tube([(%.4f,%.4f,%.4f), (0,%.4f,%.4f), (%.4f,%.4f,%.4f)], r=0.0022)) | mat("glasses", color=(0.62,0.48,0.22), metallic=0.6, roughness=0.35)'
  % (-EYE_X + 0.023, gyb + 0.004, GZ + 0.002, gyb, GZ + 0.006, EYE_X - 0.023, gyb + 0.004, GZ + 0.002))
# ланцюжок: від кінців дужок униз за вуха й петлею по шиї ззаду
for nm, sx in (("R", 1), ("L", -1)):
    pts = [(sx * 0.108, 0.010, GZ - 0.004), (sx * 0.112, 0.030, hc - 0.070), (sx * 0.090, 0.055, hc - 0.150),
           (sx * 0.045, 0.072, hc - 0.200), (0.0, 0.078, hc - 0.212)]
    w('chain%s = hd(tube([%s], r=0.0020)) | mat("glasses", color=(0.62,0.48,0.22), metallic=0.6, roughness=0.35)' % (nm, ", ".join(P3(p) for p in pts)))

D = os.path.dirname(os.path.abspath(__file__))
names = ("legR legL slipR slipL skirt torso collar neck sleeveR sleeveL armR armL handR handL head cheekR cheekL nose "
         "browR browL mouth").split()
# зачіска теж окремим шматком: під нею лишається ціла голова (у перцівці зачіска злітає, а під нею — фарбоване волосся)
acc = "perm eyeR eyeL rimR rimL templeR templeL bridge chainR chainL".split()
src = "\n".join(L) + "\n"
open(os.path.join(D, "Nina_parts.sculta"), "w", encoding="utf-8").write(src)
merged = src + "SK_Nina = union([" + ", ".join(names) + "]) | smooth(angle=50) | unwrap(angle=45, margin=0.01)\n" \
    + "\n".join('del("%s")' % n for n in names) + "\n" \
    + "\n".join("%s = %s | smooth(angle=50)" % (n, n) for n in acc) + "\n"
open(os.path.join(D, "Nina.sculta"), "w", encoding="utf-8").write(merged)

# ------------------------------------------------------------------ авоська з трилітровою банкою огірків: півот у хваті, +Z — униз уздовж руки
av = [
    "# Авоська тітки Ніни: півот у хваті (середина кулака), вісь +Z — від хвату вниз уздовж руки.",
    "# Дві ручки-шнурки, помаранчева сітка навколо трилітрової банки огірків з бляшаною кришкою.",
    'def net(p) = p | mat("net", color=(0.92,0.46,0.10), roughness=0.8)',
    "_handA = tube([(-0.010,0,-0.022), (-0.034,0,0.040), (-0.062,0,0.118)], r=0.0045)",
    "_handB = tube([(0.010,0,-0.022), (0.034,0,0.040), (0.062,0,0.118)], r=0.0045)",
    "_jar = cyl(0.075, 0.215, segs=18, z0=0.135) | bevel(all, 0.012)",
    "_lid = cyl(0.068, 0.020, segs=18, z0=0.118) | bevel(all, 0.004)",
    "_cukes = union([sphere(0.024, segs=8, rings=6) | scale(1, 1, 2.6) | move(%.4f, %.4f, %.4f) for k in range(1)])",
]
cukes = []
for i in range(7):
    a = 2 * math.pi * i / 7
    cukes.append("sphere(0.0215, segs=8, rings=6) | scale(1, 1, 2.6) | rot(0, %.1f, 0) | move(%.4f, %.4f, %.4f)"
                 % (8 * math.sin(3 * a), 0.058 * math.cos(a), 0.058 * math.sin(a), 0.245 + 0.03 * math.sin(2 * a)))
av[-1] = "_cukes = union([%s])" % ", ".join(cukes)
verts = []
for i in range(6):
    a = 2 * math.pi * (i + 0.5) / 6
    c, s = math.cos(a), math.sin(a)
    verts.append("tube([(%.4f,%.4f,0.120), (%.4f,%.4f,0.170), (%.4f,%.4f,0.300), (%.4f,%.4f,0.348), (0,0,0.356)], r=0.0030)"
                 % (0.066 * c, 0.066 * s, 0.080 * c, 0.080 * s, 0.080 * c, 0.080 * s, 0.040 * c, 0.040 * s))
av.append("_mesh = union([%s, %s])" % (", ".join(verts), ", ".join(
    "torus(0.0795, 0.0030, segs=18, rings=4) | move(0, 0, %.3f)" % z for z in (0.180, 0.235, 0.290))))
av.append('SM_Nina_Avoska = union([net(_handA), net(_handB), net(_mesh), '
          '_jar | mat("jar", color=(0.62,0.74,0.58), roughness=0.15), '
          '_lid | mat("lid", color=(0.70,0.70,0.66), metallic=0.7, roughness=0.35), '
          '_cukes | mat("cucumber", color=(0.24,0.42,0.16), roughness=0.5)]) | smooth(angle=40)')
open(os.path.join(D, "Nina_Avoska.sculta"), "w", encoding="utf-8").write("\n".join(av) + "\n")
print("HEAD_Z", round(HEAD_Z, 4), "SHOE_X", round(SHOE_X, 4), "EYE_Y", round(face_y(EYE_X, EYE_Z), 4), "written")
