/**
 * The Phaser's heat-driven kill damage and its stun's shield (phaser.h,
 * invitems.c, chr.c).
 *
 * The killing beam's damage climbs with the weapon's heat: cold it deals its
 * base, two-thirds of the bar doubles it and it stays there (phaserHeatMult).
 * The stun deals its base without scaling and gives back what it deals, to the
 * shooter, as shield - the coop respawn code moves shield between players the
 * same way (player.c), so the primitives are the game's own.
 *
 * No random number is drawn and the heat is a fixed function of the trigger,
 * so a replay plays the same game.
 */
#include <ultra64.h>
#include "platform.h"
#include "constants.h"
#include "types.h"
#include "bss.h"
#include "data.h"
#include "game/chraction.h"
#include "game/player.h"
#include "heat.h"
#include "phaser.h"

f32 phaserHeatMult(void)
{
	// The Phaser's heat lives in whichever hand holds it; the other hand's bar
	// is kept at zero, so the higher of the two is the Phaser's.
	f32 heat = heatGet(HAND_LEFT);
	f32 other = heatGet(HAND_RIGHT);

	if (other > heat) {
		heat = other;
	}

	// Cold deals the base, and the bar's two-thirds point doubles it
	f32 frac = heat * 1.5f;

	if (frac > 1.0f) {
		frac = 1.0f;
	}

	return 1.0f + frac;
}

void phaserStunShield(f32 damage)
{
	f32 frac = playerGetShieldFrac() + damage * 0.5f / 8.0f; // half the damage dealt, and a full shield is 8 chr units

	if (frac > 1.0f) {
		frac = 1.0f;
	}

	playerSetShieldFrac(frac);
}