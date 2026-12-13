# KAR-98 model working area

The KAR-98's held/floor mesh: GoldenEye XBLA's `prop/chrsniperrifle`
(same 3550-triangle body as its view mesh, in chr pose/units), fitted
into Perfect Dark's `PchrsniperrifleZ` rest space. Until 2026-12-13 the
pack's Chr file was a verbatim dump of PD's own `PchrsniperrifleZ`, so a
body held the stock PD sniper in third person.

`dumps/` holds the GE chr source (a snapshot of the game's asset dump,
`build/model-dumps/ge-xbla/new/prop/chrsniperrifle` - that folder is not
in the repo). `make-pack.py` fits it with
`models-custom/fit-to-pd-dump.py` (preset `gechr`) against the PD chr
reference dump and writes `model-packs/kar98/xbla/PdKar98Chr.obj/.mtl`.
The texture is the same picture the view mesh already ships
(`00_0x0E677A65.png`, byte-identical in both dumps).

The hunting rifle's held/LOD meshes are the same pattern from its edited
view mesh (`models-custom/hunting-rifle/make-chr.py`); the DB-Shotgun's
Blender fit (`models-custom/db-shotgun/fit-to-pd.py`) is the reference
the whole approach follows.
