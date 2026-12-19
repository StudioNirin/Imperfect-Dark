#ifndef _IN_HEAT_H
#define _IN_HEAT_H

#include <PR/ultratypes.h>

/**
 * A weapon's heat (port/src/heat.c), the Phaser's bar. Heat climbs while the
 * trigger is held and falls while it is not; at full the gun overloads - the
 * beam cuts, the bar stays full and the gun unfirable for five seconds, then
 * the heat drains quickly to empty. Keyed by hand and armed per weapon number,
 * so another gun or mode can put the same bar and gate on its own.
 */

// Whether `weaponnum` runs on heat at all (the list lives in heat.c).
bool heatArmed(s32 weaponnum);

// Move this hand's heat one step: up while firing, down while not, and locked
// at full until it drains to empty. Call once a frame per hand.
void heatTick(s32 handnum, s32 weaponnum, bool firing);

// Whether this hand's gun is locked out at full heat.
bool heatLocked(s32 handnum);

// This hand's heat, 0 cool to 1 full, for the bar.
f32 heatGet(s32 handnum);

// Back to cool (a match ending, a switch of gun).
void heatReset(s32 handnum);

#endif