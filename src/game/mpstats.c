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
#include "game/options.h"
#include "bss.h"
#include "data.h"
#include "types.h"
#include "net/net.h"
#include "killfeed.h"

u32 var80070590 = 0x00000000;

// Defined below: the two counters above it need it (this file's header is
// not included here).
bool mpstatsGsetIsMelee(struct gset *gset);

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

void mpstatsRecordDeath(s32 aplayernum, s32 vplayernum)
{
	s32 vmpindex = -1;
	struct mpchrconfig *vmpchr = NULL;
	s32 ampindex;
	struct mpchrconfig *ampchr = NULL;
	s32 prevplayernum;
	char text[256];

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
