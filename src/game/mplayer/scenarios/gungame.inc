/**
 * Gun Game
 *
 * A free-for-all ladder: every seat starts on the same gun, one kill advances
 * one rung and replaces the gun in hand, and a kill with the final rung (the
 * unarmed punch) ends the match. The ladder lives in scenarios.c as
 * g_GunGameLadder; the final row must be WEAPON_UNARMED. Respawn is instant,
 * floor pickups are suppressed, and ammo is topped up every tick so nobody can
 * run dry. Kills with anything that is not the attacker's assigned gun
 * (gadgets, explosions, falls) never advance anyone.
 *
 * With teams on the ladder is shared: the whole team is on one gun, a kill on
 * the enemy is one point to the team and the rung is the points over the kills
 * a rung costs - the average team size rounded up, so a full team advances on
 * its own members' kills. A suicide or a team kill costs a point, which can
 * drop the team a rung only if it falls under the rung's breakpoint. Only
 * enemy kills score, and a team that kills with the final rung wins.
 *
 * Everything is host-authoritative. A net client only renders the state
 * published in the NETSCEN block (see netscen.c's GG_* offsets), the same
 * way One Shall Stand... publishes lives and Close Encounters publishes roles.
 */

#include <string.h>
#ifndef PLATFORM_N64
#include "system.h"
#endif
#include "game/player.h"
#include "game/bot.h"
#include "game/botinv.h"
#include "game/botact.h"
#include "game/mplayer/mplayer.h"
#include "game/challenge.h"
#include "game/savebuffer.h"
#include "gungameladders.h"
#include "game/game_0b0fd0.h"
#include "game/inv.h"
#include "game/hudmsg.h"
#include "data.h"
#include "killfeed.h"

extern struct menudialogdef g_ExtGameOptionsMenuDialog;

// Must be the same range the ladder uses; the last row is the unarmed punch.
#define GUNGAME_NOBODY 0xff

#ifndef PLATFORM_N64
// Published by the host, indexed by chr index (not net slot). The host is
// the only one that advances these; the client reads them and mirrors the
// local seats' hands from them.
u8 g_GunGameNetLevel[MAX_MPCHRS];
// With teams on: the host's kill points per team (the scoreboard's number).
s16 g_GunGameNetPoints[MAX_TEAMS];
u8 g_GunGameNetWinner = GUNGAME_NOBODY;
bool g_GunGameNetBlockSeen = false;
#endif

static s32 gungameClampLevel(s32 level)
{
	if (level < 0) {
		return 0;
	}
	if (level >= g_GunGameLadderLength) {
		return g_GunGameLadderLength - 1;
	}
	return level;
}

s32 gungameWeaponAt(s32 level)
{
	return g_GunGameLadder[gungameClampLevel(level)];
}

static s32 gungameChrIndex(struct chrdata *chr)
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

// --- team mode ----------------------------------------------------------------
//
// With teams on the team is one ladder: its rung is its kill points over the
// kills a rung costs, and the kills a rung costs is the average team size
// rounded up (a full team advances on its own members' kills). Only enemy
// kills score; a suicide or a team kill costs the team a point, which can
// drop it a rung only once it falls under that rung's breakpoint.

static bool gungameTeamsOn(void)
{
	return (g_MpSetup.options & MPOPTION_TEAMSENABLED) != 0;
}

static bool gungameOutOfPlay(s32 index)
{
#ifndef PLATFORM_N64
	if (index >= 0 && index < PLAYERCOUNT() && netPlayerOutOfPlay(index)) {
		return true;
	}
#endif
	return false;
}

static s32 gungameTeamOf(s32 chrindex)
{
	if (chrindex < 0 || chrindex >= g_MpNumChrs || !g_MpAllChrConfigPtrs[chrindex]) {
		return -1;
	}

	return g_MpAllChrConfigPtrs[chrindex]->team < MAX_TEAMS
			? (s32)g_MpAllChrConfigPtrs[chrindex]->team : -1;
}

// The kills a team needs to climb one rung: the average team size, rounded
// up. The pure form takes its numbers so the self-test can check the maths
// without a match running.
static s32 gungameKillsFor(s32 members, s32 teams)
{
	if (members < 1 || teams < 1) {
		return 1;
	}

	return (members + teams - 1) / teams;
}

static s32 gungameTeamRung(void)
{
	bool teamseen[MAX_TEAMS];
	s32 members = 0;
	s32 teams = 0;
	s32 i;
	s32 t;

	memset(teamseen, 0, sizeof(teamseen));

	for (i = 0; i < g_MpNumChrs && i < MAX_MPCHRS; i++) {
		if (!g_MpAllChrConfigPtrs[i] || gungameOutOfPlay(i)) {
			continue;
		}

		t = gungameTeamOf(i);

		if (t < 0) {
			continue;
		}

		members++;
		teamseen[t] = true;
	}

	for (t = 0; t < MAX_TEAMS; t++) {
		if (teamseen[t]) {
			teams++;
		}
	}

	return gungameKillsFor(members, teams);
}

// The team's scoreboard number - its kill points. Public: the team rankings
// read it (mplayer.c), and on a client it answers from the NETSCEN mirror.
s32 gungameTeamPoints(s32 teamnum)
{
	if (teamnum < 0 || teamnum >= MAX_TEAMS) {
		return 0;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT && g_GunGameNetBlockSeen) {
		return g_GunGameNetPoints[teamnum];
	}
#endif
	return g_ScenarioData.gungame.teampoints[teamnum];
}

static s32 gungameTeamLevel(s32 teamnum)
{
	if (teamnum < 0 || teamnum >= MAX_TEAMS) {
		return 0;
	}

	return gungameClampLevel((s32)g_ScenarioData.gungame.teampoints[teamnum] / gungameTeamRung());
}

s32 gungameSeatLevel(s32 playernum)
{
	if (playernum < 0 || playernum >= MAX_MPCHRS) {
		return 0;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT && g_GunGameNetBlockSeen) {
		return g_GunGameNetLevel[playernum];
	}
#endif

	// With teams on the team is one ladder: every member reads the team's
	// rung. The host keeps no per-seat levels in that case; the rung is
	// the team's points over what a rung costs.
	if (gungameTeamsOn()) {
		return gungameTeamLevel(gungameTeamOf(playernum));
	}

	return g_ScenarioData.gungame.level[playernum];
}

// The local copy of playerSpawnGiveGunAmmo (player.c, static), for the
// seats we equip by hand mid-match - the spawn sites in playerSpawnWeapons()
// and botSpawn() use the real helper instead.
static void gungameGiveFullAmmo(s32 weaponnum)
{
	struct weapon *def = weaponFindById(weaponnum);
	s32 pool;

	if (!def) {
		return;
	}

	for (pool = 0; pool < ARRAYCOUNT(def->ammos); pool++) {
		if (def->ammos[pool]) {
			bgunSetAmmoQuantity(def->ammos[pool]->type,
					bgunGetAmmoCapacityForWeapon(weaponnum, pool));
		}
	}
}

void gungameStageReset(void)
{
	memset(&g_ScenarioData.gungame, 0, sizeof(g_ScenarioData.gungame));
	g_ScenarioData.gungame.winner = GUNGAME_NOBODY;

#ifndef PLATFORM_N64
	memset(g_GunGameNetLevel, 0, sizeof(g_GunGameNetLevel));
	memset(g_GunGameNetPoints, 0, sizeof(g_GunGameNetPoints));
	g_GunGameNetWinner = GUNGAME_NOBODY;
	g_GunGameNetBlockSeen = false;
#endif
}

// Which saved ladder the live one stands on, -1 for a ladder nobody saved
// (edited, stretched, reset, or a set deleted out from under it). Any rung,
// length or reset edit retires the mark; picking a set, or saving over one,
// restores it - the weapon sets' dirty question, kept simpler: a ladder is
// either that set or it is not. Declared up here because gungameInit() marks
// the live ladder with a challenge's authored ladder.
static s32 s_CurrentLadderSet = -1;

void gungameInit(void)
{
	s32 i;

	// Teams may be on or off - with them on the team is one ladder (the
	// helpers above), with them off each seat climbs its own. Clear the
	// six slots so no weapon is placed on the map.
	for (i = 0; i < NUM_MPWEAPONSLOTS; i++) {
		g_MpSetup.weapons[i] = MPWEAPON_NONE;
	}

	gungameStageReset();

#ifndef PLATFORM_N64
	// A challenge's Gun Game ladder row names the ladder to climb, picked
	// out of the ladders' list the way the editor's Set row picks it
	// (gungameladders.c): the built-in presets and the player's saved
	// ladders. Only the host and offline resolve the name - RULES carries
	// the resolved rungs to clients, and a client's own list may not hold
	// it at all. A name nobody saved leaves the live ladder standing.
	if (!NET_CLIENT && g_BossFile.locktype == MPLOCKTYPE_CHALLENGE && g_ChallengeMode
			&& g_MpChallengeIndex < 30) {
		const char *laddername = g_MpPlusChallengeGunGameLadders[g_MpChallengeIndex];

		if (laddername && laddername[0] != '\0') {
			s32 set = mpGunGameLaddersFind(laddername);

			if (set >= 0) {
				const struct gungameladderentry *e = mpGunGameLaddersGet(set);

				memcpy(g_GunGameLadder, e->rungs, sizeof(g_GunGameLadder));
				g_GunGameLadderLength = e->len;
				gungameLadderNormalize();
				s_CurrentLadderSet = set;
				sysLogPrintf(LOG_NOTE, "gungame: challenge %d climbs the `%s` ladder, %d rungs",
						g_MpChallengeIndex + 1, laddername, g_GunGameLadderLength);
			} else {
				sysLogPrintf(LOG_NOTE, "gungame: challenge %d names the `%s` ladder, no such ladder: the live one stands",
						g_MpChallengeIndex + 1, laddername);
			}
		}
	}
#endif
}

/**
 * Give `level`'s gun to `playernum`'s own seat, on whatever machine is
 * running this code - the host for its local seats, a client for the seat
 * it owns. The new gun goes in at the inventory list head, so the old gun
 * is second by the time invRemoveItemByNum() walks from the next item on.
 * invGiveSingleWeapon() refuses a gun the seat already holds, so a first
 * equip that coincides with the spawn is a no-op and cannot double-count.
 *
 * `bgunEquipHands()` sets the CHANGEGUN switchtoweaponnum, so
 * bgunTickIncChangeGun() plays the gun's own draw animation - the seamless
 * swap. WEAPON_NONE for the left hand keeps the unarmed punch in one hand.
 */
void gungameEquipLevel(s32 playernum, s32 level)
{
	s32 prev;
	s32 oldweapon;
	s32 newweapon;

	if (playernum < 0 || playernum >= MAX_MPCHRS) {
		return;
	}

	oldweapon = gungameWeaponAt(gungameSeatLevel(playernum));
	newweapon = gungameWeaponAt(level);

	prev = g_Vars.currentplayernum;
	setCurrentPlayerNum(playernum);

	if (oldweapon != newweapon) {
		invGiveSingleWeapon(newweapon);
		gungameGiveFullAmmo(newweapon);
		bgunEquipHands(newweapon, WEAPON_NONE);
		invRemoveItemByNum(oldweapon);
		sysLogPrintf(LOG_NOTE, "gungame: equip chr %d -> %d weapon %d", playernum, level, newweapon);
	}

	setCurrentPlayerNum(prev);
}

/**
 * Same for a simulant: give the new gun, switch to it, drop the old one.
 * botinvDrop() must not be used - it would leave a pickup on the floor.
 * The bot's unlimited-ammo flag is set once at spawn and untouched here.
 */
void gungameEquipBot(struct chrdata *chr, s32 level)
{
	s32 oldweapon;
	s32 newweapon;
	s32 pool;
	struct aibot *aibot;
	struct weapon *def;
	struct invitem *item;

	if (!chr || !chr->aibot) {
		return;
	}

	const s32 seat = gungameChrIndex(chr);

	aibot = chr->aibot;

	if (seat < 0) {
		return;
	}

	oldweapon = gungameWeaponAt(gungameSeatLevel(seat));
	newweapon = gungameWeaponAt(level);

	if (oldweapon == newweapon) {
		return;
	}

	botinvGiveSingleWeapon(chr, newweapon);

	// The sim's unlimited-ammo flag (set at spawn, as the one-weapon modes'
	// is) makes botactGiveAmmoByType() a no-op, and a reload is refused
	// while a pool stands at zero even under the flag - the spawn kit gets
	// around that by giving before it sets the flag, but a rung swap
	// happens mid-life, with the flag already on, so the new rung's pool
	// would arrive empty and the sim would hold the gun and never fire it
	// (playtest, 2026-12-17: every gun past the first, until a death and
	// respawn rebuilt the kit). Lift the flag for the give and restore it
	// after, so the pool arrives full either way.
	const u32 flagsbefore = aibot->flags;

	aibot->flags &= ~BOTFLAG_UNLIMITEDAMMO;

	def = weaponFindById(newweapon);
	for (pool = 0; def && pool < ARRAYCOUNT(def->ammos); pool++) {
		if (def->ammos[pool]) {
			botactGiveAmmoByType(aibot, def->ammos[pool]->type,
					bgunGetAmmoCapacityForWeapon(newweapon, pool));
		}
	}

	aibot->flags = flagsbefore;

	botinvSwitchToWeapon(chr, newweapon, FUNC_PRIMARY);
	botinvRemoveItem(chr, oldweapon);
	sysLogPrintf(LOG_NOTE, "gungame: bot equip chrnum %d -> %d weapon %d", chr->chrnum, level, newweapon);
}

/**
 * Move every living member of `teamnum` onto `level`'s gun. Call it before
 * the team's points move: the equips' own read of the seat's current gun is
 * still the old rung then (gungameEquipLevel/gungameEquipBot compare against
 * gungameSeatLevel). Dead members need nothing here - their respawn reads the
 * rung afresh (bot.c's and player.c's ladder hand-out).
 */
static void gungameEquipTeam(s32 teamnum, s32 level)
{
	struct chrdata *chr;
	s32 i;

	for (i = 0; i < g_MpNumChrs && i < MAX_MPCHRS; i++) {
		if (gungameTeamOf(i) != teamnum) {
			continue;
		}

		chr = g_MpAllChrPtrs[i];

		if (!chr || chrIsDead(chr)) {
			continue;
		}

		if (chr->aibot) {
			gungameEquipBot(chr, level);
		} else if (i < PLAYERCOUNT() && g_Vars.players[i]) {
			gungameEquipLevel(i, level);
		}
	}
}

/**
 * A suicide or a team kill costs the victim's (or the shooter's) team one
 * point. At zero there is nothing left to cost, and a lost point drops the
 * team a rung only once the points fall under that rung's breakpoint - the
 * mid-tier loss stings but costs no gun.
 */
static void gungameTeamCostPoint(s32 teamnum, s32 seatnum, const char *cause)
{
	struct scenariodata_gungame *data = &g_ScenarioData.gungame;
	s32 oldlevel;
	s32 newlevel;
	s32 newpoints;
	char text[80];

	if (teamnum < 0 || teamnum >= MAX_TEAMS || data->teampoints[teamnum] <= 0) {
		return;
	}

	oldlevel = gungameTeamLevel(teamnum);
	newpoints = data->teampoints[teamnum] - 1;
	newlevel = gungameClampLevel(newpoints / gungameTeamRung());

	// Equip before the points move, so the swap reads the old rung.
	if (newlevel != oldlevel) {
		gungameEquipTeam(teamnum, newlevel);
		sysLogPrintf(LOG_NOTE, "gungame: team %d level %d -> %d (weapon %d)",
				teamnum, oldlevel, newlevel, gungameWeaponAt(newlevel));
	}

	data->teampoints[teamnum] = (s16)newpoints;
	sysLogPrintf(LOG_NOTE, "gungame: team %d -1 (%s, %d pts, level %d) chr %d",
			teamnum, cause, newpoints, newlevel, seatnum);

	if (seatnum >= 0 && seatnum < g_MpNumChrs && g_MpAllChrConfigPtrs[seatnum]) {
		if (newlevel != oldlevel) {
			sprintf(text, "%s's team is back on the %s\n", g_MpAllChrConfigPtrs[seatnum]->name,
					bgunGetName(gungameWeaponAt(newlevel)));
		} else {
			sprintf(text, "%s's team lost a point\n", g_MpAllChrConfigPtrs[seatnum]->name);
		}

		hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);
	}
}

/**
 * The kill hook, called from mpstatsRecordDeath(). One kill advances the
 * attacker one rung, or ends the match when the kill lands on the unarmed
 * final rung. With teams on it is the team that advances (and wins), and a
 * kill on a teammate costs the team a point instead.
 *
 * Credit comes from the death itself (mpstatsRecordDeath passes the
 * attacker), not from a weapon name: the Devastator's blast is a grenade
 * explosion, and the explosion's kill-feed label is KILLFEED_WEAPON_EXPLOSION
 * rather than a weapon number, so checking the kill feed could never credit
 * it. "Every time you make a kill" is the mode's rule, and the death is
 * already the same accounting (combat kills, gadget kills and falls of the
 * victim all resolve through it), with suicides and open seats excluded by
 * the caller. The host is the only caller: the NET_CLIENT path already
 * returned before the call site.
 */
void gungameHandleKill(s32 attackernum, s32 victimnum)
{
	s32 level;
	s32 newlevel;
	struct chrdata *attackerchr;
	char text[80];

	if (attackernum < 0 || attackernum == victimnum || attackernum >= g_MpNumChrs) {
		return;
	}

	// Teams on: the team's ladder moves on the team's kills. A kill on the
	// enemy is one point; a kill on a teammate costs one; nobody else's
	// deaths move it. A kill with the final rung wins the match for the
	// team, so at the top there is nothing left to advance to.
	if (gungameTeamsOn()) {
		struct scenariodata_gungame *data = &g_ScenarioData.gungame;
		const s32 team = gungameTeamOf(attackernum);
		const s32 victimteam = victimnum >= 0 && victimnum < g_MpNumChrs
				? gungameTeamOf(victimnum) : -1;
		s32 newpoints;

		if (team < 0 || victimteam < 0) {
			return;
		}

		if (victimteam == team) {
			gungameTeamCostPoint(team, attackernum, "team kill");
			return;
		}

		level = gungameTeamLevel(team);

		if (level >= g_GunGameLadderLength - 1) {
			g_ScenarioData.gungame.winner = (u8)attackernum;
#ifndef PLATFORM_N64
			g_GunGameNetWinner = (u8)attackernum;
#endif
			sysLogPrintf(LOG_NOTE, "gungame: winner %d at frame %d", attackernum, g_Vars.lvframenum);
			sprintf(text, "%s's team has won the gun game!\n", g_MpAllChrConfigPtrs[attackernum]->name);
			hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);
			return;
		}

		newpoints = data->teampoints[team] + 1;
		newlevel = gungameClampLevel(newpoints / gungameTeamRung());

		// Equip before the points move, so the swap reads the old rung.
		if (newlevel != level) {
			gungameEquipTeam(team, newlevel);
			sysLogPrintf(LOG_NOTE, "gungame: team %d level %d -> %d (weapon %d)",
					team, level, newlevel, gungameWeaponAt(newlevel));

			sprintf(text, "%s's team is now on the %s\n", g_MpAllChrConfigPtrs[attackernum]->name,
					bgunGetName(gungameWeaponAt(newlevel)));
			hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);
		}

		data->teampoints[team] = (s16)newpoints;
		sysLogPrintf(LOG_NOTE, "gungame: team %d +1 (%d pts, level %d) chr %d",
				team, newpoints, newlevel, attackernum);
		return;
	}

	level = gungameSeatLevel(attackernum);

	if (level >= g_GunGameLadderLength - 1) {
		g_ScenarioData.gungame.winner = (u8)attackernum;
#ifndef PLATFORM_N64
		g_GunGameNetWinner = (u8)attackernum;
#endif
		sysLogPrintf(LOG_NOTE, "gungame: winner %d at frame %d", attackernum, g_Vars.lvframenum);
		sprintf(text, "%s has won the gun game!\n", g_MpAllChrConfigPtrs[attackernum]->name);
		hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);
		return;
	}

	newlevel = level + 1;

	// Equip first: the level has not moved yet, so the equip's own read of
	// the seat's current gun is still the rung the kill was made with.
	attackerchr = g_MpAllChrPtrs[attackernum];

	if (attackerchr && attackerchr->aibot) {
		// A simulant: the host owns its hands. The owning client converges
		// its sim's record from the SNAP; it never AI-ticks the sim.
		gungameEquipBot(attackerchr, newlevel);
	} else if (attackernum < PLAYERCOUNT() && g_Vars.players[attackernum]) {
		// A human seat: give the new gun in hand. On the host this also
		// updates the seat record the SNAP publishes; the owning client
		// mirrors the same equip in its NETSCEN handler.
		gungameEquipLevel(attackernum, newlevel);
	}

	g_ScenarioData.gungame.level[attackernum] = (u8)newlevel;
#ifndef PLATFORM_N64
	g_GunGameNetLevel[attackernum] = (u8)newlevel;
#endif

	sysLogPrintf(LOG_NOTE, "gungame: advance chr %d %d -> %d (weapon %d)",
			attackernum, level, newlevel, gungameWeaponAt(newlevel));

	sprintf(text, "%s is now on the %s\n", g_MpAllChrConfigPtrs[attackernum]->name,
				bgunGetName(gungameWeaponAt(newlevel)));
	hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);
}

/**
 * The chr slot that landed the winning punch, or -1 before the match is
 * decided. The ranking asks this so the winner always places first: the
 * match-over delay still lets everyone play, and a suicide in that window
 * (or a rival who also reached the final rung with fewer deaths) must not
 * outrank the seat that actually won.
 */
s32 gungameWinner(void)
{
	if (g_MpSetup.scenario != MPSCENARIO_GUNGAME) {
		return -1;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT) {
		return g_GunGameNetWinner == GUNGAME_NOBODY ? -1 : g_GunGameNetWinner;
	}
#endif
	return g_ScenarioData.gungame.winner == GUNGAME_NOBODY ? -1 : g_ScenarioData.gungame.winner;
}

/**
 * A suicide costs one rung. Being killed does not - only throwing your own
 * life away does - so lobbing a grenade at your feet to deny a rival the
 * kill still costs the rung the kill would have kept. The bottom rung holds
 * (there is nowhere to drop to), and once the match is won nothing drops:
 * the end delay must not demote the winner, and the ranking puts them
 * first regardless. With teams on the cost is one point off the team's
 * score instead (gungameTeamCostPoint).
 */
void gungameHandleSuicide(s32 playernum)
{
	s32 level;
	s32 newlevel;
	struct chrdata *chr;
	char text[80];

	if (playernum < 0 || playernum >= g_MpNumChrs || gungameWinner() >= 0) {
		return;
	}

	// Teams on: the life thrown away costs the team one point - the same
	// price a team kill pays, and it only costs a rung at a breakpoint.
	if (gungameTeamsOn()) {
		gungameTeamCostPoint(gungameTeamOf(playernum), playernum, "suicide");
		return;
	}

	level = gungameSeatLevel(playernum);

	if (level <= 0) {
		return;
	}

	newlevel = level - 1;

	// Equip first, as in gungameHandleKill: the level has not moved yet, so
	// the equip's own read of the seat's current gun is the rung just lost.
	chr = g_MpAllChrPtrs[playernum];

	if (chr && chr->aibot) {
		gungameEquipBot(chr, newlevel);
	} else if (playernum < PLAYERCOUNT() && g_Vars.players[playernum]) {
		gungameEquipLevel(playernum, newlevel);
	}

	g_ScenarioData.gungame.level[playernum] = (u8)newlevel;
#ifndef PLATFORM_N64
	g_GunGameNetLevel[playernum] = (u8)newlevel;
#endif

	sysLogPrintf(LOG_NOTE, "gungame: suicide chr %d %d -> %d (weapon %d)",
			playernum, level, newlevel, gungameWeaponAt(newlevel));

	sprintf(text, "%s suicided - back to the %s\n", g_MpAllChrConfigPtrs[playernum]->name,
			bgunGetName(gungameWeaponAt(newlevel)));
	hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);
}

s32 gungameMatchOver(void)
{
	if (g_MpSetup.scenario != MPSCENARIO_GUNGAME) {
		return 0;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT) {
		return g_GunGameNetWinner != GUNGAME_NOBODY;
	}
#endif
	return g_ScenarioData.gungame.winner != GUNGAME_NOBODY;
}

/**
 * Score is ladder progress: the seat's current level, or - with teams on -
 * the team's kill points, which every member shares. mpGetPlayerRankings()
 * breaks ties on fewest deaths; the team rankings count the points once
 * (mpCalculateTeamScore, mplayer.c).
 */
void gungameCalculatePlayerScore(struct mpchrconfig *mpchr, s32 mpchrnum, s32 *score, s32 *deaths)
{
	if (gungameTeamsOn()) {
		*score = gungameTeamPoints(mpchr->team);
		*deaths = mpchr->numdeaths;
		return;
	}

	// The rankings call this with a config slot (players 0-11, then the sims
	// past MAX_PLAYERS), while the ladder is kept by chr index - the number
	// the kill hook, the HUD and the NETSCEN block all use. func0f18d0e8() is
	// that conversion; read straight, a simulant's score asks a slot no kill
	// ever touched and stays zero whatever the match did (its chr index and
	// its config slot differ by every human seat ahead of it).
	s32 chrindex = func0f18d0e8(mpchrnum);

	*score = chrindex >= 0 ? gungameSeatLevel(chrindex) : 0;
	*deaths = mpchr->numdeaths;
}

/**
 * The local player's progress. Copy of lmsRenderHud(), with the level as the
 * headline and the weapon underneath it; the final rung says what matters.
 */
Gfx *gungameRenderHud(Gfx *gdl)
{
	s32 textwidth;
	s32 textheight;
	s32 x;
	s32 y;
	s32 index;
	s32 level;
	char text[64];
	struct player *player = g_Vars.currentplayer;

	if (!player || !player->prop || !player->prop->chr) {
		return gdl;
	}

	index = mpPlayerGetIndex(player->prop->chr);
	level = index >= 0 ? gungameSeatLevel(index) : 0;

	if (level >= g_GunGameLadderLength - 1) {
		sprintf(text, "FINAL KILL: FISTS");
	} else {
		sprintf(text, "LEVEL %d / %d", level + 1, g_GunGameLadderLength);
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
	gdl = textRender(gdl, &x, &y, text, g_CharsHandelGothicXs, g_FontHandelGothicXs, 0xff0000ff, 0xa0, viGetWidth(), viGetHeight(), 0, 0);
#else
	gdl = text0f153858(gdl, &x, &y, &textwidth, &textheight);
	gdl = textRender(gdl, &x, &y, text, g_CharsHandelGothicXs, g_FontHandelGothicXs, 0xff0000ff, 0x88, viGetWidth(), viGetHeight(), 0, 0);
#endif
	gdl = text0f153780(gdl);

#ifndef PLATFORM_N64
	gSPClearExtraGeometryModeEXT(gdl++, G_ASPECT_MODE_EXT);
#endif

	return gdl;
}

// The option space, built once when the page opens: the placeable rows in
// table order, as row indices into g_MpWeapons.
static s32 gungameLadderOptionRows[GUNGAME_MAX_RUNGS];
static s32 gungameLadderOptionCount;
static bool gungameLadderOptionsBuilt;

static void gungameLadderBuildOptions(void)
{
	s32 i;
	s32 n = 0;

	for (i = 0; i < (s32) ARRAYCOUNT(g_MpWeapons); i++) {
		if (gungameRungIsPlaceable(g_MpWeapons[i].weaponnum)) {
			gungameLadderOptionRows[n++] = i;
		}
	}

	gungameLadderOptionCount = n;
	gungameLadderOptionsBuilt = true;
}

/**
 * The ladder's own checks, built-in table and editor alike. The editor checks
 * move the live ladder and put it back as they found it: the self-test runs
 * before the mode does, and the checks are the feature's whole reach.
 */
void gungameSelfTest(void)
{
	s32 checks = 0;
	s32 failed = 0;
	s32 i;
#define GUNGAME_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "gungame test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "gungame test: FAIL %s", what); \
			failed++; \
		} \
	} while (0)

	GUNGAME_CHECK(g_GunGameLadderLength >= 2, "ladder has at least two rungs");
	GUNGAME_CHECK(g_GunGameLadder[g_GunGameLadderLength - 1] == WEAPON_UNARMED,
			"last rung is the unarmed punch");

	for (i = 0; i < g_GunGameLadderLength; i++) {
		GUNGAME_CHECK(g_GunGameLadder[i] > WEAPON_NONE && g_GunGameLadder[i] < NUM_WEAPONS,
				"rung is a valid weapon number");
		GUNGAME_CHECK(weaponFindById(g_GunGameLadder[i]) != NULL,
				"rung resolves to a weapon");
	}

	GUNGAME_CHECK(gungameWeaponAt(-1) == g_GunGameLadder[0], "negative level clamps to the first rung");
	GUNGAME_CHECK(gungameWeaponAt(999) == g_GunGameLadder[g_GunGameLadderLength - 1],
			"past-the-end level clamps to the last rung");
	GUNGAME_CHECK(gungameSeatLevel(0) >= 0, "seat level 0 reads as a number");

	// Team mode maths: a rung costs the average team size rounded up - 10
	// seats split 2 teams average 5, 11 seats split 2 average 5.5 and the
	// half rises to 6, and an empty match still costs one kill.
	GUNGAME_CHECK(gungameKillsFor(10, 2) == 5, "a rung costs the average team size");
	GUNGAME_CHECK(gungameKillsFor(11, 2) == 6, "the average team size rounds up");
	GUNGAME_CHECK(gungameKillsFor(5, 2) == 3, "a ragged split still rounds up");
	GUNGAME_CHECK(gungameKillsFor(4, 4) == 1, "four seats over four teams is one kill a rung");
	GUNGAME_CHECK(gungameKillsFor(0, 2) == 1 && gungameKillsFor(8, 0) == 1,
			"no seats or no teams still costs one kill a rung");

	// The team's level is its points over the kills a rung costs, clamped.
	// With no seats standing the rung costs one kill, so the level reads the
	// points straight - the same clamp as gungameWeaponAt.
	{
		s16 keep = g_ScenarioData.gungame.teampoints[0];

		g_ScenarioData.gungame.teampoints[0] = 7;
		GUNGAME_CHECK(gungameTeamLevel(0) == 7, "the level is the points over the rung cost");
		g_ScenarioData.gungame.teampoints[0] = 9999;
		GUNGAME_CHECK(gungameTeamLevel(0) == g_GunGameLadderLength - 1,
				"the level clamps at the final rung");
		g_ScenarioData.gungame.teampoints[0] = keep;

		GUNGAME_CHECK(gungameTeamPoints(-1) == 0 && gungameTeamPoints(MAX_TEAMS) == 0,
				"team numbers outside the teams read no points");
	}

	// A lost point comes off the team's score, and zero cannot go below
	// zero. With no seats standing the equip walk finds nobody and the
	// message has no name to give, so this checks the accounting alone.
	{
		s16 keep = g_ScenarioData.gungame.teampoints[0];

		g_ScenarioData.gungame.teampoints[0] = 3;
		gungameTeamCostPoint(0, -1, "self-test");
		GUNGAME_CHECK(g_ScenarioData.gungame.teampoints[0] == 2, "a lost point comes off the team's score");

		g_ScenarioData.gungame.teampoints[0] = 0;
		gungameTeamCostPoint(0, -1, "self-test");
		GUNGAME_CHECK(g_ScenarioData.gungame.teampoints[0] == 0, "zero points cannot go below zero");

		g_ScenarioData.gungame.teampoints[0] = keep;
	}

	// The editor's bounds and the Length row's stretch: the rungs added copy
	// the last gun rung, and the punch holds the end either way. The ladder
	// is put back as it was found - the self-test runs before the mode does.
	{
		u8 keep[GUNGAME_MAX_RUNGS];
		s32 keeplen = g_GunGameLadderLength;
		s32 i;
		bool roundtrip;

		memcpy(keep, g_GunGameLadder, sizeof(keep));

		gungameLadderSetLength(10);
		gungameLadderSetLength(20);
		GUNGAME_CHECK(g_GunGameLadderLength == 20, "stretching to 20 sets the length");
		GUNGAME_CHECK(g_GunGameLadder[19] == WEAPON_UNARMED, "the stretched ladder ends on the punch");
		GUNGAME_CHECK(g_GunGameLadder[15] == g_GunGameLadder[14]
				&& g_GunGameLadder[14] == g_GunGameLadder[8] && g_GunGameLadder[8] != WEAPON_UNARMED,
				"the stretched rungs copy the last gun rung");

		gungameLadderSetLength(2);
		GUNGAME_CHECK(g_GunGameLadderLength == 2 && g_GunGameLadder[1] == WEAPON_UNARMED,
				"shrinking to two leaves the punch last");

		gungameLadderSetLength(999);
		GUNGAME_CHECK(g_GunGameLadderLength == GUNGAME_MAX_RUNGS, "a length past the most clamps");

		// The option space maps onto placeable rows only.
		gungameLadderBuildOptions();
		roundtrip = gungameLadderOptionCount > 0;

		for (i = 0; i < gungameLadderOptionCount && roundtrip; i++) {
			roundtrip = gungameRungIsPlaceable(g_MpWeapons[gungameLadderOptionRows[i]].weaponnum);
		}

		GUNGAME_CHECK(roundtrip, "every offered option is a placeable row");

		gungameLadderLoadDefault();
		GUNGAME_CHECK(g_GunGameLadderLength == GUNGAME_MAX_RUNGS
				&& g_GunGameLadder[GUNGAME_MAX_RUNGS - 1] == WEAPON_UNARMED,
				"the reset puts the built-in ladder back");

		memcpy(g_GunGameLadder, keep, sizeof(keep));
		g_GunGameLadderLength = keeplen;
	}

	// The setup block's tail: a Gun Game setup saved at the tail's version
	// carries its ladder back, and one from before the tail reads the built-in
	// one - the round trip mpsetupfileSaveWad()/mpsetupfileLoadWad() make of
	// every saved setup, in memory. The written block is copied to a readback
	// (the way the file layer does it) and the live ladder is scrambled between
	// the two halves, so a load that decoded nothing cannot pass by leaving the
	// saved state standing.
	{
		struct savebuffer buffer;
		struct savebuffer readback;
		u8 keep[GUNGAME_MAX_RUNGS];
		s32 keeplen = g_GunGameLadderLength;
		s32 scenkeep = g_MpSetup.scenario;

		memcpy(keep, g_GunGameLadder, sizeof(keep));

		g_MpSetup.scenario = MPSCENARIO_GUNGAME;
		gungameLadderSetLength(12);
		g_GunGameLadder[3] = WEAPON_MAULER;

		savebufferClear(&buffer);
		mpsetupfileSaveWad(&buffer, MPSETUP_VERSION_LATEST);
		memcpy(readback.bytes, buffer.bytes, MPSETUP_BLOCKSIZE);
		readback.bitpos = 0;

		gungameLadderSetLength(7);
		mpsetupfileLoadWad(&readback, MPSETUP_VERSION_LATEST);

		GUNGAME_CHECK(g_GunGameLadderLength == 12 && g_GunGameLadder[3] == WEAPON_MAULER,
				"a saved Gun Game setup carries its ladder back");

		g_MpSetup.scenario = MPSCENARIO_GUNGAME;
		gungameLadderSetLength(5);
		savebufferClear(&buffer);
		mpsetupfileSaveWad(&buffer, MPSETUP_VERSION_NOGEARMOUR);
		memcpy(readback.bytes, buffer.bytes, MPSETUP_BLOCKSIZE);
		readback.bitpos = 0;

		gungameLadderSetLength(7);
		mpsetupfileLoadWad(&readback, MPSETUP_VERSION_NOGEARMOUR);

		GUNGAME_CHECK(g_GunGameLadderLength == GUNGAME_MAX_RUNGS
				&& g_GunGameLadder[16] == WEAPON_KAR98,
				"a setup from before the tail reads the built-in ladder");

		g_MpSetup.scenario = scenkeep;
		memcpy(g_GunGameLadder, keep, sizeof(keep));
		g_GunGameLadderLength = keeplen;
	}

#undef GUNGAME_CHECK

	if (failed == 0) {
		sysLogPrintf(LOG_NOTE, "gungame test: all %d checks as expected", checks);
	} else {
		sysLogPrintf(LOG_NOTE, "gungame test: %d of %d checks as expected: %d FAILED", checks - failed, checks, failed);
	}
}

/**
 * The ladder editor: one dropdown row per rung, the shape of the six weapon
 * slots on the Weapons page (a row whose param3 is the rung), plus a Length
 * row, Reset and Back. The rows past the ladder's length hide; the final
 * rung - the punch - is greyed, fixed and not chosen. Reached from the Gun
 * Game Options page, which the online room opens as well (netlobbymenu.c),
 * so the host edits the ladder joiners play by.
 *
 * The dropdown's option space is the g_MpWeapons rows a rung may hold -
 * gungameRungIsPlaceable()'s test, the same one the ladder's own bounds use -
 * so what the picker offers and what a rung keeps cannot drift.
 */

static char *gungameLadderOptionLabel(s32 option)
{
	s32 row;

	if (!gungameLadderOptionsBuilt) {
		gungameLadderBuildOptions();
	}

	if (option < 0 || option >= gungameLadderOptionCount) {
		return "";
	}

	row = gungameLadderOptionRows[option];

	return bgunGetName(g_MpWeapons[row].weaponnum);
}

// The name page below, declared here because the row that opens it sits above it
extern struct menudialogdef g_GunGameLadderSetNameMenuDialog;

/**
 * The Set row: Custom first - a dropdown cannot show "nothing", and Custom is
 * the honest answer for a ladder edited by hand, the same shape the random
 * groups' Manual row is - then the saved ladders by name. Picking one loads
 * it into the live ladder; picking Custom leaves the ladder as it stands.
 */
MenuItemHandlerResult menuhandlerMpGunGameLadderSet(s32 operation, struct menuitem *item, union handlerdata *data)
{
	s32 value = data->dropdown.value;

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = mpGunGameLaddersNum() + 1;
		break;
	case MENUOP_GETOPTIONTEXT:
		if (value <= 0) {
			return (uintptr_t) "Custom\n";
		}
		{
			const struct gungameladderentry *e = mpGunGameLaddersGet(value - 1);

			return (uintptr_t) (e != NULL ? e->name : "");
		}
	case MENUOP_SET:
		if (value <= 0) {
			s_CurrentLadderSet = -1;
			break;
		}
		{
			const struct gungameladderentry *e = mpGunGameLaddersGet(value - 1);

			if (e != NULL) {
				memcpy(g_GunGameLadder, e->rungs, sizeof(g_GunGameLadder));
				g_GunGameLadderLength = e->len;
				gungameLadderNormalize();
				s_CurrentLadderSet = value - 1;
			}
		}
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = s_CurrentLadderSet >= 0 ? s_CurrentLadderSet + 1 : 0;
		break;
	}

	return 0;
}

// What the player typed on the name page, and the ladder their last Enter
// collided with. No to the question leaves them here with their word in the
// field, as the weapon set's name page does.
static char s_LadderSetNameDraft[MPSETUP_MAXNAME + 1];

static MenuItemHandlerResult menuhandlerMpSaveLadderRow(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		// Prefilled when the ladder already has a name: Save (leave the word,
		// overwrite) and Save As (change it, keep both) one gesture, as the
		// weapon sets' Save row is.
		snprintf(s_LadderSetNameDraft, sizeof(s_LadderSetNameDraft), "%s",
				s_CurrentLadderSet >= 0
					? mpGunGameLaddersGet(s_CurrentLadderSet)->name : "");

		menuPushDialog(&g_GunGameLadderSetNameMenuDialog);
	}

	return 0;
}

/**
 * The name page's keyboard row. The whole decision lives here, because this is
 * the only operation a keyboard row is ever given, and nothing here may pop
 * the dialog: a pop from MENUOP_SETTEXT takes the menu's frame down under
 * itself (the weapon set name page's lesson, menuhandlerMpSaveCustomSet).
 */
MenuItemHandlerResult menuhandlerMpSaveGunGameLadderName(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETTEXT:
		snprintf(data->keyboard.string, MPSETUP_MAXNAME + 1, "%s", s_LadderSetNameDraft);
		break;
	case MENUOP_SETTEXT:
		{
			s32 found;

			snprintf(s_LadderSetNameDraft, sizeof(s_LadderSetNameDraft), "%s", data->keyboard.string);
			found = mpGunGameLaddersFind(s_LadderSetNameDraft);

			if (s_LadderSetNameDraft[0] == '\0') {
				sysLogPrintf(LOG_NOTE, "menu: a Gun Game ladder named nothing saved nothing");
			} else if (found >= 0) {
				// A name this player used writes that ladder with the rungs on
				// screen, as the weapon sets do.
				if (mpGunGameLaddersUpdate(found)) {
					s_CurrentLadderSet = found;
				}
			} else if (mpGunGameLaddersSave(s_LadderSetNameDraft) >= 0) {
				s_CurrentLadderSet = mpGunGameLaddersNum() - 1;
			} else {
				sysLogPrintf(LOG_NOTE, "menu: a Gun Game ladder named `%s` saved nothing", s_LadderSetNameDraft);
			}
		}
		break;
	}

	return 0;
}

static MenuItemHandlerResult menuhandlerMpRemoveLadderRow(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKHIDDEN) {
		return s_CurrentLadderSet < 0;
	}

	if (operation == MENUOP_SET) {
		if (mpGunGameLaddersDelete(s_CurrentLadderSet)) {
			// The rungs stay on the page and the name goes, which is what a
			// delete of the ladder being looked at has to mean.
			s_CurrentLadderSet = -1;
		}
	}

	return 0;
}

/**
 * The row's own label, "N:" - the same built-per-row shape the simulant page
 * uses past the ROM's eight (mpMenuTextSimulantSlotLabel, setup.c). The
 * closed row shows the gun the option text gives, so the rung needs nothing
 * of its own to carry the name.
 */
char *mpMenuTextGunGameRungLabel(struct menuitem *item)
{
	static char labels[GUNGAME_MAX_RUNGS][8];
	s32 index = item->param3;

	if (index < 0 || index >= GUNGAME_MAX_RUNGS) {
		return "";
	}

	if (labels[index][0] == '\0') {
		// The trailing newline is required: textMeasure() only adds a line
		// of height when it sees one.
		snprintf(labels[index], sizeof(labels[index]), "%d:\n", index + 1);
	}

	return labels[index];
}

// The page below, declared here because the row that opens it sits above it
extern struct menudialogdef g_GunGameLadderMenuDialog;

static MenuItemHandlerResult menuhandlerMpGunGameLadderEdit(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		gungameLadderBuildOptions();
		menuPushDialog(&g_GunGameLadderMenuDialog);
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpGunGameRung(s32 operation, struct menuitem *item, union handlerdata *data)
{
	s32 rung = item->param3;

	switch (operation) {
	case MENUOP_CHECKHIDDEN:
		return rung >= g_GunGameLadderLength;
	case MENUOP_CHECKDISABLED:
		// The final rung is the punch, fixed; the row says so and takes no pick.
		return rung == g_GunGameLadderLength - 1;
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = gungameLadderOptionCount;
		break;
	case MENUOP_GETOPTIONTEXT:
		return (uintptr_t) gungameLadderOptionLabel(data->dropdown.value);
	case MENUOP_SET:
		if (rung < g_GunGameLadderLength - 1
				&& data->dropdown.value >= 0 && data->dropdown.value < gungameLadderOptionCount) {
			g_GunGameLadder[rung] = g_MpWeapons[gungameLadderOptionRows[data->dropdown.value]].weaponnum;
			s_CurrentLadderSet = -1;
		}
		break;
	case MENUOP_GETSELECTEDINDEX:
		{
			s32 i;
			s32 current = g_GunGameLadder[rung];

			data->dropdown.value = 0;

			for (i = 0; i < gungameLadderOptionCount; i++) {
				if (g_MpWeapons[gungameLadderOptionRows[i]].weaponnum == current) {
					data->dropdown.value = i;
					break;
				}
			}
		}
		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpGunGameLadderLength(s32 operation, struct menuitem *item, union handlerdata *data)
{
	static char text[8];
	s32 value = data->dropdown.value;

	if (value < 0) {
		value = 0;
	}

	if (value > GUNGAME_MAX_RUNGS - 2) {
		value = GUNGAME_MAX_RUNGS - 2;
	}

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		// Rungs 2 through GUNGAME_MAX_RUNGS; the punch is one of them.
		data->dropdown.value = GUNGAME_MAX_RUNGS - 1;
		break;
	case MENUOP_GETOPTIONTEXT:
		snprintf(text, sizeof(text), "%d\n", value + 2);
		return (uintptr_t) text;
	case MENUOP_SET:
		gungameLadderSetLength(value + 2);
		s_CurrentLadderSet = -1;
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = g_GunGameLadderLength - 2;
		break;
	}

	return 0;
}

static MenuItemHandlerResult menuhandlerMpGunGameLadderReset(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		gungameLadderLoadDefault();
		s_CurrentLadderSet = -1;
	}

	return 0;
}

struct menuitem g_GunGameLadderMenuItems[] = {
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Set:\n",
		0,
		menuhandlerMpGunGameLadderSet,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Length:\n",
		0,
		menuhandlerMpGunGameLadderLength,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		0,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		1,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		2,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		3,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		4,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		5,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		6,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		7,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		8,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		9,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		10,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		11,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		12,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		13,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		14,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		15,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		16,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		17,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		18,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		19,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		20,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		21,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		22,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		23,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		24,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		25,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		26,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		27,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		28,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		29,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		30,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		31,
		menuhandlerMpGunGameRung,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t)&mpMenuTextGunGameRungLabel,
		32,
		menuhandlerMpGunGameRung,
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
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Save Ladder\n",
		0,
		menuhandlerMpSaveLadderRow,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Remove Set\n",
		0,
		menuhandlerMpRemoveLadderRow,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Reset to Default\n",
		0,
		menuhandlerMpGunGameLadderReset,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Back\n",
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_GunGameLadderMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t) "Gun Game Ladder\n",
	g_GunGameLadderMenuItems,
	NULL,
	MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_LITERAL_TEXT,
	NULL,
};

struct menuitem g_GunGameLadderSetNameMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t)"Enter the ladder name:\n",
		0,
		NULL,
	},
	{
		MENUITEMTYPE_KEYBOARD,
		MPSETUP_MAXNAME,
		0,
		0,
		1,
		menuhandlerMpSaveGunGameLadderName,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_SMALLFONT | MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t)"Reusing a ladder's name\noverwrites that ladder.\n",
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_GunGameLadderSetNameMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t) "Gun Game Ladder Name\n",
	g_GunGameLadderSetNameMenuItems,
	NULL,
	MENUDIALOGFLAG_LITERAL_TEXT,
	NULL,
};

struct menuitem g_GunGameOptionsMenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Gun Game Ladder...\n",
		0,
		menuhandlerMpGunGameLadderEdit,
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
		L_MPMENU_225, // "Display Team"
		MPOPTION_DISPLAYTEAM,
		menuhandlerMpDisplayTeam,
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

struct menudialogdef g_GunGameOptionsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t) "Gun Game Options\n",
	g_GunGameOptionsMenuItems,
	mpOptionsMenuDialog,
	MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_LITERAL_TEXT,
	&g_ExtGameOptionsMenuDialog,
};
