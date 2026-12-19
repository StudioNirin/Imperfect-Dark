#include <ultra64.h>
#include "constants.h"
#include "game/game_006900.h"
#include "game/title.h"
#include "game/game_0b0fd0.h"
#include "game/tex.h"
#include "game/savebuffer.h"
#include "game/menu.h"
#include "game/mainmenu.h"
#include "game/filemgr.h"
#include "game/lv.h"
#include "game/mplayer/ingame.h"
#include "game/challenge.h"
#include "game/lang.h"
#include "game/mplayer/mplayer.h"
#include "game/mplayer/setup.h"
#include "game/mpstats.h"
#include "game/options.h"
#include "game/playermgr.h"
#include "bss.h"
#include "lib/main.h"
#include "data.h"
#include "types.h"
#ifndef PLATFORM_N64
#include "net/net.h"
#include "modloader.h"
#include "system.h"
#endif

// read only by the Japanese layout (JPNLAYOUT), which a CJK pack selects
#if VERSION >= VERSION_JPN_FINAL || !defined(PLATFORM_N64)
#define JPNFLAG_1000 MENUDIALOGFLAG_1000
#else
#define JPNFLAG_1000 0
#endif

struct menudialogdef g_MpEndscreenChallengeCompletedMenuDialog;
struct menudialogdef g_MpEndscreenIndGameOverMenuDialog;
struct menudialogdef g_MpEndscreenTeamGameOverMenuDialog;

#if VERSION >= VERSION_NTSC_1_0
struct menudialogdef g_MpEndscreenSavePlayerMenuDialog;
#endif

MenuItemHandlerResult mpStatsForPlayerDropdownHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	struct mpchrconfig *mpchr;
	s32 v0;
	s32 v1;
	s32 a1;

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->list.value = 0;

		for (v0 = 0; v0 < MAX_MPCHRS; v0++) {
			if (mpIsChrSlotOn(v0)) {
				data->list.value++;
			}
		}
		break;
	case MENUOP_GETOPTIONTEXT:
		v0 = 0;

		for (a1 = 0; a1 < MAX_MPCHRS; a1++) {
			if (mpIsChrSlotOn(a1)) {
				mpchr = MPCHR(a1);

				if (v0 == data->list.value) {
					return (uintptr_t) mpchr->name;
				}

				v0++;
			}
		}

		return (uintptr_t) "";
	case MENUOP_SET:
		v0 = 0;

		for (a1 = 0; a1 < MAX_MPCHRS; a1++) {
			if (mpIsChrSlotOn(a1)) {
				if (v0);

				if (data->list.value == v0) {
					g_MpSelectedPlayersForStats[g_MpPlayerNum] = a1;
				}

				v0++;
			}
		}

		break;
	case MENUOP_GETSELECTEDINDEX:
		v0 = 0;

		for (v1 = 0; v1 < MAX_MPCHRS; v1++) {
			if (mpIsChrSlotOn(v1)) {
				if (v0);

				if (g_MpSelectedPlayersForStats[g_MpPlayerNum] == v1) {
					data->list.value = v0;
				}

				v0++;
			}
		}

		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpEndGame(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
#ifndef PLATFORM_N64
		// netplay: End Game on a client leaves the session (H11)
		if (g_NetMode != NETMODE_NONE && netIsClient()) { netClientLeave(); return 0; }
#endif
		g_Vars.currentplayer->aborted = true;
		mainEndStage();
	}

	return 0;
}

/**
 * This is something near the top of the "End Game" dialog during gameplay.
 */
MenuItemHandlerResult menuhandler00178018(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKHIDDEN) {
		if (g_BossFile.locktype != MPLOCKTYPE_CHALLENGE) {
			return true;
		}
	}

	return 0;
}

char *mpMenuTextInGameLimit(struct menuitem *item)
{
	*g_StringPointer = 0;

	switch (item->param) {
	case 0:
		sprintf(g_StringPointer, langGet(L_MPMENU_114), g_MpSetup.timelimit + 1);
		break;
	case 1:
		sprintf(g_StringPointer, langGet(L_MPMENU_113), g_MpSetup.scorelimit + 1);
		break;
	case 2:
		sprintf(g_StringPointer, langGet(L_MPMENU_113), mpCalculateTeamScoreLimit() + 1);
		break;
	}

	return g_StringPointer;
}

MenuItemHandlerResult menuhandlerMpInGameLimitLabel(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKHIDDEN) {
		switch (item->param) {
		case 0: if (g_MpSetup.timelimit == 60) return true; break;
		case 1: if (g_MpSetup.scorelimit == 100) return true; break;
		case 2: if (g_MpSetup.teamscorelimit == 400) return true; break;
		}
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpPause(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		if (mpIsPaused()) {
			mpSetPaused(MPPAUSEMODE_UNPAUSED);
		} else {
			mpSetPaused(MPPAUSEMODE_PAUSED);
		}
	}

	if (operation == MENUOP_CHECKHIDDEN) {
#ifndef PLATFORM_N64
		// netplay: nobody pauses everyone's match from their own menu
		if (g_NetMode != NETMODE_NONE) return true;
#endif

		if (PLAYERCOUNT() == 1) {
			return true;
		}
	}

	if (operation == MENUOP_CHECKPREFOCUSED) {
		if (item->param == 1) {
			return true;
		}
	}

	return 0;
}

char *menutextPauseOrUnpause(s32 arg0)
{
	if (mpIsPaused()) {
		return langGet(L_MPMENU_289); // "Unpause"
	}

	return langGet(L_MPMENU_288); // "Pause"
}

char *menutextMatchTime(s32 arg0)
{
#if PAL
	formatTime(g_StringPointer, lvGetStageTime60() * 60 / 50, TIMEPRECISION_SECONDS);
#else
	formatTime(g_StringPointer, lvGetStageTime60(), TIMEPRECISION_SECONDS);
#endif

	return g_StringPointer;
}

struct menuitem g_MpEndGameMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_SELECTABLE_CENTRE | MENUITEMFLAG_LESSHEIGHT,
		L_MPMENU_291, // "Are you sure?"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_SEPARATOR,
		0,
		0,
		0x00000082,
		0,
		NULL,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG | MENUITEMFLAG_SELECTABLE_CENTRE,
		L_MPMENU_292, // "Cancel"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CENTRE,
		L_MPMENU_293, // "End Game"
		0,
		menuhandlerMpEndGame,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpEndGameMenuDialog = {
	MENUDIALOGTYPE_DANGER,
	L_MPMENU_290, // "End Game"
	g_MpEndGameMenuItems,
	NULL,
	0,
	NULL,
};

#ifndef PLATFORM_N64
char *netLobbyMenuTextPlayers(struct menuitem *item);
MenuItemHandlerResult netLobbyMenuHandlerPlayers(s32 operation, struct menuitem *item, union handlerdata *data);
#endif

struct menuitem g_MpPauseControlMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_SELECTABLE_CENTRE,
		(uintptr_t) &mpMenuTextChallengeName,
		0,
		menuhandler00178018,
	},
#if VERSION != VERSION_JPN_FINAL
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_SELECTABLE_CENTRE,
		(uintptr_t) &mpMenuTextScenarioName,
		0,
		NULL,
	},
#endif
	{
		MENUITEMTYPE_LABEL,
		0,
#if VERSION == VERSION_JPN_FINAL
		MENUITEMFLAG_LESSLEFTPADDING,
#else
		MENUITEMFLAG_SMALLFONT,
#endif
		L_MPWEAPONS_162, // "Time Limit:"
		(uintptr_t) &mpMenuTextInGameLimit,
		menuhandlerMpInGameLimitLabel,
	},
	{
		MENUITEMTYPE_LABEL,
		1,
#if VERSION == VERSION_JPN_FINAL
		MENUITEMFLAG_LESSLEFTPADDING,
#else
		MENUITEMFLAG_SMALLFONT,
#endif
		L_MPWEAPONS_163, // "Score Limit:"
		(uintptr_t) &mpMenuTextInGameLimit,
		menuhandlerMpInGameLimitLabel,
	},
	{
		MENUITEMTYPE_LABEL,
		2,
#if VERSION == VERSION_JPN_FINAL
		MENUITEMFLAG_LESSLEFTPADDING,
#else
		MENUITEMFLAG_SMALLFONT,
#endif
		L_MPWEAPONS_164, // "Team Score Limit:"
		(uintptr_t) &mpMenuTextInGameLimit,
		menuhandlerMpInGameLimitLabel,
	},
	{
		MENUITEMTYPE_SEPARATOR,
		0,
		0,
		0x00000082,
		0,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
#if VERSION == VERSION_JPN_FINAL
		MENUITEMFLAG_LESSLEFTPADDING,
#else
		0,
#endif
		L_MPMENU_286, // "Game Time:"
		(uintptr_t)&menutextMatchTime,
		NULL,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		1,
		MENUITEMFLAG_SELECTABLE_CENTRE,
		(uintptr_t)&menutextPauseOrUnpause,
		0,
		menuhandlerMpPause,
	},
#ifndef PLATFORM_N64
	{
		// netplay: who is in, their pings, and the chat without a keyboard
		// (netlobbymenu.c); hidden offline
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CENTRE,
		(uintptr_t)&netLobbyMenuTextPlayers,
		0,
		netLobbyMenuHandlerPlayers,
	},
#endif
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG | MENUITEMFLAG_SELECTABLE_CENTRE,
		L_MPMENU_287, // "End Game"
		0,
		(void *)&g_MpEndGameMenuDialog,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpPauseControlMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
#if VERSION >= VERSION_JPN_FINAL
	(uintptr_t)&mpMenuTextScenarioName,
#else
	L_MPMENU_285, // "Control"
#endif
	g_MpPauseControlMenuItems,
	NULL,
	0,
	NULL,
};

#if VERSION >= VERSION_JPN_FINAL
char *mpMenuTextWeaponDescription(struct menuitem *item)
{
	struct weapon *weapondef = weaponFindById(g_Menus[g_MpPlayerNum].training.weaponnum);

	if (weapondef != NULL) {
		if (weaponHost(g_Menus[g_MpPlayerNum].training.weaponnum) == WEAPON_EYESPY) {
			if (g_Vars.currentplayer->eyespy != NULL) {
				if (g_Vars.currentplayer->eyespy->mode == EYESPYMODE_DRUGSPY) {
					return langGet(L_GUN_237);
				}

				if (g_Vars.currentplayer->eyespy->mode == EYESPYMODE_BOMBSPY) {
					return langGet(L_GUN_236);
				}
			}
		}

		if (weaponHost(g_Menus[g_MpPlayerNum].training.weaponnum) == WEAPON_NECKLACE && g_Vars.stagenum == STAGE_ATTACKSHIP) {
			if (lvGetDifficulty() >= DIFF_PA) {
				u8 username[] = {
					'C' + 9 * 1,
					'D' + 9 * 2,
					'V' + 9 * 3,
					'7' + 9 * 4,
					'8' + 9 * 5,
					'0' + 9 * 6,
					'3' + 9 * 7,
					'2' + 9 * 8,
					'2' + 9 * 9,
					'\0' + 9 * 10,
				};

				u8 password[] = {
					'I' + 4 * 1,
					'8' + 4 * 2,
					'M' + 4 * 3,
					'O' + 4 * 4,
					'Z' + 4 * 5,
					'Y' + 4 * 6,
					'M' + 4 * 7,
					'8' + 4 * 8,
					'N' + 4 * 9,
					'D' + 4 * 10,
					'I' + 4 * 11,
					'8' + 4 * 12,
					'5' + 4 * 13,
					'\0' + 4 * 14,
				};

				s32 i;

				for (i = 0; i < ARRAYCOUNT(username); i++) {
					username[i] -= i * 9 + 9;
				}

				for (i = 0; i < ARRAYCOUNT(password); i++) {
					password[i] -= i * 4 + 4;
				}

				sprintf(g_StringPointer, langGet(L_GUN_239), username, password);

				return g_StringPointer;
			}
		}

		return langGet(weapondef->description);
	}

	return langGet(L_OPTIONS_003); // ""
}
#else
char *mpMenuTextWeaponDescription(struct menuitem *item)
{
	struct weapon *weapon = weaponFindById(g_Menus[g_MpPlayerNum].mppause.weaponnum);

	if (weapon) {
		return langGet(weapon->description);
	}

	return "\n";
}
#endif

char *mpMenuTitleStatsFor(struct menudialogdef *dialogdef)
{
	struct mpchrconfig *mpchr = MPCHR(g_MpSelectedPlayersForStats[g_MpPlayerNum]);

	// "Stats for %s"
	sprintf(g_StringPointer, langGet(L_MPMENU_280), mpchr->name);
	return g_StringPointer;
}

MenuItemHandlerResult func0f178440(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation);

	return 0;
}

char *mpMenuTextWeaponOfChoiceName(struct menuitem *item)
{
	return mpPlayerGetWeaponOfChoiceName(g_Menus[g_MpPlayerNum].playernum, 0);
}

char *mpMenuTextAward1(struct menuitem *item)
{
	return g_Vars.players[g_Menus[g_MpPlayerNum].playernum]->award1;
}

char *mpMenuTextAward2(struct menuitem *item)
{
	return g_Vars.players[g_Menus[g_MpPlayerNum].playernum]->award2;
}

struct menuitem g_Mp2PMissionInventoryMenuItems[] = {
	{
		MENUITEMTYPE_LIST,
		0,
		0,
		0x00000078,
		0x00000042,
		menuhandlerInventoryList,
	},
	{
		MENUITEMTYPE_MARQUEE,
		0,
		MENUITEMFLAG_SMALLFONT | MENUITEMFLAG_MARQUEE_FADEBOTHSIDES,
		(uintptr_t)&mpMenuTextWeaponDescription,
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpPauseInventoryMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_284, // "Inventory"
	g_Mp2PMissionInventoryMenuItems,
	NULL,
	0,
	&g_MpPauseControlMenuDialog,
};

struct menudialogdef g_2PMissionInventoryHMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_284, // "Inventory"
	g_Mp2PMissionInventoryMenuItems,
	NULL,
	0,
	&g_2PMissionOptionsHMenuDialog,
};

struct menudialogdef g_2PMissionInventoryVMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_284, // "Inventory"
	g_Mp2PMissionInventoryMenuItems,
	NULL,
	0,
	&g_2PMissionOptionsVMenuDialog,
};

struct menuitem g_MpInGamePlayerStatsMenuItems[] = {
	{
		MENUITEMTYPE_PLAYERSTATS,
		0,
		0,
		0,
		0,
		mpStatsForPlayerDropdownHandler,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpPausePlayerStatsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)&mpMenuTitleStatsFor,
	g_MpInGamePlayerStatsMenuItems,
	NULL,
	JPNFLAG_1000,
	&g_MpPauseInventoryMenuDialog,
};

struct menudialogdef g_MpEndscreenPlayerStatsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)&mpMenuTitleStatsFor,
	g_MpInGamePlayerStatsMenuItems,
	NULL,
	JPNFLAG_1000,
	NULL,
};

/**
 * Hidden per-player stats (plus the match-global Game Time leading the
 * panel): the graded stats the standard stats panel does not
 * show. Every row is a plain label item (name from param2, value right-aligned
 * from param3), so the menu lays out, colours and scrolls the panel like any
 * other one - no custom display-list code. The player is the one the standard
 * panel selects; this panel's dropdown writes the same value, so both stay in
 * step.
 */
// The rows in the order the panel shows them (2026-12-19, the owner's list):
// the match's length first, then the score rows, then the shooting rows,
// then the streaks and damage, and the time rows last. The row's param is
// its place here: the value formatter's cases, both row tables (the end
// screen's and the lobby's Previous Stats) and the snapshot's saved rows
// all speak these numbers.
static const char *const s_ExtStatNames[] = {
	// Match-global, not per-player: the same value whichever chr the
	// dropdown selects, formatted exactly like the pause menu's
	// "Game Time:" row (menutextMatchTime) - minutes and seconds, with
	// hours appearing past the hour. It leads the panel so the match
	// length is visible without scrolling.
	"Game Time\n",
	"Kill score\n",
	// Team modes only (mpstats.c): a free-for-all's row reads 0 rather than
	// being hidden, the panel has no per-mode rows.
	"Assists\n",
	"K/D Ratio\n",
	"Accuracy\n",
	"Shots fired\n",
	"Total hits\n",
	"Headshots\n",
	"Back shots\n",
	"Multi-kills\n",
	"Best multi-kill\n",
	"Longest spree\n",
	// The plain-number time rows carry their unit in the name: the value font's
	// lowercase s is a Handel Gothic glyph that reads as a chunky capital
	// S after the digits, so the plain-number values stay clean and the
	// (s) sits in the label like the panel's other parentheses (2026-11-28).
	"Fastest 2 kills (s)\n",
	"Damage dealt\n",
	"Damage taken\n",
	"Longest life (s)\n",
	"Objective time (s)\n",
	"Cloak time (s)\n",
	"Distance\n",
};

// The character to show: whatever the stats dropdown selects, or -1 when the
// selection names nobody in the match. Simulant slots are now returned as
// what they are: they have no playerstats of their own, and used to be
// answered with the first live player instead - which made every sim row in
// this panel repeat the host's accuracy, damage and distance, on both
// machines (reported online, 2026-11-28).
static s32 mpExtendedStatsChr(void)
{
	s32 chrslot = g_MpSelectedPlayersForStats[g_MpPlayerNum];

	if (chrslot >= 0 && chrslot < MAX_MPCHRS && mpIsChrSlotOn(chrslot)) {
		return chrslot;
	}

	return -1;
}

// Whether the shown chr has a player behind it, and so a stats record. A
// simulant's slot has only the replicated kill table, which is enough for a
// K/D but for nothing else.
static bool mpExtendedStatsHasPlayer(s32 chrslot)
{
	return chrslot >= 0 && chrslot < MAX_PLAYERS && g_Vars.players[chrslot] != NULL;
}

char *mpMenuTextExtendedStatName(struct menuitem *item)
{
	if (item->param >= 0 && item->param < (s32) ARRAYCOUNT(s_ExtStatNames)) {
		return (char *) s_ExtStatNames[item->param];
	}

	return "";
}

// The kills the K/D ratio counts: enemy kills only. A teammate killed is not
// a kill - the same reading the kill score gives it (mpstats.c's
// mpstatsGetPlayerKillScore takes one away, challenge grading never sees it)
// and the one the owner asked for when a friendly-fire kill was showing on
// the ratio. The raw killcount still feeds the spree and streak rows, which
// are about the player's hands, not the room's politics.
static s32 mpExtendedStatsKillsForKd(s32 chrslot)
{
	s32 kills = 0;
	s32 i;

	for (i = 0; i < MAX_MPCHRS; i++) {
		if (i == chrslot || !mpIsChrSlotOn(i)) {
			continue;
		}

		if ((g_MpSetup.options & MPOPTION_TEAMSENABLED)
				&& MPCHR(i)->team == MPCHR(chrslot)->team) {
			continue;
		}

		kills += MPCHR(chrslot)->killcounts[i];
	}

	return kills;
}

// One row's value for one chr slot, formatted exactly as the panel shows it
// (trailing newline included). The panel answers it for the selected slot;
// mpStatsSnapshotCapture() answers it for every slot at the match's end, so
// the saved rows and the live ones cannot drift apart.
static void mpExtendedStatValueText(s32 chrslot, s32 param, char *text, s32 size)
{
	s32 chrnum = chrslot >= 0 ? mpGetChrIndexBySlotNum(chrslot) : -1;
	s32 prevplayernum = g_Vars.currentplayernum;
	struct playerstats *stats;
	s32 deaths = 0;
	s32 hits = 0;
	s32 shots;
	s32 i;

	// Game Time is the match's own length, not a per-player stat: it is
	// answered before the selection checks below so it shows for a
	// simulant and for a selection naming nobody alike, and it reuses
	// the pause menu's formatter so the two "Game Time" readings cannot
	// drift apart (PAL scaling included). The stage timer stops when
	// mpEndMatch pauses the match as game over, so what is read here on
	// the end screen is the final length, frozen.
	if (param == 0) {
		snprintf(text, size, "%s\n", menutextMatchTime(0));
		return;
	}

	if (chrslot < 0) {
		text[0] = 0;
		return;
	}

	// every chr's kills on this one, its own included (the stock panel lists
	// that diagonal separately as suicides)
	for (i = 0; i < MAX_MPCHRS; i++) {
		if (mpIsChrSlotOn(i)) {
			deaths += MPCHR(i)->killcounts[chrslot];
		}
	}

	// A simulant is in the replicated kill table and nowhere else: the host
	// does not count a sim's shots, hits or distance either (they are not
	// players), so its own K/D is the most that can be honestly shown and
	// every playerstats-backed row is a dash - the alternative was wearing
	// the host's numbers.
	if (!mpExtendedStatsHasPlayer(chrslot)) {
		if (param == 1) {
			// the replicated kill table is all a sim has, and it is all
			// this row needs
			snprintf(text, size, "%d\n", mpstatsGetPlayerKillScore(chrnum));
		} else if (param == 3) {
			s32 kills = mpExtendedStatsKillsForKd(chrslot);

			snprintf(text, size, "%.2f\n", deaths > 0
					? (f32) kills / deaths : (f32) kills);
		} else {
			snprintf(text, size, "-\n");
		}

		return;
	}

	// every read below goes through the current player, including the shot
	// region counts, so the switch stays on the selected chr until the end
	setCurrentPlayerNum(chrslot);
	stats = g_Vars.currentplayerstats;

	hits = mpstatsGetPlayerHitCount();
	shots = mpstatsGetPlayerShotCountByRegion(SHOTREGION_TOTAL);

	// (case 0, Game Time, is answered above the selection checks; the row's
	// param is its place in s_ExtStatNames, the panel's display order)
	switch (param) {
	case 1:
		snprintf(text, size, "%d\n", mpstatsGetPlayerKillScore(chrnum));
		break;
	case 2: // team modes only (mpstats.c): a free-for-all's row reads 0
		snprintf(text, size, "%d\n", stats->assists);
		break;
	case 3: // enemy kills only: a teammate killed is not a kill here
		{
			s32 kills = mpExtendedStatsKillsForKd(chrslot);

			snprintf(text, size, "%.2f\n", deaths > 0
					? (f32) kills / deaths : (f32) kills);
		}
		break;
	case 4: // accuracy of this match, not the saved cross-game average
		snprintf(text, size, "%d%%\n", shots > 0 ? hits * 100 / shots : 0);
		break;
	case 5:
		snprintf(text, size, "%d\n", shots);
		break;
	case 6:
		snprintf(text, size, "%d\n", hits);
		break;
	case 7:
		snprintf(text, size, "%d\n", mpstatsGetPlayerShotCountByRegion(SHOTREGION_HEAD));
		break;
	case 8:
		snprintf(text, size, "%d\n", stats->backshotcount);
		break;
	case 9: // kills that extended a streak, over the whole match
		snprintf(text, size, "%d\n", stats->multikillcount);
		break;
	case 10: // the largest single streak, which cannot pass 4. Under 2 it is
		// not a multi-kill at all - every lone kill records a best of 1, so
		// a "best" of 1 gets a dash. The raw field keeps its 1s: challenge
		// grading and the awards' tie logic read it, and this row is only
		// ever allowed to change what's shown.
		if (stats->maxsimulkills < 2) {
			snprintf(text, size, "-\n");
		} else {
			snprintf(text, size, "%d\n", stats->maxsimulkills);
		}
		break;
	case 11: // most kills in one life, from spawn to respawn
		snprintf(text, size, "%d\n", stats->maxkills);
		break;
	case 12: // stays at its initial S32_MAX until two kills come in a row
		if (stats->fastest2kills >= S32_MAX) {
			snprintf(text, size, "-\n");
		} else {
			snprintf(text, size, "%d\n", stats->fastest2kills / 60);
		}
		break;
	// The damage counters accumulate the engine's applied damage after its
	// conversion to bar fractions (chrDamage's `* 0.125f`), so what they
	// hold as 1.0 is one player's whole life - a strange scale for a row
	// called damage, and a truncated 0 until a whole bar is gone. Show
	// weapon-damage units instead: the engine's own scale, eight to a full
	// bar, the number a weapon's damage value already carries. One decimal,
	// so a gun whose hit is 2.5 stays a 2.5. (2026-11-29, from a report
	// that the rows read like whole lives - they were.)
	case 13:
		snprintf(text, size, "%.1f\n", stats->damtransmitted * 8.0f);
		break;
	case 14:
		snprintf(text, size, "%.1f\n", stats->damreceived * 8.0f);
		break;
	case 15: // the unit is in the row's name - see s_ExtStatNames
		snprintf(text, size, "%d\n", stats->longestlife / 60);
		break;
	case 16: // the unit is in the row's name - see s_ExtStatNames
		snprintf(text, size, "%d\n", stats->tokenheldtime / 240);
		break;
	case 17:
		snprintf(text, size, "%d\n", stats->cloaktime / 60);
		break;
	case 18:
		snprintf(text, size, "%d\n", (s32) (stats->distance / 10000.0f));
		break;
	default:
		text[0] = 0;
		break;
	}

	setCurrentPlayerNum(prevplayernum);
}

char *mpMenuTextExtendedStatValue(struct menuitem *item)
{
	static char text[24];

	mpExtendedStatValueText(mpExtendedStatsChr(), item->param, text, sizeof(text));

	return text;
}

/**
 * The last match's stats, saved as the panel's own rendered rows at
 * mpEndMatch() on every machine (the extended panel's rows and nothing
 * else: the stock panel renders from live state). The lobby's Previous
 * Stats page reads these (netlobbymenu.c), so the page outlives the match
 * and the players in it: a seat emptied by a leaver keeps its name and
 * numbers here, which the live panel cannot - the seat is "(open)" by then.
 * Saved strings, not fields: the rows and the live panel share one formatter
 * (mpExtendedStatValueText), so what was shown at the end is what is read.
 */
#define MPSTATS_SNAPSHOT_ROWS 19 // param 0 (Game Time) .. 18 (Assists)

struct mpstatsSnapshotSlot {
	char name[20]; // MPCHR's name cap (types.h's mpchrconfig)
	char rows[MPSTATS_SNAPSHOT_ROWS][24];
};

static struct {
	bool valid;
	s32 nslots;
	struct mpstatsSnapshotSlot slot[MAX_MPCHRS];
} s_MpStatsSnapshot;

// Called from mpEndMatch() once the awards are final: the match's state is
// still whole here, on every machine (a client's is the host's by then,
// netClientApplyMatchEnd having run above the call)
void mpStatsSnapshotCapture(void)
{
	s32 i;
	s32 row;
	s32 n = 0;

	for (i = 0; i < MAX_MPCHRS && n < MAX_MPCHRS; i++) {
		if (!mpIsChrSlotOn(i)) {
			continue;
		}

		snprintf(s_MpStatsSnapshot.slot[n].name,
				sizeof(s_MpStatsSnapshot.slot[n].name), "%s", MPCHR(i)->name);

		for (row = 0; row < MPSTATS_SNAPSHOT_ROWS; row++) {
			mpExtendedStatValueText(i, row, s_MpStatsSnapshot.slot[n].rows[row],
					sizeof(s_MpStatsSnapshot.slot[n].rows[row]));
		}

		n++;
	}

	s_MpStatsSnapshot.valid = n > 0;
	s_MpStatsSnapshot.nslots = n;
}

bool mpStatsSnapshotValid(void)
{
	return s_MpStatsSnapshot.valid;
}

s32 mpStatsSnapshotSlots(void)
{
	return s_MpStatsSnapshot.nslots;
}

const char *mpStatsSnapshotSlotName(s32 slot)
{
	if (slot < 0 || slot >= s_MpStatsSnapshot.nslots) {
		return "";
	}

	return s_MpStatsSnapshot.slot[slot].name;
}

const char *mpStatsSnapshotRowName(s32 row)
{
	if (row < 0 || row >= MPSTATS_SNAPSHOT_ROWS) {
		return "";
	}

	return s_ExtStatNames[row];
}

const char *mpStatsSnapshotRowValue(s32 slot, s32 row)
{
	static char text[24];

	if (slot < 0 || slot >= s_MpStatsSnapshot.nslots || row < 0 || row >= MPSTATS_SNAPSHOT_ROWS) {
		text[0] = 0;
		return text;
	}

	snprintf(text, sizeof(text), "%s", s_MpStatsSnapshot.slot[slot].rows[row]);

	return text;
}

#define EXTSTAT_ROW(n) { \
	MENUITEMTYPE_LABEL, \
	(n), \
	MENUITEMFLAG_SMALLFONT, \
	(uintptr_t) &mpMenuTextExtendedStatName, \
	(uintptr_t) &mpMenuTextExtendedStatValue, \
	NULL, \
}

struct menuitem g_MpExtendedStatsMenuItems[] = {
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_DROPDOWN_BELOW,
		(uintptr_t) "Player\n",
		0,
		mpStatsForPlayerDropdownHandler,
	},
	EXTSTAT_ROW(0),
	EXTSTAT_ROW(1),
	EXTSTAT_ROW(2),
	EXTSTAT_ROW(3),
	EXTSTAT_ROW(4),
	EXTSTAT_ROW(5),
	EXTSTAT_ROW(6),
	EXTSTAT_ROW(7),
	// one long scrollable column, as asked for on 2026-11-28 - the split
	// used to be a MENUITEMFLAG_NEWCOLUMN here (two columns of seven, for
	// the end screen's height). The dialog is a plain MENUDIALOGTYPE_DEFAULT
	// with no scroll-disable flag, so the same engine that scrolls the
	// 24-row ranking panel scrolls these nineteen rows.
	EXTSTAT_ROW(8),
	EXTSTAT_ROW(9),
	EXTSTAT_ROW(10),
	EXTSTAT_ROW(11),
	EXTSTAT_ROW(12),
	EXTSTAT_ROW(13),
	EXTSTAT_ROW(14),
	EXTSTAT_ROW(15),
	EXTSTAT_ROW(16),
	EXTSTAT_ROW(17),
	EXTSTAT_ROW(18),
	{ MENUITEMTYPE_END },
};

static char *mpMenuTitleExtendedStats(struct menudialogdef *dialogdef)
{
	s32 playernum = g_MpSelectedPlayersForStats[g_MpPlayerNum];
	struct mpchrconfig *mpchr;

	if (playernum < 0 || playernum >= MAX_PLAYERS || !mpIsChrSlotOn(playernum)) {
		return "Stats";
	}

	mpchr = MPCHR(playernum);
	sprintf(g_StringPointer, langGet(L_MPMENU_280), mpchr->name);
	return g_StringPointer;
}

struct menudialogdef g_MpEndscreenExtendedStatsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)&mpMenuTitleExtendedStats,
	g_MpExtendedStatsMenuItems,
	NULL,
	JPNFLAG_1000,
	&g_MpEndscreenPlayerStatsMenuDialog,
};

struct menuitem g_MpPlayerRankingMenuItems[] = {
	{
		MENUITEMTYPE_RANKING,
		0,
		0,
		0,
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpPausePlayerRankingMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_276, // "Player Ranking"
	g_MpPlayerRankingMenuItems,
	NULL,
	JPNFLAG_1000,
	&g_MpPausePlayerStatsMenuDialog,
};

struct menudialogdef g_MpEndscreenPlayerRankingMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_276, // "Player Ranking"
	g_MpPlayerRankingMenuItems,
	NULL,
	JPNFLAG_1000,
	&g_MpEndscreenExtendedStatsMenuDialog,
};

struct menuitem g_MpTeamRankingsMenuItems[] = {
	{
		MENUITEMTYPE_RANKING,
		0,
		0,
		0x00000001,
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpPauseTeamRankingsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_279, // "Team Ranking"
	g_MpTeamRankingsMenuItems,
	NULL,
	JPNFLAG_1000,
	&g_MpPausePlayerRankingMenuDialog,
};

struct menudialogdef g_MpEndscreenTeamRankingMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_279, // "Team Ranking"
	g_MpTeamRankingsMenuItems,
	NULL,
	JPNFLAG_1000,
	&g_MpEndscreenPlayerRankingMenuDialog,
};

char *mpMenuTextPlacementWithSuffix(struct menuitem *item)
{
	u16 suffixes[] = {
		L_MPMENU_264, // "1st"
		L_MPMENU_265, // "2nd"
		L_MPMENU_266, // "3rd"
		L_MPMENU_267, // "4th"
		L_MPMENU_268, // "5th"
		L_MPMENU_269, // "6th"
		L_MPMENU_270, // "7th"
		L_MPMENU_271, // "8th"
		L_MPMENU_272, // "9th"
		L_MPMENU_273, // "10th"
		L_MPMENU_274, // "11th"
		L_MPMENU_275, // "12th"
	};

	s32 placement = g_PlayerConfigsArray[g_MpPlayerNum].base.placement;
	s32 n;
	const char *suffix;

	if (placement < 0) {
		placement = 0;
	}

	if (placement < (s32)ARRAYCOUNT(suffixes)) {
		return langGet(suffixes[placement]);
	}

	// The ROM only has ordinal strings up to "12th", which was enough for the
	// original 4 players + 8 simulants. A raised MAX_BOTS can place lower than
	// that, so build the ordinal at runtime instead of reading off the end of
	// the table.
	n = placement + 1;
	suffix = "th";

	if (n % 100 < 11 || n % 100 > 13) {
		switch (n % 10) {
		case 1: suffix = "st"; break;
		case 2: suffix = "nd"; break;
		case 3: suffix = "rd"; break;
		}
	}

	// Trailing newline required by textMeasure(); see mpMenuTextSimulantSlotLabel.
	sprintf(g_StringPointer, "%d%s\n", n, suffix);

	return g_StringPointer;
}

MenuItemHandlerResult mpPlacementMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_GETCOLOUR) {
		if (g_PlayerConfigsArray[g_MpPlayerNum].base.placement == 0) { // winner
			data->label.colour2 = colourBlend(data->label.colour2, 0xffff00ff, menuGetSinOscFrac(40) * 255);
		}
	}

	return 0;
}

MenuItemHandlerResult mpAwardsMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_RENDER) {
		Gfx *gdl = data->type19.gdl;
		struct menuitemrenderdata *renderdata = data->type19.renderdata2;
		bool configured = false;
		s32 x = renderdata->x + renderdata->width - 15;
		s32 i;
		u32 colour;

		for (i = 0; i < 4; i++) { // the four medal bits, not players
			if (g_PlayerConfigsArray[g_MpPlayerNum].medals & (1 << i)) {
				switch (i) {
				case 0: colour = 0xff7f7fff; break; // killmaster - red
				case 1: colour = 0xbfbf00ff; break; // headshot - yellow
				case 2: colour = 0x00ff00ff; break; // accuracy - green
				case 3: colour = 0x00bfbfff; break; // survivor - blue
				}

				if (!configured) {
					gDPPipeSync(gdl++);
					gDPSetTexturePersp(gdl++, G_TP_NONE);
					gDPSetAlphaCompare(gdl++, G_AC_NONE);
					gDPSetTextureLOD(gdl++, G_TL_TILE);
					gDPSetTextureConvert(gdl++, G_TC_FILT);
					gDPSetTextureFilter(gdl++, G_TF_POINT);

					texSelect(&gdl, &g_TexGeneralConfigs[35], 2, 0, 2, 1, NULL);

					gDPSetCycleType(gdl++, G_CYC_1CYCLE);
					gDPSetCombineMode(gdl++, G_CC_DECALRGBA, G_CC_DECALRGBA);
					gDPSetTextureFilter(gdl++, G_TF_POINT);

					gDPSetCombineLERP(gdl++,
							TEXEL0, 0, ENVIRONMENT, 0,
							TEXEL0, 0, ENVIRONMENT, 0,
							TEXEL0, 0, ENVIRONMENT, 0,
							TEXEL0, 0, ENVIRONMENT, 0);

					configured = true;
				}

				gDPSetEnvColorViaWord(gdl++, colour);

#if VERSION == VERSION_JPN_FINAL
				gSPTextureRectangle(gdl++,
						(x << 2) * g_ScaleX,
						(renderdata->y - 6) << 2,
						((x + 11) << 2) * g_ScaleX,
						(renderdata->y + 5) << 2,
						G_TX_RENDERTILE, 0x0010, 0x0150, 1024 / g_ScaleX, -1024);
#else
				gSPTextureRectangle(gdl++,
						(x << 2) * g_ScaleX,
						(renderdata->y - 2) << 2,
						((x + 11) << 2) * g_ScaleX,
						(renderdata->y + 9) << 2,
						G_TX_RENDERTILE, 0x0010, 0x0150, 1024 / g_ScaleX, -1024);
#endif

				x -= 14;
			}
		}

		return (uintptr_t) gdl;
	}

	return 0;
}

MenuItemHandlerResult mpPlayerTitleMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_GETCOLOUR) {
		if (g_PlayerConfigsArray[g_MpPlayerNum].title != g_PlayerConfigsArray[g_MpPlayerNum].newtitle) {
			data->label.colour2 = colourBlend(data->label.colour2, 0xffff00ff, menuGetSinOscFrac(40) * 255);
		}
	}

	return 0;
}

char *mpMenuTextPlayerTitle(s32 arg0)
{
	return langGet(L_MISC_185 + g_PlayerConfigsArray[g_MpPlayerNum].title);
}

#if VERSION >= VERSION_NTSC_1_0
MenuItemHandlerResult mpConfirmPlayerNameHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	char *name = data->keyboard.string;
	s32 i;

	switch (operation) {
	case MENUOP_GETTEXT:
		i = 0;

		while (g_PlayerConfigsArray[g_MpPlayerNum].base.name[i] != '\n'
				&& g_PlayerConfigsArray[g_MpPlayerNum].base.name[i] != '\0'
				&& i <= 10) {
			name[i] = g_PlayerConfigsArray[g_MpPlayerNum].base.name[i];
			i++;
		}

		while (i <= 10) {
			name[i] = '\0';
			i++;
		}
		break;
	case MENUOP_SETTEXT:
		i = 0;

		while (i <= 10 && name[i] != '\0') {
			g_PlayerConfigsArray[g_MpPlayerNum].base.name[i] = name[i];
			i++;
		}

		g_PlayerConfigsArray[g_MpPlayerNum].base.name[i] = '\n';
		i++;

		while (i <= 10) {
			g_PlayerConfigsArray[g_MpPlayerNum].base.name[i] = '\0';
			i++;
		}
		break;
	case MENUOP_SET:
		filemgrPushSelectLocationDialog(6, FILETYPE_MPPLAYER);
		break;
	}

	return 0;
}
#endif

void mpPushPauseDialog(void)
{
	u32 prevplayernum = g_MpPlayerNum;

#if VERSION >= VERSION_NTSC_1_0
	if (g_MpSetup.paused != MPPAUSEMODE_GAMEOVER && g_MainIsEndscreen == 0)
#endif
	{
		g_MpPlayerNum = g_Vars.currentplayerstats->mpindex;

		if (g_Menus[g_MpPlayerNum].openinhibit == 0) {
			g_Menus[g_MpPlayerNum].playernum = g_Vars.currentplayernum;

			if (g_Vars.normmplayerisrunning) {
				if (g_MpSetup.options & MPOPTION_TEAMSENABLED) {
					menuPushRootDialog(&g_MpPauseTeamRankingsMenuDialog, MENUROOT_MPPAUSE);
				} else {
					menuPushRootDialog(&g_MpPausePlayerRankingMenuDialog, MENUROOT_MPPAUSE);
				}
			} else {
				if (optionsGetScreenSplit() == SCREENSPLIT_VERTICAL) {
					menuPushRootDialog(&g_2PMissionPauseVMenuDialog, MENUROOT_MPPAUSE);
				} else {
					menuPushRootDialog(&g_2PMissionPauseHMenuDialog, MENUROOT_MPPAUSE);
				}
			}
		}

		g_MpPlayerNum = prevplayernum;
	}
}

void mpPushEndscreenDialog(u32 arg0, u32 playernum)
{
	u32 prevplayernum = g_MpPlayerNum;
	g_MpPlayerNum = playernum;

	g_Menus[g_MpPlayerNum].playernum = arg0;

	if (g_MpSetup.options & MPOPTION_TEAMSENABLED) {
		if (g_BossFile.locktype == MPLOCKTYPE_CHALLENGE) {
			// the same verdict the dialog is chosen by, which the result line
			// words itself with
			if (g_CheatsActiveBank0 || g_CheatsActiveBank1) {
				g_ChallengeEndscreenAward = CHALEND_VOID;
				menuPushRootDialog(&g_MpEndscreenChallengeCheatedMenuDialog, MENUROOT_MPENDSCREEN);
			} else if (challengeIsChallengeComplete()) {
				g_ChallengeEndscreenAward = CHALEND_AWARDED;
				menuPushRootDialog(&g_MpEndscreenChallengeCompletedMenuDialog, MENUROOT_MPENDSCREEN);
			} else {
				g_ChallengeEndscreenAward = CHALEND_UNFINISHED;
				menuPushRootDialog(&g_MpEndscreenChallengeFailedMenuDialog, MENUROOT_MPENDSCREEN);
			}
#ifndef PLATFORM_N64
			// a gate can read this award rather than infer it from the dialog
			sysLogPrintf(LOG_NOTE, "mp: challenge end screen (%s): award %s, medal %d",
					g_ChallengeMode ? "plus" : "stock",
					g_ChallengeEndscreenAward == CHALEND_AWARDED ? "awarded" :
					g_ChallengeEndscreenAward == CHALEND_VOID ? "void" : "unfinished",
					g_ChallengeMedalLevel);
#endif
		} else {
			menuPushRootDialog(&g_MpEndscreenTeamGameOverMenuDialog, MENUROOT_MPENDSCREEN);
		}
	} else {
		menuPushRootDialog(&g_MpEndscreenIndGameOverMenuDialog, MENUROOT_MPENDSCREEN);
	}

#if VERSION >= VERSION_NTSC_1_0
#if VERSION >= VERSION_JPN_FINAL
	if (IS8MB())
#endif
	{
		if ((g_PlayerConfigsArray[g_MpPlayerNum].options & OPTION_ASKEDSAVEPLAYER) == 0
				&& g_PlayerConfigsArray[g_MpPlayerNum].fileguid.fileid == 0
				&& g_PlayerConfigsArray[g_MpPlayerNum].fileguid.deviceserial == 0
#ifndef PLATFORM_N64
				&& g_NetMode == NETMODE_NONE // netplay: no profile prompt after a net match (spec-stage trap 13)
				// GoldenEye's matches keep no player profiles (F3 20261011-053806)
				&& !g_GexPlusMode
#endif
				) {
			g_PlayerConfigsArray[g_MpPlayerNum].options |= OPTION_ASKEDSAVEPLAYER;
			menuPushDialog(&g_MpEndscreenSavePlayerMenuDialog);
		}
	}
#endif

	g_MpPlayerNum = prevplayernum;
}

struct menuitem g_MpGameOverMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_LABEL_CUSTOMCOLOUR,
		(uintptr_t)&mpGetCurrentPlayerName,
		(uintptr_t)&mpMenuTextPlacementWithSuffix,
		mpPlacementMenuHandler,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
#if VERSION >= VERSION_JPN_FINAL
		MENUITEMFLAG_SELECTABLE_CENTRE | MENUITEMFLAG_LABEL_CUSTOMCOLOUR,
		(uintptr_t)&mpMenuTextPlayerTitle,
		0,
#else
		MENUITEMFLAG_LABEL_CUSTOMCOLOUR,
		L_MPMENU_261, // "Title:"
		(uintptr_t)&mpMenuTextPlayerTitle,
#endif
		mpPlayerTitleMenuHandler,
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
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_SMALLFONT,
		L_MPMENU_262, // "Weapon of Choice:"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_SELECTABLE_CENTRE | MENUITEMFLAG_LABEL_ALTCOLOUR,
		(uintptr_t)&mpMenuTextWeaponOfChoiceName,
		0,
		NULL,
	},
#if VERSION >= VERSION_JPN_FINAL
	{
		MENUITEMTYPE_MODEL,
		0,
		MENUITEMFLAG_00000002,
		0x00000001,
		0x00000003,
		NULL,
	},
#endif
	{
		MENUITEMTYPE_SEPARATOR,
		0,
		0,
		0,
		0,
		NULL,
	},
#if VERSION >= VERSION_JPN_FINAL
	{
		MENUITEMTYPE_MODEL,
		0,
		MENUITEMFLAG_00000002 | MENUITEMFLAG_LIST_CUSTOMRENDER,
		0x00000001,
		0x00000002,
		mpAwardsMenuHandler,
	},
#else
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_SMALLFONT | MENUITEMFLAG_LIST_CUSTOMRENDER,
		L_MPMENU_263, // "Awards:"
		0,
		mpAwardsMenuHandler,
	},
#endif
	{
		MENUITEMTYPE_LABEL,
		0,
#if VERSION >= VERSION_JPN_FINAL
		MENUITEMFLAG_LABEL_ALTCOLOUR,
#else
		MENUITEMFLAG_SELECTABLE_CENTRE | MENUITEMFLAG_LABEL_ALTCOLOUR,
#endif
		(uintptr_t)&mpMenuTextAward1,
		0,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
#if VERSION >= VERSION_JPN_FINAL
		MENUITEMFLAG_LABEL_ALTCOLOUR,
#else
		MENUITEMFLAG_SELECTABLE_CENTRE | MENUITEMFLAG_LABEL_ALTCOLOUR,
#endif
		(uintptr_t)&mpMenuTextAward2,
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpEndscreenIndGameOverMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_260, // "Game Over"
	g_MpGameOverMenuItems,
	NULL,
	0,
	&g_MpEndscreenPlayerRankingMenuDialog,
};

struct menudialogdef g_MpEndscreenTeamGameOverMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_260, // "Game Over"
	g_MpGameOverMenuItems,
	NULL,
	0,
	&g_MpEndscreenTeamRankingMenuDialog,
};

/**
 * Challenge result line on the Completed/Failed/Cheated screens. Shows the
 * team-wide requirement and what the team actually achieved against it.
 * A label text callback keeps the row in the normal menu layout/scissor.
 */
static char *mpMenuTextChallengeResult(struct menuitem *item)
{
	static char text[128];
	const char *suffix = "";
	const char *verdict;
	s32 fmt;

	if (!g_ChallengeMode || g_ChallengeAchievedRequirement == CHALBONUS_NONE) {
		return "";
	}

	fmt = challengeBonusFormat(g_ChallengeAchievedRequirement);
	if (fmt == 1) {
		suffix = "s";
	} else if (fmt == 2) {
		suffix = "%";
	}

	// only a finished challenge earns a star: the thresholds are graded either
	// way, so a match ended early still shows what the team managed against them
	switch (g_ChallengeEndscreenAward) {
	case CHALEND_AWARDED:
		verdict = g_ChallengeMedalLevel == 3 ? "Perfect star" :
				g_ChallengeMedalLevel == 2 ? "Gold star" :
				g_ChallengeMedalLevel == 1 ? "Silver star" : "Bronze star";
		break;
	case CHALEND_VOID:
		verdict = "Not awarded";
		break;
	default:
		verdict = "Unfinished";
		break;
	}

	if (fmt == 3) {
		// a x1000 decimal (K/D ratio, avg longest spree): show it trimmed
		// (1500 -> "1.5", 2000 -> "2", 750 -> "0.75")
		s32 milli = challengeBonusDisplayValue(g_ChallengeAchievedRequirement, g_ChallengeAchievedValue);
		char num[16];

		if (milli % 1000 == 0) {
			snprintf(num, sizeof(num), "%d", milli / 1000);
		} else if (milli % 100 == 0) {
			snprintf(num, sizeof(num), "%d.%d", milli / 1000, (milli % 1000) / 100);
		} else if (milli % 10 == 0) {
			snprintf(num, sizeof(num), "%d.%02d", milli / 1000, (milli % 1000) / 10);
		} else {
			snprintf(num, sizeof(num), "%d.%03d", milli / 1000, milli % 1000);
		}

		snprintf(text, sizeof(text), "%s: %s - %s\n",
				challengeBonusName(g_ChallengeAchievedRequirement), num, verdict);
	} else {
		snprintf(text, sizeof(text), "%s: %d%s - %s\n",
				challengeBonusName(g_ChallengeAchievedRequirement),
				challengeBonusDisplayValue(g_ChallengeAchievedRequirement, g_ChallengeAchievedValue),
				suffix, verdict);
	}

	return text;
}

/**
 * Tints the challenge result line with the medal it describes, on the same
 * colours as the star in the challenge list. Not MENUITEMFLAG_LABEL_ALTCOLOUR:
 * that colour is the palette's checkbox_checked_unfocused, which is 0x00000000
 * (fully transparent) on the success dialog, so an alternative-colour label drew
 * invisibly on Challenge Completed and only showed while a swipe was blending two
 * palettes together.
 */
static MenuItemHandlerResult mpChallengeResultMenuColour(s32 operation, struct menuitem *item, union handlerdata *data)
{
	u32 rgb;

	if (operation != MENUOP_GETCOLOUR) {
		return 0;
	}

	if (g_ChallengeEndscreenAward != CHALEND_AWARDED) {
		return 0; // nothing earned: the dialog's own label colour stands
	}

	switch (g_ChallengeMedalLevel) {
	case 3: {
		// Perfect: the star's holographic purple, shimmering with it
		u32 wave = (u32) (menuGetSinOscFrac(6) * 0x3f);

		rgb = ((0xc0 - wave / 2) << 24) | ((0x40 + wave) << 16) | 0xff00;
		break;
	}
	case 2:
		rgb = 0xffe56500; // gold
		break;
	case 1:
		rgb = 0xc0c0c000; // silver
		break;
	default:
		rgb = 0x9a5a1e00; // bronze
		break;
	}

	data->label.colour1 = (rgb & 0xffffff00) | 0xff;
	data->label.colour2 = data->label.colour1;

	return 0;
}

struct menuitem g_MpChallengeResultMenuItems[] = {
	{
		// Before the ranking table, not after it: menuitemRankingRender() sets a
		// scissor for its own table rows and leaves it set, and dialogRender()
		// applies the dialog's clip once before the item loop rather than per
		// item, so a row drawn after the table is clipped away (the result line
		// took up its 12 units of layout but drew nothing).
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LABEL_CUSTOMCOLOUR,
		(uintptr_t) &mpMenuTextChallengeResult,
		0,
		mpChallengeResultMenuColour,
	},
	{
		MENUITEMTYPE_RANKING,
		0,
		0,
		0x00000001,
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpEndscreenChallengeCompletedMenuDialog = {
	MENUDIALOGTYPE_SUCCESS,
	L_MPWEAPONS_165, // "Challenge Completed!"
	g_MpChallengeResultMenuItems,
	NULL,
	0,
	&g_MpEndscreenIndGameOverMenuDialog,
};

struct menudialogdef g_MpEndscreenChallengeCheatedMenuDialog = {
	MENUDIALOGTYPE_DANGER,
	L_MPWEAPONS_167, // "Challenge Cheated!"
	g_MpChallengeResultMenuItems,
	NULL,
	0,
	&g_MpEndscreenIndGameOverMenuDialog,
};

struct menudialogdef g_MpEndscreenChallengeFailedMenuDialog = {
	MENUDIALOGTYPE_DANGER,
	L_MPWEAPONS_166, // "Challenge Failed!"
	g_MpChallengeResultMenuItems,
	NULL,
	0,
	&g_MpEndscreenIndGameOverMenuDialog,
};

#if VERSION >= VERSION_NTSC_1_0
struct menuitem g_MpEndscreenConfirmNameMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING,
		L_MPWEAPONS_250, // "Confirm player name:"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_KEYBOARD,
		0,
		0,
		0,
		0,
		mpConfirmPlayerNameHandler,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpEndscreenConfirmNameMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_142, // "Player Name"
	g_MpEndscreenConfirmNameMenuItems,
	NULL,
	0,
	NULL,
};

struct menuitem g_MpEndscreenSavePlayerMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING,
		L_MPWEAPONS_247, // "Save new player and statistics?"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG | MENUITEMFLAG_SELECTABLE_CLOSESDIALOG | MENUITEMFLAG_SELECTABLE_CENTRE,
		L_MPWEAPONS_248, // "Save Now"
		0,
		(void *)&g_MpEndscreenConfirmNameMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG | MENUITEMFLAG_SELECTABLE_CENTRE,
		L_MPWEAPONS_249, // "No Thanks!"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpEndscreenSavePlayerMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPWEAPONS_246, // "Save Player"
	g_MpEndscreenSavePlayerMenuItems,
	NULL,
	MENUDIALOGFLAG_STARTSELECTS,
	NULL,
};
#endif
