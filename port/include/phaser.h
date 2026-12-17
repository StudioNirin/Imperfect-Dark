#ifndef _IN_PHASER_H
#define _IN_PHASER_H

#include <PR/ultratypes.h>

/**
 * The Phaser's two modes (invitems.c): the ramp on its beam and the shield the
 * stunning one gives back. The killing beam builds the longer it stays on the
 * one target - a second on target doubles its damage - and moving to another
 * target, or a gap between hits, drops it back. The stun is the same ramp at
 * half damage and gives what it deals back to the shooter as shield.
 */

// The damage multiplier the ramp is at for a hit on `target` this tick: 1 at
// the first tick on a target, climbing to 2 after PHASER_RAMP_TICKS of them.
f32 phaserRampMult(struct prop *target);

// The ramp back to nothing (a match ending, a switch of gun).
void phaserRampReset(void);

// Give `damage` back to the shooter as shield, up to a full shield.
void phaserStunShield(f32 damage);

#endif