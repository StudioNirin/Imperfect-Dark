/**
 * A weapon's heat (port/include/heat.h): the Phaser's bar.
 *
 * Heat climbs while the trigger is held and falls while it is not. At full the
 * gun is locked out - it stops firing - and stays locked until the heat drains
 * all the way to empty, which is the overheat punishment; then it is ready
 * again. Nothing here is read by the simulation and no random number is
 * drawn, so a replay plays the same game with the bar on or off.
 */
#include <ultra64.h>
#include "platform.h"
#include "constants.h"
#include "types.h"
#include "bss.h"
#include "data.h"
#include "heat.h"

#define HEAT_FULL_TICKS  150   // 2.5 s of firing to full
#define HEAT_DRAIN_TICKS 120   // 2 s from full to empty

static f32 s_Heat[2];
static bool s_Locked[2];

bool heatArmed(s32 weaponnum)
{
	return weaponnum == WEAPON_PHASER;
}

void heatTick(s32 handnum, s32 weaponnum, bool firing)
{
	const f32 dt = LVUPDATE60FREAL();

	if (!heatArmed(weaponnum)) {
		s_Heat[handnum] = 0;
		s_Locked[handnum] = false;
		return;
	}

	if (s_Locked[handnum]) {
		// Locked out: draining, and only empty unlocks it
		s_Heat[handnum] -= dt / HEAT_DRAIN_TICKS;

		if (s_Heat[handnum] <= 0) {
			s_Heat[handnum] = 0;
			s_Locked[handnum] = false;
		}
	} else if (firing) {
		s_Heat[handnum] += dt / HEAT_FULL_TICKS;

		if (s_Heat[handnum] >= 1) {
			s_Heat[handnum] = 1;
			s_Locked[handnum] = true;
		}
	} else {
		s_Heat[handnum] -= dt / HEAT_DRAIN_TICKS;

		if (s_Heat[handnum] < 0) {
			s_Heat[handnum] = 0;
		}
	}
}

bool heatLocked(s32 handnum)
{
	return s_Locked[handnum];
}

f32 heatGet(s32 handnum)
{
	return s_Heat[handnum];
}

void heatReset(s32 handnum)
{
	s_Heat[handnum] = 0;
	s_Locked[handnum] = false;
}