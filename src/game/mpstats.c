#include <ultra64.h>
#include "constants.h"
#include "game/cheats.h"
#include "game/inv.h"
#include "game/bondgun.h"
#include "game/game_0b0fd0.h"
#include "game/player.h"
#include "game/hudmsg.h"
#include "game/playermgr.h"
#include "game/mplayer/setup.h"
#include "game/botcmd.h"
#include "game/botinv.h"
#include "game/lang.h"
#include "game/modalarm.h"
#include "game/modoptions.h"
#include "game/mplayer/mplayer.h"
#include "game/mplayer/scenarios.h"
#include "game/mpstats.h"
#include "game/options.h"
#include "system.h"
#include "bss.h"
#include "data.h"
#include "types.h"
#include "net/net.h"
#include "killfeed.h"

u32 var80070590 = 0x00000000;

// (The forward declaration of mpstatsGsetIsMelee that used to sit here went
// with this file's header being included - the assists' constants live there
// too, 2026-12-18.)

// Chr hits are counted once per victim per shot (s_ShotSerial advances on
// every counted shot). A penetrating shot and a shotgun trigger both reach
// chrDamage() several times; distinct victims each count, the same victim
// does not count twice for one shot.
static u32 s_ShotSerial;
static u32 s_ShotVictimSerial;
static s32 s_ShotVictimCount;
static struct prop *s_ShotVictims[40];

// Melee is never a shot: punches, whips and knife strokes do not fire, so
// they must not enter either side of accuracy. chrDamage reaches here for
// every landed blow, and a melee-only player otherwise reads hits with no
// shots behind them - accuracy past 100% for free. The thrown knife and a
// pistol-whip are both INVENTORYFUNCTYPE_MELEE functions, thrown or not;
// an explosive throw is a projectile function and stays counted.
void mpstatsIncrementPlayerShotCount(struct gset *gset, s32 region)
{
	if (!weaponHasFlag(gset->weaponnum, WEAPONFLAG_DONTCOUNTSHOTS) && !mpstatsGsetIsMelee(gset)) {
		g_Vars.currentplayerstats->shotcount[region]++;
	}
}

void mpstatsIncrementPlayerShotCount2(struct gset *gset, s32 region)
{
	if (region == 0) {
		if (!weaponHasFlag(gset->weaponnum, WEAPONFLAG_DONTCOUNTSHOTS) && !mpstatsGsetIsMelee(gset)) {
			var80070590 = 1;
			g_Vars.currentplayerstats->shotcount[region]++;
			s_ShotSerial++;
		}
	} else {
		if (var80070590) {
			if (!weaponHasFlag(gset->weaponnum, WEAPONFLAG_DONTCOUNTSHOTS) && !mpstatsGsetIsMelee(gset)) {
				g_Vars.currentplayerstats->shotcount[region]++;
			}

			var80070590 = 0;
		}
	}
}

bool mpstatsGsetIsMelee(struct gset *gset)
{
	struct weaponfunc *func = gsetGetWeaponFunction(gset);

	return func && (func->type & 0xff) == INVENTORYFUNCTYPE_MELEE;
}

void mpstatsRecordChrHit(struct gset *gset, struct prop *victim, s32 region)
{
	s32 i;

	if (weaponHasFlag(gset->weaponnum, WEAPONFLAG_DONTCOUNTSHOTS) || mpstatsGsetIsMelee(gset)) {
		return;
	}

	if (s_ShotVictimSerial != s_ShotSerial) {
		s_ShotVictimSerial = s_ShotSerial;
		s_ShotVictimCount = 0;
	}

	for (i = 0; i < s_ShotVictimCount; i++) {
		if (s_ShotVictims[i] == victim) {
			return;
		}
	}

	if (s_ShotVictimCount < (s32) (sizeof(s_ShotVictims) / sizeof(s_ShotVictims[0]))) {
		s_ShotVictims[s_ShotVictimCount++] = victim;
	}

	g_Vars.currentplayerstats->shotcount[region]++;
}

void mpstats0f0b0520(void)
{
	var80070590 = 0;
}

s32 mpstatsGetPlayerShotCountByRegion(u32 type)
{
	return g_Vars.currentplayerstats->shotcount[type];
}

// Every shot that hit an enemy: head, body, limb, gun and hat hits on a
// chr, plus blast hits (which land in the body region). A gun or hat hit
// deals no damage but still counts - the shot connected. Melee is excluded
// at the point of counting, and so are object hits, which are a bullet
// striking a destructible prop in the world rather than an enemy.
// This is what accuracy divides by the shots fired, and what the end
// screen's Total hits row shows.
s32 mpstatsGetPlayerHitCount(void)
{
	s32 total = 0;
	s32 i;

	for (i = SHOTREGION_HEAD; i <= SHOTREGION_HAT; i++) {
		total += g_Vars.currentplayerstats->shotcount[i];
	}

	return total;
}

void mpstatsIncrementTotalKillCount(void)
{
	g_Vars.killcount++;
}

void mpstatsIncrementTotalKnockoutCount(void)
{
	g_Vars.knockoutcount++;
}

void mpstatsDecrementTotalKnockoutCount(void)
{
	g_Vars.knockoutcount--;
}

u8 mpstatsGetTotalKnockoutCount(void)
{
	return g_Vars.knockoutcount;
}

u32 mpstatsGetTotalKillCount(void)
{
	return g_Vars.killcount;
}

void mpstatsRecordPlayerKill(void)
{
	char text[256];
	s32 simulkills;
	s32 duration;
	s32 time;

	g_Vars.currentplayerstats->killcount++;
	g_Vars.currentplayer->killsthislife++;

	// The best single life so far. killsthislife is reset by playerSpawn(), so it
	// is exactly the kills since the last respawn; taking the height here rather
	// than at death also catches a spree that ended with the match. maxkills was a
	// stock field this build never filled.
	if ((s32) g_Vars.currentplayer->killsthislife > g_Vars.currentplayerstats->maxkills) {
		g_Vars.currentplayerstats->maxkills = g_Vars.currentplayer->killsthislife;
	}

	if (g_Vars.normmplayerisrunning) {
		time = playerGetMissionTime();

		// Show HUD message
		// "Kill count: %d"
		sprintf(text, "%s: %d\n", langGet(L_GUN_001), g_Vars.currentplayerstats->killcount);
		hudmsgCreate(text, HUDMSGTYPE_DEFAULT);

		// Update slowest/fastest two kills
		if (g_Vars.currentplayerstats->killcount > 1) {
			duration = time - g_Vars.currentplayer->lastkilltime60;

			if (duration > g_Vars.currentplayerstats->slowest2kills) {
				g_Vars.currentplayerstats->slowest2kills = duration;
			}

			if (duration < g_Vars.currentplayerstats->fastest2kills) {
				g_Vars.currentplayerstats->fastest2kills = duration;
			}
		}

		// Update max simultaneous kills
		simulkills = 1;

		g_Vars.currentplayer->lastkilltime60_4 = g_Vars.currentplayer->lastkilltime60_3;
		g_Vars.currentplayer->lastkilltime60_3 = g_Vars.currentplayer->lastkilltime60_2;
		g_Vars.currentplayer->lastkilltime60_2 = g_Vars.currentplayer->lastkilltime60;
		g_Vars.currentplayer->lastkilltime60 = time;

		if (g_Vars.currentplayer->lastkilltime60_2 != -1 && g_Vars.currentplayer->lastkilltime60 - g_Vars.currentplayer->lastkilltime60_2 < 120) {
			simulkills++;

			if (g_Vars.currentplayer->lastkilltime60_3 != -1 && g_Vars.currentplayer->lastkilltime60 - g_Vars.currentplayer->lastkilltime60_3 < 120) {
				simulkills++;

				if (g_Vars.currentplayer->lastkilltime60_4 != -1 && g_Vars.currentplayer->lastkilltime60 - g_Vars.currentplayer->lastkilltime60_4 < 120) {
					simulkills++;
				}
			}
		}

		if (simulkills > g_Vars.currentplayerstats->maxsimulkills) {
			g_Vars.currentplayerstats->maxsimulkills = simulkills;
		}

		// Count the streaks too, not just the biggest one: every kill that extends
		// a streak is a multi-kill, so four kills inside the window add three.
		// maxsimulkills above only records the largest single streak. Suicides
		// share the window code above but are not kills and are not counted.
		if (simulkills > 1) {
			g_Vars.currentplayerstats->multikillcount += simulkills - 1;
		}
	}
}

s32 mpstatsGetPlayerKillCount(void)
{
	return g_Vars.currentplayerstats->killcount;
}

/**
 * The kills-only score for one chr: an enemy killed adds one, a teammate
 * killed takes one away (the same sign the default scenario score gives a
 * friendly-fire kill), and suicides are not kills at all. Objective points
 * are deliberately absent: a King of the Hill score has nothing to do with
 * how many people a player shot, which is what the KILLS bonus grades.
 *
 * killcounts is indexed by config/chr number, not by chr slot, and is
 * replicated for simulants too, so this works for every row of the end
 * screen's player dropdown as well as for the host's grading.
 */
s32 mpstatsGetPlayerKillScore(s32 chrnum)
{
	struct mpchrconfig *mpchr;
	s32 score = 0;
	s32 i;

	if (chrnum < 0 || chrnum >= MAX_MPCHRS) {
		return 0;
	}

	mpchr = MPCHR(chrnum);
	for (i = 0; i < MAX_MPCHRS; i++) {
		if (i == chrnum) {
			continue;
		}

		if ((g_MpSetup.options & MPOPTION_TEAMSENABLED) && MPCHR(i)->team == mpchr->team) {
			score -= mpchr->killcounts[i];
		} else {
			score += mpchr->killcounts[i];
		}
	}

	return score;
}

void mpstatsIncrementPlayerGgKillCount(void)
{
	g_Vars.currentplayerstats->ggkillcount++;
}

void mpstatsRecordPlayerDeath(void)
{
	char buffer[256];

	g_Vars.currentplayer->deathcount++;

	if (g_Vars.normmplayerisrunning) {
		if (g_Vars.currentplayer->deathcount == 1) {
			sprintf(buffer, langGet(L_GUN_002)); // "Died once"
		} else {
			sprintf(buffer, "%s %d %s\n",
					langGet(L_GUN_003), // "Died"
					g_Vars.currentplayer->deathcount,
					langGet(L_GUN_004)); // "times"
		}

		hudmsgCreate(buffer, HUDMSGTYPE_DEFAULT);
	}
}

void mpstatsRecordPlayerSuicide(void)
{
	char text[256];
	s32 simulkills;
	s32 duration;
	s32 time;
	s32 mpindex;
	struct mpchrconfig *mpchr;

	if (g_Vars.normmplayerisrunning) {
		time = playerGetMissionTime();
		mpindex = g_Vars.currentplayerstats->mpindex;

		mpchr = MPCHR(mpindex);

		// Show HUD message
		// "Suicide count: %d"
		sprintf(text, "%s: %d\n", langGet(L_GUN_005), mpchr->killcounts[mpindex]);
		hudmsgCreate(text, HUDMSGTYPE_DEFAULT);

		// Update slowest/fastest two kills
		if (g_Vars.currentplayerstats->killcount > 1) {
			duration = time - g_Vars.currentplayer->lastkilltime60;

			if (duration > g_Vars.currentplayerstats->slowest2kills) {
				g_Vars.currentplayerstats->slowest2kills = duration;
			}

			if (duration < g_Vars.currentplayerstats->fastest2kills) {
				g_Vars.currentplayerstats->fastest2kills = duration;
			}
		}

		// Update max simultaneous kills
		simulkills = 1;

		g_Vars.currentplayer->lastkilltime60_4 = g_Vars.currentplayer->lastkilltime60_3;
		g_Vars.currentplayer->lastkilltime60_3 = g_Vars.currentplayer->lastkilltime60_2;
		g_Vars.currentplayer->lastkilltime60_2 = g_Vars.currentplayer->lastkilltime60;
		g_Vars.currentplayer->lastkilltime60 = time;

		if (g_Vars.currentplayer->lastkilltime60_2 != -1 && g_Vars.currentplayer->lastkilltime60 - g_Vars.currentplayer->lastkilltime60_2 < 120) {
			simulkills++;

			if (g_Vars.currentplayer->lastkilltime60_3 != -1 && g_Vars.currentplayer->lastkilltime60 - g_Vars.currentplayer->lastkilltime60_3 < 120) {
				simulkills++;

				if (g_Vars.currentplayer->lastkilltime60_4 != -1 && g_Vars.currentplayer->lastkilltime60 - g_Vars.currentplayer->lastkilltime60_4 < 120) {
					simulkills++;
				}
			}
		}

		if (simulkills > g_Vars.currentplayerstats->maxsimulkills) {
			g_Vars.currentplayerstats->maxsimulkills = simulkills;
		}
	}
}

// ---------------------------------------------------------------------------
// Assists (2026-12-18): the memory of who softened whom up, and the award a
// death makes of it. Per (attacker, victim) pair: the tick of the last hit,
// and the damage totalled since the streak last broke (a gap over the window
// breaks it, so old chip damage never qualifies a later kill). The clock is
// the level's 60ths, paused with the level, as the kill feed's is.
// ---------------------------------------------------------------------------

// Indexed by mpchr slot, not player slot: a simulant sits past PLAYERCOUNT()
// in g_MpAllChrPtrs and has no g_Vars.players entry, so both the damage memory
// and the award index by mpchr slot (MAX_MPCHRS bounds the array). The award's
// counter write stays inside MAX_PLAYERS, where playerstats reaches.
static s32 s_AssistLastHit[MAX_MPCHRS][MAX_MPCHRS];
static f32 s_AssistStreak[MAX_MPCHRS][MAX_MPCHRS];

// The death being recorded: who it assisted, mpchr indices in award order,
// for DEATH (E6) to carry and the kill feed to list under the kill line.
static s32 s_DeathAssists[MPSTATS_MAX_FEED_ASSISTS];
static s32 s_DeathAssistCount;

void mpstatsNoteDamage(s32 aplayernum, s32 vplayernum, f32 damage)
{
	const s32 now = g_Vars.lvframe60;

	if (!g_Vars.normmplayerisrunning || damage <= 0) {
		return;
	}

	if (aplayernum < 0 || vplayernum < 0 || aplayernum == vplayernum
			|| aplayernum >= MAX_MPCHRS || vplayernum >= MAX_MPCHRS) {
		return;
	}

	if (s_AssistStreak[aplayernum][vplayernum] > 0
			&& now - s_AssistLastHit[aplayernum][vplayernum] > MPSTATS_ASSIST_WINDOW) {
		s_AssistStreak[aplayernum][vplayernum] = 0;
	}

	s_AssistLastHit[aplayernum][vplayernum] = now;
	s_AssistStreak[aplayernum][vplayernum] += damage;
}

s32 mpstatsAwardAssists(s32 aplayernum, s32 vplayernum)
{
	s32 i;
	const s32 now = g_Vars.lvframe60;

	s_DeathAssistCount = 0;
#ifndef PLATFORM_N64
	if (NET_CLIENT) {
		return 0;
	}
#endif

	// Team modes only: in a free-for-all everyone damages everyone, and the
	// row would read as noise rather than credit.
	if (!g_Vars.normmplayerisrunning || !(g_MpSetup.options & MPOPTION_TEAMSENABLED)
			|| vplayernum < 0 || vplayernum >= MAX_MPCHRS) {
		return 0;
	}

	// The bar doubles when the Spartan Shield option is on: every chr starts
	// with a full shield, so softening one up takes more than the base.
	const f32 assist_damage = (g_MpSetup.options & MPOPTION_SPARTANSHIELD)
			? MPSTATS_ASSIST_DAMAGE * 2.0f : MPSTATS_ASSIST_DAMAGE;

	for (i = 0; i < MAX_MPCHRS; i++) {
		// the victim's own damage is no self-assist, and the killer is the
		// killer: neither assists their own death
		if (i == vplayernum || i == aplayernum) {
			continue;
		}

		if (s_AssistLastHit[i][vplayernum] < 0
				|| now - s_AssistLastHit[i][vplayernum] > MPSTATS_ASSIST_WINDOW
				|| s_AssistStreak[i][vplayernum] * 8.0f < assist_damage) {
			continue;
		}

		// playerstats reaches MAX_PLAYERS; a simulant past it has no record
		// (the end screen shows it a dash), so its assist counts for the
		// feed line only
		if (i < MAX_PLAYERS) {
			g_Vars.playerstats[i].assists++;
		}

		if (s_DeathAssistCount < MPSTATS_MAX_FEED_ASSISTS) {
			s_DeathAssists[s_DeathAssistCount++] = i;
		}
	}

	return s_DeathAssistCount;
}

void mpstatsResetAssists(void)
{
	s32 i;
	s32 j;

	for (i = 0; i < MAX_MPCHRS; i++) {
		for (j = 0; j < MAX_MPCHRS; j++) {
			s_AssistLastHit[i][j] = -1;
			s_AssistStreak[i][j] = 0;
		}
	}

	s_DeathAssistCount = 0;
}

s32 mpstatsDeathAssistCount(void)
{
	return s_DeathAssistCount;
}

s32 mpstatsDeathAssist(s32 i)
{
	if (i < 0 || i >= s_DeathAssistCount) {
		return -1;
	}

	return s_DeathAssists[i];
}

void mpstatsRecordDeath(s32 aplayernum, s32 vplayernum)
{
	s32 vmpindex = -1;
	struct mpchrconfig *vmpchr = NULL;
	s32 ampindex;
	struct mpchrconfig *ampchr = NULL;
	s32 prevplayernum;
	s32 nassists;
	char text[256];

	// The assists first: the host's DEATH event (E6) below carries this
	// death's list, and the feed's assist lines follow the kill line.
	nassists = mpstatsAwardAssists(aplayernum, vplayernum);

	if (g_NetMode != NETMODE_NONE && netEvRecordDeath(aplayernum, vplayernum)) return; // netplay E6: the host's deaths, by mpchr slot

#ifndef PLATFORM_N64
	// A death in a Combat Simulator match whose victim is not in the match
	// is one of the Guards Alerted! reinforcements (modalarm.c). Stock never
	// records one - every victim it knows is a player or a simulant - and
	// the attacker branch below would credit a kill for it, so the guards
	// would decide the score. They are an obstacle, not points: nothing is
	// recorded. Co-op keeps counting its mission guards as it always has.
	if (g_Vars.normmplayerisrunning && vplayernum < 0) {
		modAlarmRecordGuardKill(aplayernum);

		if (aplayernum >= 0 && aplayernum < PLAYERCOUNT()) {
			// "Guards killed: %d", the way a kill says "Kill count"
			prevplayernum = g_Vars.currentplayernum;
			setCurrentPlayerNum(aplayernum);
			sprintf(text, "Guards killed: %d\n", modAlarmGetGuardKills(aplayernum));
			hudmsgCreate(text, HUDMSGTYPE_DEFAULT);
			setCurrentPlayerNum(prevplayernum);
		}

		return;
	}

	// A death with no attacker in the match is a guard's doing while the
	// guards are about - it is what a guard's shot arrives as, since a guard
	// has no slot to be named by.
	if (g_Vars.normmplayerisrunning && aplayernum < 0 && vplayernum >= 0 && modIsGuardsAlertedOn()) {
		modAlarmRecordGuardDeath(vplayernum);
	}
#endif

	if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_POPACAP && !NET_CLIENT) { // netplay: a client's Pop a Cap state is the host's block
		pacHandleDeath(aplayernum, vplayernum);
	}

	if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_VIP && !NET_CLIENT) { // netplay: a client's VIP state is the host's block
		vipHandleDeath(aplayernum, vplayernum);
	}

#ifndef PLATFORM_N64
	killfeedRecord(aplayernum, vplayernum); // the kill feed's line (drawing only)

	// the assist lines under it: "Z [assist] Y", the weapon slot wearing the
	// word. A client's own replay gets its list from DEATH instead (the award
	// above answered 0 there), pushed where the event is applied.
	{
		s32 assist;

		for (assist = 0; assist < nassists; assist++) {
			killfeedRecordAssist(mpstatsDeathAssist(assist), vplayernum);
		}
	}
#endif

	// Find attacker and victim mpchrs
	if (aplayernum >= 0) {
		ampindex = func0f18d074(aplayernum);

		if (ampindex >= 0) {
			ampchr = MPCHR(ampindex);
		}
	}

	if (vplayernum >= 0) {
		vmpindex = func0f18d074(vplayernum);

		if (vmpindex >= 0) {
			vmpchr = MPCHR(vmpindex);
		}
	}

	if (vplayernum >= 0 && aplayernum == vplayernum) {
		// Player suicide
		if (vmpchr && vmpindex >= 0) {
			vmpchr->numdeaths++;
			vmpchr->killcounts[vmpindex]++;
		}

#ifndef PLATFORM_N64
		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_LASTMANSTANDING && !NET_CLIENT) {
			lmsHandleDeath(aplayernum, vplayernum);
		}

		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_ATTRITION && !NET_CLIENT) {
			attritionHandleDeath(aplayernum, vplayernum);
		}

		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_CLOSEENCOUNTERS && !NET_CLIENT) {
			closeEncountersHandleDeath(aplayernum, vplayernum);
		}

		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_GUNGAME && !NET_CLIENT) {
			gungameHandleSuicide(vplayernum);
		}

		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_JUGGERNAUT && !NET_CLIENT) {
			juggernautHandleSuicide(vplayernum);
		}

		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_COUNTERSTRIKE && !NET_CLIENT) {
			counterStrikeHandleDeath(aplayernum, vplayernum);
		}
#endif

		if (vplayernum < PLAYERCOUNT()) {
			prevplayernum = g_Vars.currentplayernum;
			setCurrentPlayerNum(vplayernum);
			mpstatsRecordPlayerSuicide();
			setCurrentPlayerNum(prevplayernum);
		}
	} else {
		// Normal kill
		if (vplayernum >= 0) {
			if (vmpchr) {
				vmpchr->numdeaths++;
			}

			if (vplayernum < PLAYERCOUNT()) {
				// Victim was a player
				prevplayernum = g_Vars.currentplayernum;
				setCurrentPlayerNum(vplayernum);

				if (g_Vars.normmplayerisrunning && aplayernum >= 0) {
					// "Killed by %s"
					sprintf(text, "%s %s", langGet(L_MISC_183), g_MpAllChrConfigPtrs[aplayernum]->name);
					hudmsgCreate(text, HUDMSGTYPE_DEFAULT);
				}

				mpstatsRecordPlayerDeath();
				setCurrentPlayerNum(prevplayernum);
			}
		}

		if (ampchr && vmpindex >= 0) {
			ampchr->killcounts[vmpindex]++;
		}

#ifndef PLATFORM_N64
		// One Shall Stand...: report the life just lost. This sits after the
		// numdeaths increment above so the message counts the new total.
		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_LASTMANSTANDING && !NET_CLIENT) {
			lmsHandleDeath(aplayernum, vplayernum);
		}

		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_ATTRITION && !NET_CLIENT) {
			attritionHandleDeath(aplayernum, vplayernum);
		}

		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_CLOSEENCOUNTERS && !NET_CLIENT) {
			closeEncountersHandleDeath(aplayernum, vplayernum);
		}

		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_GUNGAME && !NET_CLIENT) {
			gungameHandleKill(aplayernum, vplayernum);
		}

		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_JUGGERNAUT && !NET_CLIENT) {
			juggernautHandleKill(aplayernum, vplayernum);
		}

		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_DODGETHIS && !NET_CLIENT) {
			dodgeThisHandleKill(aplayernum, vplayernum);
		}

		if (g_Vars.normmplayerisrunning && g_MpSetup.scenario == MPSCENARIO_COUNTERSTRIKE && !NET_CLIENT) {
			counterStrikeHandleDeath(aplayernum, vplayernum);
		}
#endif

		if (aplayernum >= 0 && aplayernum < PLAYERCOUNT()) {
			// Attacker was a player
			prevplayernum = g_Vars.currentplayernum;
			setCurrentPlayerNum(aplayernum);

			if (g_Vars.normmplayerisrunning && vplayernum >= 0) {
				// "Killed %s"
				sprintf(text, "%s %s", langGet(L_MISC_184), g_MpAllChrConfigPtrs[vplayernum]->name);
				hudmsgCreate(text, HUDMSGTYPE_DEFAULT);
			}

			mpstatsRecordPlayerKill();
			setCurrentPlayerNum(prevplayernum);
		}

		// If someone killed an aibot
		if (g_Vars.normmplayerisrunning
				&& aplayernum >= 0
				&& vplayernum >= PLAYERCOUNT()
				&& aplayernum != vplayernum) {
			g_MpAllChrPtrs[vplayernum]->aibot->lastkilledbyplayernum = aplayernum;
		}
	}

	if (g_Vars.normmplayerisrunning && aplayernum >= 0 && g_MpAllChrPtrs[aplayernum]->aibot) {
		s32 index = mpGetWeaponSlotByWeaponNum(g_MpAllChrPtrs[aplayernum]->aibot->weaponnum);

		if (index >= 0) {
			if (aplayernum == vplayernum) {
				g_MpAllChrPtrs[aplayernum]->aibot->suicidesbygunfunc[index][g_MpAllChrPtrs[aplayernum]->aibot->gunfunc]++;
			} else {
				g_MpAllChrPtrs[aplayernum]->aibot->killsbygunfunc[index][g_MpAllChrPtrs[aplayernum]->aibot->gunfunc]++;
			}
		}
	}

	g_Vars.totalkills++;
}

// The assist rule's checks (--test-assists): the award reads the memory the
// hits left, so the checks drive both through the public pair, on a clock
// they set. Everything they touch is saved and given back.
void mpstatsAssistsSelfTest(void)
{
	s32 checks = 0;
	s32 failed = 0;
	s32 i;
	const s32 keepframe = g_Vars.lvframe60;
	const bool keeprun = g_Vars.normmplayerisrunning;
	const u32 keepopts = g_MpSetup.options;
	s32 keepassists[MAX_PLAYERS];

#define ASSIST_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "assists test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "assists test: FAIL %s", what); \
			failed++; \
		} \
	} while (0)

	for (i = 0; i < MAX_PLAYERS; i++) {
		keepassists[i] = g_Vars.playerstats[i].assists;
	}

	g_Vars.normmplayerisrunning = true;
	g_Vars.lvframe60 = 1000;

	// Team modes only: the memory fills, the award stays silent.
	mpstatsResetAssists();
	g_MpSetup.options &= ~MPOPTION_TEAMSENABLED;
	mpstatsNoteDamage(1, 5, 1.0f);
	for (i = 0; i < MAX_PLAYERS; i++) {
		g_Vars.playerstats[i].assists = 0;
	}
	ASSIST_CHECK(mpstatsAwardAssists(2, 5) == 0 && g_Vars.playerstats[1].assists == 0,
			"no assists without teams");

	g_MpSetup.options |= MPOPTION_TEAMSENABLED;
	g_MpSetup.options &= ~MPOPTION_SPARTANSHIELD;

	// The threshold, in weapon-damage units (eight to a bar): 2.9 stays out,
	// 3.0 counts and lists.
	mpstatsResetAssists();
	mpstatsNoteDamage(1, 5, 2.9f * 0.125f);
	ASSIST_CHECK(mpstatsAwardAssists(2, 5) == 0, "2.9 damage is under the 3.0 threshold");

	mpstatsResetAssists();
	mpstatsNoteDamage(1, 5, 3.0f * 0.125f);
	for (i = 0; i < MAX_PLAYERS; i++) {
		g_Vars.playerstats[i].assists = 0;
	}
	ASSIST_CHECK(mpstatsAwardAssists(2, 5) == 1 && g_Vars.playerstats[1].assists == 1
			&& mpstatsDeathAssistCount() == 1 && mpstatsDeathAssist(0) == 1
			&& mpstatsDeathAssist(1) == -1,
			"3.0 damage counts, and the feed list carries the assist");

	// The window's edges: 600 ticks is in, 601 is out.
	mpstatsResetAssists();
	mpstatsNoteDamage(1, 5, 1.0f);
	g_Vars.lvframe60 = 1601;
	ASSIST_CHECK(mpstatsAwardAssists(2, 5) == 0, "601 ticks after the hit is outside the window");

	mpstatsResetAssists();
	mpstatsNoteDamage(1, 5, 1.0f);
	g_Vars.lvframe60 = 1600;
	for (i = 0; i < MAX_PLAYERS; i++) {
		g_Vars.playerstats[i].assists = 0;
	}
	ASSIST_CHECK(mpstatsAwardAssists(2, 5) == 1 && g_Vars.playerstats[1].assists == 1,
			"600 ticks after the hit is still inside");

	// The killer is the killer: their damage to the victim is no assist.
	mpstatsResetAssists();
	mpstatsNoteDamage(1, 5, 3.0f * 0.125f);
	ASSIST_CHECK(mpstatsAwardAssists(1, 5) == 0, "the killer gets no assist for the kill");

	// The victim's own damage is no self-assist, and is not even remembered.
	mpstatsResetAssists();
	mpstatsNoteDamage(1, 5, 3.0f * 0.125f);
	mpstatsNoteDamage(5, 5, 3.0f * 0.125f);
	for (i = 0; i < MAX_PLAYERS; i++) {
		g_Vars.playerstats[i].assists = 0;
	}
	ASSIST_CHECK(mpstatsAwardAssists(2, 5) == 1 && g_Vars.playerstats[5].assists == 0,
			"a victim's own damage is no self-assist");

	// A gap over the window breaks the streak: 1.0 then 2.0 across the gap
	// total 2.0, not 3.0.
	mpstatsResetAssists();
	g_Vars.lvframe60 = 1000;
	mpstatsNoteDamage(1, 5, 1.0f * 0.125f);
	g_Vars.lvframe60 = 1700;
	mpstatsNoteDamage(1, 5, 2.0f * 0.125f);
	ASSIST_CHECK(mpstatsAwardAssists(2, 5) == 0, "a gap over the window breaks the streak");

	// The feed list caps while every award still counts.
	mpstatsResetAssists();
	g_Vars.lvframe60 = 1000;
	mpstatsNoteDamage(1, 5, 3.0f * 0.125f);
	mpstatsNoteDamage(2, 5, 3.0f * 0.125f);
	mpstatsNoteDamage(3, 5, 3.0f * 0.125f);
	mpstatsNoteDamage(4, 5, 3.0f * 0.125f);
	for (i = 0; i < MAX_PLAYERS; i++) {
		g_Vars.playerstats[i].assists = 0;
	}
	ASSIST_CHECK(mpstatsAwardAssists(6, 5) == MPSTATS_MAX_FEED_ASSISTS
			&& mpstatsDeathAssistCount() == MPSTATS_MAX_FEED_ASSISTS
			&& mpstatsDeathAssist(MPSTATS_MAX_FEED_ASSISTS) == -1
			&& g_Vars.playerstats[4].assists == 1,
			"the feed list caps at three while every award counts");

	// A simulant assistor past MAX_PLAYERS: the memory and the feed list reach
	// MAX_MPCHRS, the counter does not (playerstats stops at MAX_PLAYERS, and
	// the end screen shows such a chr a dash).
	mpstatsResetAssists();
	g_Vars.lvframe60 = 1000;
	mpstatsNoteDamage(MAX_PLAYERS + 2, 5, 3.0f * 0.125f);
	ASSIST_CHECK(mpstatsAwardAssists(2, 5) == 1 && mpstatsDeathAssist(0) == MAX_PLAYERS + 2,
			"a simulant assistor past MAX_PLAYERS is carried by the feed list");

	// The Spartan Shield option doubles the bar to 6: 3.0 stays out, 6.0 counts.
	mpstatsResetAssists();
	g_MpSetup.options |= MPOPTION_SPARTANSHIELD;
	g_Vars.lvframe60 = 1000;
	mpstatsNoteDamage(1, 5, 3.0f * 0.125f);
	const s32 doubledunder = mpstatsAwardAssists(2, 5);
	mpstatsResetAssists();
	mpstatsNoteDamage(1, 5, 6.0f * 0.125f);
	for (i = 0; i < MAX_PLAYERS; i++) {
		g_Vars.playerstats[i].assists = 0;
	}
	const s32 doubledover = mpstatsAwardAssists(2, 5);
	g_MpSetup.options &= ~MPOPTION_SPARTANSHIELD;
	ASSIST_CHECK(doubledunder == 0 && doubledover == 1,
			"Spartan Shield doubles the bar: 3.0 is out, 6.0 counts");

	// The reset clears the memory.
	mpstatsResetAssists();
	ASSIST_CHECK(mpstatsAwardAssists(6, 5) == 0, "the reset clears the memory");

#undef ASSIST_CHECK

	for (i = 0; i < MAX_PLAYERS; i++) {
		g_Vars.playerstats[i].assists = keepassists[i];
	}

	g_Vars.lvframe60 = keepframe;
	g_Vars.normmplayerisrunning = keeprun;
	g_MpSetup.options = keepopts;

	if (failed == 0) {
		sysLogPrintf(LOG_NOTE, "assists test: all %d checks as expected", checks);
	} else {
		sysLogPrintf(LOG_NOTE, "assists test: %d of %d checks as expected: %d FAILED", checks - failed, checks, failed);
	}
}
