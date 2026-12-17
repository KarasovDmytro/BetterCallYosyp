"""
Спільний генератор цільної «пластилінової» голови (варіант 3: Пластилін) без грубого шва черепа й щелепи.

1. make_clay_head(...)  — для gen_<name>.py: повертає (sculta_loft_str, face_y_fn), що будує один неперервний
   PCHIP loft від закругленого підборіддя через повні м'які щоки до маківки, без окремих сфер щок і щелепи.
2. apply_clay_sculpt(...) — для bake_rig_export_fbx.py у Blender: додає легку ручну «пластилінову» фактуру
   лише на відкритих вершинах матеріалу face (з нульовою маскою на межах матеріалів, очних орбітах, губах,
   бровах, носі й вусах, щоб очі eye_l/eye_r і шви ніколи не ламалися).
"""
import math


def make_clay_head(
    hc,
    skull_rx,
    skull_ry,
    skull_rz,
    jaw_rx,
    jaw_ry,
    jaw_dz=-0.064,
    jaw_cy=-0.008,
    chin_dz=None,
    chin_cy=None,
    rings=18,
    segs=26,
    cheek_full=0.0,
):
    """Будує плавний PCHIP-лофт однієї цільної голови та точну функцію передньої поверхні face_y(x, z)."""
    import numpy as np
    from scipy.interpolate import PchipInterpolator
    if chin_dz is None:
        chin_dz = jaw_dz - 0.088
    c_chin = jaw_cy * 1.15 if chin_cy is None else chin_cy

    mid_rx = max(skull_rx, jaw_rx) * (0.98 + cheek_full)
    mid_ry = max(skull_ry, jaw_ry) * (0.99 + cheek_full * 0.6)
    eye_z = hc + 0.012
    brow_z = hc + skull_rz * 0.54
    top_rim_z = hc + skull_rz - 0.015
    top_z = hc + skull_rz

    ctrl = [
        (hc + chin_dz, 0.024, 0.022, c_chin),
        (hc + chin_dz + 0.014, jaw_rx * 0.62, jaw_ry * 0.62, c_chin),
        (hc + jaw_dz - 0.024, jaw_rx * 0.92, jaw_ry * 0.90, jaw_cy),
        (hc + jaw_dz + 0.004, jaw_rx, jaw_ry, jaw_cy),
        (hc - 0.024, mid_rx, mid_ry, jaw_cy * 0.55),
        (eye_z, skull_rx, skull_ry, 0.0),
        (brow_z, skull_rx * 0.89, skull_ry * 0.90, 0.002),
        (top_rim_z, skull_rx * 0.52, skull_ry * 0.52, 0.004),
        (top_z, 0.024, 0.024, 0.004),
    ]

    zs_c = np.array([c[0] for c in ctrl], dtype=float)
    assert np.all(np.diff(zs_c) > 0), f"Non-monotonic head Z controls: {zs_c}"
    sp_rx = PchipInterpolator(zs_c, [c[1] for c in ctrl])
    sp_ry = PchipInterpolator(zs_c, [c[2] for c in ctrl])
    sp_cy = PchipInterpolator(zs_c, [c[3] for c in ctrl])

    zs = np.linspace(zs_c[0], zs_c[-1], rings)
    secs = ", ".join(
        "(%.4f, ell(%.4f,%.4f,%d,%.4f))" % (zz, sp_rx(zz), sp_ry(zz), segs, sp_cy(zz))
        for zz in zs
    )
    loft_str = "loft([%s])" % secs

    z_min, z_max = float(zs_c[0]), float(zs_c[-1])

    def face_y(x, z):
        zc = max(z_min + 1e-4, min(z_max - 1e-4, float(z)))
        rx = float(sp_rx(zc))
        ry = float(sp_ry(zc))
        cy = float(sp_cy(zc))
        q = 1.0 - (float(x) / max(rx, 1e-5)) ** 2
        if q <= 0.0:
            return cy
        return cy - ry * math.sqrt(q)

    return loft_str, face_y


def _smoothstep(edge0, edge1, x):
    t = max(0.0, min(1.0, (x - edge0) / max(edge1 - edge0, 1e-6)))
    return t * t * (3.0 - 2.0 * t)


def apply_clay_sculpt(obj, head_z, amp=0.0012, seed=0):
    """Додає легку органічну «пластилінову» фактуру поверхні на відкритому обличчі (Blender Mesh, метри).

    Не чіпає межі інших матеріалів, очі (eye_l/eye_r), рот, брови, вуса чи стик з шиєю/кепкою.
    """
    from mathutils import Vector
    from mathutils.kdtree import KDTree

    names = [s.material.name.split(".")[0] if s.material else "" for s in obj.material_slots]
    face_v = set()
    non_face_v = set()
    eye_v = []

    for p in obj.data.polygons:
        nm = names[p.material_index]
        if nm == "face":
            face_v.update(p.vertices)
        else:
            non_face_v.update(p.vertices)
            if nm == "face_eye":
                eye_v.extend(p.vertices)

    only_face_v = face_v - non_face_v
    if not only_face_v:
        return 0

    kd_non = None
    if non_face_v:
        kd_non = KDTree(len(non_face_v))
        for idx in non_face_v:
            kd_non.insert(obj.data.vertices[idx].co, idx)
        kd_non.balance()

    eye_centers = []
    if eye_v:
        left_e = [obj.data.vertices[i].co for i in set(eye_v) if obj.data.vertices[i].co.x > 0]
        right_e = [obj.data.vertices[i].co for i in set(eye_v) if obj.data.vertices[i].co.x <= 0]
        for pts in (left_e, right_e):
            if pts:
                c = sum(pts, Vector((0.0, 0.0, 0.0))) / len(pts)
                eye_centers.append(c)

    obj.data.update()
    ph = float(seed) * 1.37
    moved = 0
    for idx in only_face_v:
        v = obj.data.vertices[idx]
        co = v.co
        mask = 1.0
        if kd_non is not None:
            _, _, dist_b = kd_non.find(co)
            mask *= _smoothstep(0.004, 0.018, dist_b)
        if eye_centers:
            dist_e = min((co - ec).length for ec in eye_centers)
            mask *= _smoothstep(0.018, 0.032, dist_e)
        if mask < 1e-3:
            continue

        # Низькочастотна плавна пластилінова нерівність (довжина хвилі 3.5..5.5 см)
        x, y, z = co.x, co.y, co.z - head_z
        w1 = math.sin(145.0 * x + 95.0 * y + ph) * math.cos(130.0 * z - 80.0 * y + 0.7 * ph)
        w2 = math.sin(185.0 * (x - 0.6 * z) + 1.3 * ph) * math.sin(160.0 * (y + 0.5 * z) - 0.5 * ph)
        w3 = math.cos(110.0 * (x + y + z) + 2.1 * ph)
        wave = 0.45 * w1 + 0.35 * w2 + 0.20 * w3
        v.co = co + v.normal * (amp * mask * wave)
        moved += 1

    obj.data.update()
    print("CLAY sculpt applied:", moved, "face verts (amp=%.4f m)" % amp)
    return moved
