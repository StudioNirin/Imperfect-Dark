#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <PR/ultratypes.h>
#include <ultra64.h>
#include "constants.h"
#include "types.h"
#include "bss.h"
#include "data.h"
#include "system.h"
#include "input.h"
#include "lib/joy.h"
#include "lib/collision.h"
#include "game/chraction.h"
#include "game/coop.h"
#include "game/options.h"
#include "game/mplayer/mplayer.h"
#include "game/mplayer/scenarios.h"
#include "game/player.h"
#include "game/playermgr.h"
#include "lib/vi.h"
#include "game/prop.h"
#include "game/game_1531a0.h"
#include "net/net.h"
#include "netint.h"

/**
 * A spectator's camera (protocol 9; netproto.h "Join in progress").
 *
 * A spectator has no player in the match: every player is a puppet here,
 * posed from the snapshots, and the picture is drawn through player 0's
 * pass (g_NetLocalSlot 0), whose own tick never runs. In its place this
 * builds the camera each tick and hands it to player0f0c1840, which finds
 * the camera's room the way a player's eye finds its own:
 *
 *   - follow (the default): behind and above the followed player, pulled in
 *     where a wall stands between them, looking past its shoulder the way
 *     it faces; fire (Z) goes on to the next player in the match, A swaps
 *     to the free camera and back;
 *   - free: flown by the stick and the mouse from where the follow camera
 *     was, through walls (func0f065e74 keeps a room list for it as
 *     modspectate.c's does).
 *
 * The camera player's view mode is third person, so neither its gun nor its
 * HUD is drawn. ESC leaves the match. --net-test-spec-cycle N moves on to the
 * next player every N ticks, --net-test-spec-free T flies free from tick T
 * (tools/ci/netjointest.sh).
 *
 * The same two cameras serve a co-op player whose death does not come back
 * (Mission Respawn off, or Mission Lives spent: netCoopRespawnDue(); the
 * user, 2026-10-08: "let the dead players only spectate with no weapons
 * allowed"), and an eliminated player of the modes that keep the dead
 * watching: One Shall Stand... (lives spent), Attrition (pool spent) and
 * CounterStrike (out for the round - the round's fresh lives end the watch
 * by themselves). netSpecDeadCameraTick() from playerTick's dead camera, on
 * this machine's own player alone. Once the death has faded to black the
 * picture fades back in on a living player, and Z and A work as above; the
 * player stays dead - no gun, nothing to pick up, nobody's target - until
 * the mission ends, the round restarts, or the pool refills. When
 * nobody is left alive the camera takes whatever body still stands: the last
 * death's, which GoldenEye's replay poses again (gedeathcam.c).
 */

#define NETSPEC_BACK   170.f
#define NETSPEC_UP     55.f
#define NETSPEC_SPEED  20.f // a tick: the single player's free camera's (g_ModSpectateSpeed)

static s32 s_On = 0;
static s32 s_Target = -1;
static s32 s_Free = 0;
static s32 s_HaveCam = 0;
static struct coord s_CamPos;
static RoomNum s_CamRooms[8];
static f32 s_Yaw = 0;    // radians, the facing chrGetInverseTheta gives
static f32 s_Pitch = 0;
static s32 s_CycleEvery = 0;
static u32 s_FreeAt = 0;
static u32 s_LastCycle = 0;
static u32 s_Switches = 0;
static u32 s_Ticks = 0;
static u32 s_NoTarget = 0;
static u32 s_FreeTicks = 0;
static u32 s_Pulled = 0;
static f32 s_Flown = 0;  // units the free camera has moved
static u32 s_FollowTicks[MAX_PLAYERS];
static s32 s_Dead = 0;        // this machine's player, dead and out of the fight, watches
static s32 s_DeadLife = 0;    // the death it watches since (lifestarttime60)
static s32 s_DeadPlayer = -1; // offline splitscreen: which local player the watch belongs to
static struct prop *s_LmsTargetProp; // offline watch: a chr (human or simulant) to watch

/**
 * The watching mode's name for the logs: the mode whose spent gate put this
 * player here, or co-op when no mode did.
 */
static const char *netSpecWatchName(void)
{
	if (!g_Vars.normmplayerisrunning) {
		return "co-op";
	}

	switch (g_MpSetup.scenario) {
	case MPSCENARIO_LASTMANSTANDING: return "one shall stand...";
	case MPSCENARIO_ATTRITION:       return "attrition";
	case MPSCENARIO_COUNTERSTRIKE:   return "counterstrike";
	default:                         return "co-op";
	}
}

/**
 * The dead-player camera is driven by the host in netplay and by the local
 * player offline. These wrappers let the camera code below run unchanged in
 * One Shall Stand... without a net session.
 */
static s32 lmsLocalPad(void)
{
	if (g_NetMode != NETMODE_NONE) {
		return netPlayersLocalPad();
	}

	return optionsGetContpadNum1(g_Vars.currentplayerstats->mpindex);
}

static void lmsMouseDelta(f32 *dx, f32 *dy)
{
	if (g_NetMode != NETMODE_NONE) {
		netMouseDelta(g_NetLocalSlot, dx, dy);
	} else {
		*dx = 0;
		*dy = 0;
	}
}

static const struct mpplayerconfig *lmsOwnPlayer(void)
{
	if (g_NetMode != NETMODE_NONE) {
		return netRulesOwnPlayer();
	}

	return &g_PlayerConfigsArray[g_Vars.currentplayernum];
}

static bool lmsTickPass(void)
{
	return g_NetMode != NETMODE_NONE ? (g_NetPass >= NETPASS_TICK && !g_NetReplaying) : true;
}

/**
 * The offline watch modes (One Shall Stand..., Attrition, CounterStrike) have
 * simulants in the match, and they are not in g_Vars.players, so the
 * spectator cannot use the net player list to pick someone to watch. Pick a
 * living chr prop instead.
 */
static bool lmsSpecTargetOkay(void)
{
	return s_LmsTargetProp && s_LmsTargetProp->chr
		&& !(s_LmsTargetProp->chr->chrflags & CHRCFLAG_HIDDEN)
		&& s_LmsTargetProp->chr->actiontype != ACT_DEAD;
}

static void lmsSpecNextTarget(void)
{
	s32 start = -1;
	s32 i;
	s32 k;
	s32 pass;
	s32 passes = 1;
	s32 localteam = -1;

	if (s_LmsTargetProp) {
		for (i = 0; i < g_MpNumChrs; i++) {
			if (g_MpAllChrPtrs[i] == s_LmsTargetProp->chr) {
				start = i;
				break;
			}
		}
	}

	if (g_MpSetup.scenario == MPSCENARIO_ATTRITION && g_Vars.currentplayerstats) {
		// Attrition: watch teammates while any are left, then anyone -
		// the dead co-op two-pass shape, over chrs instead of players.
		const s32 mpindex = g_Vars.currentplayerstats->mpindex;

		if (mpindex >= 0 && mpindex < MAX_MPCHRS && g_MpAllChrConfigPtrs[mpindex]) {
			localteam = g_MpAllChrConfigPtrs[mpindex]->team;
			passes = 2;
		}
	}

	for (pass = 0; pass < passes; pass++) {
		for (k = 1; k <= g_MpNumChrs; k++) {
			struct prop *prop;

			i = (start + k + g_MpNumChrs * 2) % g_MpNumChrs;
			prop = g_MpAllChrPtrs[i] ? g_MpAllChrPtrs[i]->prop : NULL;

			if (prop && prop->chr && !(prop->chr->chrflags & CHRCFLAG_HIDDEN)
					&& prop->chr->actiontype != ACT_DEAD
					&& (pass == 1 || localteam < 0 || !g_MpAllChrConfigPtrs[i]
						|| g_MpAllChrConfigPtrs[i]->team == localteam)) {
				if (prop != s_LmsTargetProp) {
					sysLogPrintf(LOG_NOTE, "net: %s: following chr %d",
							netSpecWatchName(), i);
				}

				s_LmsTargetProp = prop;
				return;
			}
		}
	}
}

static s32 netSpecEligible(s32 pn)
{
	struct player *p;

	if (pn < 0 || pn >= PLAYERCOUNT() || !(p = g_Vars.players[pn]) || !p->prop || !p->prop->chr) {
		return 0;
	}

	// a dead player watches the others
	if (s_Dead && pn == g_NetLocalSlot) {
		return 0;
	}

	// a seat out of play (hidden, dead) is nobody to watch
	return !(p->prop->chr->chrflags & CHRCFLAG_HIDDEN);
}

static void netSpecNext(s32 dir, const char *why)
{
	const s32 n = PLAYERCOUNT();
	s32 pass;
	s32 k;

	// a dead co-op player looks for the living first, then any body still up
	for (pass = s_Dead ? 0 : 1; pass < 2; pass++) {
		for (k = 1; k <= n; k++) {
			const s32 pn = ((s_Target < 0 ? (dir > 0 ? -1 : 0) : s_Target) + dir * k + n * 2) % n;

			if (netSpecEligible(pn) && (pass || !g_Vars.players[pn]->isdead)) {
				if (pn != s_Target) {
					char name[16];

					snprintf(name, sizeof(name), "%s", g_PlayerConfigsArray[g_Vars.playerstats[pn].mpindex].base.name);
					name[strcspn(name, "\n")] = '\0';
					s_Switches++;
					sysLogPrintf(LOG_NOTE, "net: %s (tick %u): following player %d (\"%s\") (%s)",
							s_Dead ? netSpecWatchName() : "spectator", g_NetTick, pn, name, why);
				}

				s_Target = pn;
				return;
			}
		}
	}
}

void netSpecStop(void)
{
	s_On = 0;
	s_Dead = 0;
	s_Target = -1;
	s_HaveCam = 0;
	s_LmsTargetProp = NULL;
}

void netSpecStageStart(void)
{
	netSpecStop();
	s_On = netSessionSpectating();
	s_Free = 0;
	s_CycleEvery = sysArgGetInt("--net-test-spec-cycle", 0);
	s_FreeAt = (u32)sysArgGetInt("--net-test-spec-free", 0);
	s_LastCycle = 0;
	s_Switches = s_Ticks = s_NoTarget = s_FreeTicks = s_Pulled = 0;
	s_Flown = 0;
	memset(s_FollowTicks, 0, sizeof(s_FollowTicks));

	if (s_On) {
		sysLogPrintf(LOG_NOTE, "net: spectator: watching through player %d's pass; Z the next player, A the free camera%s",
				g_NetLocalSlot, s_CycleEvery ? " (--net-test-spec-cycle)" : "");
	}
}

void netSpecLog(const char *why)
{
	char line[128];
	s32 len = 0;
	s32 i;

	if (!s_On && !s_Dead) {
		return;
	}

	line[0] = '\0';

	for (i = 0; i < MAX_PLAYERS; i++) {
		len += snprintf(line + len, sizeof(line) - len, "%s%u", i ? " " : "", s_FollowTicks[i]);
	}

	sysLogPrintf(LOG_NOTE, "net: %s %s (tick %u): %u camera ticks, following per player [%s], free %u (flown %.0f units), nobody to follow %u, switches %u, pulled in by a wall %u",
			s_Dead ? "co-op: out of the mission, watching" : "spectator",
			why, g_NetTick, s_Ticks, line, s_FreeTicks, s_Flown, s_NoTarget, s_Switches, s_Pulled);
}

static void netSpecBasis(const struct coord *look, struct coord *up)
{
	// up square to the look, the world's up as near as it can be
	struct coord right;
	f32 len;

	right.x = -look->z;
	right.y = 0;
	right.z = look->x;
	len = sqrtf(right.x * right.x + right.z * right.z);

	if (len < 0.0001f) {
		up->x = 0;
		up->y = 0;
		up->z = 1;
		return;
	}

	right.x /= len;
	right.z /= len;

	up->x = right.y * look->z - right.z * look->y;
	up->y = right.z * look->x - right.x * look->z;
	up->z = right.x * look->y - right.y * look->x;

	if (up->y < 0) {
		up->x = -up->x;
		up->y = -up->y;
		up->z = -up->z;
	}
}

static void netSpecFollow(void)
{
	struct prop *tprop = s_LmsTargetProp ? s_LmsTargetProp : g_Vars.players[s_Target]->prop;
	struct coord eye = tprop->pos;
	struct coord cam;
	struct coord aim;
	struct coord look;
	struct coord up;
	const f32 inv = chrGetInverseTheta(tprop->chr);
	const f32 fx = sinf(inv);
	const f32 fz = cosf(inv);
	f32 frac = 1;
	f32 len;
	s32 i;

	cam.x = eye.x - fx * NETSPEC_BACK;
	cam.y = eye.y + NETSPEC_UP;
	cam.z = eye.z - fz * NETSPEC_BACK;

	// a wall between: in, a halving at a time, to where it is clear
	if (!cdTestLos04(&eye, tprop->rooms, &cam, CDTYPE_BG)) {
		s_Pulled += lmsTickPass();

		for (i = 0; i < 6; i++) {
			struct coord t;

			frac *= 0.6f;
			t.x = eye.x + (cam.x - eye.x) * frac;
			t.y = eye.y + (cam.y - eye.y) * frac;
			t.z = eye.z + (cam.z - eye.z) * frac;

			if (cdTestLos04(&eye, tprop->rooms, &t, CDTYPE_BG)) {
				break;
			}
		}

		cam.x = eye.x + (cam.x - eye.x) * frac;
		cam.y = eye.y + (cam.y - eye.y) * frac;
		cam.z = eye.z + (cam.z - eye.z) * frac;
	}

	aim.x = eye.x + fx * 80.f;
	aim.y = eye.y - 15.f;
	aim.z = eye.z + fz * 80.f;

	look.x = aim.x - cam.x;
	look.y = aim.y - cam.y;
	look.z = aim.z - cam.z;
	len = sqrtf(look.x * look.x + look.y * look.y + look.z * look.z);

	if (len < 1) {
		look.x = fx;
		look.y = 0;
		look.z = fz;
	} else {
		look.x /= len;
		look.y /= len;
		look.z /= len;
	}

	netSpecBasis(&look, &up);
	player0f0c1840(&cam, &up, &look, &tprop->pos, tprop->rooms);

	// an offline LMS target is a chr, not a player slot
	if (s_Target >= 0 && s_Target < MAX_PLAYERS) {
		s_FollowTicks[s_Target] += lmsTickPass();
	}

	// where the free camera starts from
	s_CamPos = cam;
	memcpy(s_CamRooms, g_Vars.currentplayer->prop->rooms, sizeof(s_CamRooms));
	s_CamRooms[0] = g_Vars.currentplayer->cam_room;
	s_CamRooms[1] = -1;
	s_Yaw = atan2f(look.x, look.z);
	s_Pitch = asinf(look.y < -1 ? -1 : look.y > 1 ? 1 : look.y);
	s_HaveCam = 1;
}

static void netSpecFly(s32 move)
{
	const s32 pad = lmsLocalPad();
	const s32 tick = move && lmsTickPass(); // it moves on ticks; a frame between draws it where it is
	struct coord look;
	struct coord up;
	struct coord dst;
	RoomNum dstrooms[8];
	f32 mdx = 0;
	f32 mdy = 0;
	f32 fwd;
	f32 side;

	fwd = 0;
	side = 0;

	// The controls of the single player's free camera (Dab's Mod Options'
	// spectator, modspectate.c), which walks by the player's own Control
	// Style (F3 20261014-052130: this one had a 1.1 pad's sticks whatever
	// the style, so a PC style's move stick did nothing and its look stick
	// flew): PC, the move stick and WASD (the C buttons) move and strafe,
	// the look stick and the mouse look; the N64 styles, the stick turns and
	// goes forward, the C buttons strafe and look up and down
	if (tick) {
		const struct mpplayerconfig *own = lmsOwnPlayer();
		const s32 pc = pad >= 0 && pad < MAX_PLAYERS && g_PlayerConfigsArray[pad].controlmode == CONTROLMODE_PC;
		const u16 options = own ? own->options : g_PlayerConfigsArray[0].options;
		const f32 pitchsign = (options & OPTION_FORWARDPITCH) ? 1.f : -1.f;
		const s32 cup = joyGetButtons(pad, U_CBUTTONS) != 0;
		const s32 cdown = joyGetButtons(pad, D_CBUTTONS) != 0;
		const s32 cleft = joyGetButtons(pad, L_CBUTTONS) != 0;
		const s32 cright = joyGetButtons(pad, R_CBUTTONS) != 0;

		lmsMouseDelta(&mdx, &mdy);
		s_Yaw -= mdx * 0.01f + joyGetStickX(pad) * 0.0008f;
		s_Pitch -= mdy * 0.01f;
		side = (cright ? 1.f : 0) - (cleft ? 1.f : 0);

		if (pc) {
			s_Pitch += joyGetStickY(pad) * 0.0008f * pitchsign;
			fwd = joyGetRStickY(pad) / 80.f + (cup ? 1.f : 0) - (cdown ? 1.f : 0);
			side += joyGetRStickX(pad) / 80.f;
		} else {
			fwd = joyGetStickY(pad) / 80.f;
			s_Pitch += ((cup ? 1.f : 0) - (cdown ? 1.f : 0)) * 0.04f * pitchsign;
		}

		fwd = fwd < -1.f ? -1.f : fwd > 1.f ? 1.f : fwd;
		side = side < -1.f ? -1.f : side > 1.f ? 1.f : side;
	}

	s_Pitch = s_Pitch < -1.4f ? -1.4f : s_Pitch > 1.4f ? 1.4f : s_Pitch;

	look.x = sinf(s_Yaw) * cosf(s_Pitch);
	look.y = sinf(s_Pitch);
	look.z = cosf(s_Yaw) * cosf(s_Pitch);

	dst.x = s_CamPos.x + (look.x * fwd - look.z * side) * NETSPEC_SPEED;
	dst.y = s_CamPos.y + look.y * fwd * NETSPEC_SPEED;
	dst.z = s_CamPos.z + (look.z * fwd + look.x * side) * NETSPEC_SPEED;

	func0f065e74(&s_CamPos, s_CamRooms, &dst, dstrooms);
	s_Flown += sqrtf((dst.x - s_CamPos.x) * (dst.x - s_CamPos.x) + (dst.y - s_CamPos.y) * (dst.y - s_CamPos.y)
			+ (dst.z - s_CamPos.z) * (dst.z - s_CamPos.z));
	s_CamPos = dst;
	memcpy(s_CamRooms, dstrooms, sizeof(s_CamRooms));

	netSpecBasis(&look, &up);
	player0f0c1840(&s_CamPos, &up, &look, &s_CamPos, s_CamRooms);
	s_FreeTicks += tick;
}

// A and Z on a tick: the free camera, the next player
static void netSpecControls(s32 pad)
{
	if (joyGetButtonsPressedThisFrame(pad, A_BUTTON) || (s_FreeAt && g_NetTick == s_FreeAt)) {
		s_Free = !s_Free;
		sysLogPrintf(LOG_NOTE, "net: %s (tick %u): %s camera at %.0f %.0f %.0f", s_Dead ? "co-op: out of the mission" : "spectator",
				g_NetTick, s_Free ? "free" : "follow", s_CamPos.x, s_CamPos.y, s_CamPos.z);
	}

	if (joyGetButtonsPressedThisFrame(pad, Z_TRIG)) {
		if (g_NetMode == NETMODE_NONE && g_MpSetup.scenario == MPSCENARIO_LASTMANSTANDING) {
			lmsSpecNextTarget();
		} else {
			netSpecNext(1, "fire");
		}
	} else if (s_CycleEvery > 0 && g_NetTick - s_LastCycle >= (u32)s_CycleEvery) {
		s_LastCycle = g_NetTick;
		netSpecNext(1, "--net-test-spec-cycle");
	}
}

/**
 * The camera player's tick (netpuppets.c, in place of its lvTickPlayer):
 * the input, the target, the camera
 */
s32 netSpecCameraTick(void)
{
	const s32 pad = netPlayersLocalPad();

	if (!s_On) {
		return 0;
	}

	s_Ticks += g_NetPass >= NETPASS_TICK;
	g_Vars.currentplayer->cameramode = CAMERAMODE_THIRDPERSON;

	// the view as playerTick sets it up for a player of its own: the whole
	// screen (VIEWCOUNT is 1 in a net game), this machine's aspect
	{
		const f32 aspect = player0f0bd358();

		playermgrSetFovY(PLAYER_DEFAULT_FOV);
		playermgrSetAspectRatio(aspect);
		playermgrSetViewSize(playerGetViewportWidth(), playerGetViewportHeight());
		playermgrSetViewPosition(playerGetViewportLeft(), playerGetViewportTop());
		viSetFovAspectAndSize(PLAYER_DEFAULT_FOV, aspect, playerGetViewportWidth(), playerGetViewportHeight());
		viSetViewPosition(playerGetViewportLeft(), playerGetViewportTop());
		viSetSize(playerGetFbWidth(), playerGetFbHeight());
		viSetBufSize(playerGetFbWidth(), playerGetFbHeight());
	}

	if (g_NetPass >= NETPASS_TICK) {
		if (inputKeyJustPressed(VK_ESCAPE)) {
			netClientLeave();
			return 1;
		}

		netSpecControls(pad);
	}

	if (!netSpecEligible(s_Target)) {
		netSpecNext(1, s_Target < 0 ? "the first" : "the last one went out of play");
	}

	if (s_Free && s_HaveCam) {
		netSpecFly(1);
	} else if (netSpecEligible(s_Target)) {
		netSpecFollow();
	} else {
		s_NoTarget += g_NetPass >= NETPASS_TICK;
	}

	return 1;
}

s32 netSpecOn(void)
{
	return s_On;
}

/**
 * playerTick's camera for this machine's own player, dead in an online co-op
 * mission whose death does not come back: 1 when it built the camera (follow
 * or free, as a spectator's), 0 for the game's own death camera - before the
 * death has faded to black, when the new life is on its way, and for the
 * death that lost the mission (GoldenEye's replay, or the end).
 */
s32 netSpecDeadCameraTick(void)
{
	struct player *pl = g_Vars.currentplayer;

	// An eliminated player of a mode that keeps the dead watching: the
	// mode's own spent gate is the trigger. Co-op's dead-but-waiting
	// players are handled below (netCoopRespawnDue), not here.
	bool watch = g_Vars.normmplayerisrunning && pl->prop && pl->prop->chr
		&& ((g_MpSetup.scenario == MPSCENARIO_LASTMANSTANDING && lmsLivesSpent(pl->prop->chr))
			|| (g_MpSetup.scenario == MPSCENARIO_ATTRITION && attritionLivesSpent(pl->prop->chr))
			|| (g_MpSetup.scenario == MPSCENARIO_COUNTERSTRIKE && counterStrikeRoundSpent(pl->prop->chr)));
	bool offlineWatch = watch && g_NetMode == NETMODE_NONE;

	// the host runs every player's pass: only this machine's own is watching.
	// Offline One Shall Stand... has no net slot; the local player is its own.
	if (g_NetMode == NETMODE_NONE) {
		if (!watch) {
			return 0;
		}
	} else if (netSessionSpectating() || g_Vars.currentplayernum != g_NetLocalSlot) {
		return 0;
	}

	// offline splitscreen: each local player's camera in turn
	if (g_NetMode == NETMODE_NONE && s_Dead && s_DeadPlayer != g_Vars.currentplayernum) {
		s_Dead = 0;
	}

	// (a counter-op's death is a press away from its next guard: no watching)
	if (!watch && (g_Vars.normmplayerisrunning || g_Vars.coopplayernum < 0 || !pl->isdead || netCoopRespawnDue(g_Vars.currentplayernum)
			|| coopIsAntiNum(g_Vars.currentplayernum))) {
		s_Dead = 0;
		return 0;
	}

	if (!s_Dead || s_DeadLife != pl->lifestarttime60) {
		// out once the death has gone to black, unless nobody is left alive
		// (the mission is lost, and ends on its own)
		if (!pl->redbloodfinished || !pl->deathanimfinished || !playerIsFadeComplete() || pl->colourscreenfrac < 1
				|| (!watch && (coopAllDead() || netCoopLostSubject() >= 0))) {
			s_Dead = 0;
			return 0;
		}

		s_Dead = 1;
		s_DeadPlayer = g_Vars.currentplayernum;
		s_DeadLife = pl->lifestarttime60;
		s_Free = 0;
		s_Target = -1;
		s_LmsTargetProp = NULL;
		s_HaveCam = 0;
		s_Switches = s_Ticks = s_NoTarget = s_FreeTicks = s_Pulled = 0;
		s_Flown = 0;
		memset(s_FollowTicks, 0, sizeof(s_FollowTicks));
		sysLogPrintf(LOG_NOTE, "net: %s: player %d is out (tick %u): watching the others, Z the next, A the free camera",
				netSpecWatchName(), g_Vars.currentplayernum, g_NetTick);

		if (offlineWatch) {
			lmsSpecNextTarget();
		} else {
			netSpecNext(1, "the first");
		}

		// the picture back from the death's black
		playerSetFadeColour(0, 0, 0, 1);
		playerSetFadeFrac(60, 0);
	}

	s_Ticks += lmsTickPass();

	if (lmsTickPass() && !mpIsPaused()) {
		netSpecControls(lmsLocalPad());
	}

	if (offlineWatch ? !lmsSpecTargetOkay() : !netSpecEligible(s_Target)) {
		if (offlineWatch) {
			lmsSpecNextTarget();
		} else {
			netSpecNext(1, s_Target < 0 ? "the first" : "the last one went out of play");
		}
	}

	if (s_Free && s_HaveCam) {
		netSpecFly(1);
	} else if (offlineWatch ? lmsSpecTargetOkay() : netSpecEligible(s_Target)) {
		netSpecFollow();
	} else if (s_HaveCam) {
		// nobody up to watch: the camera stays where it was
		s_NoTarget += lmsTickPass();
		netSpecFly(0);
	} else {
		s_NoTarget += lmsTickPass();
		return 0;
	}

	return 1;
}

s32 netSpecDeadOn(void)
{
	bool ownslot = g_NetMode == NETMODE_NONE
		|| (g_Vars.currentplayernum == g_NetLocalSlot && s_DeadPlayer == g_Vars.currentplayernum);

	return s_Dead && ownslot && g_Vars.currentplayer->isdead
		&& s_DeadLife == g_Vars.currentplayer->lifestarttime60;
}

/**
 * mpRenderModalText's hook: the camera player is the host's, so its
 * "Press START" (it is dead) means nothing here. A spectator gets who it
 * watches and its keys along the foot of the view instead.
 */
void *netSpecRenderText(void *gdlp)
{
	Gfx *gdl = gdlp;
	char text[96];
	s32 textwidth;
	s32 textheight;
	s32 x;
	s32 y;

	// a dead co-op player's ESC is its pause, as before
	const char *leave = s_Dead ? "" : "   ESC: leave";

	if (s_Free) {
		snprintf(text, sizeof(text), "Free camera   A: follow%s", leave);
	} else if (s_LmsTargetProp ? lmsSpecTargetOkay() : netSpecEligible(s_Target)) {
		char name[16];

		if (s_LmsTargetProp) {
			s32 i;

			name[0] = '\0';

			for (i = 0; i < g_MpNumChrs; i++) {
				if (g_MpAllChrPtrs[i] == s_LmsTargetProp->chr) {
					snprintf(name, sizeof(name), "%s", g_MpAllChrConfigPtrs[i]->name);
					break;
				}
			}
		} else {
			snprintf(name, sizeof(name), "%s", g_PlayerConfigsArray[g_Vars.playerstats[s_Target].mpindex].base.name);
		}

		name[strcspn(name, "\n")] = '\0';
		snprintf(text, sizeof(text), "Watching %s   Z: next   A: free camera%s", name, leave);
	} else {
		snprintf(text, sizeof(text), "Spectating   A: free camera%s", leave);
	}

	gdl = text0f153628(gdl);
	textMeasure(&textheight, &textwidth, text, g_CharsHandelGothicSm, g_FontHandelGothicSm, 0);
	x = viGetViewLeft() + (viGetViewWidth() - textwidth) / 2;
	y = viGetViewTop() + viGetViewHeight() - textheight - 12;
	gdl = textRender(gdl, &x, &y, text, g_CharsHandelGothicSm, g_FontHandelGothicSm, 0xffffffcc, 0x000000ff, viGetWidth(), viGetHeight(), 0, 0);
	gdl = text0f153780(gdl);

	return gdl;
}
