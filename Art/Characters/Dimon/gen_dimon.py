"""
Дімон, студент (клієнт, анімований): генератор скриптів Sculta. Пише Dimon_parts.sculta (окремі частини),
Dimon.sculta (меш SK_Dimon) і Dimon_Can.sculta (банка енергетика окремим мешем) поруч із собою.

Система координат як у Степана: метри, Z угору, обличчям до -Y, ліва сторона (_l) = +X, pivot (0,0,0) між стопами.
Креслення — у пропорціях Степана (верх кепки 1.75), fin() збільшує все до 1.78 м (K = 1.78 / 1.75): суглоби ті самі,
тож пози Степана підходять після множення на K. A-поза 38°, кисті mitten.
Силует: худий, вузький у талії, трохи розхлябаний; синій спортивний костюм (олімпійка до стегон, розстебнута до грудей,
під нею біла футболка; штани), три білі лампаси на рукавах і штанинах, капюшон на спині, білі кросівки, чорна кепка
задом наперед, з-під якої стирчить русявий чубчик, вуха трохи відстовбурчені, рідка щетина. Рюкзак на лівому плечі
(одна лямка). Лампаси, блискавка, футболка, логотип кепки, шнурки — у текстурі (bake_rig_export_fbx.py).
Очі — окремі шматки меша з білками (кістки eye_l/eye_r, хрінівка вирячує їх), як у Степана.
Запуск: python gen_dimon.py  (numpy, scipy)
"""
import numpy as np, math, os
from scipy.interpolate import PchipInterpolator as P

H = 1.78                       # зріст, м
TOP = 1.750                    # верх кепки в кресленні
K = H / TOP
HIP = (0.105, 0.82)            # кульшовий суглоб (як у Степана)
LEG_TILT = 2.5
SHOULDER = (0.235, 1.40)       # плечовий суглоб (як у Степана)
ARM_A = 38.0
ARM_LEN = 0.59                 # плече -> зап'ястя
HEAD_C = 1.600                 # центр голови в кресленні (деталі обличчя задано відносно нього)
HEAD_S = 1.08
CAP_TOP = 0.128                # верх кепки над HEAD_C у кресленні
HEAD_Z = TOP - CAP_TOP * HEAD_S  # центр голови після збільшення (у кресленні)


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
w("# Дімон, студент: A-поза, 1.78 м, Z-up, обличчям до -Y, pivot (0,0,0) між стопами.")
w("# Стилізований low-poly (як Степан): спортивний костюм, кепка задом наперед, рюкзак на плечі, енергетик окремо.")
w("def ell(rx, ry, n=18, cy=0) = [(rx*cos(2*pi*i/n), cy + ry*sin(2*pi*i/n)) for i in range(n)]")
w("def fin(p) = p | scale(%.5f, %.5f, %.5f)" % (K, K, K))
w("def hd(p) = fin(p | move(0, 0, %.4f) | scale(%.4f, %.4f, %.4f) | move(0, 0, %.4f))" % (-HEAD_C, HEAD_S, HEAD_S, HEAD_S, HEAD_Z))
w("_skin = (0.90, 0.70, 0.58)")
w("_suit = (0.10, 0.16, 0.40)")
w("_shoe = (0.92, 0.92, 0.90)")
w("_hair = (0.55, 0.42, 0.26)")
w("_cap = (0.07, 0.07, 0.08)")
w("_bag = (0.78, 0.30, 0.10)")

# ------------------------------------------------------------------ ноги (спортивні штани), таз, кросівки
leg = [(-0.70, .048, .052), (-0.62, .050, .054), (-0.56, .056, .060), (-0.42, .064, .068), (-0.34, .066, .070),
       (-0.18, .078, .082), (0.0, .096, .098), (0.05, .094, .096)]
w("def leg(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(leg, 13, 14), HIP[0], HIP[1]))
w('legR = fin(leg(1, -%.1f)) | mat("pants", color=_suit)' % LEG_TILT)
w('legL = fin(leg(-1, %.1f)) | mat("pants", color=_suit)' % LEG_TILT)
pelvis = [(0.76, .186, .140, -.002), (0.84, .192, .146, -.004), (0.92, .186, .146, -.006), (0.97, .180, .146, -.008)]
w('pelvis = fin(%s) | mat("pants", color=_suit)' % loft(pelvis, 6, 24))
SHOE_X = HIP[0] + 0.76 * math.sin(math.radians(LEG_TILT))
# кросівки: масивніші за черевики Степана, товста підошва (у текстурі), заокруглений носок
shoe = [(0.0, .060, .068, -.010), (0.06, .058, .064, -.004), (0.11, .058, .060, 0), (0.14, .054, .056, 0)]
w("def shoe(s) = (%s | add(box(0.120, 0.275, 0.085, z0=0) | bevel(all, 0.036, segs=3) | move(0, -0.075, 0))"
  "\n  | add(sphere(0.056, segs=12, rings=8) | scale(1.05, 1.5, 0.70) | move(0, -0.165, 0.036))) | move(s*%.3f, 0, 0)"
  % (loft(shoe, 5, 14), SHOE_X))
w('shoeR = fin(shoe(1)) | mat("shoes", color=_shoe, roughness=0.5)')
w('shoeL = fin(shoe(-1)) | mat("shoes", color=_shoe, roughness=0.5)')

# ------------------------------------------------------------------ тулуб в олімпійці (до стегон): худий, вузька талія, трохи сутулий
jacket = [(0.80, .196, .152, -.004), (0.86, .186, .148, -.008), (0.94, .178, .146, -.012), (1.02, .180, .144, -.012),
          (1.10, .190, .142, -.006), (1.18, .204, .142, 0.000), (1.26, .216, .142, .006), (1.32, .226, .140, .010),
          (1.38, .230, .134, .014), (1.425, .204, .122, .016), (1.455, .146, .104, .016), (1.478, .084, .078, .014)]
w('torso = fin(%s) | mat("jacket", color=_suit, roughness=0.55)' % loft(jacket, 16, 24))
# комір-стійка олімпійки
collar = [(1.420, .086, .082, .012), (1.450, .080, .076, .012), (1.488, .076, .072, .010)]
w('collar = fin(%s) | mat("jacket", color=_suit, roughness=0.55)' % loft(collar, 4, 20))
# капюшон, що лежить на спині
w('hood = fin(sphere(0.105, segs=16, rings=10) | scale(1.15, 0.55, 0.75) | move(0, 0.112, 1.405)) | mat("jacket", color=_suit, roughness=0.55)')
w('neck = fin(cyl(0.050, 0.13, segs=14, z0=1.40)) | mat("skin", color=_skin)')

# ------------------------------------------------------------------ руки: рукав олімпійки з резинкою на зап'ясті, кисті
sleeve = [(-ARM_LEN + .004, .042, .042), (-ARM_LEN + .016, .050, .050), (-ARM_LEN + .036, .046, .046), (-0.40, .052, .052),
          (-0.30, .056, .056), (-0.15, .060, .060), (0.00, .064, .064), (0.025, .060, .060), (0.045, .050, .050),
          (0.060, .034, .034), (0.068, .012, .012)]
w("def sleeve(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(sleeve, 16, 14), SHOULDER[0], SHOULDER[1]))
w('sleeveR = fin(sleeve(1, -%.0f)) | mat("jacket", color=_suit, roughness=0.55)' % ARM_A)
w('sleeveL = fin(sleeve(-1, %.0f)) | mat("jacket", color=_suit, roughness=0.55)' % ARM_A)
w("def hand(s, a) = (sphere(0.050, segs=14, rings=10) | scale(1.0, 0.60, 1.36) | move(0, 0, -0.076)\n"
  "  | add(sphere(0.023, segs=10, rings=8) | scale(1, 1, 1.6) | rot(0, -s*25, 0) | move(-s*0.052, -0.025, -0.062)))\n"
  "  | move(0, 0, -%.3f) | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (ARM_LEN - 0.006, SHOULDER[0], SHOULDER[1]))
w('handR = fin(hand(1, -%.0f)) | mat("skin", color=_skin)' % ARM_A)
w('handL = fin(hand(-1, %.0f)) | mat("skin", color=_skin)' % ARM_A)

# ------------------------------------------------------------------ рюкзак на лівому плечі: корпус на спині зліва, одна лямка
w('backpack = fin(box(0.250, 0.120, 0.330, z0=0) | bevel(all, 0.040, segs=2) | rot(0, 0, 0) | move(0.050, 0.205, 1.000)'
  '\n  | add(box(0.200, 0.050, 0.130, z0=0) | bevel(all, 0.022, segs=2) | move(0.050, 0.275, 1.030))) | mat("backpack", color=_bag, roughness=0.6)')
strap = [(0.020, 0.150, 1.300), (0.120, 0.135, 1.400), (0.165, 0.040, 1.445), (0.175, -0.080, 1.400),
         (0.165, -0.135, 1.300), (0.140, -0.150, 1.180), (0.110, -0.150, 1.080)]
w('strap = fin(tube([%s], r=0.012)) | mat("backpack_strap", color=(0.12,0.12,0.13), roughness=0.6)' % ", ".join(P3(p) for p in strap))

# ------------------------------------------------------------------ голова, обличчя: молоде вузьке обличчя
hc = HEAD_C
HR = 0.102                     # радіус черепа
w('head = hd(sphere(%.3f, segs=24, rings=18) | scale(0.96, 1.0, 1.05) | move(0, 0, %.3f)\n'
  '  | add(sphere(0.088, segs=22, rings=14) | scale(1.0, 1.0, 1.02) | move(0, -0.010, %.3f))) | mat("face", color=_skin)' % (HR, hc, hc - 0.066))
for nm, sx in (("R", 1), ("L", -1)):
    # відстовбурчені вуха
    w('ear%s = hd(sphere(0.029, segs=10, rings=8) | scale(0.45, 0.85, 1.25) | rot(0, 0, %.1f) | move(%.3f, 0.006, %.3f)) | mat("face", color=_skin)'
      % (nm, -sx * 28.0, sx * 0.101, hc - 0.012))
# кирпатий ніс
w('nose = hd(sphere(0.025, segs=14, rings=10) | scale(0.95, 1.10, 1.00) | move(0, -0.106, %.3f)) | mat("face", color=_skin)' % (hc - 0.028))


def face_y(x, z):
    """Передня поверхня голови (об'єднання сфери голови й щелепи) в точці (x, z) креслення."""
    ys = []
    for (cx, cy, cz), (rx, ry, rz) in (((0, 0, hc), (HR * .96, HR, HR * 1.05)),
                                       ((0, -.010, hc - .066), (.088, .088, .088 * 1.02))):
        q = 1 - (x / rx) ** 2 - ((z - cz) / rz) ** 2
        if q > 0:
            ys.append(cy - ry * math.sqrt(q))
    return min(ys) if ys else -0.06


EYE_X, EYE_Z, EYE_R = 0.037, hc + 0.012, 0.0150
for nm, sx in (("R", 1), ("L", -1)):
    # білки ока — окремий шматок меша (кістка eye_*); райдужка й зіниця — у текстурі
    ey = face_y(sx * EYE_X, EYE_Z) + 0.006
    w('eye%s = hd(sphere(%.4f, segs=14, rings=10) | scale(1.0, 0.62, 0.82) | move(%.4f, %.4f, %.4f)) | mat("face_eye", color=(0.95,0.94,0.90), roughness=0.3)'
      % (nm, EYE_R, sx * EYE_X, ey, EYE_Z))
    # тонкі брови, трохи здивовано підняті
    pts = [(sx * .062, face_y(.062, hc + .034) - .003, hc + .034), (sx * .038, face_y(.038, hc + .044) - .005, hc + .044),
           (sx * .014, face_y(.014, hc + .040) - .005, hc + .040)]
    w('brow%s = hd(tube([%s], r=0.0085)) | mat("face_brow", color=_hair)' % (nm, ", ".join(P3(p) for p in pts)))

# рот: легка усмішка
pts = []
for x in (-0.020, -0.010, 0.0, 0.010, 0.020):
    z = hc - 0.074 + 0.010 * (abs(x) / 0.020) ** 2
    pts.append((x, face_y(x, z) - 0.001, z))
w('mouth = hd(tube([%s], r=0.0042)) | mat("face_mouth", color=(0.62,0.30,0.28))' % ", ".join(P3(p) for p in pts))

# ------------------------------------------------------------------ кепка задом наперед: тулія, козирок дивиться назад (+Y) і трохи вниз
CL = 0.016
cap = [(hc + CL + .026, .104, .110, .004), (hc + CL + .048, .110, .116, .002), (hc + CL + .072, .104, .110, .002),
       (hc + CL + .092, .080, .088, .002), (hc + CL + .104, .044, .050, .002), (hc + CAP_TOP, .010, .012, .002)]
w('cap = hd(%s) | mat("cap", color=_cap, roughness=0.6)' % loft(cap, 10, 24))
w('capbutton = hd(sphere(0.010, segs=10, rings=6) | scale(1, 1, 0.6) | move(0, 0.002, %.3f)) | mat("cap", color=_cap, roughness=0.6)' % (hc + CAP_TOP))
vis = [(0.082 * math.cos(math.pi * i / 12), 0.090 * math.sin(math.pi * i / 12)) for i in range(13)]
w('visor = hd(extrude2d([%s], -0.005, 0.005) | bevel(all, 0.004) | rot(-12, 0, 0) | move(0, 0.098, %.3f)) | mat("capvisor", color=_cap, roughness=0.6)'
  % (", ".join("(%.4f,%.4f)" % p for p in vis), hc + CL + 0.034))
# русявий чубчик з-під кепки над лобом (у слоті волосся: перцівка обпалює)
fr = []
for x in (-0.050, -0.030, -0.010, 0.012, 0.034, 0.052):
    z = hc + 0.036 - 0.008 * math.cos(x * 40.0)
    fr.append((x, face_y(x, z) - 0.004, z))
w('fringe = hd(tube([%s], r=0.0140)) | mat("face_brow_fringe", color=_hair)' % ", ".join(P3(p) for p in fr))

D = os.path.dirname(os.path.abspath(__file__))
names = ("legR legL pelvis shoeR shoeL torso collar hood neck sleeveR sleeveL handR handL head earR earL nose "
         "browR browL mouth fringe").split()
# кепка — окремі шматки поверх цілої голови (не в union): у хрінівці й перцівці вона злітає, а під нею — голова з волоссям
acc = "eyeR eyeL backpack strap cap capbutton visor".split()
src = "\n".join(L) + "\n"
open(os.path.join(D, "Dimon_parts.sculta"), "w", encoding="utf-8").write(src)
merged = src + "SK_Dimon = union([" + ", ".join(names) + "]) | smooth(angle=50) | unwrap(angle=45, margin=0.01)\n" \
    + "\n".join('del("%s")' % n for n in names) + "\n" \
    + "\n".join("%s = %s | smooth(angle=50)" % (n, n) for n in acc) + "\n"
open(os.path.join(D, "Dimon.sculta"), "w", encoding="utf-8").write(merged)

# ------------------------------------------------------------------ банка енергетика: півот у хваті, вісь +Z уздовж руки (від кулака вниз)
can = [
    "# Банка енергетика Дімона (0.5 л): півот у хваті (середина кулака), вісь +Z — від хвату вздовж передпліччя назовні.",
    "# Кулак обхоплює банку біля дна (-Z, до зап'ястя); кришка з кільцем — назовні (+Z): нею Дімон підносить банку до рота.",
    "_body = cyl(0.033, 0.150, segs=20, z0=-0.070) | bevel(all, 0.004)",
    "_lid = cyl(0.028, 0.006, segs=20, z0=0.080)",
    "_tab = box(0.018, 0.026, 0.004, z0=0.086) | move(0, 0.008, 0)",
    "_band = cyl(0.0335, 0.050, segs=20, z0=0.000)",
    'SM_Dimon_Can = union([_body | mat("can", color=(0.10,0.55,0.20), metallic=0.6, roughness=0.35), '
    '_band | mat("label", color=(0.95,0.85,0.10), metallic=0.3, roughness=0.4), '
    '_lid | mat("steel", color=(0.75,0.76,0.78), metallic=0.9, roughness=0.3), '
    '_tab | mat("steel", color=(0.75,0.76,0.78), metallic=0.9, roughness=0.3)]) | smooth(angle=40)',
]
open(os.path.join(D, "Dimon_Can.sculta"), "w", encoding="utf-8").write("\n".join(can) + "\n")
print("K", round(K, 5), "HEAD_Z", round(HEAD_Z * K, 4), "SHOE_X", round(SHOE_X, 4), "EYE_Y", round(face_y(EYE_X, EYE_Z), 4), "written")
