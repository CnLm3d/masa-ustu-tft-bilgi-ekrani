#!/usr/bin/env python3
"""Export cnlm3d logo.blend loose 3D islands into compact PROGMEM C header & JSON.

Run inside Blender:
  blender --background "cnlm3d logo.blend" --python tools/export_cnlm3d_splash.py
"""

import json
import math
from pathlib import Path
import bmesh
import bpy
import mathutils

REPO_DIR = Path(__file__).resolve().parent.parent
OUT_H = REPO_DIR / "include" / "cnlm3d_splash_data.h"
OUT_JSON = Path(
    r"C:\Users\otoem\.gemini\antigravity\brain\023b2819-c3d4-4f8a-b68c-d805cab232d7\scratch\cnlm3d_mesh.json"
)
REF_PNG = Path(
    r"C:\Users\otoem\.gemini\antigravity\brain\023b2819-c3d4-4f8a-b68c-d805cab232d7\.user_uploaded\media_1795954328787_41b9aaaf.png"
)


def load_ref_sampler(png_path: Path):
    img = bpy.data.images.load(str(png_path))
    w, h = img.size[0], img.size[1]
    pix = list(img.pixels[:])  # RGBA bottom-up in Blender!

    # Find tight bounding box of true logo/letter pixels (skip light JPEG background noise)
    min_x, max_x = w, -1
    min_y, max_y = h, -1
    for y in range(0, h, 2):
        row_off = y * w * 4
        for x in range(0, w, 2):
            i = row_off + x * 4
            r, g, b, a = pix[i], pix[i + 1], pix[i + 2], pix[i + 3]
            if a > 0.25 and min(r, g, b) < 0.85:
                if x < min_x: min_x = x
                if x > max_x: max_x = x
                if y < min_y: min_y = y
                if y > max_y: max_y = y

    print(f"[REF] Image {w}x{h}, tight logo bbox X=[{min_x},{max_x}] Y=[{min_y},{max_y}] (bottom-up)")

    def sample_is_cyan(u: float, v: float) -> bool:
        """u in [0,1] left->right, v in [0,1] bottom->top."""
        px = max(0, min(w - 1, int(min_x + u * (max_x - min_x))))
        py = max(0, min(h - 1, int(min_y + v * (max_y - min_y))))
        # Sample tiny 5x5 neighborhood looking for colored/non-white pixel
        best_c = 0.0
        best_dark = 0
        for dy in (-4, 0, 4):
            for dx in (-4, 0, 4):
                sx = max(0, min(w - 1, px + dx))
                sy = max(0, min(h - 1, py + dy))
                idx = (sy * w + sx) * 4
                r, g, b, a = pix[idx], pix[idx + 1], pix[idx + 2], pix[idx + 3]
                if a < 0.25 or (r > 0.90 and g > 0.90 and b > 0.90):
                    continue
                if b - r > 0.18 and g > 0.35:
                    best_c += 1.0
                else:
                    best_dark += 1
        return best_c >= best_dark and best_c > 0

    return sample_is_cyan


def decimate_part(obj, max_tris: int):
    # Fast C-level pre-decimate for dense high-poly meshes so bmesh ops run in milliseconds
    cur = len(obj.data.polygons)
    pre_target = max(max_tris * 6, 400)
    if cur > pre_target:
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        mod = obj.modifiers.new(name="PreCollapse", type='DECIMATE')
        mod.decimate_type = 'COLLAPSE'
        mod.ratio = float(pre_target) / float(cur)
        mod.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier=mod.name)

    # Dissolve planar regions on the lightweight mesh, then fast ear-clip triangulate
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.0012)
    bmesh.ops.dissolve_limit(
        bm,
        angle_limit=math.radians(14.0),
        use_dissolve_boundaries=False,
        verts=bm.verts[:],
        edges=bm.edges[:],
        delimit={'NORMAL'},
    )
    bmesh.ops.triangulate(bm, faces=bm.faces[:], quad_method='SHORT_EDGE', ngon_method='EAR_CLIP')
    bm.normal_update()
    bm.to_mesh(obj.data)
    bm.free()

    for _ in range(2):
        cur_tris = len(obj.data.polygons)
        if cur_tris <= max_tris:
            break
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        mod = obj.modifiers.new(name="Collapse", type='DECIMATE')
        mod.decimate_type = 'COLLAPSE'
        mod.ratio = max(0.05, min(0.95, float(max_tris) / float(cur_tris)))
        mod.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier=mod.name)

    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.triangulate(bm, faces=bm.faces[:], quad_method='SHORT_EDGE', ngon_method='EAR_CLIP')
    bm.normal_update()
    bm.to_mesh(obj.data)
    bm.free()


def classify_part_role(bmin, bmax):
    cx = 0.5 * (bmin.x + bmax.x)
    cz = 0.5 * (bmin.z + bmax.z)
    if cz < -0.55:
        if cx < -0.40:
            return "text_Cn"
        if cx < -0.13:
            return "text_L"
        if cx < 0.2595:
            return "text_m"
        if cx < 0.60:
            return "text_3"
        return "text_D"
    if cz > 0.40 and abs(cx) < 0.30 and bmin.x > -0.30:
        return "hotend"
    if bmin.x < -0.45:
        return "bracket_left"
    if bmax.x > 0.45:
        return "bracket_right"
    return "layers_stack"


# Curated flight parameters in normalized [-1000, +1000] space:
# Camera looks from -Y toward +Y; +X is right, +Z is up.
# Negative startY -> flies from behind camera / depth? Wait: in camera space, +Y is deeper into space!
# Putting startY POSITIVE (+900..+1800) makes parts fly FROM DEEP SPACE toward camera, OR mix of depth + outer screen!
FLIGHT_PRESETS = {
    "bracket_left":  {"sx": -1250, "sy":  950, "sz":  380, "rx": -320, "ry":  480, "rz": -260, "t0":   0, "t1": 480, "max_tris": 110},
    "bracket_right": {"sx":  1280, "sy": 1050, "sz":  180, "rx":  290, "ry": -510, "rz":  280, "t0":  50, "t1": 540, "max_tris": 65},
    "layers_stack":  {"sx":   -80, "sy": 1450, "sz": -340, "rx":  420, "ry":  240, "rz": -380, "t0": 120, "t1": 620, "max_tris": 180},
    "hotend":        {"sx":    60, "sy":  700, "sz": 1150, "rx": -380, "ry":  340, "rz":  210, "t0": 220, "t1": 690, "max_tris": 70},
    "text_Cn":       {"sx": -1100, "sy": 1100, "sz": -820, "rx":  480, "ry": -360, "rz":  240, "t0": 140, "t1": 610, "max_tris": 125},
    "text_L":        {"sx":  -480, "sy": 1350, "sz": -960, "rx": -420, "ry":  420, "rz": -310, "t0": 180, "t1": 640, "max_tris": 48},
    "text_m":        {"sx":    80, "sy": 1500, "sz": -980, "rx":  360, "ry":  480, "rz":  290, "t0": 210, "t1": 665, "max_tris": 85},
    "text_3":        {"sx":   640, "sy": 1300, "sz": -920, "rx": -460, "ry": -340, "rz": -260, "t0": 240, "t1": 695, "max_tris": 95},
    "text_D":        {"sx":  1180, "sy": 1080, "sz": -780, "rx":  380, "ry": -460, "rz":  340, "t0": 270, "t1": 720, "max_tris": 75},
}


def main():
    sample_is_cyan = load_ref_sampler(REF_PNG)

    root = bpy.data.objects["Mesh_0"]
    bpy.ops.object.select_all(action='DESELECT')
    root.select_set(True)
    bpy.context.view_layer.objects.active = root

    # Ensure overall world bounding box before separation
    mw = root.matrix_world
    coords = [mw @ v.co for v in root.data.vertices]
    gx0 = min(c.x for c in coords)
    gx1 = max(c.x for c in coords)
    gy0 = min(c.y for c in coords)
    gy1 = max(c.y for c in coords)
    gz0 = min(c.z for c in coords)
    gz1 = max(c.z for c in coords)
    gcx = 0.5 * (gx0 + gx1)
    gcy = 0.5 * (gy0 + gy1)
    gcz = 0.5 * (gz0 + gz1)
    max_half = max(0.5 * (gx1 - gx0), 0.5 * (gz1 - gz0))
    scale_to_norm = 950.0 / max_half

    print(f"[GEO] Global center=({gcx:.3f},{gcy:.3f},{gcz:.3f}) spanX={gx1-gx0:.3f} spanZ={gz1-gz0:.3f} scale={scale_to_norm:.2f}")

    # Separate loose islands
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.separate(type='LOOSE')
    bpy.ops.object.mode_set(mode='OBJECT')

    mesh_objs = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    print(f"[GEO] Separated into {len(mesh_objs)} parts")

    all_verts = []
    all_tris = []
    parts_meta = []

    role_order = [
        "bracket_left", "bracket_right", "layers_stack", "hotend",
        "text_Cn", "text_L", "text_m", "text_3", "text_D",
    ]
    identified = []
    for obj in mesh_objs:
        wverts = [obj.matrix_world @ v.co for v in obj.data.vertices]
        bmin = mathutils.Vector((min(c.x for c in wverts), min(c.y for c in wverts), min(c.z for c in wverts)))
        bmax = mathutils.Vector((max(c.x for c in wverts), max(c.y for c in wverts), max(c.z for c in wverts)))
        role = classify_part_role(bmin, bmax)
        identified.append((role, obj, bmin, bmax))

    identified.sort(key=lambda it: role_order.index(it[0]) if it[0] in role_order else 99)

    for role, obj, bmin, bmax in identified:
        preset = FLIGHT_PRESETS[role]
        decimate_part(obj, preset["max_tris"])

        bm = bmesh.new()
        bm.from_mesh(obj.data)
        bm.normal_update()

        # Recompute centroid in normalized space
        wco = [obj.matrix_world @ v.co for v in bm.verts]
        nco = [
            mathutils.Vector((
                (c.x - gcx) * scale_to_norm,
                (c.y - gcy) * scale_to_norm,
                (c.z - gcz) * scale_to_norm,
            ))
            for c in wco
        ]
        pcx = sum(v.x for v in nco) / len(nco)
        pcy = sum(v.y for v in nco) / len(nco)
        pcz = sum(v.z for v in nco) / len(nco)

        v_base = len(all_verts)
        for v in nco:
            all_verts.append([
                int(round(v.x - pcx)),
                int(round(v.y - pcy)),
                int(round(v.z - pcz)),
            ])

        tri_start = len(all_tris)
        # Ensure outward winding relative to face normal
        for f in bm.faces:
            if len(f.verts) != 3:
                continue
            ia, ib, ic = (v_base + f.verts[0].index, v_base + f.verts[1].index, v_base + f.verts[2].index)
            # Centroid in original world coords for color classification
            fc = obj.matrix_world @ f.calc_center_median()
            u = (fc.x - gx0) / max(1e-6, (gx1 - gx0))
            v = (fc.z - gz0) / max(1e-6, (gz1 - gz0))

            if role in ("bracket_left", "text_3", "text_D"):
                mat = 0  # MAT_CYAN
            elif role in ("bracket_right", "hotend", "text_Cn", "text_L", "text_m"):
                mat = 1  # MAT_DARK
            else:
                # layers_stack: sample ref PNG + fallback to clean 4 alternating bands along Z
                if sample_is_cyan(u, v):
                    mat = 0
                else:
                    # Also check 4 Z sub-bands inside layers_stack [z0..z1] from top down: Cyan, Dark, Cyan, Dark
                    rz = (fc.z - bmin.z) / max(1e-6, (bmax.z - bmin.z))
                    mat = 0 if (rz > 0.72 or (0.28 < rz <= 0.50)) else 1
                    # Keep true sampled color if image already gave cyan near centroid
                    if sample_is_cyan(u, v):
                        mat = 0

            # Check triangle winding matches Blender's face normal
            va = mathutils.Vector(all_verts[ia])
            vb = mathutils.Vector(all_verts[ib])
            vc = mathutils.Vector(all_verts[ic])
            wn = (obj.matrix_world.to_3x3() @ f.normal).normalized()
            geo_n = (vb - va).cross(vc - va)
            if geo_n.length > 1e-6 and geo_n.dot(wn) < 0:
                ib, ic = ic, ib

            all_tris.append([ia, ib, ic, mat])

        tri_count = len(all_tris) - tri_start
        bm.free()

        parts_meta.append({
            "role": role,
            "cx": int(round(pcx)), "cy": int(round(pcy)), "cz": int(round(pcz)),
            "triStart": tri_start, "triCount": tri_count,
            "sx": preset["sx"], "sy": preset["sy"], "sz": preset["sz"],
            "rx": preset["rx"], "ry": preset["ry"], "rz": preset["rz"],
            "t0": preset["t0"], "t1": preset["t1"],
        })
        print(f"  part {role:14s}: tris={tri_count:3d} center=({int(round(pcx)):+4d},{int(round(pcy)):+4d},{int(round(pcz)):+4d})")

    print(f"[EXPORT] Total verts={len(all_verts)}, tris={len(all_tris)}, parts={len(parts_meta)}")

    # Write JSON for pixel-exact simulator
    OUT_JSON.parent.mkdir(parents=True, exist_ok=True)
    OUT_JSON.write_text(json.dumps({
        "verts": all_verts,
        "tris": all_tris,
        "parts": parts_meta,
    }), encoding="utf-8")

    # Write compact PROGMEM header
    lines = [
        "#pragma once",
        "#include <pgmspace.h>",
        "#include <stdint.h>",
        "",
        "struct SplashVert { int16_t x, y, z; };",
        "struct SplashTri  { uint16_t a, b, c; uint8_t mat; };",
        "struct SplashPart {",
        "    int16_t cx, cy, cz;",
        "    uint16_t triStart, triCount;",
        "    int16_t sx, sy, sz;",
        "    int16_t rx, ry, rz;",
        "    uint16_t t0, t1;",
        "};",
        "",
        f"constexpr uint16_t SPLASH_VERT_COUNT = {len(all_verts)};",
        f"constexpr uint16_t SPLASH_TRI_COUNT  = {len(all_tris)};",
        f"constexpr uint8_t  SPLASH_PART_COUNT = {len(parts_meta)};",
        "",
        "const SplashVert SPLASH_VERTS[SPLASH_VERT_COUNT] PROGMEM = {",
    ]
    for i in range(0, len(all_verts), 4):
        chunk = ", ".join(f"{{{v[0]},{v[1]},{v[2]}}}" for v in all_verts[i:i+4])
        lines.append(f"    {chunk},")
    lines += [
        "};",
        "",
        "const SplashTri SPLASH_TRIS[SPLASH_TRI_COUNT] PROGMEM = {",
    ]
    for i in range(0, len(all_tris), 4):
        chunk = ", ".join(f"{{{t[0]},{t[1]},{t[2]},{t[3]}}}" for t in all_tris[i:i+4])
        lines.append(f"    {chunk},")
    lines += [
        "};",
        "",
        "const SplashPart SPLASH_PARTS[SPLASH_PART_COUNT] PROGMEM = {",
    ]
    for p in parts_meta:
        lines.append(
            f"    {{{p['cx']},{p['cy']},{p['cz']},{p['triStart']},{p['triCount']},"
            f"{p['sx']},{p['sy']},{p['sz']},{p['rx']},{p['ry']},{p['rz']},{p['t0']},{p['t1']}}}, // {p['role']}"
        )
    lines += ["};", ""]
    OUT_H.write_text("\n".join(lines), encoding="utf-8")
    print(f"[EXPORT] Wrote {OUT_H} ({OUT_H.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
