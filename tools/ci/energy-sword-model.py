#!/usr/bin/env python3
"""Check the Energy Sword held/floor pack's two rest spaces and stock grips."""

from pathlib import Path
import sys


def read_obj(path):
    vertices = []
    colors = []
    faces = []
    group = ""
    material = ""
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "v":
            vertices.append(tuple(float(x) for x in fields[1:4]))
            colors.append(tuple(fields[4:]))
        elif fields[0] == "g":
            group = fields[1]
        elif fields[0] == "usemtl":
            material = fields[1]
        elif fields[0] == "f":
            corners = [int(corner.split("/")[0]) - 1 for corner in fields[1:]]
            faces.append((group, material, corners))
    return vertices, colors, faces


def face_vertices(faces, group=None, materials=None):
    result = set()
    for face_group, material, corners in faces:
        if group is not None and face_group != group:
            continue
        if materials is not None and material not in materials:
            continue
        result.update(corners)
    return result


def check_clean_edit(name, pristine, edited, faces, blade_faces, axis):
    """Require a guard-anchored stretch, not a translated or distorted blade."""
    pristine_v, _, _ = pristine
    edited_v, _, _ = edited
    if len(pristine_v) != len(edited_v):
        raise SystemExit(f"FAIL energy-sword-model: {name} vertex count changed")
    blade_vertices = {v for face in blade_faces for v in faces[face][2]}
    other_vertices = {v for face in range(len(faces)) if face not in blade_faces
                      for v in faces[face][2]}
    other_positions = {tuple(round(x, 3) for x in pristine_v[v]) for v in other_vertices}
    shared_positions = {tuple(round(x, 3) for x in pristine_v[v]) for v in blade_vertices}
    shared_positions &= other_positions
    guard = (min(pristine_v[v][axis] for v in blade_vertices) if axis == 0
             else max(pristine_v[v][axis] for v in blade_vertices))
    direction = 1 if axis == 0 else -1
    old_tip = (max if direction > 0 else min)(pristine_v[v][axis] for v in blade_vertices)
    new_tip = (max if direction > 0 else min)(edited_v[v][axis] for v in blade_vertices)
    ratio = (new_tip - guard) / (old_tip - guard)
    if ratio <= 1.0:
        raise SystemExit(f"FAIL energy-sword-model: {name} blade was not lengthened")
    for i, (before, after) in enumerate(zip(pristine_v, edited_v)):
        position = tuple(round(x, 3) for x in before)
        movable = i in blade_vertices and position not in shared_positions
        if not movable:
            if max(abs(after[a] - before[a]) for a in range(3)) > 0.001:
                raise SystemExit(f"FAIL energy-sword-model: {name} handle/seam vertex {i} moved")
            continue
        if any(abs(after[a] - before[a]) > 0.001 for a in range(3) if a != axis):
            raise SystemExit(f"FAIL energy-sword-model: {name} blade vertex {i} left its axis")
        expected = guard + (before[axis] - guard) * ratio
        if abs(after[axis] - expected) > 0.002:
            raise SystemExit(f"FAIL energy-sword-model: {name} blade vertex {i} is not a guard-anchored stretch")
    print(f"ok   energy-sword-model: {name} clean blade stretch, ratio {ratio:.6f}, seam fixed")


def flip_held(point, guard):
    """Turn a held vertex 180 degrees around the X axis through the guard."""
    return (point[0], 2.0 * guard[1] - point[1], 2.0 * guard[2] - point[2])


def check_xbla_pack(root, name, edited, blade_faces, flip_guard=None):
    """The release-space pack is the edited mesh, with only the blade recoloured.

    The held copy (flip_guard given) is also turned 180 degrees around the X
    axis through the guard, like the N64 held pack.
    """
    pack_v, _, pack_f = read_obj(root / "model-packs" / "energy-sword" / "xbla" / (name + ".obj"))
    edit_v, _, edit_f = edited
    if len(pack_v) != len(edit_v):
        raise SystemExit(f"FAIL energy-sword-model: {name} XBLA vertex count changed")
    if {g for g, _, _ in pack_f} != {"part0"}:
        raise SystemExit(f"FAIL energy-sword-model: {name} XBLA pack is not one part0 group")
    for i, (before, after) in enumerate(zip(edit_v, pack_v)):
        expected = flip_held(before, flip_guard) if flip_guard else before
        if max(abs(after[a] - expected[a]) for a in range(3)) > 0.001:
            raise SystemExit(f"FAIL energy-sword-model: {name} XBLA vertex {i} moved")
    actual_blue = {i for i, (_, material, _) in enumerate(pack_f) if material == "energy_blade"}
    if actual_blue != blade_faces:
        raise SystemExit(f"FAIL energy-sword-model: {name} XBLA blue faces changed")
    for i, (_, material, _) in enumerate(pack_f):
        expected = "energy_blade" if i in blade_faces else edit_f[i][1]
        if material != expected:
            raise SystemExit(f"FAIL energy-sword-model: {name} XBLA material {i} changed")
    print(f"ok   energy-sword-model: {name} separate XBLA pack preserves the edit and blue blade")


def main():
    root = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[2])
    custom = root / "models-custom" / "energy-sword"
    pack = root / "model-packs" / "energy-sword" / "n64" / "PdEnergySwordChr.obj"
    ref_v, ref_c, ref_f = read_obj(custom / "dumps" / "PchrknifeZ-n64.obj")
    edit_v, edit_c, edit_f = read_obj(custom / "Energy-Sword-held.obj")
    pack_v, pack_c, pack_f = read_obj(pack)
    view_pristine = read_obj(custom / "dumps" / "GknifeZ.obj")
    held_pristine = read_obj(custom / "dumps" / "PchrknifeZ.obj")
    view_edited = read_obj(custom / "Energy-Sword-view.obj")
    held_edited = read_obj(custom / "Energy-Sword-held.obj")
    blade_face_indices = {
        i for i, (_, _, corners) in enumerate(view_pristine[2])
        if sum(view_pristine[0][v][0] for v in corners) / len(corners) > 150.0
    }
    check_clean_edit("view", view_pristine, view_edited, view_pristine[2], blade_face_indices, 0)
    check_clean_edit("held", held_pristine, held_edited, held_pristine[2], blade_face_indices, 2)

    # The held poses are turned 180 degrees around the X axis through their
    # guard centres, so the blade points up in the hand (normal sword grip)
    # rather than down in the knife's reverse grip. Compute both centres and
    # the blade-length ratio exactly as fit-to-n64.py does.
    held_blade_vertices = {v for face in blade_face_indices
                           for v in held_pristine[2][face][2]}
    xguard_z = max(held_pristine[0][v][2] for v in held_blade_vertices)
    xtip_z = min(held_pristine[0][v][2] for v in held_blade_vertices)
    xband = max(1.0, (xguard_z - xtip_z) * 0.1)
    xguard_pts = [held_pristine[0][v] for v in held_blade_vertices
                  if held_pristine[0][v][2] >= xguard_z - xband]
    xbla_guard = tuple(sum(p[a] for p in xguard_pts) / len(xguard_pts) for a in range(3))
    new_tip_z = min(edit_v[v][2] for v in held_blade_vertices)
    ratio = (xguard_z - new_tip_z) / (xguard_z - xtip_z)

    check_xbla_pack(root, "PdEnergySwordZ", view_edited, blade_face_indices)
    check_xbla_pack(root, "PdEnergySwordChr", held_edited, blade_face_indices, xbla_guard)
    check_xbla_pack(root, "PdEnergySwordLod", view_edited, blade_face_indices)

    if len(pack_v) != len(ref_v) + len(edit_v):
        raise SystemExit("FAIL energy-sword-model: held vertex count is not N64 plus XBLA")
    if {g for g, _, _ in pack_f} != {"node0", "node1"}:
        raise SystemExit("FAIL energy-sword-model: expected node0 and node1")
    if sum(g == "node0" for g, _, _ in pack_f) != len(ref_f):
        raise SystemExit("FAIL energy-sword-model: node0 face count changed")
    if sum(g == "node1" for g, _, _ in pack_f) != len(edit_f):
        raise SystemExit("FAIL energy-sword-model: node1 face count changed")

    handle = face_vertices(ref_f, materials={"n64_0323", "n64_038b"})
    blade = face_vertices(ref_f, materials={"n64_0639", "n64_063a"})
    if handle & blade:
        raise SystemExit("FAIL energy-sword-model: reference handle and blade share vertices")
    if any(pack_c[i] != ref_c[i] for i in handle):
        raise SystemExit("FAIL energy-sword-model: N64 handle vertex colors changed")
    if any(pack_c[len(ref_v) + i] != edit_c[i] for i in range(len(edit_v))):
        raise SystemExit("FAIL energy-sword-model: XBLA vertex colors changed")

    # Expected node0: stretch the N64 blade along its stock guard-to-tip axis
    # (guard seam fixed), then turn the whole pose around the X axis through
    # the guard. Expected node1: the XBLA edit turned likewise in its space.
    points = [ref_v[i] for i in blade]
    zlo = min(p[2] for p in points)
    zhi = max(p[2] for p in points)
    band = max(1.0, (zhi - zlo) * 0.1)
    guard_points = [p for p in points if p[2] >= zhi - band]
    tip_points = [p for p in points if p[2] <= zlo + band]
    guard = tuple(sum(p[a] for p in guard_points) / len(guard_points) for a in range(3))
    tip = tuple(sum(p[a] for p in tip_points) / len(tip_points) for a in range(3))
    axis = tuple(tip[a] - guard[a] for a in range(3))
    length = sum(x * x for x in axis) ** 0.5
    if length <= 0.0:
        raise SystemExit("FAIL energy-sword-model: stock blade has no axis")
    axis = tuple(x / length for x in axis)
    handle_positions = {tuple(round(x, 3) for x in ref_v[i]) for i in handle}
    seam = {i for i in blade if tuple(round(x, 3) for x in ref_v[i]) in handle_positions}
    expected0 = list(ref_v)
    for i in blade:
        if i in seam:
            continue
        dist = sum((ref_v[i][a] - guard[a]) * axis[a] for a in range(3))
        if dist > 0.0:
            expected0[i] = tuple(ref_v[i][a] + axis[a] * dist * (ratio - 1.0) for a in range(3))
    expected0 = [flip_held(p, guard) for p in expected0]
    node0_error = max((max(abs(pack_v[i][a] - expected0[i][a]) for a in range(3))
                       for i in range(len(ref_v))), default=0.0)
    if node0_error > 0.002:
        raise SystemExit(f"FAIL energy-sword-model: N64 held pose differs from stretched-and-turned reference by {node0_error:.6f}")

    expected1 = [flip_held(p, xbla_guard) for p in edit_v]
    xbla_error = max((max(abs(pack_v[len(ref_v) + i][a] - expected1[i][a]) for a in range(3))
                      for i in range(len(edit_v))), default=0.0)
    if xbla_error > 0.002:
        raise SystemExit(f"FAIL energy-sword-model: XBLA group differs from turned edit by {xbla_error:.6f}")

    actual_node0_blue = {i for i, (g, m, _) in enumerate(pack_f)
                         if g == "node0" and m == "energy_blade"}
    actual_node1_blue = {i - len(ref_f) for i, (g, m, _) in enumerate(pack_f)
                         if g == "node1" and m == "energy_blade"}
    expected_node0_blue = {i for i, (_, m, _) in enumerate(ref_f)
                           if m in {"n64_0639", "n64_063a"}}
    view_v, _, view_f = view_pristine
    expected_node1_blue = {i for i, (_, _, corners) in enumerate(view_f)
                           if sum(view_v[v][0] for v in corners) / len(corners) > 150.0}
    if actual_node0_blue != expected_node0_blue:
        raise SystemExit("FAIL energy-sword-model: N64 blade faces changed")
    if actual_node1_blue != expected_node1_blue:
        raise SystemExit("FAIL energy-sword-model: XBLA blade faces changed")

    print(f"ok   energy-sword-model: node0 stretched-and-turned reference matches, "
          f"node1 matches turned XBLA edit ({len(edit_v)} vertices), exact blue faces")


if __name__ == "__main__":
    main()
