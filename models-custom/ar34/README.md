# AR34 model working area

The AR34 (`Gar34Z`) model as the fork's source of the muzzle flash. Dumped from
`build/model-dumps/pd-xbla/Gar34Z.obj` (the XBLA look, 2,317 vertices / 1,105
faces / 1 material) and `build/model-dumps/pd-n64/Gar34Z.obj` (the N64 mesh,
525 vertices / 320 triangles / 12 materials - the one that carries the flash).
The MTLs point at the canonical pictures under `build/texture-dumps/` the same
way `models-custom/dmr392/` does: `Gar34Z.mtl` at the pd-xbla set, `Gar34Z-n64.mtl`
at the pd-n64 set. If those pictures move, repoint the `map_Kd` lines - an MTL
with a broken path loads untextured and says nothing.

Two different answers to "where is the muzzle flash?":

- **The XBLA dump (`Gar34Z.obj`) does not carry the flash.** The release mesh
  holds only the body (part0) and the two magazines (part1, part2); the flash
  sprites were dropped when the release mesh was built. It is the right file for
  the body and the look.
- **The N64 dump (`Gar34Z-n64.obj`) carries the flash.** Its `node0` group is
  the muzzle-flash group: 16 faces, four sprite quads, four textures
  (`n64_039c`, `n64_039b`, `n64_039e`, `n64_039d`). Those are the sprite meshes
  the game positions at the muzzle when the shot leaves.

To add the flash to the DMR-392, extract the `node0` group (the flash quads and
their 4 textures) from `Gar34Z-n64.obj`, position it at the DMR's muzzle, and
add it to the DMR's `.blend` / working exports. The game draws the flash via
the model's parts (the flash sprites are toggled pieces, not a model-pack
feature), so getting it right means adding the sprites to the model - not just
the mesh - and giving the DMR's row the part visibility that matches.
