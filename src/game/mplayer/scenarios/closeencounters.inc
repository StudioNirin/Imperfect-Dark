#include <string.h>
#ifndef PLATFORM_N64
#include "system.h"
#include "mod.h"
#endif
#include "game/bot.h"
#include "game/body.h"
#include "game/chr.h"
#include "game/modelmgr.h"
#include "game/player.h"
#include "game/radar.h"
#include "lib/model.h"
#include "data.h"

/**
 * Close Encounters
 *
 * A free-for-all in which the infected wear Skedar bodies and fight with
 * their fists, while the survivors carry a DB Shotgun and a Falcon 2 Scope. The
 * infected chase at half again the walking speed - the survivors' own
 * sprint, permanently, and sprint adds nothing on top of it. About one chr
 * in four starts infected each round (players and simulants alike),
 * and an uninfected chr that dies rises as a zombie. A five-second countdown
 * before each round says who is who; nobody can be hurt during it. The round
 * ends when its clock runs out - every survivor still uninfected gets two
 * points - or when the last uninfected chr falls. Three rounds are played,
 * with a fresh roll of starters each time; the winner is decided on total
 * points afterwards. Close Encounters are off the radar unless the option says
 * otherwise, and then only in red.
 *
 * Everything is host-authoritative. A net client only renders state published
 * in the NETSCEN block (see netscen.c's CE_* offsets), the same way One Shall
 * Stand... publishes lives and eliminations.
 *
 * The scenario's 32-bit save word holds the number of rounds and the radar
 * option.
 */

extern struct menudialogdef g_ExtGameOptionsMenuDialog;
extern s32 g_MpTimeLimit60;

s32 g_CloseEncountersRounds = 3;
bool g_CloseEncountersRadarInfected = false;

#define CE_PHASE_NONE    0
#define CE_PHASE_FIGHT   1
#define CE_PHASE_END     2
#define CE_PHASE_READY   3
// Seconds, and the phasetime below multiplies by 60 for the clock's own
// unit: TICKS(5) is five sixtyths of a second (the constant.h note beside
// SPRINT_RECOVERY60 spells this trap out the hard way).
#define CE_READY_SECONDS 5
#define CE_NOTICE_SECONDS 4
#define CE_END_SECONDS 3

// A red for textRender, which takes colours as alpha, red, green, blue -
// the same red the paused overlay's flash and the engine's blood use. The
// radar's g_TeamColours array is the other byte order (the radar's dot
// routine reorders it itself), so it must not be handed to textRender: as
// text it is invisible black.
#define CE_TEXT_RED      0xff0000ff

#ifndef PLATFORM_N64
// Published by the host, indexed by g_MpAllChrPtrs index (not net slot).
u8 g_CloseEncountersNetRole[MAX_MPCHRS];
s16 g_CloseEncountersNetScore[MAX_MPCHRS];
u8 g_CloseEncountersNetRound;
u8 g_CloseEncountersNetPhase;
u16 g_CloseEncountersNetTime60;
bool g_CloseEncountersNetBlockSeen = false;
bool g_CloseEncountersTrace = false; // --close-encounters-trace, set with the other debug flags at boot
#endif

// A seat that was turned wakes to a banner saying so. The pending
// mark is set the moment the conversion is known (on the host at the death,
// on a client when the host's role byte flips); the banner itself starts
// when the seat comes back to life.
static s32 sCloseEncountersNotice60[MAX_LOCAL_PLAYERS];
static bool sCloseEncountersConvertPending[MAX_LOCAL_PLAYERS];
// A client's snapshot of the published roles, to spot the flip to infected.
static u8 sCloseEncountersLastNetRole[MAX_MPCHRS];
static s32 sCloseEncountersLastNetRound = -1;
// The host's fight-phase log line: the last uninfected count and round it
// was printed for, so the line repeats only when something changed.
static s32 sCloseEncountersLastLoggedUninfected = -1;
static s32 sCloseEncountersLastLoggedRound = -1;

/**
 * A seat nobody plays (an open seat on a host): it is real in the player
 * list but out of play, so it takes no part in the round - not the starter
 * pool, not the fight's uninfected count, not the end-of-round points, and
 * not the score table. The same seam Pop a Cap and the co-op modes use.
 */
static bool closeEncountersOutOfPlay(s32 index)
{
#ifndef PLATFORM_N64
	if (index >= 0 && index < PLAYERCOUNT() && netPlayerOutOfPlay(index)) {
		return true;
	}
#endif
	return false;
}

/**
 * Rounds slider, above the familiar free-for-all rows.
 */
MenuItemHandlerResult menuhandlerMpCloseEncountersRounds(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETSLIDER:
		data->slider.value = g_CloseEncountersRounds - 1;
		break;
	case MENUOP_SET:
		g_CloseEncountersRounds = data->slider.value + 1;
		break;
	case MENUOP_GETSLIDERLABEL:
		sprintf(data->slider.label, "%d", data->slider.value + 1);
		break;
	}

	return 0;
}

/**
 * Whether the infected show up on the radar. Off by default: only the
 * survivors are blipped, so a zombie can stalk unseen. On: the infected get
 * a red blip instead of the usual green.
 */
MenuItemHandlerResult menuhandlerMpCloseEncountersRadar(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GET:
		return g_CloseEncountersRadarInfected;
	case MENUOP_SET:
		g_CloseEncountersRadarInfected = data->checkbox.value != 0;
		break;
	}

	return 0;
}

struct menuitem g_CloseEncountersOptionsMenuItems[] = {
	{
		MENUITEMTYPE_SLIDER,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t) "Rounds\n",
		8,
		menuhandlerMpCloseEncountersRounds,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t) "Close Encounters show on radar\n",
		0,
		menuhandlerMpCloseEncountersRadar,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_223, // "Slow Motion"
		0,
		menuhandlerMpSlowMotion,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_224, // "Fast Movement"
		MPOPTION_FASTMOVEMENT,
		menuhandlerMpCheckboxOption,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_226, // "No Radar"
		MPOPTION_NORADAR,
		menuhandlerMpCheckboxOption,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_227, // "No Auto-Aim"
		MPOPTION_NOAUTOAIM,
		menuhandlerMpCheckboxOption,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Spartan Shield",
		MPOPTION_SPARTANSHIELD,
		menuhandlerMpCheckboxOption,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Disable GE Armour",
		MPOPTION_NOGEARMOUR,
		menuhandlerMpCheckboxOption,
	},
	{
		MENUITEMTYPE_SEPARATOR,
		0,
		0,
		0,
		0,
		NULL,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_239, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_CloseEncountersOptionsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t) "Close Encounters Options\n",
	g_CloseEncountersOptionsMenuItems,
	mpOptionsMenuDialog,
	MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_LITERAL_TEXT,
	&g_ExtGameOptionsMenuDialog,
};

void closeEncountersWriteSave(struct savebuffer *buffer)
{
	savebufferOr(buffer, g_CloseEncountersRounds | (g_CloseEncountersRadarInfected ? 0x10000 : 0), 32);
}

void closeEncountersReadSave(struct savebuffer *buffer, u8 version)
{
	s32 value = savebufferReadBits(buffer, 32);

	g_CloseEncountersRadarInfected = (value & 0x10000) != 0;
	g_CloseEncountersRounds = value & 0xff;

	if (g_CloseEncountersRounds < 1 || g_CloseEncountersRounds > 9) {
		g_CloseEncountersRounds = 3;
	}
}

/**
 * Find the g_MpAllChrPtrs index a chr occupies, or -1.
 */
static s32 closeEncountersChrIndex(struct chrdata *chr)
{
	s32 i;

	if (!chr) {
		return -1;
	}

	for (i = 0; i < g_MpNumChrs; i++) {
		if (g_MpAllChrPtrs[i] == chr) {
			return i;
		}
	}

	return -1;
}

/**
 * True if this chr is infected. Clients read the host's published byte.
 */
bool closeEncountersIsInfected(struct chrdata *chr)
{
	s32 index = closeEncountersChrIndex(chr);

	if (index < 0) {
		return false;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT && g_CloseEncountersNetBlockSeen) {
		return g_CloseEncountersNetRole[index] != 0;
	}
#endif
	return g_ScenarioData.closeencounters.infected[index] != 0;
}

/**
 * Take the body-rebuild request for the current local player.
 */
/**
 * Whether a seat's body needs rebuilding after a Close Encounters role change, without
 * consuming the mark. The normal player tick has to ask this before deciding
 * to rebuild a body that is already standing: a role flip does not by itself
 * remove the old body, and the Take below is only reached once that rebuild
 * starts. Indexed by player number so an already-built human can be converted
 * on the host as well as on a client puppet.
 */
bool closeEncountersBodyStaleIs(s32 playernum)
{
	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_CLOSEENCOUNTERS) {
		return false;
	}

	if (playernum < 0 || playernum >= ARRAYCOUNT(g_ScenarioData.closeencounters.bodystale)) {
		return false;
	}

	return g_ScenarioData.closeencounters.bodystale[playernum];
}

/**
 * Take a seat's stale mark, by an explicit player number. The client puppet
 * tick passes the seat it is currently ticking, which need not be
 * g_Vars.currentplayernum; using the global there desynchronises the consumer
 * from the mark the NETSCEN block set.
 */
bool closeEncountersBodyStaleTakeForPlayer(s32 playernum)
{
	bool stale = closeEncountersBodyStaleIs(playernum);

	if (stale) {
		g_ScenarioData.closeencounters.bodystale[playernum] = false;
	}

	return stale;
}

bool closeEncountersBodyStaleTake(void)
{
	return closeEncountersBodyStaleTakeForPlayer(g_Vars.currentplayernum);
}

/**
 * Whether the seat's role is infected, asked by local player number. For
 * callers that cannot lean on a chr pointer, which may be gone mid-respawn.
 * Players hold the head of the g_MpAllChrPtrs pool, so the seat number is
 * the role index.
 */
bool closeEncountersSeatIsInfected(s32 playernum)
{
	// The role arrays survive a switch to another mode (only this mode's own
	// stage reset clears them), so outside the mode they mean nothing - and
	// the movement hooks that ask are running in every mode.
	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_CLOSEENCOUNTERS) {
		return false;
	}

	if (playernum < 0 || playernum >= g_MpNumChrs) {
		return false;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT && g_CloseEncountersNetBlockSeen) {
		return g_CloseEncountersNetRole[playernum] != 0;
	}
#endif
	return g_ScenarioData.closeencounters.infected[playernum] != 0;
}

/**
 * Called as a local seat comes back to life. One that was turned
 * wakes to a banner saying so, so nobody wonders why a Skedar is looking
 * back at them from the mirror.
 */
void closeEncountersSeatWokeUp(s32 playernum)
{
	if (playernum < 0 || playernum >= ARRAYCOUNT(sCloseEncountersConvertPending)) {
		return;
	}

	if (!sCloseEncountersConvertPending[playernum]) {
		return;
	}

	sCloseEncountersConvertPending[playernum] = false;
	sCloseEncountersNotice60[playernum] = TICKS(CE_NOTICE_SECONDS * 60);
}

/**
 * False during the countdown before a round: nobody may hurt anybody until
 * the fight actually starts. Outside the mode it is always true.
 */
bool closeEncountersRoundInProgress(void)
{
	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_CLOSEENCOUNTERS) {
		return true;
	}

	return g_ScenarioData.closeencounters.phase == CE_PHASE_FIGHT;
}

/**
 * True while the round's countdown is on screen: the seconds between a
 * round starting and the fight opening, when every seat - players and
 * simulants alike - stands still and nobody fires. The mode's damage gate
 * already refused hits in this phase; this is the same hold for bodies.
 */
bool closeEncountersCountdownActive(void)
{
	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_CLOSEENCOUNTERS) {
		return false;
	}

#ifndef PLATFORM_N64
	// A net client follows the host's published phase, the same way the
	// countdown's own display does. Until the first block arrives the
	// client's local phase says (scenarioReset at load started this
	// round, and it is the host's to change), so the fallback is the
	// local read below rather than a guess.
	if (NET_CLIENT && g_CloseEncountersNetBlockSeen) {
		return g_CloseEncountersNetPhase == CE_PHASE_READY;
	}
#endif

	return g_ScenarioData.closeencounters.phase == CE_PHASE_READY;
}

/**
 * The body override. Called after the player's own choice and the spectator
 * override in playerTickChrBody(), so an infected player is Skedar whichever
 * of those won. The Skedar model carries its own head.
 */
/**
 * A survivor must not wear one of the built-in bonus bodies: they became
 * selectable in the Combat Simulator, so a player can reach Close Encounters already
 * wearing Skedar or Dr Caroll. Only the infected side wears Skedar here.
 */
static s32 closeEncountersSurvivorBody(s32 bodynum)
{
	if (bodynum == modBuiltinSkedarBody() || (modBuiltinActive() && bodynum == 112)) {
		return 0x56; // BODY_DARK_COMBAT
	}

	return bodynum;
}

void closeEncountersNotifyChrSpawn(struct chrdata *chr, s32 *bodynum, s32 *headnum, bool *sp60)
{
	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_CLOSEENCOUNTERS) {
		return;
	}

	// A chr is not in the match's list yet on its first build (it registers
	// at the end of the build, after this runs) and on a client the host's
	// published byte is the record of its role, so the seat is the question
	// being asked here: an infected seat is Skedar, whoever the body is
	// being built for.
	if (closeEncountersIsInfected(chr) || closeEncountersSeatIsInfected(g_Vars.currentplayernum)) {
		*bodynum = modBuiltinSkedarBody();
		*headnum = -1;
		if (sp60) {
			*sp60 = false;
		}
	} else {
		s32 survivor = closeEncountersSurvivorBody(*bodynum);

		if (survivor != *bodynum) {
			*bodynum = survivor;
			*headnum = 4; // HEAD_DARK_COMBAT
		}
	}
}

/**
 * Ask what body a chr should wear in this mode. Returns -1 to leave the
 * caller's own choice alone.
 */
s32 closeEncountersBodyNumForChr(struct chrdata *chr)
{
	// One rule for the role. botSpawn() asks closeEncountersIsInfected() to decide
	// fists or kit and asks here to decide the body, forty-five lines apart
	// in the same call; a second gate here let the two answers disagree in
	// any window where the match or scenario flag had not been set yet.
	return closeEncountersIsInfected(chr) ? modBuiltinSkedarBody() : -1;
}

/**
 * --close-encounters-trace: one line per rebuild that changes anything or goes wrong.
 * A body already wearing what its role asks for is silence, not a line: a
 * client asks for every live sim on every published block, so the no-change
 * answer must not drown the roll, convert and rebuild lines that matter.
 */
#ifndef PLATFORM_N64
static const char *closeEncountersBodyName(s32 bodynum)
{
	return bodynum == modBuiltinSkedarBody() ? "skedar" : "human";
}

static void closeEncountersTraceRebuild(s32 idx, s32 chrnum, s32 role, s32 want, s32 worn, const char *result)
{
	if (g_CloseEncountersTrace) {
		sysLogPrintf(LOG_NOTE, "closeencounters: rebuild idx %d chrnum %d role %d want %s worn %s %s",
				idx, chrnum, role, closeEncountersBodyName(want), closeEncountersBodyName(worn), result);
	}
}
#else
#define closeEncountersTraceRebuild(idx, chrnum, role, want, worn, result) ((void)0)
#endif

/**
 * Prepare a simulant for a new life. botSpawn() calls this before resetting
 * it, so a chr converted during the last round comes back wearing Skedar.
 */
void closeEncountersPrepareBotSpawn(struct chrdata *chr)
{
	struct model *newmodel;
	struct model *oldmodel;
	struct prop *prop;
	f32 angle;
	s32 bodynum;
	s32 headnum = -1; // the Skedar carries its own head
	s32 idx;

	// These two calls used to run before the null test, which asked the
	// role array about a chr that had no prop to rebuild.
	if (!chr || !chr->prop || !chr->model) {
		return;
	}

	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_CLOSEENCOUNTERS) {
		return;
	}

	bodynum = closeEncountersBodyNumForChr(chr);
	idx = closeEncountersChrIndex(chr);

	if (bodynum < 0 && chr->bodynum != modBuiltinSkedarBody()) {
		// A survivor in a survivor's body: every ordinary spawn.
		return;
	}

	if (bodynum >= 0 && chr->bodynum == bodynum) {
		// An infected chr already wearing Skedar. A client asks for every
		// live sim on every published block, so a line for the no-change
		// case is thousands of lines that teach nothing and hide the ones
		// that do. Silence means the body already matches the role.
		return;
	}

	closeEncountersTraceRebuild(idx, chr->chrnum, bodynum >= 0 ? 1 : 0, bodynum, chr->bodynum, "asked");

	if (bodynum >= 0) {
		// Into the Skedar body - but first, once and only once, keep the
		// body this simulant came to the match in, so a later round that
		// does not turn it infected can hand it back.
		if (idx >= 0 && g_ScenarioData.closeencounters.homebody[idx] < 0) {
			g_ScenarioData.closeencounters.homebody[idx] = chr->bodynum;
			g_ScenarioData.closeencounters.homehead[idx] = chr->headnum;
		}
	} else {
		// A survivor still wearing last round's Skedar body. It goes back
		// to the one it came with where one was kept; botmgr.c's own
		// match-load choice (its config row, the 4MB pool's and the
		// GoldenEye rig pair's) where a rebuild went through without -
		// the same body the sim would have been spawned in fresh.
		if (idx >= 0 && g_ScenarioData.closeencounters.homebody[idx] >= 0) {
			bodynum = g_ScenarioData.closeencounters.homebody[idx];
			headnum = g_ScenarioData.closeencounters.homehead[idx];
		} else if (chr->aibot && chr->aibot->config) {
			headnum = mpGetHeadId(mpHeadNumSafe(chr->aibot->config->base.mpheadnum));
			bodynum = mpGetBodyId(chr->aibot->config->base.mpbodynum);

			if (IS4MB()) {
				headnum = HEAD_DDSHOCK;
				bodynum = BODY_DDSHOCK;
			}

			gebeanOwnRigPair(&bodynum, &headnum);
		} else {
			closeEncountersTraceRebuild(idx, chr->chrnum, 0, bodynum, chr->bodynum, "nohome");
			return;
		}

		// A sim whose configured character is one of the built-in bonus
		// bodies is still a survivor here, so give it a human body too.
		{
			s32 survivor = closeEncountersSurvivorBody(bodynum);

			if (survivor != bodynum) {
				bodynum = survivor;
				headnum = 4; // HEAD_DARK_COMBAT
			}
		}

		if (chr->bodynum == bodynum) {
			closeEncountersTraceRebuild(idx, chr->chrnum, 0, bodynum, chr->bodynum, "home");
			return;
		}
	}

	prop = chr->prop;
	oldmodel = chr->model;
	angle = modelGetChrRotY(oldmodel);
	modelFreeVertices(VTXSTORETYPE_CHRVTX, oldmodel);
	chr->model = NULL;
	modelmgrFreeModel(oldmodel);

	// Allocate the replacement after the old model is gone, so it cannot
	// inherit a slot that is still tied up by the old one.
	newmodel = bodyAllocateModel(bodynum, headnum, SPAWNFLAG_FIXEDHEIGHT);

	if (!newmodel) {
		// The chr is left without a model; bot.c guards its own use of it,
		// and the client's next NETSCEN block calls this again.
		closeEncountersTraceRebuild(idx, chr->chrnum, bodynum >= 0 ? 1 : 0, bodynum, chr->bodynum, "allocfail");
		return;
	}

	chr0f020b14(prop, newmodel, &prop->pos, prop->rooms, angle, NULL);
	prop->type = PROPTYPE_CHR;
	chr->bodynum = bodynum;
	chr->headnum = headnum;
	chr->race = bodyGetRace(bodynum);
	// bodyAllocateModel() sets each body's own scale (0.1 for Skedar); the
	// stock 1.0 reset here made an infected simulant ten players tall.
	closeEncountersTraceRebuild(idx, chr->chrnum, bodynum == modBuiltinSkedarBody() ? 1 : 0, bodynum, chr->bodynum, "done");
}

/**
 * Clear all of the mode's state. Used when it is selected, a setup is
 * loaded, and at the start of every stage: ticks can run on a stage that is
 * about to be set up again - the boot's catch-up before a match's real
 * first frame - and the first round must begin fresh even against that.
 */
void closeEncountersStageReset(void)
{
	s32 i;

	memset(&g_ScenarioData.closeencounters, 0, sizeof(g_ScenarioData.closeencounters));

	// The remember-a-sim's-body slots say "nothing stored" with -1, which a
	// memset of zeroes would read as a real body number.
	for (i = 0; i < MAX_MPCHRS; i++) {
		g_ScenarioData.closeencounters.homebody[i] = -1;
		g_ScenarioData.closeencounters.homehead[i] = -1;
	}

	memset(sCloseEncountersNotice60, 0, sizeof(sCloseEncountersNotice60));
	memset(sCloseEncountersConvertPending, 0, sizeof(sCloseEncountersConvertPending));
	memset(sCloseEncountersLastNetRole, 0, sizeof(sCloseEncountersLastNetRole));
	sCloseEncountersLastNetRound = -1;
	sCloseEncountersLastLoggedUninfected = -1;
	sCloseEncountersLastLoggedRound = -1;

#ifndef PLATFORM_N64
	// A net match never runs closeEncountersInit(): RULES write the scenario field
	// straight and this is the only mode reset the stage path calls. Without
	// this, the next match in the same process starts holding last match's
	// roles while every simulant is freshly built in its config body.
	// closeEncountersInit() clears them too; doing it here covers that net path.
	memset(g_CloseEncountersNetRole, 0, sizeof(g_CloseEncountersNetRole));
	memset(g_CloseEncountersNetScore, 0, sizeof(g_CloseEncountersNetScore));
	g_CloseEncountersNetBlockSeen = false;
#endif
}

/**
 * Clear the mode's state when it is selected or a setup is loaded.
 */
void closeEncountersInit(void)
{
	s32 i;

	g_MpSetup.options &= ~MPOPTION_TEAMSENABLED;

	// The first two slots are the survivors' two guns, shown in the Weapons
	// page where the player sets them. Seed the stock pair whenever the mode
	// is applied (menu, saved setup or the boot harness); a player can then
	// change either slot for the match. Slots 3-6 are the floor pickups this
	// mode never places, so leave them empty.
	closeEncountersSeedLoadout();

	for (i = 2; i < NUM_MPWEAPONSLOTS; i++) {
		g_MpSetup.weapons[i] = MPWEAPON_NONE;
	}

	closeEncountersStageReset();

#ifndef PLATFORM_N64
	memset(g_CloseEncountersNetRole, 0, sizeof(g_CloseEncountersNetRole));
	memset(g_CloseEncountersNetScore, 0, sizeof(g_CloseEncountersNetScore));
	g_CloseEncountersNetBlockSeen = false;
#endif
}

/**
 * Roll a fresh set of starters and begin the next round.
 */
static void closeEncountersStartRound(s32 round)
{
	s32 pool[MAX_MPCHRS];
	s32 poolcount = 0;
	s32 wanted;
	s32 i;
	s32 j;
	s32 tmp;
	s32 index;
	char text[80];

	g_ScenarioData.closeencounters.round = round;
	// The round opens on the countdown: who you are, and five seconds before
	// anybody can be hurt.
	g_ScenarioData.closeencounters.phase = CE_PHASE_READY;
	g_ScenarioData.closeencounters.roundtime60 = g_MpTimeLimit60 > 0 ? g_MpTimeLimit60 : TICKS(180 * 60);
	g_ScenarioData.closeencounters.phasetime60 = TICKS(CE_READY_SECONDS * 60);

	// A fresh roll: the infected of last round go back to being candidates.
	// Everyone whose role changes gets the body rebuild below, and the kit
	// a new life hands out reads the same array.
	memset(g_ScenarioData.closeencounters.infected, 0, sizeof(g_ScenarioData.closeencounters.infected));

	// Reuse the role array as the pool marker while rolling. A seat nobody
	// plays (an open seat on a host) is not a candidate: it is hidden, never
	// hurt, and never converts, so it would stay uninfected forever and the
	// round could never end.
	for (i = 0; i < g_MpNumChrs; i++) {
		if (closeEncountersOutOfPlay(i)) {
			continue;
		}

		pool[poolcount++] = i;
	}

	if (poolcount > 0) {
		wanted = (poolcount + 3) / 4; // ceiling division: 5 -> 2, 9 -> 3
		if (wanted < 1) {
			wanted = 1;
		}
		if (wanted > poolcount) {
			wanted = poolcount;
		}

		// Prefer chrs who have not started a previous round infected.
		for (i = poolcount - 1; i > 0; i--) {
			j = rngRandom() % (i + 1);
			tmp = pool[i];
			pool[i] = pool[j];
			pool[j] = tmp;
		}

		for (i = 0; i < poolcount && wanted > 0; i++) {
			index = pool[i];
			if (!g_ScenarioData.closeencounters.startedas[index]) {
				g_ScenarioData.closeencounters.infected[index] = 1;
				g_ScenarioData.closeencounters.startedas[index] = 1;
				wanted--;
			}
		}

		for (i = 0; i < poolcount && wanted > 0; i++) {
			index = pool[i];
			if (!g_ScenarioData.closeencounters.infected[index]) {
				g_ScenarioData.closeencounters.infected[index] = 1;
				g_ScenarioData.closeencounters.startedas[index] = 1;
				wanted--;
			}
		}
	}

	// Everyone gets a new life at a fresh spawn. Asked of the engine rather
	// than called direct: playerStartNewLife() has one sanctioned call site
	// (lv.c) which reads it from the seat it has installed, and a seat that
	// was down when the round turned is already part way through its own
	// respawn. playerStartNewLife() restocks each seat by role - fists for
	// the infected, the kit for the survivors (playerSpawnWeapons()'s
	// scenario branch); bodystale makes the rebuild pick up the new role.
	for (i = 0; i < PLAYERCOUNT() && i < ARRAYCOUNT(g_ScenarioData.closeencounters.bodystale); i++) {
		if (closeEncountersOutOfPlay(i)) {
			continue;
		}

		g_ScenarioData.closeencounters.bodystale[i] = true;
	}

	for (i = 0; i < PLAYERCOUNT() && i < ARRAYCOUNT(g_Vars.players); i++) {
		if (g_Vars.players[i] && !closeEncountersOutOfPlay(i)) {
			g_Vars.players[i]->dostartnewlife = true;
		}
	}

	for (i = 0; i < g_BotCount; i++) {
		botSpawn(g_MpBotChrPtrs[i], true);
	}

#ifndef PLATFORM_N64
	if (g_CloseEncountersTrace) {
		for (i = 0; i < g_MpNumChrs; i++) {
			struct chrdata *chr = g_MpAllChrPtrs[i];
			s32 botindex = -1;
			s32 j;

			for (j = 0; j < g_BotCount && j < MAX_BOTS; j++) {
				if (g_MpBotChrPtrs[j] == chr) {
					botindex = j;
					break;
				}
			}

			sysLogPrintf(LOG_NOTE, "closeencounters: roll round %d idx %d chrnum %d role %d body %s bot %d",
					round, i, chr && chr->model ? chr->chrnum : -1,
					g_ScenarioData.closeencounters.infected[i],
					closeEncountersBodyName(chr && chr->model ? chr->bodynum : -1), botindex);
		}

		sysLogPrintf(LOG_NOTE, "closeencounters: roll counts botcount %d numchrs %d playercount %d",
				g_BotCount, g_MpNumChrs, PLAYERCOUNT());
	}
#endif

	sprintf(text, "ROUND %d\n", round);
	hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);

#ifndef PLATFORM_N64
	{
		s32 infected = 0;
		s32 out = 0;

		for (i = 0; i < g_MpNumChrs; i++) {
			if (closeEncountersOutOfPlay(i)) {
				out++;
			} else if (g_ScenarioData.closeencounters.infected[i]) {
				infected++;
			}
		}

		if (out) {
			sysLogPrintf(LOG_NOTE, "closeencounters: round %d started, %d of %d infected (%d out of play)", round, infected,
					g_MpNumChrs - out, out);
		} else {
			sysLogPrintf(LOG_NOTE, "closeencounters: round %d started, %d of %d infected", round, infected, g_MpNumChrs);
		}
	}
#endif
}

/**
 * End the current round: every chr still uninfected banks two points.
 */
static void closeEncountersEndRound(void)
{
	s32 i;
	char text[80];

	if (g_ScenarioData.closeencounters.phase != CE_PHASE_FIGHT) {
		return;
	}

	g_ScenarioData.closeencounters.phase = CE_PHASE_END;
	g_ScenarioData.closeencounters.phasetime60 = TICKS(CE_END_SECONDS * 60);

	for (i = 0; i < g_MpNumChrs; i++) {
		if (closeEncountersOutOfPlay(i)) {
			continue;
		}

		if (!g_ScenarioData.closeencounters.infected[i]) {
			g_ScenarioData.closeencounters.score[i] += 2;
		}
	}

	sprintf(text, "ROUND %d OVER\n", g_ScenarioData.closeencounters.round);
	hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);

#ifndef PLATFORM_N64
	sysLogPrintf(LOG_NOTE, "closeencounters: round %d over", g_ScenarioData.closeencounters.round);
#endif
}

void closeEncountersTick(void)
{
	struct scenariodata_closeencounters *data = &g_ScenarioData.closeencounters;
	s32 i;
	s32 uninfected = 0;

	if (!g_Vars.normmplayerisrunning) {
		return;
	}

	// One tick's worth of the mode's visible clocks. The engine reports real
	// elapsed time, so a load hitch or a lag spike would otherwise skip the
	// countdown and the wake banner whole, on a frame nobody was watching.
	const s32 stepticks60 = g_Vars.lvupdate60 > 4 ? 4 : g_Vars.lvupdate60;

	for (i = 0; i < PLAYERCOUNT() && i < ARRAYCOUNT(sCloseEncountersNotice60); i++) {
		if (sCloseEncountersNotice60[i] > 0) {
			sCloseEncountersNotice60[i] -= stepticks60;
		}
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT) {
		if (!g_CloseEncountersNetBlockSeen) {
			return;
		}

		// A client notices its own seats turning when the host's role byte
		// flips to infected. A round turn resyncs the snapshot quietly:
		// starting a round as a zombie is not "having been infected".
		if ((s32) g_CloseEncountersNetRound != sCloseEncountersLastNetRound) {
			sCloseEncountersLastNetRound = g_CloseEncountersNetRound;
		} else {
			for (i = 0; i < PLAYERCOUNT() && i < g_MpNumChrs && i < ARRAYCOUNT(sCloseEncountersConvertPending); i++) {
				if (g_CloseEncountersNetRole[i] && !sCloseEncountersLastNetRole[i]) {
					sCloseEncountersConvertPending[i] = true;
				}
			}
		}

		for (i = 0; i < ARRAYCOUNT(sCloseEncountersLastNetRole) && i < g_MpNumChrs; i++) {
			sCloseEncountersLastNetRole[i] = g_CloseEncountersNetRole[i];
		}

		return;
	}
#endif

	if (!data->inited) {
		if (g_MpNumChrs <= 0) {
			return;
		}

		data->inited = true;
		closeEncountersStartRound(1);
		return;
	}

	if (data->phase == CE_PHASE_READY) {
		// In clock steps of at most four ticks: the engine reports real
		// elapsed time, so a load hitch or lag spike must not be able to
		// skip seconds of a countdown nobody was watching. (A round begun
		// outright before the stage's first real frame is out of the way:
		// lvSetupStage's scenarioReset starts the mode fresh.)
		//
		// The match's opening swirl holds the clock too: it runs ticks
		// behind a camera the players have no hands on, and the first
		// round's countdown was burning away before anyone was in control.
		if (g_Vars.tickmode != TICKMODE_MPSWIRL) {
			data->phasetime60 -= stepticks60;
		}

		if (data->phasetime60 <= 0) {
			data->phase = CE_PHASE_FIGHT;
		}
	} else if (data->phase == CE_PHASE_FIGHT) {
		data->roundtime60 -= g_Vars.lvupdate60;

		for (i = 0; i < g_MpNumChrs; i++) {
			if (closeEncountersOutOfPlay(i)) {
				continue;
			}

			if (!data->infected[i]) {
				uninfected++;
			}
		}

#ifndef PLATFORM_N64
		// Log one line per round-flip change, not every tick: phase, round,
		// how many are uninfected and how many are out of play, so a log can
		// show a stalled round as a stall.
		if (uninfected != sCloseEncountersLastLoggedUninfected || sCloseEncountersLastLoggedRound != data->round) {
			sCloseEncountersLastLoggedUninfected = uninfected;
			sCloseEncountersLastLoggedRound = data->round;

			{
				s32 out = 0;
				s32 k;

				for (k = 0; k < g_MpNumChrs; k++) {
					if (closeEncountersOutOfPlay(k)) {
						out++;
					}
				}

				sysLogPrintf(LOG_NOTE,
					"closeencounters: tick %u %s round %d: %d uninfected, %d out of play",
					g_NetTick, "fight", data->round, uninfected, out);
			}
		}
#endif

		if (data->roundtime60 <= 0 || uninfected == 0) {
			closeEncountersEndRound();
		}
	} else if (data->phase == CE_PHASE_END) {
		data->phasetime60 -= stepticks60;

		if (data->phasetime60 <= 0 && data->round < g_CloseEncountersRounds) {
			closeEncountersStartRound(data->round + 1);
		}
	}
}

/**
 * The host ends the match once the final round's short end phase is over.
 */
s32 closeEncountersMatchOver(void)
{
	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_CLOSEENCOUNTERS) {
		return 0;
	}

	return g_ScenarioData.closeencounters.phase == CE_PHASE_END
			&& g_ScenarioData.closeencounters.round >= g_CloseEncountersRounds;
}

/**
 * Called from mpstatsRecordDeath() for both suicides and kills. The arguments
 * are g_MpAllChrPtrs indices. Any uninfected death converts the victim; only
 * a kill by an infected attacker earns the infector a point.
 */
void closeEncountersHandleDeath(s32 attackerindex, s32 victimindex)
{
	struct scenariodata_closeencounters *data = &g_ScenarioData.closeencounters;
	char text[80];

	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_CLOSEENCOUNTERS
			|| NET_CLIENT || victimindex < 0 || victimindex >= g_MpNumChrs
			|| data->phase != CE_PHASE_FIGHT || closeEncountersOutOfPlay(victimindex)) {
		return;
	}

	if (data->infected[victimindex]) {
		return;
	}

	data->infected[victimindex] = 1;

#ifndef PLATFORM_N64
	if (g_CloseEncountersTrace) {
		sysLogPrintf(LOG_NOTE, "closeencounters: convert victim %d old 0 new 1 %s attacker %d",
				victimindex, victimindex < PLAYERCOUNT() ? "seat" : "sim", attackerindex);
	}
#endif

	// A converted player has to rebuild their body as Skedar when they come
	// back. The body is only rebuilt when the staleness flag is set; the
	// round start sets it for everyone, but a mid-round death and respawn
	// needs it set here or the seat comes back wearing its old human body.
	// The pending mark drives the banner they wake to, and is only four wide:
	// keeping it as the bound on the twelve-wide body mark left seats 4-11
	// in a human body all the way to the next round.
	if (victimindex < PLAYERCOUNT() && victimindex < ARRAYCOUNT(data->bodystale)) {
		data->bodystale[victimindex] = true;
	}

	if (victimindex < PLAYERCOUNT() && victimindex < ARRAYCOUNT(sCloseEncountersConvertPending)) {
		sCloseEncountersConvertPending[victimindex] = true;
	}

	if (attackerindex >= 0 && attackerindex < g_MpNumChrs
			&& data->infected[attackerindex]) {
		data->score[attackerindex] += 1;
		data->infections[attackerindex] += 1;
	}

	sprintf(text, "%s has turned\n", g_MpAllChrConfigPtrs[victimindex]->name);
	hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);
}

/**
 * Mode points, not kills. Clients use the host's published score byte.
 */
void closeEncountersCalculatePlayerScore(struct mpchrconfig *mpchr, s32 mpchrnum, s32 *score, s32 *deaths)
{
	*score = 0;
	*deaths = mpchr->numdeaths;

	if (mpchrnum < 0 || mpchrnum >= g_MpNumChrs) {
		return;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT && g_CloseEncountersNetBlockSeen) {
		*score = g_CloseEncountersNetScore[mpchrnum];
		return;
	}
#endif
	*score = g_ScenarioData.closeencounters.score[mpchrnum];
}

/**
 * The radar's say on one chr's blip. Returning true keeps radarRender()
 * from drawing its own. The infected are off the radar by default, so a
 * zombie is only ever announced by what you can see; with the option on
 * they blip in team red, apart from the survivors' green.
 */
bool closeEncountersRadarChr(Gfx **gdl, struct prop *prop)
{
	struct chrdata *chr;
	struct coord pos;

	if (!prop || !g_Vars.currentplayer || !g_Vars.currentplayer->prop) {
		return false;
	}

	chr = prop->chr;

	if (!chr || !closeEncountersIsInfected(chr)) {
		return false;
	}

	if (!g_CloseEncountersRadarInfected) {
		return true;
	}

	pos.x = prop->pos.x - g_Vars.currentplayer->prop->pos.x;
	pos.y = prop->pos.y - g_Vars.currentplayer->prop->pos.y;
	pos.z = prop->pos.z - g_Vars.currentplayer->prop->pos.z;

	*gdl = radarDrawDot(*gdl, prop, &pos, g_TeamColours[0], 0, 0);

	return true;
}

/**
 * One centred line, Handel Gothic Medium, in the view's middle.
 */
static Gfx *closeEncountersRenderCentreText(Gfx *gdl, char *text, s32 y, u32 colour)
{
	s32 textwidth;
	s32 textheight;
	s32 x = viGetViewLeft() + viGetViewWidth() / 2;

	gdl = text0f153628(gdl);
	textMeasure(&textheight, &textwidth, text, g_CharsHandelGothicMd, g_FontHandelGothicMd, 0);

	x -= textwidth / 2;
	textwidth += x;
	textheight += y;

#if VERSION >= VERSION_NTSC_1_0
	gdl = text0f153990(gdl, x, y, textwidth, textheight);
	gdl = textRender(gdl, &x, &y, text, g_CharsHandelGothicMd, g_FontHandelGothicMd, colour, 0xa0, viGetWidth(), viGetHeight(), 0, 0);
#else
	gdl = text0f153858(gdl, &x, &y, &textwidth, &textheight);
	gdl = textRender(gdl, &x, &y, text, g_CharsHandelGothicMd, g_FontHandelGothicMd, colour, 0x88, viGetWidth(), viGetHeight(), 0, 0);
#endif

	return text0f153780(gdl);
}

/**
 * Round number and phase at the top of the view, in the same place and the
 * same numeric font as One Shall Stand...'s lives. In the middle: during the
 * countdown before a round, what the viewer is in it and the seconds left;
 * and after a conversion, the banner saying the viewer turned.
 */
Gfx *closeEncountersRenderHud(Gfx *gdl)
{
	s32 textwidth;
	s32 textheight;
	s32 x;
	s32 y;
	s32 round;
	s32 phase;
	s32 phasetime60;
	char text[32];
	struct scenariodata_closeencounters *data = &g_ScenarioData.closeencounters;

	if (!g_Vars.currentplayer || !g_Vars.currentplayer->prop || !g_Vars.currentplayer->prop->chr) {
		return gdl;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT && g_CloseEncountersNetBlockSeen) {
		round = g_CloseEncountersNetRound;
		phase = g_CloseEncountersNetPhase;
		phasetime60 = g_CloseEncountersNetTime60;
	} else
#endif
	{
		round = data->round;
		phase = data->phase;
		phasetime60 = data->phasetime60;
	}

	if (phase == CE_PHASE_END) {
		sprintf(text, "ROUND OVER");
	} else {
		sprintf(text, "ROUND %d / %d", round, g_CloseEncountersRounds);
	}

	x = viGetViewLeft() + viGetViewWidth() / 2;
	y = viGetViewTop() + 10;

#ifndef PLATFORM_N64
	const s32 playercount = PLAYERCOUNT();
	if (playercount < 2 || (playercount == 2 && optionsGetScreenSplit() == SCREENSPLIT_HORIZONTAL)) {
		gSPSetExtraGeometryModeEXT(gdl++, G_ASPECT_CENTER_EXT);
	}
#endif

	gdl = text0f153628(gdl);
	textMeasure(&textheight, &textwidth, text, g_CharsHandelGothicXs, g_FontHandelGothicXs, 0);

	x -= textwidth / 2;
	textwidth += x;
	textheight += y;

#if VERSION >= VERSION_NTSC_1_0
	gdl = text0f153990(gdl, x, y, textwidth, textheight);
	gdl = textRender(gdl, &x, &y, text, g_CharsHandelGothicXs, g_FontHandelGothicXs, g_ModColours[MODCOLOUR_KOHHUD], 0xa0, viGetWidth(), viGetHeight(), 0, 0);
#else
	gdl = text0f153858(gdl, &x, &y, &textwidth, &textheight);
	gdl = textRender(gdl, &x, &y, text, g_CharsHandelGothicXs, g_FontHandelGothicXs, g_ModColours[MODCOLOUR_KOHHUD], 0x88, viGetWidth(), viGetHeight(), 0, 0);
#endif
	gdl = text0f153780(gdl);

	if (phase == CE_PHASE_READY) {
		s32 seconds = (phasetime60 + TICKS(60) - 1) / TICKS(60);
		bool infected = closeEncountersIsInfected(g_Vars.currentplayer->prop->chr);

		if (seconds < 0) {
			seconds = 0;
		}

		gdl = closeEncountersRenderCentreText(gdl,
				infected ? "YOU ARE INFECTED" : "YOU ARE A SURVIVOR",
				viGetViewTop() + viGetViewHeight() / 2 - 16,
				infected ? CE_TEXT_RED : g_ModColours[MODCOLOUR_KOHHUD]);

		sprintf(text, "%d", seconds);
		gdl = closeEncountersRenderCentreText(gdl, text,
				viGetViewTop() + viGetViewHeight() / 2 + 14, g_ModColours[MODCOLOUR_KOHHUD]);
	} else if (g_Vars.currentplayernum < ARRAYCOUNT(sCloseEncountersNotice60)
			&& sCloseEncountersNotice60[g_Vars.currentplayernum] > 0) {
		// Woken up as one of them: say so while the new life settles in.
		gdl = closeEncountersRenderCentreText(gdl, "YOU HAVE BEEN INFECTED",
				viGetViewTop() + viGetViewHeight() / 2, CE_TEXT_RED);
	}

#ifndef PLATFORM_N64
	gSPClearExtraGeometryModeEXT(gdl++, G_ASPECT_MODE_EXT);
#endif

	return gdl;
}

/**
 * Put the stock survivor pair in the first two weapon slots when Close Encounters is
 * selected. Called at the menu transition, after the player's own loadout has
 * been snapshotted, so leaving the mode hands it back. The player can then
 * change either slot in the Weapons page to suit the host's match.
 */
void closeEncountersSeedLoadout(void)
{
	g_MpSetup.weapons[0] = (u8) mpLoadoutRowForWeapon(WEAPON_DBSHOTGUN, 0);
	g_MpSetup.weapons[1] = (u8) mpLoadoutRowForWeapon(WEAPON_FALCON2_SCOPE, 0);
}
