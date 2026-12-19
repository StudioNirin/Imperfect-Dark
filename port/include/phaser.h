#ifndef _IN_PHASER_H
#define _IN_PHASER_H

#include <PR/ultratypes.h>
#include <ultra64.h>

/**
 * The Phaser (invitems.c): the heat-driven kill damage, the shield the stun
 * gives back, and the reflection both beams share. The killing beam's damage
 * climbs with the weapon's heat; the stun deals its base and returns it as
 * shield. Either beam that strikes a wall or prop bounces off it (a chr absorbs
 * it, damaged), each reflection dealing three-quarters of the last.
 */

// The killing beam's damage multiplier at the current heat: 1 cold (the base),
// 2 at two-thirds of the bar, and capped there.
f32 phaserHeatMult(void);

// Give `damage` back to the shooter as shield, up to a full shield.
void phaserStunShield(f32 damage);

// Reflection. phaserReflectBeam runs the bounce pass from a beam's `origin`
// along `dir`, damaging what the reflections strike and recording their
// segments; phaserReflectRender draws those segments and phaserReflectClear
// empties them. `aprop` is the shooter, for the kill feed.
void phaserReflectClear(void);
Gfx *phaserReflectRender(Gfx *gdl);
void phaserReflectBeam(struct coord *origin, struct coord *dir, struct gset *gset,
		struct prop *aprop, u8 colourmode);

#endif