# Energy Sword model working area

Staging area for the Energy Sword's first-person and held/floor meshes. The
base is the combat knife's **XBLA** mesh, edited in Blender and later fitted
to the knife's weapon row, its slash animation and its model aliases. The
held/floor pack carries both the N64 and XBLA held poses so each look keeps
the stock knife's grip. No game code is changed in this folder.
`Energy-Sword.blend` is the working file;
`make-blends.py` regenerates it from the pristine dumps, and refuses to
overwrite an edited file without `-- --force`.

The sword is melee only: it keeps the knife's slash, not its throw, so there
is no thrown-projectile mesh to fit. The held copy is still needed, for the
copy in a body's hand and on the floor.

## What is here

| Part | Working export | Stock dump | Pack groups | Material |
| --- | --- | --- | --- | --- |
| View | `Energy-Sword-view.obj/.mtl` | `dumps/GknifeZ.obj/.mtl` | `node0` | `xbla_154d` |
| Held / floor, XBLA | `Energy-Sword-held.obj/.mtl` | `dumps/PchrknifeZ.obj/.mtl` | `node1` | `xbla_0fa7` |
| Held / floor, N64 | `dumps/PchrknifeZ-n64.obj/.mtl` | `dumps/PchrknifeZ-n64.obj/.mtl` | `node0` | `n64_0323`, `n64_038b` |

`make-blends.py` generated `Energy-Sword.blend` from the dumps and holds one
collection per part: `Energy-Sword view` and `Energy-Sword held`, with objects
`Energy-Sword-view` and `Energy-Sword-held`. Only the view collection is
visible on open; unhide the held collection in the Outliner to work on it (an
object in a hidden collection is skipped by the exporter, so
`export-edited.py` unhides one collection at a time itself). `dumps/` also
holds the N64 reference dumps `GknifeZ-n64.obj`, `GknifelodZ-n64.obj` and
`PchrknifeZ-n64.obj`. The view and LOD fits use the first two; the held N64
`node0` is edited directly from `PchrknifeZ-n64.obj`, leaving its handle
vertices unchanged. The XBLA held edit becomes `node1` without a rigid fit.

There is no separate LOD collection. The XBLA `GknifelodZ` dump
(`dumps/GknifelodZ.obj`, kept here as the record) is geometrically identical
to `GknifeZ`: the same 1500 vertices and 728 faces, differing only in header,
`mtllib` and object name. The LOD reuses the view edit, but is fitted against
the N64 `GknifelodZ` reference because its alias hosts `FILE_GKNIFELOD`.

The view and held meshes have the same 728 faces in different rest spaces:
the view dump has header scale 1000, the held dump header scale 100. Edit
each one in its own space; do not copy vertices between collections.

## Textures

The dump MTLs point at the canonical pictures under
`../../../build/texture-dumps/pd-xbla/` from `dumps/`, so the materials load
without textures being copied here. `154d.png` and `0fa7.png` are the same
PNG bytes under two record names; `restore-groups.py` preserves whichever
record name the dump it is restoring against used. If those files move,
repoint the `map_Kd` lines before opening in Blender: an MTL with a broken
path loads untextured and prints no warning.

## Editing

Open `Energy-Sword.blend`, edit, and export with `export-edited.py`. The safe
edit is to **move vertices without changing the face count, face order or
the `part0` group**. The single group is what the game indexes its group
table by number. The knife has no per-part toggles to preserve:
`gunviscmds_knife` only hides the left hand, and the equip, slash and
change-function animations are gunscripts (`ANIM_GUN_KNIFE_*`), not mesh
parts.

The dump header calls the view and LOD meshes skinned: skinning is not
carried by OBJ, and a replacement is skinned by nearest vertex. A shape edit
is safe; a change that depends on new bones is not. The held mesh is not
marked skinned.

## Bringing an edit back

```bash
blender -b --python models-custom/energy-sword/export-edited.py   # -> work/Energy-Sword-*-raw.obj
cd models-custom/energy-sword
python3 restore-groups.py work/Energy-Sword-view-raw.obj --original "$PWD/dumps/GknifeZ.obj" \
        --mtl "$PWD/dumps/GknifeZ.mtl" --out Energy-Sword-view
python3 restore-groups.py work/Energy-Sword-held-raw.obj --original "$PWD/dumps/PchrknifeZ.obj" \
        --mtl "$PWD/dumps/PchrknifeZ.mtl" --out Energy-Sword-held
```

`export-edited.py` writes the geometry, UVs and normals but not the dump's
group or `usemtl` boundaries, which is what `restore-groups.py` puts back: it
takes the `v`/`vt`/`vn`/`f` lines from the edit and the group and `usemtl`
boundaries from the dump, by face index, and refuses to run if the face
counts differ. For a topology change, re-derive the `part0` boundaries by
hand first. Then run `python3 fit-to-n64.py` from this folder to rebuild
`model-packs/energy-sword/n64/` from the working exports. The script requires
Python 3 and Pillow, and refuses a vertex or face-order change so the
blade-face indices cannot be applied to a different mesh. It writes the N64
held `node0` from the N64 reference and preserves the XBLA held edit as
`node1`; the held edit also supplies the blade-length ratio for `node0`.
The generic `fix-export.py` in `models-custom/` assumes the
GoldenEye Bean groups `node0` / `part1_if1` / `part2` and is not the tool
for these PD meshes.

`work/` is scratch and `Autosaves/` and `*.blend1` are Blender's own; none of
them belong in the repo.

## Into the game

`fit-to-n64.py` writes the N64 fallback packs to `model-packs/energy-sword/n64/`
and the release-space XBLA packs to `model-packs/energy-sword/xbla/`, each as
`PdEnergySwordZ`, `PdEnergySwordChr` and `PdEnergySwordLod`, with pictures
under `textures/`. The view and LOD use a similarity transform derived from the
pristine XBLA and N64 dumps, scaled by the thinnest axis and aligned on the
grip end. The LOD uses `dumps/GknifelodZ-n64.obj`.

The N64 held/floor OBJ has two groups. `node0` is edited from the N64 held
reference: only the separate blade material group is stretched along its
own guard-to-tip axis, then the whole pose is turned 180 degrees around
the X axis through the guard. `node1` is the edited XBLA held mesh, turned
the same way in its own space and retained as a fallback for local
rendering. The XBLA and N64 held dumps have different rest poses, so a
single rigid transform cannot put both grips in the hand. The stock knife is
held in a reverse grip (handle up, blade down); the turn makes the sword a
normal grip (handle in the fist, blade up) in both looks, with the guard
seam preserved under the rigid turn. The normal XBLA path uses the
separate `xbla/` `part0` pack, turned likewise, through the release's
skinned mesh builder, under the same hand matrix as the stock knife. Blade faces are
selected from the pristine view dump (view faces whose mean `x` sits past 150,
at the guard ring, so the blue starts at the hilt) and applied to the held
meshes and LOD by face index. They get the `energy_blade` material, a
bright-blue picture generated from the stock texture while preserving its
shading; each handle keeps its own stock material and picture. Aliases that
share a release slot keep separate release-mesh cache entries, so the sword
and stock knife do not overwrite each other's XBLA mesh.
The pack is embedded at configure time, and `port/src/energysword.c` registers
aliases over `FILE_GKNIFE`, `FILE_PCHRKNIFE` and `FILE_GKNIFELOD` into the
weapon's `hi_model`/`lo_model` and the `MODEL_PD_ENERGYSWORD` state, in the
manner of `port/src/dmr392.c`. The weapon row itself, `WEAPON_ENERGYSWORD`
(0x98) in `src/game/invitems.c`, uses the combat knife's slash and hand
placement, melee only: no throw, no poison, no ammunition, raw damage 4 and
range 70. It hosts itself, so it does not inherit the knife's number-keyed
rules. `--test-energysword` checks the aliases, the row and that the stock
combat knife is untouched.

The Combat Simulator row is `MPWEAPON_ENERGYSWORD` (setup version 25, net
protocol 59), so the sword is selectable in the Weapons page.
