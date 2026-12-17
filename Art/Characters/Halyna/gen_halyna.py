"""
Галина Петрівна, продавчиня з магазину (клієнт): генератор скриптів Sculta.
Пише Halyna_parts.sculta (окремі частини), Halyna.sculta (меш SK_Halyna) і Halyna_Abacus.sculta
(дерев'яна рахівниця окремим мешем) поруч із собою.

Система координат як у Сані, Ніни, Валери: метри, Z угору, обличчям до -Y, ліва сторона (_l) = +X,
pivot (0,0,0) між стопами. Зріст 1.66 м (верх білого чепчика-кокошника). A-поза 38°, кисті mitten.
Силует: статурна жвава продавчиня у бірюзовому робочому халаті-спецівці до колін з білим відкладним коміром,
білим поясом і 3/4 відвернутими манжетами (нижче видно голі передпліччя); каштановий начіс і високий пучок
позаду (на голові) та накрохмалений білий чепчик-пілотка зверху (кістка cap для перцівки/чхання);
перлинні сережки-кліпси; темно-вишневі туфлі на невисокому підборі; в правій руці — дерев'яна рахівниця.
Кнопки планки, кишені, бейджик з ручкою, біла облямівка подолу, блакитно-бірюзові тіні на повіках,
рум'янець, помада — у текстурі (bake_rig_export_fbx.py).

Запуск: python gen_halyna.py  (numpy, scipy)
"""
import math
import os
import numpy as np
from scipy.interpolate import PchipInterpolator as P

H = 1.66                       # зріст до верху білого чепчика, м
TOP = 1.660
K = H / TOP
HIP = (0.100, 0.810)           # кульшовий суглоб
LEG_TILT = 3.0
SHOULDER = (0.212, 1.275)      # плечовий суглоб
ARM_A = 38.0
ARM_LEN = 0.52                 # плече -> зап'ястя
HEAD_C = 1.462                 # центр голови в кресленні
HEAD_S = 1.10
HEAD_Z = HEAD_C                # K == 1.0, центр голови після fin()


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
w("# Галина Петрівна: A-поза, 1.66 м, Z-up, обличчям до -Y, pivot (0,0,0) між стопами.")
w("# Бірюзовий халат продавчині, білий комір/пояс/манжети, каштановий пучок + білий чепчик, рахівниця окремо.")
w("def ell(rx, ry, n=18, cy=0) = [(rx*cos(2*pi*i/n), cy + ry*sin(2*pi*i/n)) for i in range(n)]")
w("def fin(p) = p | scale(%.5f, %.5f, %.5f)" % (K, K, K))
w("def hd(p) = fin(p | move(0, 0, %.4f) | scale(%.4f, %.4f, %.4f) | move(0, 0, %.4f))" % (-HEAD_C, HEAD_S, HEAD_S, HEAD_S, HEAD_Z))
w("_skin = (0.91, 0.72, 0.60)")
w("_smock = (0.14, 0.50, 0.47)")
w("_white = (0.94, 0.93, 0.89)")
w("_tights = (0.82, 0.65, 0.52)")
w("_shoe = (0.34, 0.09, 0.14)")
w("_hair = (0.42, 0.19, 0.10)")
w("_gold = (0.85, 0.70, 0.28)")

# ------------------------------------------------------------------ ноги в тілесних колготках + туфлі на підборах (окремі від спідниці, щоб не рвати поділ у Гопаку/сидінні)
leg = [
    (-0.74, 0.041, 0.045),
    (-0.64, 0.046, 0.050),
    (-0.50, 0.056, 0.060),
    (-0.36, 0.058, 0.062),
    (-0.20, 0.064, 0.068),
    (-0.08, 0.068, 0.072),
    (0.02, 0.070, 0.074),
]
w("def leg(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(leg, 10, 14), HIP[0], HIP[1]))
w('legR = fin(leg(1, -%.1f)) | mat("tights", color=_tights)' % LEG_TILT)
w('legL = fin(leg(-1, %.1f)) | mat("tights", color=_tights)' % LEG_TILT)
SHOE_X = HIP[0] + 0.74 * math.sin(math.radians(LEG_TILT))
w("def shoe(s) = (box(0.102, 0.214, 0.068, z0=0) | bevel(all, 0.028, segs=2) | move(0, -0.050, 0)\n"
  "  | add(sphere(0.050, segs=10, rings=8) | scale(0.98, 1.28, 0.58) | move(0, -0.125, 0.028))) | move(s*%.4f, 0, 0)" % SHOE_X)
w('shoeR = fin(shoe(1)) | mat("shoe", color=_shoe)')
w('shoeL = fin(shoe(-1)) | mat("shoe", color=_shoe)')

# ------------------------------------------------------------------ бірюзовий халат продавчині (до колін + вільна спідниця без випирання стегон)
skirt = [
    (0.49, 0.258, 0.232, -0.014),
    (0.58, 0.248, 0.224, -0.016),
    (0.67, 0.240, 0.216, -0.018),
    (0.76, 0.232, 0.208, -0.020),
    (0.84, 0.226, 0.200, -0.022),
]
w('skirt = fin(%s) | mat("smock", color=_smock)' % loft(skirt, 8, 26))
torso = [
    (0.83, 0.226, 0.200, -0.022),
    (0.88, 0.206, 0.184, -0.022),
    (0.93, 0.184, 0.166, -0.022),
    (1.02, 0.198, 0.182, -0.028),
    (1.12, 0.214, 0.198, -0.032),
    (1.20, 0.228, 0.172, -0.008),
    (1.255, 0.220, 0.148, 0.004),
    (1.290, 0.170, 0.120, 0.008),
    (1.318, 0.108, 0.088, 0.008),
    (1.335, 0.072, 0.068, 0.006),
]
w('torso = fin(%s) | mat("smock", color=_smock)' % loft(torso, 14, 26))
# білий пояс на талії та відкладний комірець
belt = [
    (0.905, 0.191, 0.174, -0.022),
    (0.930, 0.188, 0.171, -0.022),
    (0.955, 0.191, 0.174, -0.022),
]
w('belt = fin(%s) | mat("belt", color=_white)' % loft(belt, 3, 26))
collar = [
    (1.280, 0.172, 0.142, 0.004),
    (1.304, 0.148, 0.122, 0.006),
    (1.330, 0.106, 0.092, 0.008),
]
w('collar = fin(%s) | mat("collar", color=_white)' % loft(collar, 5, 22))
w('neck = fin(cyl(0.049, 0.105, segs=12, z0=1.285)) | mat("skin", color=_skin)')

# ------------------------------------------------------------------ руки: 3/4 рукави з білими манжетами + голі передпліччя + кисті
sleeve = [
    (-0.265, 0.066, 0.066),
    (-0.230, 0.072, 0.072),
    (-0.120, 0.075, 0.075),
    (0.000, 0.072, 0.072),
    (0.030, 0.066, 0.066),
    (0.055, 0.050, 0.050),
    (0.072, 0.020, 0.020),
]
w("def sleeve(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(sleeve, 8, 14), SHOULDER[0], SHOULDER[1]))
w('sleeveR = fin(sleeve(1, -%.0f)) | mat("smock", color=_smock)' % ARM_A)
w('sleeveL = fin(sleeve(-1, %.0f)) | mat("smock", color=_smock)' % ARM_A)
cuff = [
    (-0.285, 0.069, 0.069),
    (-0.262, 0.072, 0.072),
    (-0.240, 0.069, 0.069),
]
w("def cuff(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(cuff, 3, 14), SHOULDER[0], SHOULDER[1]))
w('cuffR = fin(cuff(1, -%.0f)) | mat("cuff", color=_white)' % ARM_A)
w('cuffL = fin(cuff(-1, %.0f)) | mat("cuff", color=_white)' % ARM_A)
forearm = [
    (-ARM_LEN, 0.036, 0.036),
    (-ARM_LEN + 0.020, 0.044, 0.044),
    (-0.360, 0.049, 0.049),
    (-0.260, 0.055, 0.055),
]
w("def forearm(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(forearm, 6, 12), SHOULDER[0], SHOULDER[1]))
w('armR = fin(forearm(1, -%.0f)) | mat("skin", color=_skin)' % ARM_A)
w('armL = fin(forearm(-1, %.0f)) | mat("skin", color=_skin)' % ARM_A)
w("def hand(s, a) = (sphere(0.044, segs=12, rings=8) | scale(1.0, 0.60, 1.36) | move(0, 0, -0.068)\n"
  "  | add(sphere(0.020, segs=8, rings=6) | scale(1, 1, 1.55) | rot(0, -s*25, 0) | move(-s*0.045, -0.021, -0.055)))\n"
  "  | move(0, 0, -%.3f) | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (ARM_LEN - 0.005, SHOULDER[0], SHOULDER[1]))
w('handR = fin(hand(1, -%.0f)) | mat("skin", color=_skin)' % ARM_A)
w('handL = fin(hand(-1, %.0f)) | mat("skin", color=_skin)' % ARM_A)

# ------------------------------------------------------------------ голова та риси обличчя
hc = HEAD_C
HR = 0.104
w('head = hd(sphere(%.3f, segs=24, rings=18) | scale(1.0, 1.0, 1.04) | move(0, 0, %.3f)\n'
  '  | add(sphere(0.091, segs=20, rings=14) | scale(1.04, 0.98, 0.92) | move(0, -0.010, %.3f))) | mat("face", color=_skin)' % (HR, hc, hc - 0.062))
for nm, sx in (("R", 1), ("L", -1)):
    w('cheek%s = hd(sphere(0.030, segs=12, rings=8) | scale(1.0, 0.72, 0.84) | move(%.3f, -0.058, %.3f)) | mat("face", color=_skin)' % (nm, sx * 0.048, hc - 0.036))
w('nose = hd(sphere(0.022, segs=12, rings=8) | scale(0.95, 1.08, 0.96) | move(0, -0.109, %.3f)) | mat("face", color=_skin)' % (hc - 0.022))


def face_y(x, z):
    ys = []
    for (cx, cy, cz), (rx, ry, rz) in (((0, 0, hc), (HR, HR, HR * 1.04)),
                                       ((0, -0.010, hc - 0.062), (0.091 * 1.04, 0.091 * 0.98, 0.091 * 0.92))):
        q = 1 - ((x - cx) / rx) ** 2 - ((z - cz) / rz) ** 2
        if q > 0:
            ys.append(cy - ry * math.sqrt(q))
    return min(ys) if ys else -0.06


EYE_X, EYE_Z, EYE_R = 0.036, hc + 0.012, 0.0145
for nm, sx in (("R", 1), ("L", -1)):
    ey = face_y(sx * EYE_X, EYE_Z) + 0.006
    w('eye%s = hd(sphere(%.4f, segs=12, rings=8) | scale(1.0, 0.62, 0.82) | move(%.4f, %.4f, %.4f)) | mat("face_eye", color=(0.95,0.94,0.90), roughness=0.3)'
      % (nm, EYE_R, sx * EYE_X, ey, EYE_Z))
    pts = [
        (sx * 0.060, face_y(0.060, hc + 0.036) - 0.003, hc + 0.036),
        (sx * 0.038, face_y(0.038, hc + 0.047) - 0.004, hc + 0.047),
        (sx * 0.015, face_y(0.015, hc + 0.040) - 0.004, hc + 0.040),
    ]
    w('brow%s = hd(tube([%s], r=0.0052)) | mat("face_brow", color=(0.30,0.13,0.08))' % (nm, ", ".join(P3(p) for p in pts)))

# впевнена усміхнена дуга губ із кораловою помадою
pts = []
for x in (-0.025, -0.012, 0.0, 0.012, 0.025):
    z = hc - 0.069 + 0.006 * (abs(x) / 0.025) ** 2
    pts.append((x, face_y(x, z) - 0.001, z))
w('mouth = hd(tube([%s], r=0.0058)) | mat("face_mouth", color=(0.78,0.18,0.22))' % ", ".join(P3(p) for p in pts))

# ------------------------------------------------------------------ каштановий начіс + пучок позаду (лишається на head!)
# Начіс охоплює маківку й скроні з відкритим обличчям, а ззаду зібраний у високий пишний пучок.
w('_hair_base = sphere(0.114, segs=18, rings=12) | scale(1.06, 1.06, 1.04) | move(0, 0.012, %.4f)' % (hc + 0.020))
w('_hair_bun = sphere(0.064, segs=14, rings=10) | scale(1.02, 0.95, 1.06) | move(0, 0.105, %.4f)' % (hc + 0.045))
w('_hair_sideL = sphere(0.052, segs=10, rings=8) | scale(0.70, 0.95, 1.15) | move(0.082, 0.005, %.4f)' % (hc + 0.010))
w('_hair_sideR = sphere(0.052, segs=10, rings=8) | scale(0.70, 0.95, 1.15) | move(-0.082, 0.005, %.4f)' % (hc + 0.010))
w('_hair_hole = sphere(0.102, segs=16, rings=10) | scale(0.95, 1.02, 1.12) | move(0, -0.114, %.4f)' % (hc - 0.014))
w('hair = hd(union([_hair_base, _hair_bun, _hair_sideL, _hair_sideR]) | cut(_hair_hole)) | mat("hair_piece", color=_hair)')

# ------------------------------------------------------------------ накрохмалений білий чепчик-кокошник продавчині (на кістці cap!)
# Арковий білий кокошник спереду маківки: стирчить догори над начісом до Z = 1.66 м.
w('cap_crown = hd(box(0.200, 0.042, 0.088, z0=-0.010) | bevel(all, 0.016, segs=2) | scale(1.0, 0.85, 1.05)\n'
  '  | add(cyl(0.092, 0.040, segs=16, z0=-0.018) | rot(90, 0, 0) | scale(1.08, 0.90, 0.60) | move(0, 0.008, 0.052))\n'
  '  | rot(-24, 0, 0) | move(0, -0.022, %.4f)) | mat("cap_kokoshnik", color=_white)' % (hc + 0.075))

# ------------------------------------------------------------------ сережки-кліпси (окремі прикраси на вухах, вага на head)
for nm, sx in (("R", 1), ("L", -1)):
    w('ear%s = hd(sphere(0.013, segs=10, rings=6) | scale(0.75, 0.95, 1.15) | move(%.4f, -0.004, %.4f)) | mat("jewelry", color=_gold, metallic=0.65, roughness=0.3)'
      % (nm, sx * 0.112, hc - 0.024))

D = os.path.dirname(os.path.abspath(__file__))
names = ("skirt torso belt collar neck sleeveR sleeveL cuffR cuffL armR armL handR handL head "
         "cheekR cheekL nose browR browL mouth").split()
# Окремі шматки: ноги з туфлями (не рвуть поділ халата), волосся (hair_piece -> head), білий чепчик (cap), очі, сережки
acc = "hair cap_crown eyeR eyeL earR earL".split()
src = "\n".join(L) + "\n"
open(os.path.join(D, "Halyna_parts.sculta"), "w", encoding="utf-8").write(src)
merged = src + "SK_Halyna = union([" + ", ".join(names) + "]) | smooth(angle=50) | unwrap(angle=45, margin=0.01)\n" \
    + "legShoeR = union([legR, shoeR]) | smooth(angle=45)\n" \
    + "legShoeL = union([legL, shoeL]) | smooth(angle=45)\n" \
    + "\n".join('del("%s")' % n for n in names + ["legR", "legL", "shoeR", "shoeL"]) + "\n" \
    + "\n".join("%s = %s | smooth(angle=50)" % (n, n) for n in acc) + "\n"
open(os.path.join(D, "Halyna.sculta"), "w", encoding="utf-8").write(merged)

# ------------------------------------------------------------------ дерев'яна рахівниця (abacus): півот у хваті (0,0,0), +Z — униз уздовж руки
ab = [
    "# Дерев'яна рахівниця Галини Петрівни: півот у хваті (середина кулака, верхня поперечина), вісь +Z — уздовж руки.",
    'def wood(p) = p | mat("abacus_wood", color=(0.48, 0.25, 0.10), roughness=0.55)',
    'def beadL(p) = p | mat("bead_light", color=(0.86, 0.72, 0.48), roughness=0.45)',
    'def beadD(p) = p | mat("bead_dark", color=(0.24, 0.11, 0.06), roughness=0.45)',
    'def rodM(p) = p | mat("rod", color=(0.55, 0.56, 0.58), metallic=0.8, roughness=0.35)',
    # Зовнішня рамка: верхня планка у хваті z=0, нижня на z=0.255, ширина 0.20 м (x = -0.10..0.10)
    "_top = box(0.205, 0.028, 0.024, z0=-0.012) | bevel(all, 0.005, segs=1)",
    "_bot = box(0.205, 0.028, 0.024, z0=0.244) | bevel(all, 0.005, segs=1)",
    "_sideL = box(0.022, 0.028, 0.268, z0=-0.006) | bevel(all, 0.004, segs=1) | move(0.092, 0, 0)",
    "_sideR = box(0.022, 0.028, 0.268, z0=-0.006) | bevel(all, 0.004, segs=1) | move(-0.092, 0, 0)",
    "_frame = union([_top, _bot, _sideL, _sideR])",
]
rod_exprs = []
light_beads = []
dark_beads = []
# 6 спиць з кісточками (по 6 намистин на кожній спиці, середні темніші й асиметрично зсунуті)
row_shifts = (-0.012, 0.010, -0.008, 0.014, -0.010, 0.006)
for r_idx, z_rod in enumerate((0.040, 0.080, 0.120, 0.160, 0.200, 0.228)):
    rod_exprs.append("cyl(0.0028, 0.184, segs=6, z0=-0.092) | rot(0, 90, 0) | move(0, 0, %.4f)" % z_rod)
    xs = [-0.068 + i * 0.018 + (0.022 if i >= 4 else 0.0) + row_shifts[r_idx] for i in range(6)]
    for i, bx in enumerate(xs):
        bexpr = "sphere(0.0115, segs=8, rings=4) | scale(0.78, 1.05, 1.05) | move(%.4f, 0, %.4f)" % (bx, z_rod)
        if i in (2, 3):
            dark_beads.append(bexpr)
        else:
            light_beads.append(bexpr)
ab.append("_rods = union([%s])" % ", ".join(rod_exprs))
ab.append("_beadsL = union([%s])" % ", ".join(light_beads))
ab.append("_beadsD = union([%s])" % ", ".join(dark_beads))
ab.append('SM_Halyna_Abacus = union([wood(_frame), rodM(_rods), beadL(_beadsL), beadD(_beadsD)]) | smooth(angle=45)')
open(os.path.join(D, "Halyna_Abacus.sculta"), "w", encoding="utf-8").write("\n".join(ab) + "\n")
print("HEAD_Z", round(HEAD_Z, 4), "SHOE_X", round(SHOE_X, 4), "EYE_Y", round(face_y(EYE_X, EYE_Z), 4), "written")
