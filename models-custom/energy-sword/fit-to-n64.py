#!/usr/bin/env python3
"""Fit the edited XBLA knife meshes into the N64 knife spaces, as a pack.

Run from anywhere, with Python 3 and Pillow installed:

    python3 fit-to-n64.py

The working exports (`Energy-Sword-view.obj` and `Energy-Sword-held.obj`,
from export-edited.py and restore-groups.py) are in the XBLA dump's space.
A pack built straight from them floats in the hand: the XBLA mesh is
skinned and the pack build draws it rigid under the GUNDL node's matrix,
which is not the space the release mesh is authored in. The DB-Shotgun
avoids this by fitting its mesh into the PD (N64) spaces instead, where
the dump added the list node's rest offset and the pack loader takes it
off again, symmetrically.

The view and LOD transforms are derived once from the pristine XBLA and
N64 dumps, not from the edited exports. Rotating the longest axis onto the
reference's longest axis and the thinnest axis onto the reference's
thinnest axis, scaling uniformly by the thinnest sizes, and aligning the
grip end and the other two axes' centres keeps the grip where the stock
knife's grip is, even when the blade is stretched.

The held/floor mesh needs a different treatment. Its XBLA and N64 dumps
are authored in different handle/blade rest poses, so one rigid transform
cannot put both the grip and the blade in the stock held pose. The held
pack is therefore edited from `dumps/PchrknifeZ-n64.obj`: the stock handle
vertices are left unchanged, and only the separate blade material group
is stretched along its own guard-to-tip axis. The XBLA held edit supplies
the blade-length ratio. Both held poses are then turned 180 degrees
around the X axis through the guard: the knife's reverse grip (handle up,
blade down in the hand) becomes a normal sword grip (handle in the fist,
blade up), with the guard seam preserved under the rigid turn. The output
OBJ contains that N64 mesh as `node0` and the edited XBLA held mesh as
`node1`, both turned the same way in their own spaces. The pack loader
draws `node0` in N64 look and `node1` in XBLA look; the release-space
XBLA pack is turned likewise.

The two knife meshes share face order, so the blade-face set is computed
from the pristine view dump: faces whose mean x sits past 150, at the guard
ring, so the blue starts at the hilt. Blade faces get the `energy_blade`
material, whose picture is the stock picture recoloured bright blue while
preserving its luminance shading. Everything else keeps the stock material.

Outputs the N64 fallback packs to `model-packs/energy-sword/n64/` and the
release-space XBLA packs to `model-packs/energy-sword/xbla/`, each as
`PdEnergySwordZ`, `PdEnergySwordChr` and `PdEnergySwordLod`, with pictures
under `textures/`. The LOD uses the N64 LOD reference because its alias hosts
`FILE_GKNIFELOD`, even though the XBLA LOD dump is geometrically identical to
the view dump. The XBLA packs go through the release's skinned mesh builder;
the N64 held pack retains its dual-group fallback for local rendering.
"""

import os
import shutil
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(ROOT, "..", ".."))
PACK = os.path.join(REPO, "model-packs", "energy-sword", "n64")
TEXTURES = os.path.join(PACK, "textures")
XBLAPACK = os.path.join(REPO, "model-packs", "energy-sword", "xbla")
XBLATEXTURES = os.path.join(XBLAPACK, "textures")

# (pack name, working export, pristine XBLA source, N64 reference, forward axis, forward sign)
# Forward is the tip direction: +x for the view and LOD, in both the XBLA
# source and the N64 reference. The held/floor pack is handled separately
# below because its source and reference poses are not related by one fit.
PARTS = (
    ("PdEnergySwordZ", "Energy-Sword-view", "dumps/GknifeZ.obj", "dumps/GknifeZ-n64.obj", 0, 1),
    ("PdEnergySwordLod", "Energy-Sword-view", "dumps/GknifelodZ.obj", "dumps/GknifelodZ-n64.obj", 0, 1),
)

HELD_NAME = "PdEnergySwordChr"
HELD_REFERENCE = "dumps/PchrknifeZ-n64.obj"
HELD_BLADE_MATERIALS = {"n64_0639", "n64_063a"}
HELD_HANDLE_MATERIALS = {"n64_0323", "n64_038b"}

BLADE_AXIS = 0        # the pristine view dump's long axis
# Face-mean x past the guard: the handle runs to x ~120, the guard ring to
# ~150, and the blade cross-section starts there. A face-mean cut paints
# the ring blue too, so the blue starts at the hilt, not halfway up.
BLADE_THRESHOLD = 150.0


def read_lines(path):
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        return handle.read().splitlines()


def parse_obj(lines):
    """Return (verts, uvs, normals, faces) with faces as (corners, material)."""
    verts, uvs, normals, faces = [], [], [], []
    material = ""
    for line in lines:
        parts = line.split()
        if not parts:
            continue
        if parts[0] == "v":
            verts.append(tuple(float(x) for x in parts[1:4]))
        elif parts[0] == "vt":
            uvs.append(tuple(float(x) for x in parts[1:3]))
        elif parts[0] == "vn":
            normals.append(tuple(float(x) for x in parts[1:4]))
        elif parts[0] == "usemtl":
            material = parts[1]
        elif parts[0] == "f":
            faces.append((tuple(parts[1:]), material))
    return verts, uvs, normals, faces


def bbox(verts):
    lo = tuple(min(v[i] for v in verts) for i in range(3))
    hi = tuple(max(v[i] for v in verts) for i in range(3))
    return lo, hi


def basis(forward, up):
    """3x3 matrix whose columns are right, up and forward (right = up x forward)."""
    def cross(a, b):
        return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])

    def norm(v):
        n = sum(x * x for x in v) ** 0.5
        return tuple(x / n for x in v)

    right = norm(cross(up, forward))
    return (right, norm(up), norm(forward))  # columns


def mat_vec(m, v):
    return tuple(sum(m[c][r] * v[c] for c in range(3)) for r in range(3))


def mat_transpose(m):
    return tuple(tuple(m[c][r] for c in range(3)) for r in range(3))


def mat_mul(a, b):
    return tuple(tuple(sum(a[r][k] * b[k][c] for k in range(3)) for c in range(3)) for r in range(3))


def fit_transform(src_verts, ref_verts, axis, sign):
    slo, shi = bbox(src_verts)
    rlo, rhi = bbox(ref_verts)
    s_forward = [0.0, 0.0, 0.0]
    s_forward[axis] = float(sign)
    r_forward = list(s_forward)
    # Up is the thinnest axis, sign + in both meshes (the y axis).
    s_up = (0.0, 1.0, 0.0)
    r_up = (0.0, 1.0, 0.0)
    rotation = mat_mul(basis(r_forward, r_up), mat_transpose(basis(s_forward, s_up)))
    # Scale by the thinnest axis, not the longest: only the blade was
    # stretched, so a longest-size fit would shrink the grip too.
    thin = 1
    scale = (rhi[thin] - rlo[thin]) / (shi[thin] - slo[thin])
    # Align the grip end (the long-axis end opposite the forward/tip end)
    # with the reference's, and the other two axes by their centres.
    s_grip = slo[axis] if s_forward[axis] > 0 else shi[axis]
    r_grip = rlo[axis] if r_forward[axis] > 0 else rhi[axis]
    grip_point = [0.0, 0.0, 0.0]
    grip_point[axis] = s_grip
    rotated_grip = mat_vec(rotation, tuple(grip_point))
    rotated_centre = mat_vec(rotation, tuple((slo[j] + shi[j]) * 0.5 for j in range(3)))
    offset = [0.0, 0.0, 0.0]
    for i in range(3):
        if i == axis:
            offset[i] = r_grip - rotated_grip[i] * scale
        else:
            offset[i] = (rlo[i] + rhi[i]) * 0.5 - rotated_centre[i] * scale
    return rotation, scale, offset


def blade_faces(verts, faces):
    return {i for i, (corners, _) in enumerate(faces)
            if sum(verts[int(c.split("/")[0]) - 1][BLADE_AXIS] for c in corners) / len(corners) > BLADE_THRESHOLD}


def make_blue_texture(src_png, out_png):
    """Recolour the whole stock picture bright blue, preserving shading.

    The material split selects the blade faces, so the picture does not
    need to know which UV band they use. Luminance is kept as a blue
    ramp, and alpha is preserved.
    """
    from PIL import Image

    im = Image.open(src_png).convert("RGBA")
    px = im.load()
    w, h = im.size
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            lum = (r + g + b) / 3.0 / 255.0
            px[x, y] = (round(40 + 40 * lum), round(150 + 60 * lum), 255, a)
    im.save(out_png)


def material_pictures(mtl_lines):
    pairs = []
    current = None
    for line in mtl_lines:
        if line.startswith("newmtl "):
            current = line[7:].strip()
        elif line.startswith("map_Kd ") and current:
            pairs.append((current, os.path.basename(line[7:].strip())))
    return pairs


def sub(a, b):
    return tuple(a[i] - b[i] for i in range(3))


def dot(a, b):
    return sum(a[i] * b[i] for i in range(3))


def mean(points):
    return tuple(sum(p[i] for p in points) / len(points) for i in range(3))


def normalize(v):
    length = dot(v, v) ** 0.5
    if length <= 0.0:
        sys.exit("fit-to-n64: the held blade has no guard-to-tip axis")
    return tuple(x / length for x in v)


def held_blade_ratio(pristine_held, edited_held, pristine_view, pristine_faces):
    """Read the blade-length edit from the XBLA held working export.

    The held export and the view export have the same face order. Use the
    same blade/guard boundary as the blue-material cut: the clean edit keeps
    the guard seam fixed and stretches only the blade beyond it.
    """
    length_faces = {i for i, (corners, _) in enumerate(pristine_faces)
                    if sum(pristine_view[int(c.split("/")[0]) - 1][0]
                           for c in corners) / len(corners) > BLADE_THRESHOLD}
    indices = {int(c.split("/")[0]) - 1 for i in length_faces
               for c in pristine_faces[i][0]}
    if not indices:
        sys.exit("fit-to-n64: no held blade vertices for the length ratio")
    guard_z = max(pristine_held[i][2] for i in indices)
    old_tip = min(pristine_held[i][2] for i in indices)
    new_tip = min(edited_held[i][2] for i in indices)
    if guard_z - old_tip <= 0.0 or new_tip >= guard_z:
        sys.exit("fit-to-n64: invalid held blade length edit")
    ratio = (guard_z - new_tip) / (guard_z - old_tip)
    if ratio <= 1.0:
        sys.exit("fit-to-n64: the held blade edit did not lengthen the blade")
    band = max(1.0, (guard_z - old_tip) * 0.1)
    guard = mean([pristine_held[i] for i in indices
                  if pristine_held[i][2] >= guard_z - band])
    return ratio, guard


def flip_held_point(point, guard):
    """Turn a held vertex 180 degrees around the X axis through the guard."""
    return (point[0], 2.0 * guard[1] - point[1], 2.0 * guard[2] - point[2])


def flip_held_normal(normal):
    return (normal[0], -normal[1], -normal[2])


def write_held_pack(lines, ratio, blue_picture, edit_lines, blades, xbla_guard):
    """Write both held poses: node0 is N64, node1 is the XBLA edit.

    Both poses are stretched (node0) or taken as edited (node1), then turned
    180 degrees around the X axis through their own guard centre, so the
    blade points up in the hand instead of down in the knife's reverse grip.
    """
    verts, uvs, normals, faces = parse_obj(lines)
    edit_verts, edit_uvs, edit_normals, edit_faces = parse_obj(edit_lines)
    blade_faces = {i for i, (_, material) in enumerate(faces)
                   if material in HELD_BLADE_MATERIALS}
    handle_faces = {i for i, (_, material) in enumerate(faces)
                    if material in HELD_HANDLE_MATERIALS}
    known = HELD_BLADE_MATERIALS | HELD_HANDLE_MATERIALS
    if not blade_faces or not handle_faces or any(material not in known for _, material in faces):
        sys.exit("fit-to-n64: unexpected materials in the N64 held reference")

    blade_vertices = {int(c.split("/")[0]) - 1 for i in blade_faces
                      for c in faces[i][0]}
    handle_vertices = {int(c.split("/")[0]) - 1 for i in handle_faces
                       for c in faces[i][0]}
    if blade_vertices & handle_vertices:
        sys.exit("fit-to-n64: held handle and blade share vertices; refusing to move the grip")

    # The N64 dump duplicates the guard seam. Keep blade-side vertices that
    # share a position with the handle fixed, just as the clean XBLA edit does.
    handle_positions = {tuple(round(x, 3) for x in verts[i]) for i in handle_vertices}
    seam_vertices = {i for i in blade_vertices
                     if tuple(round(x, 3) for x in verts[i]) in handle_positions}

    points = [verts[i] for i in blade_vertices]
    zlo = min(p[2] for p in points)
    zhi = max(p[2] for p in points)
    band = max(1.0, (zhi - zlo) * 0.1)
    guard_points = [p for p in points if p[2] >= zhi - band]
    tip_points = [p for p in points if p[2] <= zlo + band]
    guard = mean(guard_points)
    tip = mean(tip_points)
    axis = normalize(sub(tip, guard))

    # Stretch only the N64 blade, along its own axis. Points at or behind the
    # guard stay fixed, and every N64 handle vertex is copied unchanged. The
    # XBLA group is already edited in its own space. Both groups are then
    # turned around the X axis through their guard centres (see above).
    moved = list(verts)
    for i in blade_vertices:
        if i in seam_vertices:
            continue
        distance = dot(sub(verts[i], guard), axis)
        if distance > 0.0:
            moved[i] = tuple(verts[i][j] + axis[j] * distance * (ratio - 1.0)
                             for j in range(3))
    moved = [flip_held_point(p, guard) for p in moved]
    flipped_edit_verts = [flip_held_point(p, xbla_guard) for p in edit_verts]
    flipped_normals = [flip_held_normal(n) for n in normals]
    flipped_edit_normals = [flip_held_normal(n) for n in edit_normals]

    def colors(source_lines):
        return [line.split()[4:] for line in source_lines if line.startswith("v ")]

    def write_vertices(handle, points, source_lines):
        source_colors = colors(source_lines)
        if len(source_colors) != len(points):
            sys.exit("fit-to-n64: vertex/color count mismatch")
        for p, color in zip(points, source_colors):
            suffix = (" " + " ".join(color)) if color else ""
            handle.write("v %.4f %.4f %.4f%s\n" % (p[0], p[1], p[2], suffix))

    def write_uvs(handle, values):
        for uv in values:
            handle.write("vt %.6f %.6f\n" % (uv[0], uv[1]))

    def write_normals(handle, values):
        for normal in values:
            handle.write("vn %.6f %.6f %.6f\n" % normal)

    def offset_face(corners, vertex_offset, uv_offset, normal_offset):
        result = []
        for corner in corners:
            fields = corner.split("/")
            fields[0] = str(int(fields[0]) + vertex_offset)
            if len(fields) > 1 and fields[1]:
                fields[1] = str(int(fields[1]) + uv_offset)
            if len(fields) > 2 and fields[2]:
                fields[2] = str(int(fields[2]) + normal_offset)
            result.append("/".join(fields))
        return " ".join(result)

    out_obj = os.path.join(PACK, HELD_NAME + ".obj")
    with open(out_obj, "w", encoding="utf-8") as handle:
        handle.write("# Energy Sword held/floor: node0 N64, node1 XBLA\n")
        handle.write("mtllib %s.mtl\n" % HELD_NAME)
        write_vertices(handle, moved, lines)
        write_vertices(handle, flipped_edit_verts, edit_lines)
        write_uvs(handle, uvs)
        write_uvs(handle, edit_uvs)
        write_normals(handle, flipped_normals)
        write_normals(handle, flipped_edit_normals)

        handle.write("g node0\n")
        last_material = None
        for i, (corners, material) in enumerate(faces):
            wanted = "energy_blade" if i in blade_faces else material
            if wanted != last_material:
                handle.write("usemtl %s\n" % wanted)
                last_material = wanted
            handle.write("f " + " ".join(corners) + "\n")

        handle.write("g node1\n")
        last_material = None
        for i, (corners, material) in enumerate(edit_faces):
            wanted = "energy_blade" if i in blades else material
            if wanted != last_material:
                handle.write("usemtl %s\n" % wanted)
                last_material = wanted
            handle.write("f " + offset_face(corners, len(verts), len(uvs), len(normals)) + "\n")

    mtl_lines = read_lines(os.path.join(ROOT, "dumps/PchrknifeZ-n64.mtl"))
    pictures = material_pictures(mtl_lines)
    edit_pictures = material_pictures(read_lines(os.path.join(ROOT, "Energy-Sword-held.mtl")))
    out_mtl = os.path.join(PACK, HELD_NAME + ".mtl")
    with open(out_mtl, "w", encoding="utf-8") as handle:
        handle.write("# Perfect Dark model materials\n")
        for material, picture in pictures:
            if material not in HELD_HANDLE_MATERIALS:
                continue
            src = os.path.join(REPO, "build", "texture-dumps", "pd-n64", picture)
            if not os.path.isfile(src):
                sys.exit(f"fit-to-n64: canonical held picture {src} is missing")
            shutil.copyfile(src, os.path.join(TEXTURES, picture))
            handle.write(f"newmtl {material}\nKd 1 1 1\n")
            handle.write(f"map_Kd textures/{picture}\n\n")
        for material, picture in edit_pictures:
            src = os.path.join(REPO, "build", "texture-dumps", "pd-xbla", picture)
            if not os.path.isfile(src):
                sys.exit(f"fit-to-n64: canonical XBLA held picture {src} is missing")
            shutil.copyfile(src, os.path.join(TEXTURES, picture))
            handle.write(f"newmtl {material}\nKd 1 1 1\n")
            handle.write(f"map_Kd textures/{picture}\n\n")
        handle.write("newmtl energy_blade\nKd 1 1 1\n")
        handle.write(f"map_Kd textures/{blue_picture}\n\n")

    print(f"fit-to-n64: {HELD_NAME}: node0 stock handle and {len(seam_vertices)} seam vertices "
          f"stretched by {ratio:.4f} then turned around the guard, "
          f"{len(blade_faces)} N64 blade faces; node1 XBLA edit turned likewise")


def write_xbla_pack(name, source_stem, blades, blue_picture, flip_guard=None):
    """Write the release-space XBLA copy, skinned by the normal mesh builder.

    The held copy passes flip_guard and is turned 180 degrees around the X
    axis through the guard, like the N64 held pack; the view and LOD copies
    keep the first-person orientation, which is already correct.
    """
    source_obj = os.path.join(ROOT, source_stem + ".obj")
    source_mtl = os.path.join(ROOT, source_stem + ".mtl")
    lines = read_lines(source_obj)
    verts, uvs, normals, faces = parse_obj(lines)
    if not verts or not faces or not any(line.startswith("g part0") for line in lines):
        sys.exit(f"fit-to-n64: {source_stem} is not a part0 working export")

    os.makedirs(XBLATEXTURES, exist_ok=True)
    out_obj = os.path.join(XBLAPACK, name + ".obj")
    with open(out_obj, "w", encoding="utf-8") as handle:
        handle.write(f"mtllib {name}.mtl\n")
        for line in lines:
            if flip_guard is not None and line.startswith("v "):
                fields = line.split()
                point = flip_held_point(tuple(float(x) for x in fields[1:4]), flip_guard)
                rest = (" " + " ".join(fields[4:])) if len(fields) > 4 else ""
                handle.write("v %.4f %.4f %.4f%s\n" % (*point, rest))
            elif flip_guard is not None and line.startswith("vn "):
                fields = line.split()
                normal = flip_held_normal(tuple(float(x) for x in fields[1:4]))
                handle.write("vn %.6f %.6f %.6f\n" % normal)
            elif line.startswith(("v ", "vt ", "vn ")):
                handle.write(line + "\n")
        handle.write("g part0\n")
        last_material = None
        for i, (corners, material) in enumerate(faces):
            wanted = "energy_blade" if i in blades else material
            if wanted != last_material:
                handle.write(f"usemtl {wanted}\n")
                last_material = wanted
            handle.write("f " + " ".join(corners) + "\n")

    pictures = material_pictures(read_lines(source_mtl))
    if len(pictures) != 1:
        sys.exit(f"fit-to-n64: {source_stem}.mtl must have exactly one stock picture")
    material, picture = pictures[0]
    stock_src = os.path.join(REPO, "build", "texture-dumps", "pd-xbla", picture)
    blue_src = os.path.join(TEXTURES, blue_picture)
    if not os.path.isfile(stock_src) or not os.path.isfile(blue_src):
        sys.exit(f"fit-to-n64: missing XBLA picture for {name}")
    shutil.copyfile(stock_src, os.path.join(XBLATEXTURES, picture))
    shutil.copyfile(blue_src, os.path.join(XBLATEXTURES, blue_picture))
    with open(os.path.join(XBLAPACK, name + ".mtl"), "w", encoding="utf-8") as handle:
        handle.write("# Perfect Dark model materials\n")
        handle.write(f"newmtl {material}\nKd 1 1 1\nmap_Kd textures/{picture}\n\n")
        handle.write(f"newmtl energy_blade\nKd 1 1 1\nmap_Kd textures/{blue_picture}\n")
    print(f"fit-to-n64: {name}.obj/.mtl written to xbla/ from {source_stem}")


def main():
    os.makedirs(TEXTURES, exist_ok=True)
    os.makedirs(XBLATEXTURES, exist_ok=True)

    # The blade set and every transform come from the pristine dumps, so
    # editing the working exports cannot move the cut or the grip fit.
    pristine_view_verts, _, _, pristine_view_faces = parse_obj(read_lines(os.path.join(ROOT, "dumps/GknifeZ.obj")))
    blades = blade_faces(pristine_view_verts, pristine_view_faces)
    print(f"fit-to-n64: {len(blades)} blade faces of {len(pristine_view_faces)}")

    transforms = {}
    source_vertex_counts = {}
    source_face_signatures = {}
    for name, stem, source, ref, axis, sign in PARTS:
        source_verts, _, _, source_faces = parse_obj(read_lines(os.path.join(ROOT, source)))
        ref_verts, _, _, _ = parse_obj(read_lines(os.path.join(ROOT, ref)))
        source_vertex_counts[name] = len(source_verts)
        source_face_signatures[name] = [tuple(int(c.split("/")[0]) for c in corners)
                                        for corners, _ in source_faces]
        transforms[name] = fit_transform(source_verts, ref_verts, axis, sign)

    pristine_held_verts, _, _, pristine_held_faces = parse_obj(
        read_lines(os.path.join(ROOT, "dumps/PchrknifeZ.obj")))
    edited_held_lines = read_lines(os.path.join(ROOT, "Energy-Sword-held.obj"))
    edited_held_verts, _, _, edited_held_faces = parse_obj(edited_held_lines)
    held_signature = [tuple(int(c.split("/")[0]) for c in corners)
                      for corners, _ in pristine_held_faces]
    edited_held_signature = [tuple(int(c.split("/")[0]) for c in corners)
                             for corners, _ in edited_held_faces]
    if (source_face_signatures["PdEnergySwordZ"] != held_signature
            or edited_held_signature != held_signature
            or len(edited_held_verts) != len(pristine_held_verts)):
        sys.exit("fit-to-n64: view and held meshes have different face order; "
                 "the shared blade-face indices would be wrong")
    ratio, xbla_guard = held_blade_ratio(pristine_held_verts, edited_held_verts,
                                         pristine_view_verts, pristine_view_faces)
    held_lines = read_lines(os.path.join(ROOT, HELD_REFERENCE))

    # One blue picture per stock picture, generated once. The held export
    # supplies the length ratio and is also preserved as the pack's XBLA group.
    blue_for = {}
    for stem in ("Energy-Sword-view", "Energy-Sword-held"):
        pictures = material_pictures(read_lines(os.path.join(ROOT, stem + ".mtl")))
        if len(pictures) != 1:
            sys.exit(f"fit-to-n64: {stem}.mtl must have exactly one picture for the blade material")
        _, picture = pictures[0]
        if picture in blue_for:
            continue
        src = os.path.join(REPO, "build", "texture-dumps", "pd-xbla", picture)
        if not os.path.isfile(src):
            sys.exit(f"fit-to-n64: canonical picture {src} is missing")
        blue = picture[:-4] + "_blade.png" if picture.endswith(".png") else picture + "_blade"
        make_blue_texture(src, os.path.join(TEXTURES, blue))
        blue_for[picture] = blue
        print(f"fit-to-n64: {picture} -> {blue}")

    for name, stem, source, ref, axis, sign in PARTS:
        src_path = os.path.join(ROOT, stem + ".obj")
        if not os.path.isfile(src_path):
            sys.exit(f"fit-to-n64: {src_path} is missing "
                     "(run export-edited.py and restore-groups.py first)")
        verts, uvs, normals, faces = parse_obj(read_lines(src_path))
        face_signature = [tuple(int(c.split("/")[0]) for c in corners)
                          for corners, _ in faces]
        if len(verts) != source_vertex_counts[name] or face_signature != source_face_signatures[name]:
            sys.exit(f"fit-to-n64: {stem}.obj changed vertex or face order; "
                     "keep the dump's topology and face order")
        rotation, scale, offset = transforms[name]
        print(f"fit-to-n64: {name} scale {scale:.4f} offset {[round(x, 1) for x in offset]} from {source} to {ref}")

        out_obj = os.path.join(PACK, name + ".obj")
        with open(out_obj, "w", encoding="utf-8") as handle:
            handle.write(f"mtllib {name}.mtl\n")
            handle.write("g node0\n")
            for v in verts:
                moved = mat_vec(rotation, v)
                fitted = tuple(moved[i] * scale + offset[i] for i in range(3))
                handle.write("v %.4f %.4f %.4f\n" % fitted)
            for uv in uvs:
                handle.write("vt %.6f %.6f\n" % uv)
            for n in normals:
                handle.write("vn %.6f %.6f %.6f\n" % n)
            last_material = None
            for i, (corners, material) in enumerate(faces):
                wanted = "energy_blade" if i in blades else material
                if wanted != last_material:
                    handle.write(f"usemtl {wanted}\n")
                    last_material = wanted
                handle.write("f " + " ".join(corners) + "\n")

        out_mtl = os.path.join(PACK, name + ".mtl")
        pictures = material_pictures(read_lines(os.path.join(ROOT, stem + ".mtl")))
        with open(out_mtl, "w", encoding="utf-8") as handle:
            handle.write("# Perfect Dark model materials\n")
            for material, picture in pictures:
                handle.write(f"newmtl {material}\nKd 1 1 1\nmap_Kd textures/{picture}\n\n")
                shutil.copyfile(os.path.join(REPO, "build", "texture-dumps", "pd-xbla", picture),
                                os.path.join(TEXTURES, picture))
            handle.write("newmtl energy_blade\nKd 1 1 1\n")
            handle.write(f"map_Kd textures/{blue_for[pictures[0][1]]}\n\n")
        print(f"fit-to-n64: {name}.obj/.mtl, {len(faces)} faces")

    write_held_pack(held_lines, ratio, blue_for["0fa7.png"], edited_held_lines, blades, xbla_guard)
    write_xbla_pack("PdEnergySwordZ", "Energy-Sword-view", blades, blue_for["154d.png"])
    write_xbla_pack("PdEnergySwordChr", "Energy-Sword-held", blades, blue_for["0fa7.png"], xbla_guard)
    write_xbla_pack("PdEnergySwordLod", "Energy-Sword-view", blades, blue_for["154d.png"])


if __name__ == "__main__":
    main()
