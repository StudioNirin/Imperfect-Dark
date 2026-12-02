#ifndef _IN_DMR392FLASH_H
#define _IN_DMR392FLASH_H

#ifdef __cplusplus
extern "C" {
#endif

struct hand;
struct modelrenderdata;

/**
 * Draw the DMR-392's muzzle flash this frame: a starburst radiating outward
 * from the muzzle tip, flickering, while the hand's flash is on - the same
 * moment the model flash would fire (hand->flashon), gated to the DMR-392 so
 * no other gun is affected.
 *
 * The flash is the one thing the model cannot bring: the DMR wears the sniper
 * rifle's model, whose part list carries none of the muzzle-flash toggles and
 * sprite positions the game's flash path reads, so no flag or pack edit can
 * turn one on. This draws it instead, directly in the hand's render stream,
 * in the same frame the gun draws.
 *
 * The flame is drawn in code: a screen-parallel burst of spikes (a fan of
 * triangles radiating outward from a hot centre vertex), centred on the
 * mesh-space muzzle tip and drawn past the tip, with vertex colours going
 * from white-yellow at the centre through amber to deep orange-red at the
 * tips - a stand-in for the model's star gunfire, not the model's own flash.
 * The mesh is rest-shifted by the pack builder before it draws, so the
 * muzzle constants are taken back through the same offset the builder
 * subtracts (at draw time, not as a pre-baked constant), and the burst rides
 * the gun's own matrix, so it tracks the recoil pose.
 */
void dmr392FlashRender(struct hand *hand, struct modelrenderdata *renderdata);

#ifdef __cplusplus
}
#endif

#endif
