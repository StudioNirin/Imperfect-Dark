# Hunting rifle model working area

Staging area for the hunting rifle's first-person mesh. It holds the **GoldenEye
XBLA** sniper rifle mesh (`ge-xbla/new/gun/sniperrifle`), the same base the
KAR-98's built-in mesh is exported from, here for editing into the hunting
rifle - the scope removed, as a plain hunting rifle. No game code is changed
here. `Hunting-Rifle.blend` is the working file; the mesh it exports is built
into the executable by the build (see the last section).

## What is here

The GE sniper comes as a single view mesh (`G...Z` - the first-person gun; the
GE dump's held mesh (`prop/chrsniperrifle`) is the same body in chr pose, but
with the scope on. The hunting rifle's held/floor and LOD meshes are this
folder's scope-less edit fitted into PD's chr and lod rest spaces by
`make-chr.py` (2026-12-13); before that only the view mesh shipped and the
held alias resolved to the stock sniper's files, so a body held the PD sniper
in third person:

| Part | Working export | Stock dump | Groups |
| --- | --- | --- | --- |
| View | `Hunting-Rifle-view.obj/.mtl` | `dumps/sniperrifle.obj/.mtl` | `part0` |

`make-blends.py` generated `Hunting-Rifle.blend` from the dump and holds one
collection: `Hunting-Rifle view`, with the object `Hunting-Rifle-view` inside,
named so `export-edited.py` can find it.

`dumps/` holds this folder's own copy of the stock mesh, so a round trip can
be checked without running the game's asset dump. That is a snapshot of
`build/model-dumps/ge-xbla/new/gun/sniperrifle.obj`, which the game writes
with `--dump-assets` or the Dump All Assets To Disk menu row; that folder is
not in the repo.

## Textures

The dump MTL points at `build/texture-dumps/ge-xbla/new/gun/sniperrifle/` -
here rewritten to `../../../build/texture-dumps/ge-xbla/new/gun/sniperrifle/`
so the picture resolves from `dumps/`, and `restore-groups.py` repoints the
working exports at the same PNG. There is one canonical set under
`build/texture-dumps/ge-xbla/new/gun/sniperrifle/` and nothing has been copied
into this folder; the pack that ships takes its own copy. If these files move,
repoint the `map_Kd` lines before opening in Blender: an MTL with a broken path
loads untextured and prints no warning.

## Editing

Open `Hunting-Rifle.blend`, edit, and export a new OBJ from Blender with UVs,
normals and materials. The GE sniper is a single `part0` group - the scope is
part of the body, not a separate group - so removing the scope is a vertex
edit inside part0. The safe edit is to **move vertices without changing the
face count, face order or part groups**. The `g part0` line names the model's
part and the game indexes its group table by number, so a part that loses its
group stops behaving as that part.

The dump header calls this a skinned mesh: skinning is not carried by OBJ, and
a replacement is skinned by nearest vertex. A shape edit is safe; a change
that depends on new bones is not.

## Bringing an edit back

```bash
blender -b --python models-custom/hunting-rifle/export-edited.py   # -> work/Hunting-Rifle-view-raw.obj
cd models-custom/hunting-rifle
python3 restore-groups.py work/Hunting-Rifle-view-raw.obj --original "$PWD/dumps/sniperrifle.obj" \
        --mtl "$PWD/dumps/sniperrifle.mtl" --textures ../../build/texture-dumps/ge-xbla/new/gun/sniperrifle --out Hunting-Rifle-view
```

`export-edited.py` writes the geometry, UVs and normals but not the dump's
group or `usemtl` boundaries, which is what `restore-groups.py` puts back: it
takes the `v`/`vt`/`vn`/`f` lines from the edit and the group and `usemtl`
boundaries from the dump, by face index, and refuses to run if the face counts
differ. For a topology change (a scope-removed edit that deletes faces), the
group is a single `part0` for every face - re-derive the boundaries by hand
first, or pass the edited OBJ through `restore-groups.py` with a dump that has
the new face count. The generic `fix-export.py` in `models-custom/` assumes
the GoldenEye Bean groups `node0` / `part1_if1` / `part2` and is not the tool
for these meshes.

`work/` is scratch and `Autosaves/` and `*.blend1` are Blender's own; none of
them belong in the repo.

## Into the game

`make-pack.py` writes the shipped mesh from the working export:

```bash
python3 models-custom/hunting-rifle/make-pack.py
```

It renames the `mtllib` line to its pack name and copies the picture into the
pack's `textures/` folder. The pack lands in `model-packs/hunting-rifle/xbla/`
as `PdHuntingRifleZ`, with the PNG under `textures/`. The build embeds that
folder (`tools/modelpack/embed.py`), so nothing is installed and no model pack
is selected: the weapon's row will register the alias over the sniper's files
and the mesh is served from the compiled-in table, the same way the KAR-98's
is (port/src/gemodels.c). See the KAR-98 section of
`CLAUDE-notes/weapons.md` for the pattern the weapon's row will follow.

`make-chr.py` then fits that shipped view mesh into the held and LOD rest
spaces (`PdHuntingRifleChr`, `PdHuntingRifleLod`) with
`models-custom/fit-to-pd-dump.py`; run it after `make-pack.py` whenever the
view edit changes. The KAR-98's held mesh is the same pattern from the GE
chr dump (`models-custom/kar98/`).