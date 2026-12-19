#include <ultra64.h>
#include "constants.h"
#include "types.h"
#include "bss.h"
#include "data.h"
#include "game/chraction.h"
#include "game/mplayer/mplayer.h"
#include "game/spartanshield.h"
#ifndef PLATFORM_N64
#include "geroom.h"
#include "net/net.h"
#endif

/**
 * Halo-style timing, in 60Hz ticks (LVUPDATE60FREAL()'s unit, so PAL is handled
 * by the engine's own frame-rate conversion). Full shield is 8 units.
 */
#define SPARTANSHIELD_DELAY  360.0f // 6 seconds without damage
#define SPARTANSHIELD_REFILL 360.0f // then a further 6 seconds back to full
#define SPARTANSHIELD_MAX    8.0f

/**
 * The flag is a match-wide rule, so it applies to everyone in the match - no
 * per-slot or per-team choice. One-hit-kill deliberately zeroes the shield on
 * every hit and GoldenEye's body armour borrows the same cshield field, so
 * neither is a place for a regenerating shield.
 */
bool spartanshieldIsOn(void)
{
	if (!g_Vars.normmplayerisrunning) {
		return false;
	}

	if ((g_MpSetup.options & MPOPTION_SPARTANSHIELD) == 0) {
		return false;
	}

	if (g_MpSetup.options & MPOPTION_ONEHITKILLS) {
		return false;
	}

#ifndef PLATFORM_N64
	if (geRoomActive()) {
		return false;
	}
#endif

	return true;
}

/**
 * Whether the regenerating shield applies to this chr. Everyone gets it when
 * the match option is ticked. A SpartanSim gets it either way: its whole
 * personality is built on the shield coming back, so ticking the option is
 * not required to field one. The two exclusions still hold for it - a
 * one-hit-kill match and a GoldenEye room deliberately fight a refilling
 * shield - so there it falls back to an ordinary general sim.
 */
bool spartanshieldAppliesTo(struct chrdata *chr)
{
	if (!g_Vars.normmplayerisrunning) {
		return false;
	}

	if (g_MpSetup.options & MPOPTION_ONEHITKILLS) {
		return false;
	}

#ifndef PLATFORM_N64
	if (geRoomActive()) {
		return false;
	}
#endif

	if ((g_MpSetup.options & MPOPTION_SPARTANSHIELD) != 0) {
		return true;
	}

	return chr && chr->aibot && chr->aibot->config
			&& chr->aibot->config->type == BOTTYPE_SPARTAN;
}

static void spartanshieldReset(struct chrdata *chr)
{
	chr->spartanshielddelay = 0;
}

/**
 * Called from chrDamage() for every hit that actually lands, player or sim.
 * A hit on health counts as well as one on the shield: in Halo there is no
 * other layer, and a lull in the fighting means a lull in all damage.
 */
void spartanshieldNoteDamage(struct chrdata *chr)
{
	if (spartanshieldAppliesTo(chr)) {
		chr->spartanshielddelay = SPARTANSHIELD_DELAY;
	}
}

/**
 * True from the first hit until the shield is full again. The HUD uses this
 * to hold the health/shield bar on screen and keep its displayed value moving
 * while the refill is in progress; without it the bar closes on its usual
 * timer and looks frozen even though cshield is climbing.
 */
bool spartanshieldIsRegening(struct chrdata *chr)
{
	return spartanshieldAppliesTo(chr) && !chrIsDead(chr) && chr->cshield < SPARTANSHIELD_MAX;
}

void spartanshieldGrant(struct chrdata *chr)
{
	if (spartanshieldAppliesTo(chr)) {
		chr->cshield = SPARTANSHIELD_MAX;
		spartanshieldReset(chr);
	}
}

/**
 * Deliberately writes cshield directly instead of going through
 * chrSetShield(): that would restart the HUD bar animation and add to the
 * armour-collected stat on every tick of the refill. The bar follows anyway,
 * because HEALTHSHOWMODE_CURRENT reads playerGetShieldFrac() each frame.
 *
 * Damage is host-authoritative in netplay, so regeneration must be too - the
 * shield value is already carried in the world snapshots.
 */
static void spartanshieldTick(struct chrdata *chr)
{
#ifndef PLATFORM_N64
	if (NET_CLIENT) {
		return;
	}
#endif

	if (!spartanshieldAppliesTo(chr) || chrIsDead(chr)) {
		return;
	}

	if (chr->spartanshielddelay > 0) {
		chr->spartanshielddelay -= LVUPDATE60FREAL();

		if (chr->spartanshielddelay < 0) {
			chr->spartanshielddelay = 0;
		}

		return;
	}

	if (chr->cshield < SPARTANSHIELD_MAX) {
		chr->cshield += SPARTANSHIELD_MAX * LVUPDATE60FREAL() / SPARTANSHIELD_REFILL;

		if (chr->cshield > SPARTANSHIELD_MAX) {
			chr->cshield = SPARTANSHIELD_MAX;
		}
	}
}

/**
 * Tick every participant's refill once, from the frame-level tick in lvTick()
 * beside scenarioTick() and under the same host gate.
 *
 * This deliberately does not ride on chrTick(). A local player in their own
 * first-person view never reaches chrTick() at all: playerTickThirdPerson()
 * only calls it when the body drives the player or in third person, so the
 * human's shield never refilled while every simulant's did. One loop over the
 * chr slots here covers players (local, split and remote puppets) and bots
 * alike, exactly once per frame whatever camera each player is looking
 * through.
 */
void spartanshieldTickAll(void)
{
	struct chrdata *chr;
	s32 i;

	if (!g_Vars.normmplayerisrunning) {
		return;
	}

	for (i = 0; i < g_NumChrSlots; i++) {
		chr = &g_ChrSlots[i];

		if (chr->chrnum < 0 || !chr->prop) {
			continue;
		}

		if (chr->prop->type != PROPTYPE_CHR && chr->prop->type != PROPTYPE_PLAYER) {
			continue;
		}

		spartanshieldTick(chr);
	}
}
