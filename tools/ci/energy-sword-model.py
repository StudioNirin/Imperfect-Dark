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


def main():
    root = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[2])
    custom = root / "models-custom" / "energy-sword"
    pack = root / "model-packs" / "energy-sword" / "n64" / "PdEnergySwordChr.obj"
    ref_v, ref_c, ref_f = read_obj(custom / "dumps" / "PchrknifeZ-n64.obj")
    edit_v, edit_c, edit_f = read_obj(custom / "Energy-Sword-held.obj")
    pack_v, pack_c, pack_f = read_obj(pack)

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
    handle_error = max((max(abs(pack_v[i][a] - ref_v[i][a]) for a in range(3)) for i in handle), default=0.0)
    if handle_error > 0.001:
        raise SystemExit(f"FAIL energy-sword-model: N64 handle moved by {handle_error:.6f}")
    if any(pack_c[i] != ref_c[i] for i in handle):
        raise SystemExit("FAIL energy-sword-model: N64 handle vertex colors changed")

    xbla_error = max((max(abs(pack_v[len(ref_v) + i][a] - edit_v[i][a]) for a in range(3))
                      for i in range(len(edit_v))), default=0.0)
    if xbla_error > 0.001:
        raise SystemExit(f"FAIL energy-sword-model: XBLA group differs from its edit by {xbla_error:.6f}")
    if any(pack_c[len(ref_v) + i] != edit_c[i] for i in range(len(edit_v))):
        raise SystemExit("FAIL energy-sword-model: XBLA vertex colors changed")

    actual_node0_blue = {i for i, (g, m, _) in enumerate(pack_f)
                         if g == "node0" and m == "energy_blade"}
    actual_node1_blue = {i - len(ref_f) for i, (g, m, _) in enumerate(pack_f)
                         if g == "node1" and m == "energy_blade"}
    expected_node0_blue = {i for i, (_, m, _) in enumerate(ref_f)
                           if m in {"n64_0639", "n64_063a"}}
    view_v, _, view_f = read_obj(custom / "dumps" / "GknifeZ.obj")
    expected_node1_blue = {i for i, (_, _, corners) in enumerate(view_f)
                           if sum(view_v[v][0] for v in corners) / len(corners) > 150.0}
    if actual_node0_blue != expected_node0_blue:
        raise SystemExit("FAIL energy-sword-model: N64 blade faces changed")
    if actual_node1_blue != expected_node1_blue:
        raise SystemExit("FAIL energy-sword-model: XBLA blade faces changed")

    # The N64 edit may lengthen the blade only along its stock guard-to-tip
    # axis. A rotated or reversed blade is not a grip-preserving edit.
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
    moved = 0
    for i in blade:
        delta = tuple(pack_v[i][a] - ref_v[i][a] for a in range(3))
        along = sum(delta[a] * axis[a] for a in range(3))
        perpendicular = tuple(delta[a] - along * axis[a] for a in range(3))
        if sum(x * x for x in perpendicular) > 0.000004 or along < -0.001:
            raise SystemExit(f"FAIL energy-sword-model: N64 blade vertex {i} left its stock axis")
        if along > 0.001:
            moved += 1
    if not moved:
        raise SystemExit("FAIL energy-sword-model: N64 blade was not lengthened")

    print(f"ok   energy-sword-model: node0 handle fixed ({len(handle)} vertices), "
          f"node1 matches XBLA edit ({len(edit_v)} vertices), exact blue faces and blade axis")


if __name__ == "__main__":
    main()
