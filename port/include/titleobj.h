#ifndef _IN_TITLEOBJ_H
#define _IN_TITLEOBJ_H

#include <ultra64.h>
#include "types.h"

/**
 * Edited Perfect Dark logo lettering, drawn in place of the ROM models.
 *
 * `assets/logo/PpdtwoZ.obj` and `PpdthreeZ.obj` beside the game (or at
 * the repository root in a dev tree) replace the "PERFECT DARK"
 * lettering models in the title logo sequence: Blender exports of the dumps
 * in `pd-logo-models/`, edited and re-exported. The old
 * `pd-logo-models/override/` location is still probed as a fallback.
 * Axes follow Blender's OBJ export of those dumps (x negated, y/z
 * swapped against the game's), which
 * the loader undoes. Vertex colours the export carries are used as-is;
 * without them each vertex borrows its nearest dump vertex's. Either way
 * they are signed shading vectors on these models, not albedo, and the
 * loader shades them into a steel finish (titleobj.c, shadeNormals).
 *
 * This is a port-only try-out path: the ROM models keep their morph/twist
 * rendering (`titleRenderPdLogoModel`); an override mesh is drawn rest-pose
 * under the caller's matrix, in the steps the ROM lettering would draw.
 * Remove the folder and the stock sequence is back, unchanged.
 */

// Whether at least one override mesh loaded.
s32 titleObjPdTextLoaded(void);

// Draw the lettering (which: 2 = PpdtwoZ, 3 = PpdthreeZ; a missing one falls
// back to the other) under the caller's matrix, as the ROM models draw.
// alpha is the opacity (255 opaque, below that translucent); slideY is a
// mesh-local Y offset added to every vertex before the matrix, for the
// lettering's slow rise during its presenting step.
Gfx *titleObjRenderPdText(Gfx *gdl, s32 which, Mtxf *mtx, s32 alpha, f32 slideY);

// Rebuild the two lettering models' dl parts (FRONTSIDE and its morph
// pair) in memory from the override OBJs, so the stock morph renderer
// and its per-side lights draw them. Called from titleInitPdLogo after
// both models load, before the morph buffers are sized. A model whose
// override is absent or fails to build keeps its ROM parts.
// titleObjModelsRebuilt: whether any model was rebuilt (the rest-pose
// draw above then stands down for the rebuilt ones' steps).
void titleObjApplyToModels(struct modeldef *pdTwo, struct modeldef *pdThree);
s32 titleObjModelsRebuilt(void);

#endif
