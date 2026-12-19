/**
 * A weapon's heat (port/include/heat.h): the Phaser's bar.
 *
 * Heat climbs while the trigger is held and falls while it is not. Releasing
 * the trigger short of full simply drains it back. At full the gun overloads:
 * the beam cuts, the bar stays full and the gun unfirable for a five-second
 * penalty, then the heat drains quickly to empty and the gun is ready again.
 * Nothing here is read by the simulation and no random number is drawn, so a
 * replay plays the same game with the bar on or off.
 */
#include <ultra64.h>
#include "platform.h"
#include "constants.h"
#include "types.h"
#include "bss.h"
#include "data.h"
#include "heat.h"

#define HEAT_FULL_TICKS  150   // 2.5 s of firing to full
#define HEAT_DRAIN_TICKS 120   // 2 s from full to empty when the trigger is released
#define HEAT_OVERLOAD_HOLD_TICKS  300  // 5 s locked at full once the bar overloads
#define HEAT_OVERLOAD_DRAIN_TICKS 60   // ~1 s fast drain after the hold

static f32 s_Heat[2];
static bool s_Locked[2];
static f32 s_Overload[2];  // ticks left locked at full after an overload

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
		s_Overload[handnum] = 0;
		return;
	}

	if (s_Locked[handnum]) {
		if (s_Overload[handnum] > 0) {
			// Overloaded: hold at full, unfirable, for the penalty
			s_Overload[handnum] -= dt;

			if (s_Overload[handnum] < 0) {
				s_Overload[handnum] = 0;
			}

			s_Heat[handnum] = 1;
		} else {
			// The hold is over: drain quickly to empty, then unlock
			s_Heat[handnum] -= dt / HEAT_OVERLOAD_DRAIN_TICKS;

			if (s_Heat[handnum] <= 0) {
				s_Heat[handnum] = 0;
				s_Locked[handnum] = false;
			}
		}
	} else if (firing) {
		s_Heat[handnum] += dt / HEAT_FULL_TICKS;

		if (s_Heat[handnum] >= 1) {
			s_Heat[handnum] = 1;
			s_Locked[handnum] = true;
			s_Overload[handnum] = HEAT_OVERLOAD_HOLD_TICKS;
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
	s_Overload[handnum] = 0;
}