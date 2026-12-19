/**
 * The Phaser's ramp and its stun's shield (port/include/phaser.h, invitems.c).
 *
 * The killing beam is a stream like the Laser's, but its damage builds the
 * longer the beam stays on the one target: a second of unbroken hits doubles
 * it (0.1 a tick to 0.2), and a different target or a gap of a few ticks
 * between hits drops it back to the bottom. The stun runs the same ramp at
 * half the damage and gives back what it deals, to the shooter, as shield -
 * the coop respawn code moves shield between players the same way
 * (player.c), so the primitives are the game's own.
 *
 * Drawing and damage only: nothing here is read by the simulation, and no
 * random number is drawn, so a replay plays the same game with it on or off.
 */
#include <ultra64.h>
#include "platform.h"
#include "constants.h"
#include "types.h"
#include "bss.h"
#include "data.h"
#include "game/chraction.h"
#include "game/player.h"
#include "phaser.h"

#define PHASER_RAMP_TICKS 60   // a second on target to reach the peak
#define PHASER_GAP_TICKS  4    // a gap this wide between hits drops the ramp

static struct prop *s_Target = NULL;  // the target the ramp is on
static s32 s_Ticks = 0;               // unbroken hits on it so far
static s32 s_LastTick = -1;           // the tick of the last hit

f32 phaserRampMult(struct prop *target)
{
	const s32 now = g_Vars.lvframe60;

	if (target != s_Target || (s_LastTick >= 0 && now - s_LastTick > PHASER_GAP_TICKS)) {
		s_Target = target;
		s_Ticks = 0;
	} else if (s_Ticks < PHASER_RAMP_TICKS) {
		s_Ticks++;
	}

	s_LastTick = now;

	return 1.0f + (f32)s_Ticks / (f32)PHASER_RAMP_TICKS;
}

void phaserRampReset(void)
{
	s_Target = NULL;
	s_Ticks = 0;
	s_LastTick = -1;
}

void phaserStunShield(f32 damage)
{
	f32 frac = playerGetShieldFrac() + damage * 0.5f / 8.0f; // half the damage dealt, and a full shield is 8 chr units

	if (frac > 1.0f) {
		frac = 1.0f;
	}

	playerSetShieldFrac(frac);
}