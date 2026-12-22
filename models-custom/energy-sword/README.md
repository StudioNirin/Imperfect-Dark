# Energy Sword model working area

Staging area for the Energy Sword's first-person and held/floor meshes. The
base is the combat knife's **XBLA** mesh, edited in Blender and later fitted
to the knife's weapon row, its slash animation and its model aliases. No game
code is changed in this folder. `Energy-Sword.blend` is the working file;
`make-blends.py` regenerates it from the pristine dumps, and refuses to
overwrite an edited file without `-- --force`.

The sword is melee only: it keeps the knife's slash, not its throw, so there
is no thrown-projectile mesh to fit. The held copy is still needed, for the
copy in a body's hand and on the floor.

## What is here

| Part | Working export | Stock dump | Groups | Material |
| --- | --- | --- | --- | --- |
| View | `Energy-Sword-view.obj/.mtl` | `dumps/GknifeZ.obj/.mtl` | `part0` | `xbla_154d` |
| Held / floor | `Energy-Sword-held.obj/.mtl` | `dumps/PchrknifeZ.obj/.mtl` | `part0` | `xbla_0fa7` |

`make-blends.py` generated `Energy-Sword.blend` from the dumps and holds one
collection per part: `Energy-Sword view` and `Energy-Sword held`, with objects
`Energy-Sword-view` and `Energy-Sword-held`. Only the view collection is
visible on open; unhide the held collection in the Outliner to work on it (an
object in a hidden collection is skipped by the exporter, so
`export-edited.py` unhides one collection at a time itself).

There is no LOD collection. The XBLA `GknifelodZ` dump (`dumps/GknifelodZ.obj`,
kept here as the record) is geometrically identical to `GknifeZ`: the same
1500 vertices and 728 faces, differing only in header, `mtllib` and object
name. The LOD reuses the view edit.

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
hand first. The generic `fix-export.py` in `models-custom/` assumes the
GoldenEye Bean groups `node0` / `part1_if1` / `part2` and is not the tool
for these PD meshes.

`work/` is scratch and `Autosaves/` and `*.blend1` are Blender's own; none of
them belong in the repo.

## Into the game

Not done yet. The next step after the shape is settled is a `make-pack.py`
in the DMR-392 pattern, writing `model-packs/energy-sword/xbla/` as
`PdEnergySwordZ`, `PdEnergySwordChr` and `PdEnergySwordLod` (the LOD from the
view export), plus a weapon row, a `MODEL_PD_ENERGYSWORD` state and a
`port/src/energysword.c` alias refresh over `FILE_GKNIFE`, `FILE_PCHRSNIFE`
and `FILE_GKNIFELOD`, in the manner of `port/src/dmr392.c`. Until then the
XBLA-only sword leaves the N64 look drawing the stock knife.
