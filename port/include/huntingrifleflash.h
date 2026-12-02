#ifndef _IN_HUNTINGRIFLEFLASH_H
#define _IN_HUNTINGRIFLEFLASH_H

#ifdef __cplusplus
extern "C" {
#endif

struct hand;
struct modelrenderdata;

/**
 * Draw the hunting rifle's muzzle flash this frame: a starburst radiating
 * outward from the muzzle while the hand's flash is on - the same moment the
 * model flash would fire (hand->flashon), gated to the hunting rifle.
 *
 * The flash is the one thing the model cannot bring: the hunting rifle wears
 * the sniper rifle's model, whose part list carries none of the muzzle-flash
 * toggles and sprite positions the game's flash path reads. This draws it
 * instead, in the hand's render stream, in the same frame the gun draws.
 *
 * The flame is drawn in code: a camera-facing burst of spikes (a fan of
 * triangles) centred on the mesh-space muzzle tip, coloured from a hot
 * white-yellow centre to deep orange-red tips - a stand-in for the model's
 * star gunfire, not the model's own flash.
 */
void huntingrifleFlashRender(struct hand *hand, struct modelrenderdata *renderdata);

#ifdef __cplusplus
}
#endif

#endif