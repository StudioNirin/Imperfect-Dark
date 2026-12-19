/**
 * Juggernaut
 *
 * One Juggernaut at a time: a random living seat starts as it, and the only
 * way to hold it is to kill the current one - the kill hands the role (with
 * its kit) to the killer and scores nothing. Only the Juggernaut scores: a
 * kill it makes is 1 point to it, and nobody else's kills count. The
 * Juggernaut carries full health, a Spartan shield that refills after a lull
 * in the fighting (twice spartanshield.c's refill time, run for the Juggernaut
 * only - the match-wide option already covers everyone when it is on), a speed
 * boost, and their own guns with the ammunition refilled. A death that is not
 * a kill (a suicide, the environment) passes the role to a random living seat
 * other than the one that just died.
 *
 * Everything is host-authoritative. A net client only renders the state
 * published in the NETSCEN block (see netscen.c's JUGG_WHO offset), the same
 * way Gun Game publishes its ladder; the scores ride the generic per-slot
 * numpoints channel (OFF_POINTS), as Capture the Case's do.
 */

#include <string.h>
#ifndef PLATFORM_N64
#include "system.h"
#endif
#include "game/bot.h"
#include "game/botinv.h"
#include "game/botact.h"
#include "game/chr.h"
#include "game/player.h"
#include "game/mplayer/mplayer.h"
#include "game/game_0b0fd0.h"
#include "game/hudmsg.h"
#include "game/radar.h"
#include "game/spartanshield.h"
#include "game/bondgun.h"
#include "lib/rng.h"
#include "data.h"

extern struct menudialogdef g_ExtGameOptionsMenuDialog;

// The Juggernaut's own numbers. The shield is spartanshield.c's shape - a
// lull, then a refill - run here only while the match-wide option is off,
// and slower: twice the refill time, so the holder cannot hide behind it as
// long as everyone else's (2026-12-19 playtest). The speed boost is
// JUGGERNAUT_SPEED_MULT in constants.h, beside the sprint's and the
// infected's.
#define JUGGERNAUT_KILLPOINTS    1
#define JUGGERNAUT_SHIELDDELAY   360.0f
#define JUGGERNAUT_SHIELDREFILL  720.0f
#define JUGGERNAUT_SHIELDMAX     8.0f

#ifndef PLATFORM_N64
// Published by the host: the Juggernaut's slot on this machine's chr order
// (-1 = none). The client reads it and mirrors its own seat's kit from it.
s8 g_JuggNetWho = -1;
bool g_JuggNetBlockSeen = false;
#endif

static bool juggernautOutOfPlay(s32 index)
{
#ifndef PLATFORM_N64
	if (index >= 0 && index < PLAYERCOUNT() && netPlayerOutOfPlay(index)) {
		return true;
	}
#endif
	return false;
}

static s32 juggernautChrIndex(struct chrdata *chr)
{
	s32 i;

	for (i = 0; i < g_MpNumChrs; i++) {
		if (g_MpAllChrPtrs[i] == chr) {
			return i;
		}
	}

	return -1;
}

bool juggernautSeatIsJugg(s32 chrindex)
{
	if (chrindex < 0 || chrindex >= g_MpNumChrs) {
		return false;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT && g_JuggNetBlockSeen) {
		return g_JuggNetWho == chrindex;
	}
#endif
	return g_ScenarioData.juggernaut.jugg == chrindex;
}

bool juggernautIsJuggChr(struct chrdata *chr)
{
	return juggernautSeatIsJugg(juggernautChrIndex(chr));
}

/**
 * The Juggernaut's kit: full health, a full shield, and the ammunition of
 * every gun they hold refilled (the mode keeps the player's own guns). The
 * shield's refill runs in the tick; this only fills it now.
 */
void juggernautApplyKit(s32 chrindex)
{
	struct chrdata *chr;
	struct aibot *aibot;

	if (chrindex < 0 || chrindex >= g_MpNumChrs) {
		return;
	}

	chr = g_MpAllChrPtrs[chrindex];

	if (!chr) {
		return;
	}

	// Full health. The shield: full now, the refill delay clear so a hit is
	// what starts it (the tick's own delay bookkeeping takes it from there).
	chr->damage = 0;
	chrSetShield(chr, JUGGERNAUT_SHIELDMAX);
	chr->spartanshielddelay = 0;

	if (chr->aibot) {
		// A simulant: refill every pool of every gun it holds. The
		// unlimited-ammo flag makes the give a no-op (the rung-swap lesson,
		// gungame.inc), so it is lifted for the give and restored after.
		// The inventory is an array of maxitems slots, type -1 = empty
		// (botinv.c), not a linked list.
		const u32 flagsbefore = chr->aibot->flags;
		s32 i;

		aibot = chr->aibot;
		aibot->flags &= ~BOTFLAG_UNLIMITEDAMMO;

		for (i = 0; i < aibot->maxitems; i++) {
			struct invitem *slot = &aibot->items[i];
			struct weapon *def;
			s32 pool;

			if (slot->type != INVITEMTYPE_WEAP && slot->type != INVITEMTYPE_DUAL) {
				continue;
			}

			def = weaponFindById(slot->type_weap.weapon1);

			for (pool = 0; def && pool < ARRAYCOUNT(def->ammos); pool++) {
				if (def->ammos[pool]) {
					botactGiveAmmoByType(aibot, def->ammos[pool]->type,
							bgunGetAmmoCapacityForWeapon(slot->type_weap.weapon1, pool));
				}
			}
		}

		aibot->flags = flagsbefore;

#ifndef PLATFORM_N64
		// The first held gun's primary reserve, after the refill: the
		// gate's proof the give landed (the flag-lift pattern, gungame.inc).
		{
			struct invitem *first = NULL;

			for (i = 0; i < aibot->maxitems; i++) {
				if (aibot->items[i].type == INVITEMTYPE_WEAP
						|| aibot->items[i].type == INVITEMTYPE_DUAL) {
					first = &aibot->items[i];
					break;
				}
			}

			if (first) {
				struct weapon *def = weaponFindById(first->type_weap.weapon1);

				if (def && def->ammos[0]) {
					sysLogPrintf(LOG_NOTE, "jugg: chr %d kitted, first reserve %d",
							chrindex, botactGetAmmoQuantityByType(aibot, def->ammos[0]->type, false));
				}
			}
		}
#endif
	} else if (chrindex < PLAYERCOUNT() && g_Vars.players[chrindex]) {
		// A human seat: the player's own hands. Every reserve to capacity;
		// the magazines feed from them as the gun is fired.
		const s32 prev = g_Vars.currentplayernum;

		setCurrentPlayerNum(chrindex);
		bgunGiveMaxAmmo(true);
		setCurrentPlayerNum(prev);
	}

	g_ScenarioData.juggernaut.kited = true;

#ifndef PLATFORM_N64
	sysLogPrintf(LOG_NOTE, "jugg: chr %d kitted (health 0, shield %.0f)",
			chrindex, chr->cshield);
#endif
}

/**
 * Hand the role to a chr: the kit, and the callout everyone hears. The host
 * is the only caller - the client's own seat kits itself from the published
 * block (netscen.c's JUGG_WHO handler).
 */
static void juggernautSetJugg(s32 chrindex)
{
	struct scenariodata_juggernaut *data = &g_ScenarioData.juggernaut;
	char text[80];

	data->jugg = (s16)chrindex;
	data->prevshield = 0;
	data->kited = false;
	// The role has landed: the exclusion of the chr that last died out of the
	// slot ends here, so a later vacancy is open to everyone again.
	data->recentjugg = -1;

	juggernautApplyKit(chrindex);

	if (chrindex >= 0 && chrindex < g_MpNumChrs && g_MpAllChrConfigPtrs[chrindex]) {
		sprintf(text, "%s is the Juggernaut!\n", g_MpAllChrConfigPtrs[chrindex]->name);
		hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);
	}

#ifndef PLATFORM_N64
	sysLogPrintf(LOG_NOTE, "jugg: chr %d is the juggernaut at frame %d",
			chrindex, g_Vars.lvframenum);
#endif
}

/**
 * A random living seat takes the role - the death that handed it over was not
 * a kill (a suicide, the environment), and the seat that lost it is dead or
 * gone, so the list excludes it by itself. The recentjugg exclusion covers
 * the other half: when the death left nobody living the slot goes vacant and
 * this runs again from the tick, by which time the chr that died has
 * respawned - it is skipped, so the role lands on someone new rather than
 * straight back on the chr that just died (2026-12-19 playtest).
 */
static void juggernautReassignRandom(void)
{
	s32 living[MAX_MPCHRS];
	s32 num = 0;
	s32 i;
	const struct scenariodata_juggernaut *data = &g_ScenarioData.juggernaut;

	for (i = 0; i < g_MpNumChrs; i++) {
		struct chrdata *chr = g_MpAllChrPtrs[i];

		if (chr && !chrIsDead(chr) && i != data->recentjugg && !juggernautOutOfPlay(i)) {
			living[num++] = i;
		}
	}

	if (num == 0) {
		// Nobody left to hold it: the slot stays vacant and the tick's
		// first branch refills it when a seat is back.
		g_ScenarioData.juggernaut.jugg = -1;
		return;
	}

	juggernautSetJugg(living[rngRandom() % num]);
}

/**
 * The kill hook, called from mpstatsRecordDeath() for every kill (the Gun
 * Game dispatch point). Only the Juggernaut scores: a kill it makes is 1
 * point to it. The Juggernaut's own death hands the role (with its kit) to
 * the killer and scores nothing; a death with no attacker (the environment,
 * a guard) passes the role on.
 */
void juggernautHandleKill(s32 attackerindex, s32 victimindex)
{
	struct scenariodata_juggernaut *data = &g_ScenarioData.juggernaut;
	s32 slot;

	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_JUGGERNAUT
			|| victimindex < 0 || victimindex >= g_MpNumChrs) {
		return;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT) {
		return;
	}
#endif

	if (data->jugg == victimindex) {
		// The Juggernaut is down: the role passes to the killer (with its
		// kit), or to a random living seat when there is no attacker to
		// credit. Neither scores.
		if (attackerindex >= 0 && attackerindex < g_MpNumChrs && attackerindex != victimindex
				&& !juggernautOutOfPlay(attackerindex) && g_MpAllChrPtrs[attackerindex]) {
			juggernautSetJugg(attackerindex);
		} else {
			data->recentjugg = (s16)victimindex;
			juggernautReassignRandom();
		}

		return;
	}

	if (data->jugg == attackerindex) {
		// The Juggernaut made a kill: 1 point to it.
		slot = func0f18d074(attackerindex);

		if (slot >= 0) {
			MPCHR(slot)->numpoints += JUGGERNAUT_KILLPOINTS;

#ifndef PLATFORM_N64
			sysLogPrintf(LOG_NOTE, "jugg: chr %d +1 for the kill (%d points)",
					attackerindex, MPCHR(slot)->numpoints);
#endif
		}
	}
}

/**
 * The suicide hook, called from mpstatsRecordDeath()'s suicide branch. The
 * Juggernaut's own death with no attacker to credit: the role passes to a
 * random living seat.
 */
void juggernautHandleSuicide(s32 victimindex)
{
	struct scenariodata_juggernaut *data = &g_ScenarioData.juggernaut;

	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_JUGGERNAUT
			|| victimindex < 0 || victimindex >= g_MpNumChrs) {
		return;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT) {
		return;
	}
#endif

	if (data->jugg != victimindex) {
		return;
	}

	data->recentjugg = (s16)victimindex;
	juggernautReassignRandom();
}

void juggernautStageReset(void)
{
	memset(&g_ScenarioData.juggernaut, 0, sizeof(g_ScenarioData.juggernaut));
	g_ScenarioData.juggernaut.jugg = -1;
	g_ScenarioData.juggernaut.recentjugg = -1;

#ifndef PLATFORM_N64
	g_JuggNetWho = -1;
	g_JuggNetBlockSeen = false;
#endif
}

void juggernautInit(void)
{
	juggernautStageReset();
}

void juggernautTick(void)
{
	struct scenariodata_juggernaut *data = &g_ScenarioData.juggernaut;
	struct chrdata *chr;

	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_JUGGERNAUT) {
		return;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT) {
		return; // the client mirrors the host's block
	}
#endif

	// A random living seat starts as the Juggernaut; a vacant slot (the
	// holder left, or died to the environment with nobody to credit) is
	// refilled the same way. Past the boot's first frames, when the seats
	// have spawned.
	if (data->jugg < 0) {
		if (g_Vars.lvframenum > 10) {
			juggernautReassignRandom();
		}

		return;
	}

	chr = g_MpAllChrPtrs[data->jugg];

	if (!chr) {
		data->jugg = -1;
		return;
	}

	// Out of play (left the match): vacate; the branch above refills it.
	if (juggernautOutOfPlay(data->jugg)) {
		data->jugg = -1;
		return;
	}

	// The kit, on the first frame the holder exists if the hand-over could
	// not reach them (the random starter, or a chr that spawned late).
	if (!data->kited) {
		juggernautApplyKit(data->jugg);
	}

	// The Juggernaut's shield: full now, refilled after a lull in the
	// fighting. The match-wide option refills everyone when it is on, so
	// this runs only when it is not - and a hit restarts the delay, which
	// the drop in cshield since the last tick is what says.
	if (!spartanshieldIsOn()) {
		if (chr->cshield < data->prevshield) {
			chr->spartanshielddelay = JUGGERNAUT_SHIELDDELAY;
		}

		data->prevshield = chr->cshield;

		if (chr->spartanshielddelay > 0) {
			chr->spartanshielddelay -= LVUPDATE60FREAL();

			if (chr->spartanshielddelay < 0) {
				chr->spartanshielddelay = 0;
			}
		} else if (chr->cshield < JUGGERNAUT_SHIELDMAX) {
			chr->cshield += JUGGERNAUT_SHIELDMAX * LVUPDATE60FREAL() / JUGGERNAUT_SHIELDREFILL;

			if (chr->cshield > JUGGERNAUT_SHIELDMAX) {
				chr->cshield = JUGGERNAUT_SHIELDMAX;
			}
		}
	}
}

/**
 * Score is the seat's points: 1 per kill the Juggernaut makes, and nothing
 * else scores. The rankings count numpoints as they are (Capture the Case's
 * shape), and kills break a tie there.
 */
void juggernautCalculatePlayerScore(struct mpchrconfig *mpchr, s32 mpchrnum, s32 *score, s32 *deaths)
{
	*score = mpchr->numpoints;
	*deaths = mpchr->numdeaths;
}

/**
 * The Juggernaut on everyone's radar, always: the mode's identity is knowing
 * where it is, so the dot is not gated on the Show on Radar option the way
 * Pop a Cap's target is.
 */
bool juggernautRadarChr(Gfx **gdl, struct prop *prop)
{
	struct coord dist;

	if (!prop->chr || !juggernautIsJuggChr(prop->chr)) {
		return false;
	}

	dist.x = prop->pos.x - g_Vars.currentplayer->prop->pos.x;
	dist.y = prop->pos.y - g_Vars.currentplayer->prop->pos.y;
	dist.z = prop->pos.z - g_Vars.currentplayer->prop->pos.z;

	*gdl = radarDrawDot(*gdl, prop, &dist, g_ModColours[MODCOLOUR_SCENRADAR], 0, 1);

	return true;
}

/**
 * The holder glows where the VIP glows: the highlight-target option and the
 * same subtle alpha, but in purple, written straight rather than through a
 * MODCOLOUR (the mod table carries the green channel only). The radar dot
 * above is the other half of standing out; this is the half seen in the
 * world. (2026-12-18)
 */
bool juggernautHighlightProp(struct prop *prop, s32 *colour)
{
	if (!(g_MpSetup.options & MPOPTION_PAC_HIGHLIGHTTARGET)
			|| (prop->type != PROPTYPE_PLAYER && prop->type != PROPTYPE_CHR)
			|| !prop->chr || !juggernautIsJuggChr(prop->chr)) {
		return false;
	}

	colour[0] = 0x80;
	colour[1] = 0x00;
	colour[2] = 0x80;
	colour[3] = 0x40;
	return true;
}

void juggernautSelfTest(void)
{
	s32 checks = 0;
	s32 failed = 0;
#define JUGGERNAUT_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "juggernaut test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "juggernaut test: FAIL %s", what); \
			failed++; \
		} \
	} while (0)

	// The state's shape: a reset leaves the slot vacant, and the seat
	// reader answers for a valid index only. The reader bounds by
	// g_MpNumChrs, which is zero before a match - the check runs with a
	// seat count standing in for one.
	juggernautStageReset();

	JUGGERNAUT_CHECK(g_ScenarioData.juggernaut.jugg == -1, "a reset leaves the slot vacant");
	JUGGERNAUT_CHECK(!g_ScenarioData.juggernaut.kited, "a reset has not kitted anyone");

	{
		const s32 numkeep = g_MpNumChrs;

		g_MpNumChrs = 8;

		JUGGERNAUT_CHECK(!juggernautSeatIsJugg(-1), "a negative index is never the Juggernaut");

		g_ScenarioData.juggernaut.jugg = 3;

		JUGGERNAUT_CHECK(juggernautSeatIsJugg(3), "the slot reader answers for the holder");
		JUGGERNAUT_CHECK(!juggernautSeatIsJugg(4), "the slot reader answers no for another");

		g_MpNumChrs = numkeep;
	}

	// The purple glow (2026-12-18): the holder wears the highlight colour
	// when the option is on, and nobody does with it off.
	{
		struct chrdata fakechr;
		struct prop fakeprop;
		s32 colour[4];
		const s32 numkeep = g_MpNumChrs;
		struct chrdata *const keepchr = g_MpAllChrPtrs[3];
		const u32 keepopts = g_MpSetup.options;

		memset(&fakechr, 0, sizeof(fakechr));
		g_MpAllChrPtrs[3] = &fakechr;
		g_MpNumChrs = 8;
		g_ScenarioData.juggernaut.jugg = 3;

		memset(&fakeprop, 0, sizeof(fakeprop));
		fakeprop.type = PROPTYPE_CHR;
		fakeprop.chr = &fakechr;

		g_MpSetup.options |= MPOPTION_PAC_HIGHLIGHTTARGET;
		colour[0] = colour[1] = colour[2] = colour[3] = -1;
		JUGGERNAUT_CHECK(juggernautHighlightProp(&fakeprop, colour)
				&& colour[0] == 0x80 && colour[1] == 0 && colour[2] == 0x80 && colour[3] == 0x40,
				"the holder glows purple with the option on");

		g_MpSetup.options &= ~MPOPTION_PAC_HIGHLIGHTTARGET;
		JUGGERNAUT_CHECK(!juggernautHighlightProp(&fakeprop, colour),
				"no glow with the option off");

		g_MpNumChrs = numkeep;
		g_MpAllChrPtrs[3] = keepchr;
		g_MpSetup.options = keepopts;
	}

	// The numbers the mode is built on: the points and the kit.
	JUGGERNAUT_CHECK(JUGGERNAUT_KILLPOINTS == 1, "a Juggernaut kill is 1 point");
	JUGGERNAUT_CHECK(JUGGERNAUT_SHIELDMAX == 8.0f, "the shield is the standard 8");
	JUGGERNAUT_CHECK(JUGGERNAUT_SPEED_MULT == 1.5f, "the speed boost is 1.5x");

	sysLogPrintf(LOG_NOTE, "juggernaut test: %d checks, %d failed", checks, failed);
}
