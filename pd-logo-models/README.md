# Perfect Dark logo models (title screen)

The four ROM models `titleInitPdLogo` loads (`src/game/title.c:675`), dumped
to OBJ by the port's asset dump (`--dump-assets`, `port/src/assetdump.c`)
from the NTSC-final ROM, at each model's rest pose, one group per list node.
Untextured: the logo is vertex-coloured geometry the renderer twists, lights
and fades per frame (`titleRenderPdLogoModel`, `title.c:919`), so there are
no textures to copy.

| File | ROM file | Game model | Verts / tris | Role in code |
| --- | --- | --- | --- | --- |
| `PnlogoZ.obj` | `PnlogoZ` (file 0x0e0) | `MODEL_NLOGO` | 1888 / 640 | Instantiated with animation; the spinning cube's sides are its toggle parts (`MODELPART_LOGO_*`) |
| `Pnlogo2Z.obj` | `Pnlogo2Z` (file 0x0de) | `MODEL_NLOGO2` | 1400 / 472 | Instantiated with animation; second spin model |
| `PpdtwoZ.obj` | `PpdtwoZ` (file 0x0e5) | `MODEL_PDTWO` | 3198 / 1574 | The "PERFECT DARK" lettering for animation steps 2+; its front-side vertex/colour buffers are copied and manipulated directly (`title.c:805,2142`) |
| `PpdthreeZ.obj` | `PpdthreeZ` (file 0x0e4) | `MODEL_PDTHREE` | 3198 / 1574 | The same lettering for animation step 1: same counts, different mesh (`title.c:2138`) |

`Pnlogo3Z.obj` also exists in the full dump (`build/model-dumps/pd-n64/`)
but this sequence's init does not load it.

Re-dump everything (all models and textures) with the game running
`--dump-assets`; output lands in `build/model-dumps/pd-n64/` and
`build/texture-dumps/pd-n64/`.

## Edited lettering, shipped in `assets/logo/`

`assets/logo/PpdtwoZ.obj` and `PpdthreeZ.obj` (with their `.mtl` files
and the `ID1.png` texture the MTL names) are Blender re-exports of the
dumps above with the text changed to IMPERFECT DARK (an added I). They
live under `assets/` so they travel with the game and are carried by
the assets archive Check for Updates applies; the loader still probes
this folder's `override/` as a fallback. The Blender source
(`override/perfect dark logo coloured.blend`, plus its Autosaves) stays
here as dev material and is not shipped. The port draws the lettering
in place of the ROM models during the logo sequence
(`port/src/titleobj.c`, called from `titleRenderPdLogo`): axes are
un-swapped from Blender's export, colours are borrowed from the nearest
dump vertex when the export carries none, painted faces sample the
MTL texture, and the mesh is drawn rest-pose under the caller's matrix;
the ROM models' vertex morph between their two states is not
replicated. Delete `assets/logo/` and the stock sequence is back
unchanged. This is a port-only path; the ROM files are untouched.
