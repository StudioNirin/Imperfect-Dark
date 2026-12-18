#ifndef PLATFORM_N64
#include "system.h"
#include "mod.h"
#endif
#include "game/bot.h"
#include "game/chr.h"
#include "game/player.h"
#include "game/game_0b0fd0.h"
#include "game/radar.h"
#include "data.h"

/**
 * VIP
 *
 * A team mode built on Pop a Cap's machinery: each team has one VIP. A
 * point goes to the team that kills an enemy VIP; killing anyone else
 * scores nothing. When the VIP dies the slot vacates and the next player
 * to respawn on that team becomes the VIP - but not the one that just died
 * as it: the death loop where the same seat was the VIP over and over is
 * gated (vipHandleDeath marks it, vipAssignIfVacant skips it), and it is
 * eligible again only once it dies again with the slot still vacant.
 * Assignment is driven by spawns, so the first spawner of a match holds it
 * initially.
 *
 * The VIP spawns with a standard shield bar and the gun in weapon slot 1
 * (host-selectable, DMR-392 fallback), and cannot be disarmed: there is no
 * floor copy guaranteed to take the gun back up with. Everyone else plays
 * by ordinary Combat Simulator weapons rules.
 *
 * Everything is host-authoritative. Clients mirror the NETSCEN block
 * (see netscen.c's VIP_* offsets) for who holds each team's slot and the
 * points, the same reads Close Encounters' roles use.
 */

extern struct menudialogdef g_ExtGameOptionsMenuDialog;

#ifndef PLATFORM_N64
// A client's read of the host's per-team VIP chr indices and points.
s16 g_VipNetVip[MAX_TEAMS];
u16 g_VipNetPoints[MAX_TEAMS];
bool g_VipNetBlockSeen = false;
#endif

static bool vipOutOfPlay(s32 index)
{
#ifndef PLATFORM_N64
	if (index >= 0 && index < PLAYERCOUNT() && netPlayerOutOfPlay(index)) {
		return true;
	}
#endif
	return false;
}

static s32 vipChrIndex(struct chrdata *chr)
{
	s32 i;

	for (i = 0; i < g_MpNumChrs; i++) {
		if (g_MpAllChrPtrs[i] == chr) {
			return i;
		}
	}

	return -1;
}

static s32 vipTeamOf(s32 chrindex)
{
	if (chrindex < 0 || chrindex >= g_MpNumChrs) {
		return -1;
	}

	if (g_MpAllChrConfigPtrs[chrindex]) {
		return g_MpAllChrConfigPtrs[chrindex]->team;
	}

	// A human seat's config pointer lands at body build, after the first
	// spawn-weapons call has already asked for its team. The playerstats
	// row knows the config slot from the start, so read the team there.
	if (chrindex < PLAYERCOUNT() && g_Vars.playerstats[chrindex].mpindex >= 0
			&& g_Vars.playerstats[chrindex].mpindex < MAX_PLAYERS) {
		return g_PlayerConfigsArray[g_Vars.playerstats[chrindex].mpindex].base.team;
	}

	return -1;
}

s32 vipPoints(s32 teamnum)
{
	if (teamnum < 0 || teamnum >= MAX_TEAMS) {
		return 0;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT && g_VipNetBlockSeen) {
		return g_VipNetPoints[teamnum];
	}
#endif
	return g_ScenarioData.vip.points[teamnum];
}

bool vipSeatIsVip(s32 chrindex)
{
	s32 team;

	if (chrindex < 0 || chrindex >= g_MpNumChrs) {
		return false;
	}

	team = vipTeamOf(chrindex);

	if (team < 0 || team >= MAX_TEAMS) {
		return false;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT && g_VipNetBlockSeen) {
		return g_VipNetVip[team] == chrindex;
	}
#endif
	return g_ScenarioData.vip.vip[team] == chrindex;
}

bool vipIsVipChr(struct chrdata *chr)
{
	return vipSeatIsVip(vipChrIndex(chr));
}

/**
 * The VIP's gun: weapon slot 1 ("1:" on the Weapons page), resolved against
 * the live table as Dodge This resolves its gun. An unset, disabled or
 * unusable row falls back to the DMR-392, so a VIP always spawns armed.
 */
static bool vipWeaponIsUsable(s32 weaponnum)
{
	struct weaponfunc *func;
	struct inventory_ammo *ammo;

	if (weaponnum <= WEAPON_UNARMED || weaponnum >= NUM_WEAPONS) {
		return false;
	}

	func = weaponGetFunctionById(weaponnum, FUNC_PRIMARY);

	if (!func || func->ammoindex < 0 || (func->type & 0xff) == INVENTORYFUNCTYPE_MELEE) {
		return false;
	}

	ammo = weaponGetAmmoByFunction(weaponnum, FUNC_PRIMARY);

	if (!ammo || ammo->type <= 0 || ammo->clipsize <= 0) {
		return false;
	}

	if (ammo->flags & AMMOFLAG_NORESERVE) {
		return false;
	}

	return true;
}

s32 vipWeapon(void)
{
	const s32 row = g_MpSetup.weapons[0];

	if (row > 0 && row < (s32) ARRAYCOUNT(g_MpWeapons)) {
		const s32 weaponnum = g_MpWeapons[row].weaponnum;

		if (vipWeaponIsUsable(weaponnum)) {
			return weaponnum;
		}
	}

	return WEAPON_DMR392;
}

/**
 * If this spawner's team has no VIP, they become it (host and offline
 * only: clients read the published slot). Grants the standard shield bar
 * when a chr is at hand; the spawn branches re-grant on their own check
 * too, since a client's seat spawns from the mirror, not the assignment.
 */
bool vipAssignIfVacant(s32 chrindex, struct chrdata *chr)
{
	struct scenariodata_vip *data = &g_ScenarioData.vip;
	s32 team;

	if (g_MpSetup.scenario != MPSCENARIO_VIP || chrindex < 0 || chrindex >= g_MpNumChrs
			|| vipOutOfPlay(chrindex)) {
		return false;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT) {
		return false;
	}
#endif

	team = vipTeamOf(chrindex);

	if (team < 0 || team >= MAX_TEAMS) {
		return false;
	}

	// The chr that most recently died as this team's VIP does not take the
	// slot back on its next respawn; the next respawn that is not it takes
	// the slot instead. vipHandleDeath clears the mark once it dies again,
	// so with the slot still vacant by then it may have it (2026-12-18).
	if (data->recentvipdeath[team] == chrindex) {
		return false;
	}

	if (data->vip[team] >= 0 && data->vip[team] != chrindex && !vipOutOfPlay(data->vip[team])) {
		return false;
	}

	if (data->vip[team] == chrindex) {
		return false;
	}

	data->vip[team] = (s16) chrindex;

	if (chrindex < PLAYERCOUNT() && chrindex < (s32) ARRAYCOUNT(data->bodystale)) {
		data->bodystale[chrindex] = true;
	}

	if (chr) {
		chrSetShield(chr, 8);
	}

#ifndef PLATFORM_N64
	sysLogPrintf(LOG_NOTE, "vip: team %d vip chr %d", team, chrindex);
#endif
	return true;
}

/**
 * The head paired with the bundled Dr Caroll body in the character list,
 * or -1 where no row names it (the body then carries the caller's head).
 */
static s32 vipDrCarollHead(void)
{
	const s32 bodynum = modBuiltinDrCarollBody();
	s32 i;

	if (bodynum < 0) {
		return -1;
	}

	for (i = 0; i < (s32) ARRAYCOUNT(g_MpBodies); i++) {
		if (g_MpBodies[i].bodynum == bodynum) {
			return g_MpBodies[i].headnum;
		}
	}

	return -1;
}

/**
 * The body override, called from playerTickChrBody() after Close
 * Encounters' own: the VIP wears Dr Caroll, whoever else they would have
 * been. Role changes happen only at spawn and death, and both set the
 * bodystale mark the rebuild below consumes, so the swap lands within a
 * tick of becoming (or ceasing to be) the VIP.
 */
void vipNotifyChrSpawn(struct chrdata *chr, s32 *bodynum, s32 *headnum, bool *sp60)
{
	const s32 drbody = modBuiltinDrCarollBody();

	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_VIP || drbody < 0) {
		return;
	}

	if (vipIsVipChr(chr) || vipSeatIsVip(g_Vars.currentplayernum)) {
		const s32 head = vipDrCarollHead();

		*bodynum = drbody;

		if (head >= 0) {
			*headnum = head;
		}
#ifndef PLATFORM_N64
		sysLogPrintf(LOG_NOTE, "vip: seat %d body -> %d head %d",
				g_Vars.currentplayernum, drbody, head);
#endif
	}
}

bool vipBodyStaleIs(s32 playernum)
{
	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_VIP) {
		return false;
	}

	if (playernum < 0 || playernum >= (s32) ARRAYCOUNT(g_ScenarioData.vip.bodystale)) {
		return false;
	}

	return g_ScenarioData.vip.bodystale[playernum];
}

bool vipBodyStaleTakeForPlayer(s32 playernum)
{
	const bool stale = vipBodyStaleIs(playernum);

	if (stale) {
		g_ScenarioData.vip.bodystale[playernum] = false;
	}

	return stale;
}

bool vipBodyStaleTake(void)
{
	return vipBodyStaleTakeForPlayer(g_Vars.currentplayernum);
}

/**
 * Prepare a simulant for a new life, wearing Dr Caroll exactly while it
 * holds its team's VIP slot and its own body otherwise. botSpawn() calls
 * this before resetting it, as Close Encounters does for its infected;
 * a client asks again whenever the published slot changes hands.
 */
void vipPrepareBotSpawn(struct chrdata *chr)
{
	struct model *newmodel;
	struct model *oldmodel;
	struct prop *prop;
	f32 angle;
	s32 bodynum;
	s32 headnum = -1;
	s32 idx;
	const s32 drbody = modBuiltinDrCarollBody();

	if (!chr || !chr->prop || !chr->model || drbody < 0) {
		return;
	}

	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_VIP) {
		return;
	}

	idx = vipChrIndex(chr);

	if (idx < 0) {
		return;
	}

	bodynum = vipIsVipChr(chr) ? drbody : -1;

	if (bodynum < 0 && chr->bodynum != drbody) {
		return;
	}

	if (bodynum >= 0 && chr->bodynum == bodynum) {
		return;
	}

	if (bodynum >= 0) {
		headnum = vipDrCarollHead();

		if (g_ScenarioData.vip.homebody[idx] < 0) {
			g_ScenarioData.vip.homebody[idx] = chr->bodynum;
			g_ScenarioData.vip.homehead[idx] = chr->headnum;
		}
	} else if (g_ScenarioData.vip.homebody[idx] >= 0) {
		bodynum = g_ScenarioData.vip.homebody[idx];
		headnum = g_ScenarioData.vip.homehead[idx];
	} else if (chr->aibot && chr->aibot->config) {
		headnum = mpGetHeadId(mpHeadNumSafe(chr->aibot->config->base.mpheadnum));
		bodynum = mpGetBodyId(chr->aibot->config->base.mpbodynum);

		if (IS4MB()) {
			headnum = HEAD_DDSHOCK;
			bodynum = BODY_DDSHOCK;
		}

		gebeanOwnRigPair(&bodynum, &headnum);
	} else {
		return;
	}

	if (bodynum < 0 || bodynum == chr->bodynum) {
		return;
	}

	prop = chr->prop;
	oldmodel = chr->model;
	angle = modelGetChrRotY(oldmodel);
	// Free first, allocate after: Close Encounters' round-6 lesson, where
	// allocating into the still-tied slot corrupted the chr that freed it.
	modelFreeVertices(VTXSTORETYPE_CHRVTX, oldmodel);
	chr->model = NULL;
	modelmgrFreeModel(oldmodel);

	newmodel = bodyAllocateModel(bodynum, headnum, SPAWNFLAG_FIXEDHEIGHT);

	if (!newmodel) {
		// Left without a model; bot.c guards its own use of it, and the
		// client's next NETSCEN block asks again.
		return;
	}

	chr0f020b14(prop, newmodel, &prop->pos, prop->rooms, angle, NULL);
	prop->type = PROPTYPE_CHR;
	chr->bodynum = bodynum;
	chr->headnum = headnum;
	chr->race = bodyGetRace(bodynum);
#ifndef PLATFORM_N64
	sysLogPrintf(LOG_NOTE, "vip: bot body chrnum %d -> body %d", chr->chrnum, bodynum);
#endif
}

void vipStageReset(void)
{
	s32 t;

	memset(&g_ScenarioData.vip, 0, sizeof(g_ScenarioData.vip));

	for (t = 0; t < MAX_MPCHRS; t++) {
		g_ScenarioData.vip.homebody[t] = -1;
		g_ScenarioData.vip.homehead[t] = -1;
	}

	for (t = 0; t < MAX_TEAMS; t++) {
		g_ScenarioData.vip.vip[t] = -1;
		g_ScenarioData.vip.recentvipdeath[t] = -1;
	}

#ifndef PLATFORM_N64
	for (t = 0; t < MAX_TEAMS; t++) {
		g_VipNetVip[t] = -1;
		g_VipNetPoints[t] = 0;
	}

	g_VipNetBlockSeen = false;
#endif
}

void vipInit(void)
{
	// Teams are the mode. The weapon slots are the host's setup as they
	// stand: slot 1 is the VIP gun, the rest are ordinary floor weapons.
	g_MpSetup.options |= MPOPTION_TEAMSENABLED;
	vipStageReset();
}

/**
 * Called from mpstatsRecordDeath() for every death (the Pop a Cap dispatch
 * point). A VIP death vacates the slot; an enemy kill banks the point.
 */
void vipHandleDeath(s32 attackerindex, s32 victimindex)
{
	struct scenariodata_vip *data = &g_ScenarioData.vip;
	s32 team;
	s32 attackerteam = -1;

	if (!g_Vars.normmplayerisrunning || g_MpSetup.scenario != MPSCENARIO_VIP
			|| NET_CLIENT || victimindex < 0 || victimindex >= g_MpNumChrs
			|| vipOutOfPlay(victimindex)) {
		return;
	}

	team = vipTeamOf(victimindex);

	if (team < 0 || team >= MAX_TEAMS) {
		return;
	}

	if (data->vip[team] != victimindex) {
		// Not the VIP. If this is the chr that most recently died as the
		// VIP, it is eligible for the slot again: the mark only holds it off
		// its next respawn, and dying again with the slot still vacant is
		// how it comes back (the user's rule, 2026-12-18).
		if (data->recentvipdeath[team] == victimindex) {
			data->recentvipdeath[team] = -1;
		}

		return;
	}

	data->vip[team] = -1;

	// The VIP that just died does not take the slot back on its next respawn
	// - the death loop where the same seat was the VIP over and over. The
	// next respawn that is not it takes the slot; vipAssignIfVacant reads this
	// mark, and the non-VIP branch above clears it when it dies again.
	data->recentvipdeath[team] = (s16) victimindex;

	// The next respawn rebuilds without the Dr Caroll body (or with it
	// again, once it is eligible for the slot).
	if (victimindex < PLAYERCOUNT() && victimindex < (s32) ARRAYCOUNT(data->bodystale)) {
		data->bodystale[victimindex] = true;
	}

	if (attackerindex >= 0 && attackerindex < g_MpNumChrs && !vipOutOfPlay(attackerindex)) {
		attackerteam = vipTeamOf(attackerindex);
	}

	if (attackerteam >= 0 && attackerteam < MAX_TEAMS && attackerteam != team) {
		data->points[attackerteam]++;

		if (attackerindex < PLAYERCOUNT()) {
			scenarioCreateHudmsg(attackerindex, "Enemy VIP down - point!\n");
		}
	}

#ifndef PLATFORM_N64
	sysLogPrintf(LOG_NOTE, "vip: team %d vip chr %d down (point team %d)", team, victimindex, attackerteam);
#endif
}

void vipTick(void)
{
	struct scenariodata_vip *data = &g_ScenarioData.vip;
	s32 t;

	if (!g_Vars.normmplayerisrunning) {
		return;
	}

#ifndef PLATFORM_N64
	if (NET_CLIENT) {
		return;
	}
#endif

	// A VIP whose seat went out of play (left the match) vacates the slot
	// here, the way Pop a Cap's host check passes its turn over the seat.
	for (t = 0; t < MAX_TEAMS; t++) {
		const s32 idx = data->vip[t];

		if (idx >= 0 && vipOutOfPlay(idx)) {
			data->vip[t] = -1;
#ifndef PLATFORM_N64
			sysLogPrintf(LOG_NOTE, "vip: team %d vip chr %d out of play, slot vacant", t, idx);
#endif
		}
	}
}

/**
 * Score is the team's VIP points. The team rankings count it once per team
 * (mplayer.c), and kills break a player's tie there.
 */
void vipCalculatePlayerScore(struct mpchrconfig *mpchr, s32 mpchrnum, s32 *score, s32 *deaths)
{
	if (mpchrnum >= 0 && mpchrnum < g_MpNumChrs && vipOutOfPlay(mpchrnum)) {
		*score = 0;
	} else {
		*score = vipPoints(mpchr->team);
	}

	*deaths = mpchr->numdeaths;
}

bool vipHighlightProp(struct prop *prop, s32 *colour)
{
	if (!(g_MpSetup.options & MPOPTION_PAC_HIGHLIGHTTARGET)
			|| (prop->type != PROPTYPE_PLAYER && prop->type != PROPTYPE_CHR)
			|| !prop->chr || !vipIsVipChr(prop->chr)) {
		return false;
	}

	colour[0] = 0;
	colour[1] = g_ModColours[MODCOLOUR_HIGHLIGHTG] & 0xff;
	colour[2] = 0;
	colour[3] = 0x40;
	return true;
}

bool vipRadarChr(Gfx **gdl, struct prop *prop)
{
	struct coord dist;

	if (!(g_MpSetup.options & MPOPTION_PAC_SHOWONRADAR)
			|| !prop->chr || !vipIsVipChr(prop->chr)) {
		return false;
	}

	dist.x = prop->pos.x - g_Vars.currentplayer->prop->pos.x;
	dist.y = prop->pos.y - g_Vars.currentplayer->prop->pos.y;
	dist.z = prop->pos.z - g_Vars.currentplayer->prop->pos.z;

	if (g_MpSetup.options & MPOPTION_TEAMSENABLED) {
		const u32 colour = g_TeamColours[radarGetTeamIndex(prop->chr->team)];

		*gdl = radarDrawDot(*gdl, prop, &dist, colour, 0, 1);
	} else {
		*gdl = radarDrawDot(*gdl, prop, &dist, g_ModColours[MODCOLOUR_SCENRADAR], 0, 1);
	}

	return true;
}

Gfx *vipRenderHud(Gfx *gdl)
{
	s32 textwidth;
	s32 textheight;
	s32 x;
	s32 y;
	char text[32];
	struct player *player = g_Vars.currentplayer;

	if (!player || !player->prop || !player->prop->chr || !vipIsVipChr(player->prop->chr)) {
		return gdl;
	}

	sprintf(text, "VIP");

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

#ifndef PLATFORM_N64
	gSPClearExtraGeometryModeEXT(gdl++, G_ASPECT_MODE_EXT);
#endif

	return gdl;
}

void vipSelfTest(void)
{
	const u8 savedrow = g_MpSetup.weapons[0];
	s32 checks = 0;
	s32 failed = 0;
#define VIP_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "vip test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "vip test: FAIL %s", what); \
			failed++; \
		} \
	} while (0)

	g_MpSetup.weapons[0] = (u8) mpLoadoutRowForWeapon(WEAPON_DMR392, MPWEAPON_NONE);
	VIP_CHECK(vipWeapon() == WEAPON_DMR392, "the DMR row stands");

	g_MpSetup.weapons[0] = (u8) mpLoadoutRowForWeapon(WEAPON_FALCON2, MPWEAPON_NONE);
	VIP_CHECK(vipWeapon() == WEAPON_FALCON2, "a chosen gun stands");

	g_MpSetup.weapons[0] = MPWEAPON_NONE;
	VIP_CHECK(vipWeapon() == WEAPON_DMR392, "Nothing falls back to the DMR-392");

	g_MpSetup.weapons[0] = (u8) mpLoadoutRowForWeapon(WEAPON_CLOAKINGDEVICE, MPWEAPON_NONE);
	VIP_CHECK(vipWeapon() == WEAPON_DMR392, "a no-reserve gadget falls back to the DMR-392");

	g_MpSetup.weapons[0] = (u8) mpLoadoutRowForWeapon(WEAPON_COMBATKNIFE, MPWEAPON_NONE);
	VIP_CHECK(vipWeapon() == WEAPON_DMR392, "a melee row falls back to the DMR-392");

	g_MpSetup.weapons[0] = (u8) mpLoadoutRowForWeapon(WEAPON_MPSHIELD, MPWEAPON_NONE);
	VIP_CHECK(vipWeapon() == WEAPON_DMR392, "the shield row falls back to the DMR-392");

	g_MpSetup.weapons[0] = savedrow;

	// Succession gating (2026-12-18): the VIP that just died does not take
	// the slot back on its next respawn, the next respawn that is not it does,
	// and once the mark clears (it died again with the slot still vacant) it
	// may have it. vipHandleDeath sets and clears the mark; this pins the
	// assignment side, which needs no running match.
	{
		struct mpchrconfig fake0, fake1;
		const s32 keepnum = g_MpNumChrs;
		struct mpchrconfig *const keep0 = g_MpAllChrConfigPtrs[0];
		struct mpchrconfig *const keep1 = g_MpAllChrConfigPtrs[1];
		const s32 keepsenario = g_MpSetup.scenario;
		const s16 keepvip = g_ScenarioData.vip.vip[0];
		const s16 keeprecent = g_ScenarioData.vip.recentvipdeath[0];

		memset(&fake0, 0, sizeof(fake0));
		memset(&fake1, 0, sizeof(fake1));
		fake0.team = 0;
		fake1.team = 0;
		g_MpAllChrConfigPtrs[0] = &fake0;
		g_MpAllChrConfigPtrs[1] = &fake1;
		g_MpNumChrs = 2;
		g_MpSetup.scenario = MPSCENARIO_VIP;
		g_ScenarioData.vip.vip[0] = -1;

		g_ScenarioData.vip.recentvipdeath[0] = 0;
		VIP_CHECK(!vipAssignIfVacant(0, NULL), "the VIP that just died does not retake the slot");
		VIP_CHECK(vipAssignIfVacant(1, NULL), "the next respawn that is not it takes the slot");

		g_ScenarioData.vip.recentvipdeath[0] = -1;
		g_ScenarioData.vip.vip[0] = -1;
		VIP_CHECK(vipAssignIfVacant(0, NULL), "with the mark cleared and the slot vacant it may have it");

		g_MpNumChrs = keepnum;
		g_MpAllChrConfigPtrs[0] = keep0;
		g_MpAllChrConfigPtrs[1] = keep1;
		g_MpSetup.scenario = keepsenario;
		g_ScenarioData.vip.vip[0] = keepvip;
		g_ScenarioData.vip.recentvipdeath[0] = keeprecent;
	}

#undef VIP_CHECK

	if (failed == 0) {
		sysLogPrintf(LOG_NOTE, "vip test: all %d checks as expected", checks);
	} else {
		sysLogPrintf(LOG_NOTE, "vip test: %d of %d checks as expected: %d FAILED", checks - failed, checks, failed);
	}
}

struct menuitem g_VipOptionsMenuItems[] = {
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
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_230, // "Highlight Target"
		MPOPTION_PAC_HIGHLIGHTTARGET,
		menuhandlerMpCheckboxOption,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_238, // "Show on Radar"
		MPOPTION_PAC_SHOWONRADAR,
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

struct menudialogdef g_VipOptionsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t) "VIP Options\n",
	g_VipOptionsMenuItems,
	mpOptionsMenuDialog,
	MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_LITERAL_TEXT,
	&g_ExtGameOptionsMenuDialog,
};
