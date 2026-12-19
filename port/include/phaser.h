#ifndef _IN_PHASER_H
#define _IN_PHASER_H

#include <PR/ultratypes.h>

/**
 * The Phaser's two modes (invitems.c): the heat-driven kill damage and the
 * shield the stun gives back. The killing beam's damage climbs with the
 * weapon's heat - cold it deals its base, two-thirds of the bar doubles it and
 * it stays there. The stun deals its base without scaling and gives what it
 * deals back to the shooter as shield.
 */

// The killing beam's damage multiplier at the current heat: 1 cold (the base),
// 2 at two-thirds of the bar, and capped there.
f32 phaserHeatMult(void);

// Give `damage` back to the shooter as shield, up to a full shield.
void phaserStunShield(f32 damage);

#endif