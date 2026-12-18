#include <string.h>
#ifndef PLATFORM_N64
#include "system.h"
#include "mod.h"
#endif
#include "game/bot.h"
#include "game/chr.h"
#include "game/player.h"
#include "data.h"

/**
 * CounterStrike
 *
 * A team mode of Counter-Strike-style rounds: every seat has one life per
 * round, and the round ends when only one team has a living member. A
 * simultaneous wipe goes to the team whose member died last (the death
 * hook's order is the record). Rounds are best-of: the slider is the total
 * rounds on offer (odd, default five), and the match ends as soon as a
 * team reaches a majority. If the round clock runs out, the team with
 * more players alive takes the round; level counts draw and replay.
 *
 * Weapons are Loadout's, keyed by scenario instead of by the Start Armed
 * setting: slots 1-2 are handed out at every round start, slots 3-6 are
 * floor pickups with the long Loadout regen, and the round reset restores
 * only the players (floor guns keep their regen timers).
 *
 * Round flow is Close Encounters' soft reset (no stage reload): a frozen
 * countdown, the fight, a short end phase, then fresh lives. Everything is
 * host-authoritative; clients mirror the NETSCEN block (see netscen.c's
 * CST_* offsets).
 */

extern struct menudialogdef g_ExtGameOptionsMenuDialog;
extern s32 g_MpTimeLimit60;

s32 g_CounterStrikeRounds = 5;

#define CST_PHASE_NONE    0
#define CST_PHASE_FIGHT   1
#define CST_PHASE_END     2
#define CST_PHASE_READY   3
#define CST_READY_SECONDS 5
#define CST_END_SECONDS   3

#ifndef PLATFORM_N64
// A client's read of the host's round state.
u8 g_CounterStrikeNetRoundsWon[MAX_TEAMS];
u8 g_CounterStrikeNetRound;
u8 g_CounterStrikeNetPhase;
u16 g_CounterStrikeNetTime60;
s8 g_CounterStrikeNetWinner = -1;
bool g_CounterStrikeNetBlockSeen = false;
#endif

static bool counterStrikeOutOfPlay(s32 index)
{
#ifndef PLATFORM_N64
	if (index >= 0 && index < PLAYERCOUNT() && netPlayerOutOfPlay(index)) {
		return true;
	}
#endif
	return false;
}

static s32 counterStrikeChrIndex(struct chrdata *chr)
{
	s32 i;

	for (i = 0; i < g_MpNumChrs; i++) {
		if (g_MpAllChrPtrs[i] == chr) {
			return i;
		}
	}

	return -1;
}

static s32 counterStrikeMajority(s32 totalrounds)
{
	return totalrounds / 2 + 1;
}

static s32 counterStrikeClampRounds(s32 value)
{
	if (value < 1 || value > 15) {
		return 5;
	}

	// Best-of totals are odd: an even count can tie at the majority line.
	return (value & 1) ? value : value + 1;
}

s32 counterStrikeRoundsWon(s32 teamnum)
{
	if (teamnum < 0 || teamnum >= MAX_TEAMS) {
		return 0;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT && g_CounterStrikeNetBlockSeen) {
		return g_CounterStrikeNetRoundsWon[teamnum];
	}
#endif
	return g_ScenarioData.counterstrike.roundswon[teamnum];
}

static s32 counterStrikePhase(void)
{
#ifndef PLATFORM_N64
	if (NET_CLIENT && g_CounterStrikeNetBlockSeen) {
		return g_CounterStrikeNetPhase;
	}
#endif
	return g_ScenarioData.counterstrike.phase;
}

/**
 * A seat out for the round: its death count has moved past the round's
 * start snapshot. The death record is the truth here, not the chr's state -
 * a human seat's chr stays ACT_STAND once dead (seen 2026-12-18), so an
 * action-type test reads a dead human as alive: the round then waits on a
 * respawn that should never come, and the START that does respawn it is what
 * finally trips the round's end. Bots' chrs do go ACT_DIE/ACT_DEAD, but one
 * test for both is the simpler truth.
 */
static bool counterStrikeSeatSpent(s32 index)
{
	if (index < 0 || index >= g_MpNumChrs || !g_MpAllChrConfigPtrs[index]) {
		return false;
	}

	return g_MpAllChrConfigPtrs[index]->numdeaths > g_ScenarioData.counterstrike.roundstartdeaths[index];
}

/**
 * Teams still in the round, and their living counts. A team with no member
 * in the match (every seat open or empty) does not count: it cannot win a
 * round it never fields.
 */
static s32 counterStrikeAliveTeams(s32 *alivecounts)
{
	bool present[MAX_TEAMS];
	s32 teamsalive = 0;
	s32 i;

	for (i = 0; i < MAX_TEAMS; i++) {
		present[i] = false;
		if (alivecounts) {
			alivecounts[i] = 0;
		}
	}

	for (i = 0; i < g_MpNumChrs; i++) {
		s32 team;

		if (counterStrikeOutOfPlay(i)) {
			continue;
		}

		team = g_MpAllChrConfigPtrs[i]->team;

		if (team < 0 || team >= MAX_TEAMS) {
			continue;
		}

		present[team] = true;

		if (alivecounts && !counterStrikeSeatSpent(i)) {
			alivecounts[team]++;
		}
	}

	for (i = 0; i < MAX_TEAMS; i++) {
		// A present team counts as in while any member stands; without
		// counts the caller only asked who is left, so derive it there too.
		if (present[i] && (alivecounts ? alivecounts[i] > 0 : true)) {
			teamsalive++;
		}
	}

	return teamsalive;
}

/**
 * True once this chr is dead in a round that is not being reset. player.c,
 * chraction.c and modbodies.c ask this beside attritionLivesSpent() /
 * lmsLivesSpent(), so a dead seat spectates until the next round starts
 * fresh lives (the READY phase clears the gate).
 */
bool counterStrikeRoundSpent(struct chrdata *chr)
{
	s32 index;

	if (!chr || !g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_COUNTERSTRIKE) {
		return false;
	}

	if (counterStrikePhase() == CST_PHASE_READY) {
		return false;
	}

	index = counterStrikeChrIndex(chr);

	if (index < 0) {
		return false;
	}

	if (counterStrikeOutOfPlay(index)) {
		return true;
	}

	// The death record, not the chr's state: a dead human's chr stays
	// ACT_STAND, and a chr-state test reads that seat as alive.
	return counterStrikeSeatSpent(index);
}

bool counterStrikeRoundInProgress(void)
{
	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_COUNTERSTRIKE) {
		return true;
	}

	return counterStrikePhase() == CST_PHASE_FIGHT;
}

bool counterStrikeCountdownActive(void)
{
	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_COUNTERSTRIKE) {
		return false;
	}

	return counterStrikePhase() == CST_PHASE_READY;
}

void counterStrikeStageReset(void)
{
	memset(&g_ScenarioData.counterstrike, 0, sizeof(g_ScenarioData.counterstrike));
	g_ScenarioData.counterstrike.lastdeathteam = -1;
	g_ScenarioData.counterstrike.roundwinner = -1;
	g_ScenarioData.counterstrike.matchwinner = -1;

#ifndef PLATFORM_N64
	memset(g_CounterStrikeNetRoundsWon, 0, sizeof(g_CounterStrikeNetRoundsWon));
	g_CounterStrikeNetRound = 0;
	g_CounterStrikeNetPhase = 0;
	g_CounterStrikeNetTime60 = 0;
	g_CounterStrikeNetWinner = -1;
	g_CounterStrikeNetBlockSeen = false;
#endif
}

void counterStrikeInit(void)
{
	// Teams are the mode. The host's slots are the setup as they stand:
	// 1-2 spawn as the kit, 3-6 are the floor, and nothing is overwritten.
	g_MpSetup.options |= MPOPTION_TEAMSENABLED;
	counterStrikeStageReset();

	// A challenge's Lives/Rounds row sets the total rounds on offer, as
	// Attrition's sets its pool (attrition.inc). The clamp keeps best-of
	// totals odd and in range; an absent row (0) leaves the slider's value.
	if (g_BossFile.locktype == MPLOCKTYPE_CHALLENGE && g_ChallengeMode && g_MpChallengeIndex < 30) {
		const s32 tier = challengeRecordTier(challengeHumanCount()) - 1;
		const s32 rounds = g_MpPlusChallengeLives[g_MpChallengeIndex][tier];

		if (rounds >= 1) {
			g_CounterStrikeRounds = counterStrikeClampRounds(rounds);
		}
	}
}

void counterStrikeWriteSave(struct savebuffer *buffer)
{
	savebufferOr(buffer, g_CounterStrikeRounds, 32);
}

void counterStrikeReadSave(struct savebuffer *buffer, u8 version)
{
	g_CounterStrikeRounds = counterStrikeClampRounds(savebufferReadBits(buffer, 32));
}

MenuItemHandlerResult menuhandlerMpCounterStrikeRounds(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETSLIDER:
		data->slider.value = (g_CounterStrikeRounds - 1) / 2;
		break;
	case MENUOP_SET:
		g_CounterStrikeRounds = data->slider.value * 2 + 1;
		break;
	case MENUOP_GETSLIDERLABEL:
		sprintf(data->slider.label, "%d", data->slider.value * 2 + 1);
		break;
	}

	return 0;
}

static void counterStrikeStartRound(s32 round)
{
	struct scenariodata_counterstrike *data = &g_ScenarioData.counterstrike;
	s32 i;
	char text[80];

	data->round = round;
	data->phase = CST_PHASE_READY;
	data->roundtime60 = g_MpTimeLimit60 > 0 ? g_MpTimeLimit60 : TICKS(180 * 60);
	data->phasetime60 = TICKS(CST_READY_SECONDS * 60);
	data->lastdeathseq = 0;
	data->lastdeathteam = -1;
	data->roundwinner = -1;

	// The death record's snapshot: a seat that dies from here is out for
	// this round (counterStrikeSeatSpent reads it past this mark).
	for (i = 0; i < g_MpNumChrs && i < MAX_MPCHRS; i++) {
		data->roundstartdeaths[i] = g_MpAllChrConfigPtrs[i]
				? (s16)g_MpAllChrConfigPtrs[i]->numdeaths : 0;
	}

	// Fresh lives for every seat, asked of the engine the way Close
	// Encounters asks: playerStartNewLife() has one sanctioned call site,
	// and the spawn branches hand out the Loadout kit to its settings.
	for (i = 0; i < PLAYERCOUNT() && i < ARRAYCOUNT(g_Vars.players); i++) {
		if (g_Vars.players[i] && !counterStrikeOutOfPlay(i)) {
			g_Vars.players[i]->dostartnewlife = true;
		}
	}

	for (i = 0; i < g_BotCount; i++) {
		botSpawn(g_MpBotChrPtrs[i], true);
	}

	sprintf(text, "ROUND %d\n", round);
	hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);
	sysLogPrintf(LOG_NOTE, "counterstrike: round %d started", round);
}

static void counterStrikeEndRound(s32 winnerteam)
{
	struct scenariodata_counterstrike *data = &g_ScenarioData.counterstrike;
	char text[96];

	if (data->phase != CST_PHASE_FIGHT) {
		return;
	}

	data->phase = CST_PHASE_END;
	data->phasetime60 = TICKS(CST_END_SECONDS * 60);
	data->roundwinner = winnerteam;

	if (winnerteam >= 0 && winnerteam < MAX_TEAMS) {
		data->roundswon[winnerteam]++;

		if (data->roundswon[winnerteam] >= counterStrikeMajority(g_CounterStrikeRounds)) {
			data->matchwinner = winnerteam;
		}

		sprintf(text, "%s wins the round\n", g_BossFile.teamnames[winnerteam]);
	} else {
		sprintf(text, "ROUND DRAWN\n");
	}

	hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);
	sysLogPrintf(LOG_NOTE, "counterstrike: round %d over, winner team %d", data->round, winnerteam);
}

void counterStrikeTick(void)
{
	struct scenariodata_counterstrike *data = &g_ScenarioData.counterstrike;
	const s32 stepticks60 = g_Vars.lvupdate60 > 4 ? 4 : g_Vars.lvupdate60;

	if (!g_Vars.normmplayerisrunning) {
		return;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT) {
		return;
	}
#endif

	if (!data->inited) {
		if (g_MpNumChrs <= 0) {
			return;
		}

		data->inited = true;
		counterStrikeStartRound(1);
		return;
	}

	if (data->phase == CST_PHASE_READY) {
		if (g_Vars.tickmode != TICKMODE_MPSWIRL) {
			data->phasetime60 -= stepticks60;
		}

		if (data->phasetime60 <= 0) {
			data->phase = CST_PHASE_FIGHT;
		}
	} else if (data->phase == CST_PHASE_FIGHT) {
		s32 alivecounts[MAX_TEAMS];
		s32 teamsalive;
		s32 i;
		s32 bestteam = -1;
		s32 bestcount = -1;
		bool tied = false;

		data->roundtime60 -= g_Vars.lvupdate60;
		teamsalive = counterStrikeAliveTeams(alivecounts);

		if (teamsalive <= 1) {
			s32 winner = -1;

			if (teamsalive == 1) {
				for (i = 0; i < MAX_TEAMS; i++) {
					if (alivecounts[i] > 0) {
						winner = i;
						break;
					}
				}
			} else {
				// A simultaneous wipe: the team whose member died last
				// in the host's own death order takes the round.
				winner = data->lastdeathteam;
			}

			counterStrikeEndRound(winner);
			return;
		}

		if (data->roundtime60 <= 0) {
			for (i = 0; i < MAX_TEAMS; i++) {
				if (alivecounts[i] > bestcount) {
					bestcount = alivecounts[i];
					bestteam = i;
					tied = false;
				} else if (alivecounts[i] == bestcount && alivecounts[i] > 0) {
					tied = true;
				}
			}

			counterStrikeEndRound(tied ? -1 : bestteam);
		}
	} else if (data->phase == CST_PHASE_END) {
		data->phasetime60 -= stepticks60;

		if (data->phasetime60 <= 0 && data->matchwinner < 0) {
			// A drawn round replays under the same number.
			counterStrikeStartRound(data->roundwinner >= 0 ? data->round + 1 : data->round);
		}
	}
}

s32 counterStrikeMatchOver(void)
{
	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_COUNTERSTRIKE) {
		return 0;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT && g_CounterStrikeNetBlockSeen) {
		return g_CounterStrikeNetWinner >= 0;
	}
#endif
	return g_ScenarioData.counterstrike.matchwinner >= 0
		&& g_ScenarioData.counterstrike.phase == CST_PHASE_END;
}

/**
 * Called from mpstatsRecordDeath() for both suicides and kills. Records the
 * death's order and team: a simultaneous wipe is decided by whose member
 * died last, and the host processes deaths one at a time, so the sequence
 * is exact even inside a single explosion.
 */
void counterStrikeHandleDeath(s32 attackerindex, s32 victimindex)
{
	struct scenariodata_counterstrike *data = &g_ScenarioData.counterstrike;

	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_COUNTERSTRIKE
			|| NET_CLIENT || victimindex < 0 || victimindex >= g_MpNumChrs
			|| data->phase != CST_PHASE_FIGHT || counterStrikeOutOfPlay(victimindex)) {
		return;
	}

	data->lastdeathseq++;
	data->lastdeathteam = g_MpAllChrConfigPtrs[victimindex]->team;
}

/**
 * Score is the team's rounds won. The team rankings count it once per team
 * (mplayer.c), and kills break a player's tie there.
 */
void counterStrikeCalculatePlayerScore(struct mpchrconfig *mpchr, s32 mpchrnum, s32 *score, s32 *deaths)
{
	if (mpchrnum >= 0 && mpchrnum < g_MpNumChrs && counterStrikeOutOfPlay(mpchrnum)) {
		*score = 0;
	} else {
		*score = counterStrikeRoundsWon(mpchr->team);
	}

	*deaths = mpchr->numdeaths;
}

static Gfx *counterStrikeRenderCentreText(Gfx *gdl, char *text, s32 y, u32 colour)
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

Gfx *counterStrikeRenderHud(Gfx *gdl)
{
	s32 textwidth;
	s32 textheight;
	s32 x;
	s32 y;
	s32 round;
	s32 phase;
	s32 phasetime60;
	char text[64];
	struct player *player = g_Vars.currentplayer;

	if (!player || !player->prop || !player->prop->chr) {
		return gdl;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT && g_CounterStrikeNetBlockSeen) {
		round = g_CounterStrikeNetRound;
		phase = g_CounterStrikeNetPhase;
		phasetime60 = g_CounterStrikeNetTime60;
	} else
#endif
	{
		round = g_ScenarioData.counterstrike.round;
		phase = g_ScenarioData.counterstrike.phase;
		phasetime60 = g_ScenarioData.counterstrike.phasetime60;
	}

	if (phase == CST_PHASE_END) {
		sprintf(text, "ROUND OVER");
	} else {
		sprintf(text, "ROUND %d / %d", round, g_CounterStrikeRounds);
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

	if (phase == CST_PHASE_READY) {
		s32 seconds = (phasetime60 + TICKS(60) - 1) / TICKS(60);

		if (seconds < 0) {
			seconds = 0;
		}

		sprintf(text, "%d", seconds);
		gdl = counterStrikeRenderCentreText(gdl, text,
				viGetViewTop() + viGetViewHeight() / 2 + 14, g_ModColours[MODCOLOUR_KOHHUD]);
	} else if (phase == CST_PHASE_END) {
		// The host knows who took the round; a client reads only the
		// published round count, so its ROUND OVER line stands on its own.
		const s32 winner = g_ScenarioData.counterstrike.roundwinner;

		if (winner >= 0 && winner < MAX_TEAMS) {
			sprintf(text, "%s WINS THE ROUND", g_BossFile.teamnames[winner]);
			gdl = counterStrikeRenderCentreText(gdl, text,
					viGetViewTop() + viGetViewHeight() / 2, g_ModColours[MODCOLOUR_KOHHUD]);
		}
	}

#ifndef PLATFORM_N64
	gSPClearExtraGeometryModeEXT(gdl++, G_ASPECT_MODE_EXT);
#endif

	return gdl;
}

void counterStrikeSelfTest(void)
{
	s32 checks = 0;
	s32 failed = 0;
#define CST_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "counterstrike test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "counterstrike test: FAIL %s", what); \
			failed++; \
		} \
	} while (0)

	CST_CHECK(counterStrikeMajority(5) == 3, "best of five needs three");
	CST_CHECK(counterStrikeMajority(1) == 1, "best of one needs one");
	CST_CHECK(counterStrikeMajority(15) == 8, "best of fifteen needs eight");
	CST_CHECK(counterStrikeClampRounds(5) == 5, "five stands");
	CST_CHECK(counterStrikeClampRounds(4) == 5, "an even total rounds up to odd");
	CST_CHECK(counterStrikeClampRounds(0) == 5, "zero falls back to five");
	CST_CHECK(counterStrikeClampRounds(99) == 5, "past the top falls back to five");
	CST_CHECK(counterStrikeRoundsWon(0) == 0 && counterStrikeRoundsWon(MAX_TEAMS) == 0,
			"round wins read zeroed and out-of-range teams read zero");

	// A seat's spent state follows the death record, not the chr's state:
	// a seat whose numdeaths has moved past the round's snapshot is out,
	// one at or below it stands. (A dead human's chr stays ACT_STAND - the
	// chr-state test that read it as alive is gone.)
	{
		struct mpchrconfig fake;
		s32 keepnum = g_MpNumChrs;
		struct mpchrconfig *keep0 = g_MpAllChrConfigPtrs[0];

		memset(&fake, 0, sizeof(fake));
		g_MpAllChrConfigPtrs[0] = &fake;
		g_MpNumChrs = 1;
		g_ScenarioData.counterstrike.roundstartdeaths[0] = 2;

		fake.numdeaths = 2;
		CST_CHECK(!counterStrikeSeatSpent(0), "a seat at its snapshot stands");
		fake.numdeaths = 3;
		CST_CHECK(counterStrikeSeatSpent(0), "a seat past its snapshot is out");
		CST_CHECK(!counterStrikeSeatSpent(-1) && !counterStrikeSeatSpent(1),
				"seats outside the match are not spent");

		g_MpNumChrs = keepnum;
		g_MpAllChrConfigPtrs[0] = keep0;
	}

#undef CST_CHECK

	if (failed == 0) {
		sysLogPrintf(LOG_NOTE, "counterstrike test: all %d checks as expected", checks);
	} else {
		sysLogPrintf(LOG_NOTE, "counterstrike test: %d of %d checks as expected: %d FAILED", checks - failed, checks, failed);
	}
}

struct menuitem g_CounterStrikeOptionsMenuItems[] = {
	{
		MENUITEMTYPE_SLIDER,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t) "Rounds\n",
		7,
		menuhandlerMpCounterStrikeRounds,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_222, // "One-Hit Kills"
		MPOPTION_ONEHITKILLS,
		menuhandlerMpOneHitKills,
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

struct menudialogdef g_CounterStrikeOptionsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t) "CounterStrike Options\n",
	g_CounterStrikeOptionsMenuItems,
	mpOptionsMenuDialog,
	MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_LITERAL_TEXT,
	&g_ExtGameOptionsMenuDialog,
};
