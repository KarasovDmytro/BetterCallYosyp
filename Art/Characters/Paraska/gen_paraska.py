"""
Баба Параска (пілот №2): генератор скриптів Sculta. Пише Paraska_parts.sculta (окремі частини) і Paraska.sculta
(злитий меш SK_Paraska) поруч із собою, а також Paraska_Basket.sculta (кошик окремим мешем).

Система координат як у Сані: метри, Z угору, обличчям до -Y, ліва сторона (_l) = +X, pivot (0,0,0) між стопами.
Зріст 1.55 м (верх хустки). A-поза 38°, руки кофти до зап'ясть, кисті mitten.
Дрібне (картата спідниця, візерунок хустки, смуги фартуха, блузка під кофтою, рот, рум'янець) — у текстурі
(bake_rig_export_fbx.py), геометрією лише силует (K28, K30).
Запуск: python gen_paraska.py  (numpy, scipy)
"""
import numpy as np, math, os, sys
from scipy.interpolate import PchipInterpolator as P

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Shared"))
from clay_head import make_clay_head  # noqa: E402

H = 1.55                       # зріст, м
TOP = 1.552                    # верх хустки в одиницях креслення (перевіряється в bake-скрипті)
K = H / TOP                    # масштаб fin(); креслення вже в метрах, тож K≈1

# --- суглоби (метри, у кресленні); bake_rig_export_fbx.py бере ці ж числа
HIP = (0.090, 0.76)            # кульшовий суглоб: x, z
LEG_TILT = 3.0                 # нахил ноги, градуси
SHOULDER = (0.205, 1.19)       # плечовий суглоб: x, z
ARM_A = 38.0                   # A-поза, градуси від вертикалі
ARM_LEN = 0.47                 # плече -> зап'ястя
HEAD_C = 1.400                 # центр голови в кресленні (деталі обличчя задано відносно нього)
HEAD_S = 1.15                  # голова й хустка більші за реалістичні (стилізація, як на референсі)
HEAD_Z = 1.384                 # де центр голови після збільшення: верх хустки = TOP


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
w("# Баба Параска: A-поза, 1.55 м, Z-up, обличчям до -Y, pivot (0,0,0) між стопами.")
w("# Стилізований low-poly (як Саня): м'які форми, хустка з вузлом, об'ємна кофта, довга спідниця, фартух.")
w("def ell(rx, ry, n=18, cy=0) = [(rx*cos(2*pi*i/n), cy + ry*sin(2*pi*i/n)) for i in range(n)]")
w("def fin(p) = p | scale(%.5f, %.5f, %.5f)" % (K, K, K))
w("def hd(p) = fin(p | move(0, 0, %.4f) | scale(%.4f, %.4f, %.4f) | move(0, 0, %.4f))" % (-HEAD_C, HEAD_S, HEAD_S, HEAD_S, HEAD_Z))
w("_skin = (0.88, 0.66, 0.54)")
w("_card = (0.50, 0.31, 0.17)")

# ------------------------------------------------------------------ ноги й чоботи (видно лише нижче спідниці)
leg = [(-0.70, .046, .050), (-0.62, .052, .056), (-0.50, .062, .066), (-0.36, .066, .070), (-0.20, .074, .078), (0.02, .085, .088)]
w("def leg(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(leg, 8, 14), HIP[0], HIP[1]))
w('legR = fin(leg(1, -%.1f)) | mat("stockings", color=(0.42,0.35,0.31))' % LEG_TILT)
w('legL = fin(leg(-1, %.1f)) | mat("stockings", color=(0.42,0.35,0.31))' % LEG_TILT)
boot = [(0.0, .066, .070, -.01), (0.06, .064, .068, -.005), (0.14, .058, .062, 0), (0.22, .060, .063, 0), (0.25, .063, .066, 0)]
w("def boot(s) = (%s | add(box(0.112, 0.200, 0.085, z0=0) | bevel(all, 0.034, segs=3) | move(0, -0.055, 0))) | move(s*0.118, 0, 0)" % loft(boot, 6, 14))
w('bootR = fin(boot(1)) | mat("boots", color=(0.26,0.16,0.10))')
w('bootL = fin(boot(-1)) | mat("boots", color=(0.26,0.16,0.10))')

# ------------------------------------------------------------------ спідниця, фартух
skirt = [(0.30, .262, .236, 0), (0.36, .257, .232, 0), (0.48, .246, .222, -.005), (0.60, .236, .210, -.01),
         (0.70, .226, .200, -.015), (0.78, .214, .190, -.015), (0.84, .204, .182, -.015)]
w('skirt = fin(%s) | mat("skirt", color=(0.36,0.17,0.13))' % loft(skirt, 9, 26))
apron = [(z, rx + .010, ry + .012, cy) for z, rx, ry, cy in skirt if 0.34 <= z]
apron[0] = (0.355,) + apron[0][1:]
w('apron = fin(%s | intersect(box(0.33, 0.40, 0.60, at=(0, -0.235, 0.62)))) | mat("apron", color=(0.89,0.83,0.70))' % loft(apron, 8, 26))

# ------------------------------------------------------------------ кофта (тулуб)
card = [(0.70, .242, .220, -.012), (0.76, .238, .216, -.018), (0.84, .234, .214, -.030), (0.93, .232, .214, -.034),
        (1.01, .230, .207, -.026), (1.07, .224, .188, -.012), (1.12, .210, .168, -.002), (1.165, .186, .150, .004),
        (1.20, .156, .132, .006), (1.235, .118, .110, .006), (1.265, .074, .078, .004)]
w('torso = fin(%s) | mat("cardigan", color=_card)' % loft(card, 16, 26))

# ------------------------------------------------------------------ руки (рукави кофти) і кисті
arm = [(-ARM_LEN, .040, .040), (-ARM_LEN + .015, .052, .052), (-ARM_LEN + .055, .056, .056), (-ARM_LEN + .075, .050, .050),
       (-0.30, .056, .056), (-0.22, .062, .062), (-0.10, .071, .071), (0.00, .079, .079),
       (0.030, .075, .075), (0.052, .064, .064), (0.068, .046, .046), (0.078, .026, .026), (0.084, .008, .008)]
w("def arm(s, a) = %s | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (loft(arm, 14, 14), SHOULDER[0], SHOULDER[1]))
w('armR = fin(arm(1, -%.0f)) | mat("cardigan", color=_card)' % ARM_A)
w('armL = fin(arm(-1, %.0f)) | mat("cardigan", color=_card)' % ARM_A)
w("def hand(s, a) = (sphere(0.044, segs=14, rings=10) | scale(1.0, 0.58, 1.40) | move(0, 0, -0.068)\n"
  "  | add(sphere(0.020, segs=10, rings=8) | scale(1, 1, 1.6) | rot(0, -s*25, 0) | move(-s*0.046, -0.022, -0.055)))\n"
  "  | move(0, 0, -%.3f) | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (ARM_LEN - 0.005, SHOULDER[0], SHOULDER[1]))
w('handR = fin(hand(1, -%.0f)) | mat("skin", color=_skin)' % ARM_A)
w('handL = fin(hand(-1, %.0f)) | mat("skin", color=_skin)' % ARM_A)

# ------------------------------------------------------------------ шия, голова, обличчя (цільна пластилінова форма)
w('neck = fin(cyl(0.052, 0.11, segs=14, z0=1.22)) | mat("skin", color=_skin)')
hc = HEAD_C
_head_loft, face_y = make_clay_head(
    hc,
    skull_rx=0.112, skull_ry=0.112, skull_rz=0.112 * 1.04,
    jaw_rx=0.096 * 1.04, jaw_ry=0.096 * 0.98,
    jaw_dz=-0.068, jaw_cy=-0.010, chin_dz=-0.156,
    rings=20, segs=26, cheek_full=0.045,
)
w('head = hd(%s) | mat("face", color=_skin)' % _head_loft)
w('nose = hd(sphere(0.026, segs=14, rings=10) | scale(0.95, 1.05, 1.0) | move(0, %.4f, %.3f)) | mat("face", color=_skin)' % (face_y(0.0, hc - 0.022) - 0.004, hc - 0.022))
for nm, sx in (("R", 1), ("L", -1)):
    ey = face_y(sx * 0.038, hc + 0.010) + 0.003
    w('eye%s = hd(sphere(0.0115, segs=10, rings=8) | scale(1.0, 0.55, 1.15) | move(%.3f, %.4f, %.3f)) | mat("face_eye", color=(0.06,0.05,0.05), roughness=0.3)' % (nm, sx * 0.038, ey, hc + 0.010))
    pts = [
        (sx * 0.062, face_y(0.062, hc + 0.036) - 0.003, hc + 0.036),
        (sx * 0.040, face_y(0.040, hc + 0.043) - 0.004, hc + 0.043),
        (sx * 0.018, face_y(0.018, hc + 0.038) - 0.004, hc + 0.038),
    ]
    w('brow%s = hd(tube([%s], r=0.0065)) | mat("face_brow", color=(0.62,0.60,0.58))' % (nm, ", ".join(P3(p) for p in pts)))
# усмішка: дуга по поверхні пластилінового обличчя
pts = []
for x in (-0.032, -0.020, -0.008, 0.0, 0.008, 0.020, 0.032):
    z = hc - 0.072 + 0.010 * (abs(x) / 0.032) ** 2
    pts.append((x, face_y(x, z) - 0.001, z))
w('mouth = hd(tube([%s], r=0.0045)) | mat("face_mouth", color=(0.50,0.20,0.18))' % ", ".join(P3(p) for p in pts))

# ------------------------------------------------------------------ хустка: маківка, обгортка під щелепою, хвіст на спині, виріз для обличчя
w('_crown = sphere(0.126, segs=26, rings=18) | scale(1.02, 1.05, 1.06) | move(0, 0.006, %.3f)' % (hc + 0.012))
wrap = [(hc - 0.150, .100, .094, 0.004), (hc - 0.120, .112, .104, 0.004), (hc - 0.070, .124, .116, 0.004), (hc - 0.020, .128, .124, 0.006)]
w('_wrap = %s' % loft(wrap, 5, 26))
flap = [(1.05, .200, .214, -.018), (1.12, .200, .186, -.004), (1.18, .180, .160, .006), (1.24, .140, .136, .008), (1.30, .110, .118, .010)]
w('_flap = %s | intersect(box(0.6, 0.4, 0.4, at=(0, 0.2, 1.18))) | intersect(extrude2d([(-0.26,1.33),(0.26,1.33),(0,1.02)], -0.4, 0.4) | rot(90, 0, 0))' % loft(flap, 7, 26))
w('_hole = sphere(0.100, segs=26, rings=18) | scale(0.86, 1.0, 1.16) | move(0, -0.122, %.3f)' % (hc - 0.012))
w('scarf = hd(_crown | add(_wrap) | cut(_hole)) | mat("scarf", color=(0.74,0.16,0.12))')
w('shawl = fin(_flap) | mat("scarf", color=(0.74,0.16,0.12))')
w('knot = hd(sphere(0.034, segs=14, rings=10) | scale(1.30, 0.85, 0.90) | move(0, -0.120, %.3f)) | mat("scarf", color=(0.74,0.16,0.12))' % (hc - 0.150))
for nm, sx, a in (("R", 1, 18), ("L", -1, -14)):
    w('tail%s = hd(sphere(0.032, segs=12, rings=10) | scale(0.80, 0.38, 1.6) | rot(0, %d, 0) | move(%.3f, -0.150, %.3f)) | mat("scarf", color=(0.74,0.16,0.12))' % (nm, a, sx * 0.026, hc - 0.215))

# ------------------------------------------------------------------ українське: намисто, крайка з китицями, вишиті манжети
# намисто: дві нитки червоних коралів по поверхні кофти (видно з боків від вузла хустки)
_cz = np.array([c[0] for c in card]); _crx = P(_cz, [c[1] for c in card]); _cry = P(_cz, [c[2] for c in card]); _ccy = P(_cz, [c[3] for c in card])
def front_y(x, z, off):
    u = min(abs(x) / float(_crx(z)), 0.97)
    return float(_ccy(z)) - float(_cry(z)) * math.sqrt(1 - u * u) - off
beads = []
for n, wid, drop, ztop, r in ((7, 0.100, 0.050, 1.190, 0.0140), (9, 0.122, 0.078, 1.178, 0.0132)):
    for i in range(n):
        t = -1 + 2 * i / (n - 1)
        x, z = wid * t, ztop - drop * (1 - t * t)
        beads.append("sphere(%.4f, segs=7, rings=5) | move(%.4f, %.4f, %.4f)" % (r, x, front_y(x, z, 0.85 * r), z))
w('namysto = fin(union([%s])) | mat("beads", color=(0.80,0.10,0.08), roughness=0.3)' % ", ".join(beads))
# крайка (червоний пояс) поверх кофти, вузол збоку спереду, два кінці з китицями
belt = [(0.795, .246, .226, -.022), (0.830, .245, .226, -.028), (0.865, .243, .225, -.032)]
w('krayka = fin(%s) | mat("belt", color=(0.72,0.06,0.06))' % loft(belt, 3, 26))
w('beltknot = fin(sphere(0.026, segs=12, rings=8) | scale(1.2, 0.8, 1.0) | move(0.150, -0.214, 0.830)) | mat("belt", color=(0.72,0.06,0.06))')
for nm, x, a, zb in (("A", 0.138, 6, 0.735), ("B", 0.172, -10, 0.750)):
    w('beltend%s = fin(sphere(0.030, segs=10, rings=8) | scale(0.62, 0.26, 2.0) | rot(0, %d, 0) | move(%.3f, -0.228, %.3f)) | mat("belt", color=(0.72,0.06,0.06))' % (nm, a, x, zb))
    w('tassel%s = fin(cone(0.020, 0.006, 0.055) | rot(180, 0, 0) | move(%.3f, -0.228, %.3f)) | mat("belt", color=(0.72,0.06,0.06))' % (nm, x - 0.0035 * a / 6, zb - 0.052))
# вишиті манжети сорочки, що виглядають з-під рукавів кофти: білий обідок і червона вишита смужка
w("def cuff(s, a) = cyl(0.047, 0.030, segs=14, z0=%.3f) | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (-ARM_LEN - 0.015, SHOULDER[0], SHOULDER[1]))
w("def stitch(s, a) = cyl(0.0488, 0.009, segs=14, z0=%.3f) | rot(0, a, 0) | move(s*%.3f, 0, %.3f)" % (-ARM_LEN - 0.006, SHOULDER[0], SHOULDER[1]))
w('cuffR = fin(cuff(1, -%.0f)) | mat("cuff", color=(0.93,0.91,0.86))' % ARM_A)
w('cuffL = fin(cuff(-1, %.0f)) | mat("cuff", color=(0.93,0.91,0.86))' % ARM_A)
w('stitchR = fin(stitch(1, -%.0f)) | mat("cuffstitch", color=(0.70,0.05,0.05))' % ARM_A)
w('stitchL = fin(stitch(-1, %.0f)) | mat("cuffstitch", color=(0.70,0.05,0.05))' % ARM_A)

D = os.path.dirname(os.path.abspath(__file__))
names = ("legR legL bootR bootL skirt apron torso armR armL handR handL neck head nose eyeR eyeL "
         "browR browL mouth scarf shawl knot tailR tailL").split()
# прикраси не зливаються з тілом: union різав би кофту по лініях дотику (+2.5 тис. трикутників); вони йдуть
# окремими шматками того самого меша (Blender з'єднує всі частини GLB в один об'єкт SK_Paraska)
acc = "namysto krayka beltknot beltendA beltendB tasselA tasselB cuffR cuffL stitchR stitchL".split()
src = "\n".join(L) + "\n"
open(os.path.join(D, "Paraska_parts.sculta"), "w", encoding="utf-8").write(src)
m = src + "SK_Paraska = union([" + ", ".join(names) + "]) | smooth(angle=50) | unwrap(angle=45, margin=0.01)\n" \
    + "\n".join('del("%s")' % n for n in names) + "\n" \
    + "\n".join("%s = %s | smooth(angle=50)" % (n, n) for n in acc) + "\n"
open(os.path.join(D, "Paraska.sculta"), "w", encoding="utf-8").write(m)

# ------------------------------------------------------------------ кошик: окремий меш, pivot у хваті (верх ручки)
B = []
b = B.append
b("# Кошик баби Параски: окремий статичний меш (SM_Paraska_Basket), pivot у хваті (верх ручки), дно на Z = -0.36.")
b("_body = revolve([(0.0,0.0),(0.150,0.0),(0.175,0.05),(0.190,0.15),(0.195,0.17),(0.180,0.17),(0.172,0.06),(0.150,0.02),(0.0,0.02)], segs=24)")
b("_rim = torus(0.192, 0.014, segs=24, rings=8) | move(0, 0, 0.168)")
b("_handle = arc_tube(center=(0, 0, 0.16), rx=0.180, rz=0.20, start=0, end=180, r=0.013)")
b("_weave = [torus(0.176 + 0.012 * k, 0.008, segs=24, rings=6) | move(0, 0, 0.045 + 0.042 * k) for k in range(3)]")
b('_wicker = _body | add(_rim) | add(_handle) | add(_weave) | mat("wicker", color=(0.66,0.46,0.24))')
b('_cabbage = sphere(0.075, segs=14, rings=10) | scale(1, 1, 0.9) | move(-0.06, 0.03, 0.14) | mat("cabbage", color=(0.48,0.70,0.30))')
b('_beet = sphere(0.045, segs=12, rings=8) | move(0.07, -0.05, 0.13) | mat("beet", color=(0.50,0.10,0.20))')
b('_carrot = cone(0.022, 0.004, 0.20) | rot(0, 55, 20) | move(0.06, 0.06, 0.14) | mat("carrot", color=(0.95,0.48,0.10))')
b('_greens = union([cone(0.012, 0.003, 0.09) | rot(0, 55 + 18 * k, 20 + 25 * k) | move(0.155, 0.115, 0.215) | mat("greens", color=(0.25,0.55,0.18)) for k in range(3)])')
b("SM_Paraska_Basket = union([_wicker, _cabbage, _beet, _carrot, _greens]) | move(0, 0, -0.36) | smooth(angle=50)")
open(os.path.join(D, "Paraska_Basket.sculta"), "w", encoding="utf-8").write("\n".join(B) + "\n")
print("OK", os.path.join(D, "Paraska.sculta"))
