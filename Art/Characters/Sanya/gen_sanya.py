import numpy as np, math, os, sys
from scipy.interpolate import PchipInterpolator as P

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Shared"))
from clay_head import make_clay_head  # noqa: E402
K=1.80/1.855
def loft(ctrl, rings, segs, name=None):
    z=np.array([c[0] for c in ctrl]); rx=P(z,[c[1] for c in ctrl]); ry=P(z,[c[2] for c in ctrl])
    cy=P(z,[c[3] if len(c)>3 else 0 for c in ctrl])
    zs=np.linspace(z[0],z[-1],rings)
    secs=", ".join("(%.4f, ell(%.4f,%.4f,%d,%.4f))"%(zz,rx(zz),ry(zz),segs,cy(zz)) for zz in zs)
    return "loft([%s])"%secs
L=[]
w=L.append
w("# Дільничний Саня v4: A-поза, 1.80 м, Z-up, обличчям до -Y, pivot (0,0,0) між стопами.")
w("# Стилізований low-poly (Schedule I/Overcooked): м'які форми, пузо, круглі плечі, маленькі очі, плавні вуса.")
w("def ell(rx, ry, n=18, cy=0) = [(rx*cos(2*pi*i/n), cy + ry*sin(2*pi*i/n)) for i in range(n)]")
w("def fin(p) = p | scale(%.5f, %.5f, %.5f)"%(K,K,K))
w("_skin = (0.86, 0.62, 0.50)\n_navy = (0.12, 0.16, 0.32)")
leg=[(-0.84,.062,.066),(-0.76,.070,.074),(-0.50,.098,.102),(-0.40,.100,.105),(-0.18,.120,.124),(-0.06,.134,.136),(0.03,.128,.130)]
w("def leg(s, a) = %s | rot(0, a, 0) | move(s*0.11, 0, 0.90)"%loft(leg,14,16))
w('legR = fin(leg(1, -6)) | mat("trousers", color=(0.10,0.12,0.24))\nlegL = fin(leg(-1, 6)) | mat("trousers", color=(0.10,0.12,0.24))')
w("def boot(s) = box(0.150, 0.320, 0.120, z0=0) | bevel(all, 0.040, segs=3) | move(s*0.215, -0.05, 0)")
w('bootR = fin(boot(1)) | mat("boots", color=(0.07,0.07,0.08))\nbootL = fin(boot(-1)) | mat("boots", color=(0.07,0.07,0.08))')
torso=[(0.88,.215,.150,0),(0.98,.232,.175,-.02),(1.06,.242,.205,-.05),(1.14,.246,.222,-.07),(1.22,.255,.205,-.05),(1.30,.268,.172,-.015),(1.37,.252,.152,0),(1.42,.226,.140,0),(1.455,.190,.124,0),(1.48,.140,.105,0),(1.50,.090,.088,0)]
w('torso = fin(%s) | mat("uniform", color=_navy)'%loft(torso,20,24))
vest=[(1.06,.256,.219,-.05),(1.14,.262,.236,-.07),(1.22,.269,.218,-.05),(1.30,.284,.186,-.015),(1.37,.266,.166,0),(1.42,.240,.153,0),(1.45,.208,.139,0),(1.472,.176,.127,0)]
w('vest = fin(%s | cut(cyl(0.090, 0.30, segs=16, z0=1.40))) | mat("vest", color=(0.72,0.90,0.12))'%loft(vest,10,24))

belt=[(0.96,.238,.188,-.02),(1.03,.246,.203,-.04)]
w('belt = fin(%s) | mat("belt", color=(0.06,0.06,0.07))'%loft(belt,3,24))
w('buckle = fin(box(0.075, 0.03, 0.060, at=(0, -0.246, 0.995)) | bevel(all, 0.006)) | mat("buckle", color=(0.55,0.55,0.50), metallic=0.8, roughness=0.4)')
arm=[(-0.68,.049,.049),(-0.58,.052,.052),(-0.48,.058,.058),(-0.34,.070,.070),(-0.26,.075,.075),(-0.10,.086,.086),(0.02,.094,.094),(0.045,.088,.088),(0.065,.076,.076),(0.080,.056,.056),(0.090,.034,.034),(0.096,.010,.010)]
w("def arm(s, a) = %s | rot(0, a, 0) | move(s*0.262, 0, 1.355)"%loft(arm,16,14))
w('armR = fin(arm(1, -38)) | mat("sleeve", color=_navy)\narmL = fin(arm(-1, 38)) | mat("sleeve", color=_navy)')
w("def hand(s, a) = (sphere(0.052, segs=14, rings=10) | scale(1.0, 0.55, 1.45) | move(0, 0, -0.085)\n  | add(sphere(0.024, segs=10, rings=8) | scale(1, 1, 1.7) | rot(0, -s*25, 0) | move(-s*0.056, -0.028, -0.07)))\n  | move(0, 0, -0.62) | rot(0, a, 0) | move(s*0.262, 0, 1.355)")
w('handR = fin(hand(1, -38)) | mat("skin", color=_skin)\nhandL = fin(hand(-1, 38)) | mat("skin", color=_skin)')
w('neck = fin(cyl(0.068, 0.16, segs=16, z0=1.40)) | mat("skin", color=_skin)')
_sanya_loft, _sanya_face_y = make_clay_head(
    1.645,
    skull_rx=0.135, skull_ry=0.135 * 1.02, skull_rz=0.135 * 1.05,
    jaw_rx=0.112, jaw_ry=0.112 * 0.97,
    jaw_dz=-0.080, jaw_cy=-0.012, chin_dz=-0.185, chin_cy=-0.032,
    rings=20, segs=26, cheek_full=0.025,
)
w('head = fin(%s) | mat("face", color=_skin)' % _sanya_loft)
w('earR = fin(sphere(0.022, segs=10, rings=8) | scale(0.5, 0.85, 1.25) | move(0.134, 0.0, 1.625)) | mat("skin", color=_skin)\nearL = fin(sphere(0.022, segs=10, rings=8) | scale(0.5, 0.85, 1.25) | move(-0.134, 0.0, 1.625)) | mat("skin", color=_skin)')
w('nose = fin(sphere(0.028, segs=14, rings=10) | scale(0.9, 1.2, 1.1) | move(0, %.4f, 1.598)) | mat("face", color=_skin)' % (_sanya_face_y(0.0, 1.598) - 0.008))
def avi(sx, n=16):
    # краплеподібний контур лінзи (x, z) відносно центру: пласкіший верх, глибший низ, крапля до носа
    pts=[]
    for i in range(n):
        t=2*math.pi*i/n
        x=.043*math.cos(t); z=math.sin(t)
        z=.021*z if z>0 else .036*z
        x-= .010*max(0,-math.sin(t))      # нижня точка краплі зсунута до носа
        pts.append((sx*x, z))
    return pts
for nm,sx in (("R",1),("L",-1)):
    cx, cz, yaw = sx*0.051, 1.648, sx*10   # зовнішні краї лінз відходять назад
    AP=avi(sx)
    poly=", ".join("(%.4f,%.4f)"%p for p in AP)
    w('lens%s = fin(extrude2d([%s], -0.003, 0.003) | rot(90, 0, 0) | rot(0, 0, %d) | move(%.3f, -0.134, %.3f)) | mat("face_lens", color=(0.03,0.03,0.04), metallic=0.1, roughness=0.15)'%(nm,poly,yaw,cx,cz))
    ring=[(p[0],0.0,p[1]) for p in AP]+[(AP[0][0],0.0,AP[0][1])]
    rp=", ".join("(%.4f,%.4f,%.4f)"%p for p in ring)
    w('rim%s = fin(tube([%s], r=0.0042) | rot(0, 0, %d) | move(%.3f, -0.1365, %.3f)) | mat("face_frame", color=(0.70,0.62,0.38), metallic=0.8, roughness=0.3)'%(nm,rp,yaw,cx,cz))
    w('temple%s = fin(tube([(%.3f,-0.124,1.660),(%.3f,-0.080,1.661),(%.3f,-0.020,1.656)], r=0.0040)) | mat("face_frame", color=(0.70,0.62,0.38), metallic=0.8, roughness=0.3)'%(nm,sx*0.092,sx*0.124,sx*0.133))
    pts=[(sx*.088,-.096,1.700),(sx*.058,-.116,1.695),(sx*.026,-.128,1.682)]
    w('brow%s = fin(tube([%s], r=0.0115)) | mat("face_brow", color=(0.12,0.08,0.05))'%(nm,", ".join("(%.3f,%.3f,%.3f)"%p for p in pts)))
w('bridge = fin(tube([(-0.014,-0.140,1.662),(0,-0.143,1.666),(0.014,-0.140,1.662)], r=0.0035) | add(tube([(-0.011,-0.139,1.651),(0,-0.142,1.653),(0.011,-0.139,1.651)], r=0.0030))) | mat("face_frame", color=(0.70,0.62,0.38), metallic=0.8, roughness=0.3)')
xs=[-.105,-.08,-.05,-.02,0,.02,.05,.08,.105]
pts=[]
for x in xs:
    s=abs(x)/.105
    ysurf=-.012-.97*math.sqrt(max(.112**2-x*x,.0004))
    pts.append((x, ysurf-.006, 1.562+.014*s*s))
w('stache = fin(tube([%s], r=0.0185)) | mat("stache", color=(0.12,0.08,0.05))'%", ".join("(%.3f,%.3f,%.3f)"%p for p in pts))
cap=[(1.71,.138,.142),(1.75,.142,.147),(1.785,.168,.172),(1.82,.185,.187),(1.845,.183,.185),(1.852,.130,.132),(1.855,.060,.062)]
w('cap = fin(%s) | mat("cap", color=(0.10,0.14,0.30))'%loft(cap,12,24))
vis=[(0.118*math.cos(math.pi*i/12), -0.118*0.95*math.sin(math.pi*i/12)) for i in range(13)]
w('visor = fin(extrude2d([%s], -0.009, 0.009) | bevel(all, 0.004) | rot(12, 0, 0) | move(0, -0.085, 1.735)) | mat("capvisor", color=(0.05,0.05,0.07))'%", ".join("(%.4f,%.4f)"%p for p in vis))
w('_baton = cyl(0.018, 0.52, segs=10, z0=-0.10) | add(cyl(0.026, 0.14, segs=10, z0=-0.14))\nbaton = _baton | mat("baton", color=(0.05,0.05,0.06)) | pivot((0,0,-0.06))')
import os
D=os.path.dirname(os.path.abspath(__file__))
open(os.path.join(D,'Sanya_parts.sculta'),'w',encoding='utf-8').write("\n".join(L)+"\n")
names="legR legL bootR bootL torso vest belt buckle armR armL handR handL neck head earR earL nose lensR lensL rimR rimL templeR templeL bridge browR browL stache cap visor".split()
m="\n".join(L)+"\nSK_Sanya = union(["+", ".join(names)+"]) | smooth(angle=50) | unwrap(angle=45, margin=0.01)\n"+"\n".join('del("%s")'%n for n in names)+'\ndel("baton")\n'
open(os.path.join(D,'Sanya.sculta'),'w',encoding='utf-8').write(m)
