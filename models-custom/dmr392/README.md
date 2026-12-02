# DMR-392 model working area

Staging area for the DMR-392's first-person, held and LOD meshes. It holds the
**Perfect Dark XBLA** sniper rifle mesh, whose scope and longer body are the
base the DMR look is edited from. The XBLA mesh is the detailed one: 3,763
vertices / 1,761 triangles for the view, against 734 / 431 in the N64 model.
No game code is changed here. `DMR-392.blend` is the working file; the meshes
it exports are built into the executable by the build (see the last section).

## What is here

The model comes as a view mesh (`G...Z`), a held/floor mesh (`Pchr...Z`) and a
low-detail view mesh (`...lodZ`):

| Part | Working export | Stock dump | Groups |
| --- | --- | --- | --- |
| View | `DMR-392-view.obj/.mtl` | `dumps/GsniperrifleZ.obj/.mtl` | `part0`, `part1`, `part2` |
| Held / floor | `DMR-392-held.obj/.mtl` | `dumps/PchrsniperrifleZ.obj/.mtl` | `part0` |
| LOD | `DMR-392-lod.obj/.mtl` | `dumps/GsniperlodZ.obj/.mtl` | `part0`, `part1`, `part2` |

`make-blends.py` generated `DMR-392.blend` from the dumps and holds one
collection per part: `DMR-392 view`, `DMR-392 held`, `DMR-392 LOD`. The objects
inside are `DMR-392-view`, `DMR-392-held` and `DMR-392-lod`, named so
`export-edited.py` can find them. Only the view collection is visible on open;
unhide another in the Outliner to work on it (an object in a hidden collection
is skipped by the exporter, so `export-edited.py` unhides all three itself).

`dumps/` holds this folder's own copy of the stock meshes, so a round trip can
be checked without running the game's asset dump. Those are snapshots of
`build/model-dumps/pd-xbla/`, which the game writes with `--dump-assets` or the
Dump All Assets To Disk menu row; that folder is not in the repo.

## Textures

The dump MTLs point at `../../texture-dumps/pd-xbla/` relative to the dump
folder. Here that has been rewritten to `../../../build/texture-dumps/pd-xbla/`
so the pictures resolve from `dumps/`, and `restore-groups.py` repoints the
working exports at the same PNGs. There is one canonical set under
`build/texture-dumps/pd-xbla/` and nothing has been copied into this folder;
the pack that ships takes its own copies. If these files move, repoint the
`map_Kd` lines before opening in Blender: an MTL with a broken path loads
untextured and prints no warning.

## Editing

Open `DMR-392.blend`, edit, and export a new OBJ from Blender with UVs,
normals and materials. The safe edit is to **move vertices without changing
the face count, face order or part groups**. The `g part0`, `g part1` lines name
the model's parts and the game indexes its group table by number, so a part that
loses its group stops behaving as that part.

The dump header calls this a skinned mesh: skinning is not carried by OBJ, and a
replacement is skinned by nearest vertex. A shape edit is safe; a change that
depends on new bones is not.

## Bringing an edit back

```bash
blender -b --python models-custom/dmr392/export-edited.py   # -> work/DMR-392-*-raw.obj
cd models-custom/dmr392
python3 restore-groups.py work/DMR-392-view-raw.obj --original "$PWD/dumps/GsniperrifleZ.obj" \
        --mtl "$PWD/dumps/GsniperrifleZ.mtl" --textures ../../build/texture-dumps/pd-xbla --out DMR-392-view
```

and the same for `held` against `dumps/PchrsniperrifleZ.obj` and `lod` against
`dumps/GsniperlodZ.obj`. `export-edited.py` writes the geometry, UVs and normals
but not the dump's group or `usemtl` boundaries, which is what
`restore-groups.py` puts back: it takes the `v`/`vt`/`vn`/`f` lines from the
edit and the group and `usemtl` boundaries from the dump, by face index, and
refuses to run if the face counts differ. For a topology change, re-derive the
group boundaries by hand first. The generic `fix-export.py` in `models-custom/`
assumes the GoldenEye Bean groups `node0` / `part1_if1` / `part2` and is not the
tool for these PD meshes.

`work/` is scratch and `Autosaves/` and `*.blend1` are Blender's own; none of
them belong in the repo.

## Into the game

`make-pack.py` writes the three shipped meshes from the working exports:

```bash
python3 models-custom/dmr392/make-pack.py
```

It renames each `mtllib` line to its pack name and drops one group: the view and
LOD exports carry `part2`, the sniper's **spare magazine**
(`MODELPART_SNIPERRIFLE_MAGAZINE2`, 0x29) parked off to the side of the body.
The weapon's row hides that part (`invpartvisibility_sniperrifle`,
`gunviscmds_sniperrifle`) and the reload animation shows it for a moment, but a
pack mesh has no per-part toggle: the release's own meshes get their toggled
pieces from `xblamesh.c`, while a pack's file is drawn group by group and the
runtime part visibility the N64 models switch (`hand->unk0a6c`) is never read on
that path. Left in, it drew the whole time - the magazine floating beside the
gun. The group's faces go, and then the vertices, UVs and normals nothing else
uses, because the pack loader measures a model's bbox from the OBJ's vertices
and a dropped group left behind would still stretch the box out to where the
magazine floats (a dropped gun's falling tick reads that box).

The `.blend` and the working exports keep `part2`; only the shipped pack drops
it, so an engine fix that switches pack parts again would only have to stop
calling this. The pack lands in `model-packs/dmr392/xbla/` as `PdDmr392Z`,
`PdDmr392Chr` and `PdDmr392Lod`, with the two PNGs under `textures/`. The build
embeds that folder (`tools/modelpack/embed.py`), so nothing is installed and no
model pack is selected: `port/src/dmr392.c` registers the aliases over the
sniper's files and the meshes are served from the compiled-in table. See the
DMR-392 section of `CLAUDE-notes/weapons.md` for the weapon's row.
