#include <ultra64.h>
#include "constants.h"
#include "game/camdraw.h"
#include "game/tex.h"
#include "game/savebuffer.h"
#include "game/menu.h"
#include "game/mainmenu.h"
#include "game/modspectate.h"
#include "game/filemgr.h"
#include "game/game_1531a0.h"
#include "game/game_006900.h"
#include "game/music.h"
#include "game/mplayer/ingame.h"
#include "game/mplayer/setup.h"
#include "game/mplayer/scenarios.h"
#include "game/challenge.h"
#include "game/lang.h"
#include "langpack.h"
#include "game/mplayer/mplayer.h"
#include "game/options.h"
#include "bss.h"
#include "lib/snd.h"
#include "lib/vi.h"
#include "lib/rng.h"
#include "lib/str.h"
#include "lib/joy.h"
#include "data.h"
#ifndef PLATFORM_N64
#include "fs.h"
#include "modloader.h"
#include "modborrow.h"
#include "mod.h"
#include "gexplus.h"
#include "geguns.h"
#include "arenatabs.h"
#include "arenalist.h"
#endif
#include "gbiex.h"
#include "types.h"
#include "system.h"
#include "input.h"
#include "mpsetups.h"
#include "mpweaponsets.h"
#include "mpweaponfilters.h"
#include "mptrackfilters.h"

// defined in the Combat Simulator (mplayer.c), as netrules.c reaches it
extern s32 g_MpWeaponSetNum;
#include "game/modoptions.h"
#include "game/bondgun.h"

struct menuitem g_MpCharacterMenuItems[];
struct menudialogdef g_MpAddSimulantMenuDialog;
struct menudialogdef g_MpChangeSimulantMenuDialog;
struct menudialogdef g_MpChangeTeamNameMenuDialog;
struct menudialogdef g_MpEditSimulantMenuDialog;
struct menudialogdef g_MpSaveSetupNameMenuDialog;

extern struct menudialogdef g_ManageSettingsDialog;
extern struct menudialogdef g_FilemgrFileSavedMenuDialog;
extern struct menudialogdef g_FilemgrErrorMenuDialog;
extern struct menuitem g_MpAdvancedSetupMenuItems[];
extern struct menuitem g_MpQuickTeamGameSetupMenuItems[];
extern struct menuitem g_AdvancedSetup4MbMenuItems[];

#ifndef PLATFORM_N64
extern s32 g_MpWeaponSetNum;
#endif

MenuItemHandlerResult menuhandlerMpDropOut(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		menuPopDialog();
		menuPopDialog();
	}

	return 0;
}

char *mpGetCurrentPlayerName(struct menuitem *item)
{
	return g_PlayerConfigsArray[g_MpPlayerNum].base.name;
}

MenuItemHandlerResult menuhandlerMpTeamsLabel(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKDISABLED) {
		if ((g_MpSetup.options & MPOPTION_TEAMSENABLED) == 0) {
			return true;
		}
	}

	return 0;
}

struct menuitem g_MpDropOutMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING,
		L_MPMENU_196, // "Are you sure you want to drop out?"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		0,
		L_MPMENU_197, // "Drop Out"
		0,
		menuhandlerMpDropOut,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_198, // "Cancel"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpDropOutMenuDialog = {
	MENUDIALOGTYPE_DANGER,
	L_MPMENU_195, // "Drop Out"
	g_MpDropOutMenuItems,
	NULL,
	0,
	NULL,
};

// MP_NUM_STOCK_ARENAS, MP_NUM_MOD_ARENAS_STATIC and MP_NUM_ARENAS_STATIC are in
// constants.h, so that data.h can size this table for the mod loader.
struct mparena g_MpArenas[MP_NUM_ARENAS_STATIC + MAX_MODSTAGES] = {
	// Stage, unlock, name
	{ STAGE_MP_SKEDAR,     0,                          L_MPMENU_119 },
	{ STAGE_MP_PIPES,      0,                          L_MPMENU_120 },
	{ STAGE_MP_RAVINE,     MPFEATURE_STAGE_RAVINE,     L_MPMENU_121 },
	{ STAGE_MP_G5BUILDING, MPFEATURE_STAGE_G5BUILDING, L_MPMENU_122 },
	{ STAGE_MP_SEWERS,     MPFEATURE_STAGE_SEWERS,     L_MPMENU_123 },
	{ STAGE_MP_WAREHOUSE,  MPFEATURE_STAGE_WAREHOUSE,  L_MPMENU_124 },
	{ STAGE_MP_GRID,       MPFEATURE_STAGE_GRID,       L_MPMENU_125 },
	{ STAGE_MP_RUINS,      MPFEATURE_STAGE_RUINS,      L_MPMENU_126 },
	{ STAGE_MP_AREA52,     0,                          L_MPMENU_127 },
	{ STAGE_MP_BASE,       MPFEATURE_STAGE_BASE,       L_MPMENU_128 },
	{ STAGE_MP_FORTRESS,   MPFEATURE_STAGE_FORTRESS,   L_MPMENU_130 },
	{ STAGE_MP_VILLA,      MPFEATURE_STAGE_VILLA,      L_MPMENU_131 },
	{ STAGE_MP_CARPARK,    MPFEATURE_STAGE_CARPARK,    L_MPMENU_132 },
	{ STAGE_MP_TEMPLE,     MPFEATURE_STAGE_TEMPLE,     L_MPMENU_133 },
	{ STAGE_MP_COMPLEX,    MPFEATURE_STAGE_COMPLEX,    L_MPMENU_134 },
	{ STAGE_MP_FELICITY,   MPFEATURE_STAGE_FELICITY,   L_MPMENU_135 },
	{ 1,                   0,                          L_MPMENU_136 }, // "Random"

	// Arenas below here only appear when a mod directory is loaded; stock
	// data has no multiplayer setup for these stages. They sit after "Random"
	// so that the stock list is exactly the first MP_NUM_STOCK_ARENAS entries.
	// Names come from g_MpArenaModNames because the text IDs a mod uses for
	// them are not known to us.
	{ STAGE_CRASHSITE,     0,                          0 },
	{ STAGE_CHICAGO,       0,                          0 },
	{ STAGE_G5BUILDING,    0,                          0 },
	{ STAGE_PELAGIC,       0,                          0 },
	{ STAGE_AIRBASE,       0,                          0 },
	{ STAGE_SKEDARRUINS,   0,                          0 },
	{ STAGE_VILLA,         0,                          0 },
	{ STAGE_INFILTRATION,  0,                          0 },
	{ STAGE_DEFECTION,     0,                          0 },
	{ STAGE_AIRFORCEONE,   0,                          0 },
	{ STAGE_INVESTIGATION, 0,                          0 },
	{ STAGE_ATTACKSHIP,    0,                          0 },
	{ STAGE_DEEPSEA,       0,                          0 },
	{ STAGE_TEST_ARCH,     0,                          0 },
	{ STAGE_TEST_DEST,     0,                          0 },
	{ STAGE_TEST_MP2,      0,                          0 },
	{ STAGE_TEST_MP6,      0,                          0 },
	{ STAGE_TEST_LAM,      0,                          0 },
	{ STAGE_DEFENSE,       0,                          0 },
};

// Grows as the mod loader registers arenas.
s32 g_MpNumArenas = MP_NUM_ARENAS_STATIC;

// Set once a mod's data segment has supplied the whole list (mpImportArenas):
// the names are then its text ids, not g_MpArenaModNames.
bool g_MpArenasImported = false;

// langGet() strings for imported arenas, with the newline textMeasure() wants.
static char g_MpImportedArenaNames[MP_NUM_ARENAS_STATIC + MAX_MODSTAGES][40];

// Names for arenas registered at runtime; g_MpArenaModNames only holds
// pointers. Indexed like it, since an imported list (mpImportArenas) can leave
// the count anywhere, including below the static arenas.
static char g_MpModArenaNames[MP_NUM_MOD_ARENAS_STATIC + MAX_MODSTAGES][32];

/**
 * Names for the mod-only arenas, indexed from MP_NUM_STOCK_ARENAS.
 *
 * The trailing newline is required: textMeasure() only adds a line of height
 * when it sees one, so a name without it renders clipped.
 */
static const char *g_MpArenaModNames[MP_NUM_MOD_ARENAS_STATIC + MAX_MODSTAGES] = {
	"Crash Site\n",
	"Chicago\n",
	"G5 Building\n",
	"Pelagic II\n",
	"Air Base\n",
	"Skedar Ruins\n",
	"Villa\n",
	"Infiltration\n",
	"Defection\n",
	"Air Force One\n",
	"Investigation\n",
	"Attack Ship\n",
	"Deep Sea\n",
	"Arch\n",
	"Dest\n",
	"MP2\n",
	"MP6\n",
	"Lam\n",
	"Defense\n",
};

char *mpGetArenaName(s32 index)
{
	if (g_MpArenasImported && index >= 0 && index < (s32)ARRAYCOUNT(g_MpArenas) && g_MpArenas[index].name) {
		// The mod's text id, from whichever bank it put the name in: its own
		// LmpmenuE for a new arena, LoptionsE's mission names for a solo
		// stage. Copied so the row gets its trailing newline. An arena
		// registered on top of the list has no text id and is named below.
		char *stored = g_MpImportedArenaNames[index];
		const char *name = langGet(g_MpArenas[index].name);

		if (!name || !name[0]) {
			return "\n";
		}

		const s32 len = strlen(name);
		if (name[len - 1] == '\n') {
			return (char *)name;
		}

		snprintf(stored, sizeof(g_MpImportedArenaNames[0]), "%s\n", name);
		return stored;
	}

	if (index >= MP_NUM_STOCK_ARENAS && index < (s32)ARRAYCOUNT(g_MpArenas)) {
		const char *name = g_MpArenaModNames[index - MP_NUM_STOCK_ARENAS];
		return (char *)(name ? name : "");
	}

	return langGet(g_MpArenas[index].name);
}

/**
 * Add an arena for a stage the mod loader set up. Returns false if there is no
 * room left. The name is copied, and gets the trailing newline textMeasure()
 * needs to give the row a height.
 */
bool mpRegisterArena(s16 stagenum, const char *name)
{
	const s32 slot = g_MpNumArenas;
	const s32 nameslot = slot - MP_NUM_STOCK_ARENAS;

	if (slot >= (s32)ARRAYCOUNT(g_MpArenas) || nameslot < 0 || nameslot >= (s32)ARRAYCOUNT(g_MpArenaModNames)) {
		return false;
	}

	char *stored = g_MpModArenaNames[nameslot];
	snprintf(stored, sizeof(g_MpModArenaNames[0]), "%s\n", name);

	g_MpArenas[slot].stagenum = stagenum;
	g_MpArenas[slot].requirefeature = 0;
	g_MpArenas[slot].name = 0;
	g_MpArenaModNames[nameslot] = stored;

	g_MpNumArenas = slot + 1;

	return true;
}

/**
 * The arena row of a stage the mod loader gave to another map (a net client's
 * reclaimed stage number: modloader.c): its name now that map's. False when
 * no row has the stage.
 */
bool mpRenameArena(s16 stagenum, const char *name)
{
	s32 slot;

	for (slot = MP_NUM_STOCK_ARENAS; slot < g_MpNumArenas && slot < (s32)ARRAYCOUNT(g_MpArenas); slot++) {
		const s32 nameslot = slot - MP_NUM_STOCK_ARENAS;

		if (g_MpArenas[slot].stagenum == stagenum && nameslot < (s32)ARRAYCOUNT(g_MpArenaModNames)) {
			snprintf(g_MpModArenaNames[nameslot], sizeof(g_MpModArenaNames[0]), "%s\n", name);
			g_MpArenaModNames[nameslot] = g_MpModArenaNames[nameslot];
			g_MpArenas[slot].requirefeature = 0;
			g_MpArenas[slot].name = 0;
			return true;
		}
	}

	return false;
}

/**
 * Replace the whole list with the one a mod's data segment carries: the
 * arenas its own game offered, in its order, with its unlock features and its
 * text ids for the names. Everything past it is cleared so nothing matches a
 * stale stage number. Returns how many were taken.
 */
s32 mpImportArenas(const struct mparena *arenas, s32 count)
{
	// The Stage Loader's own arenas - the maps of every mod mounted beside the
	// one loaded (mpRegisterArena(), modloaderInit()) - are kept and put back
	// after the imported list. modloaderInit() registers them and the mod's
	// data segment is read after it, so clearing the whole table took them with
	// it: with GoldenEye X loaded, its 23 arenas left none of the GE Plus
	// conversion's, and the folder that finds its files through one of them
	// stopped opening at all.
	static struct mparena kept[MAX_MODSTAGES];
	static char keptnames[MAX_MODSTAGES][32];
	s32 numkept = 0;
	s32 i;

	if (count < 1 || count > (s32)ARRAYCOUNT(g_MpArenas)) {
		return 0;
	}

	for (i = MP_NUM_ARENAS_STATIC; i < g_MpNumArenas && i < (s32)ARRAYCOUNT(g_MpArenas); i++) {
		const char *name = g_MpArenaModNames[i - MP_NUM_STOCK_ARENAS];
		s32 len;

		if (numkept >= (s32)ARRAYCOUNT(kept)) {
			break;
		}

		kept[numkept] = g_MpArenas[i];
		snprintf(keptnames[numkept], sizeof(keptnames[0]), "%s", name ? name : "");

		// mpRegisterArena() puts the newline back on
		len = strlen(keptnames[numkept]);
		if (len > 0 && keptnames[numkept][len - 1] == '\n') {
			keptnames[numkept][len - 1] = '\0';
		}

		numkept++;
	}

	for (i = 0; i < count; i++) {
		g_MpArenas[i] = arenas[i];
	}

	for (; i < (s32)ARRAYCOUNT(g_MpArenas); i++) {
		g_MpArenas[i].stagenum = 0;
		g_MpArenas[i].requirefeature = 0;
		g_MpArenas[i].name = 0;
	}

	g_MpNumArenas = count;
	g_MpArenasImported = true;

	for (i = 0; i < numkept; i++) {
		mpRegisterArena(kept[i].stagenum, keptnames[i]);
	}

	return count;
}

s32 mpGetNumStages(void)
{
#ifndef PLATFORM_N64
	// The extra arenas need level data that only a mod provides - the
	// overlay mod's, or a directory the Stage Loader mounted for its maps.
	if (fsGetNumModDirs() > 0) {
		return g_MpNumArenas;
	}
#endif

	return MP_NUM_STOCK_ARENAS;
}

s16 mpChooseRandomStage(void)
{
	s32 i;
	s32 numchallengescomplete = 0;
	s32 index;

#ifndef PLATFORM_N64
	// GE Plus: one of the GoldenEye remake's arenas, as its own list offers
	if (g_GexPlusMode) {
		s32 count = 0;

		for (i = 0; i < mpGetNumStages(); i++) {
			if (modloaderStageInGexPlusList(g_MpArenas[i].stagenum)
					&& !arenalistIsDisabled(g_MpArenas[i].stagenum)) {
				count++;
			}
		}

		index = count > 0 ? rngRandom() % count : 0;

		for (i = 0; i < mpGetNumStages(); i++) {
			if (modloaderStageInGexPlusList(g_MpArenas[i].stagenum)
					&& !arenalistIsDisabled(g_MpArenas[i].stagenum) && index-- == 0) {
				return g_MpArenas[i].stagenum;
			}
		}
	}
#endif

	for (i = 0; i < 16; i++) {
#ifndef PLATFORM_N64
		// The Arena List page (Imperfect Settings): a deselected arena is out
		// of Random's picks, as it is out of the list (mpArenaListed())
		if (arenalistIsDisabled(g_MpArenas[i].stagenum)) {
			continue;
		}
#endif
		if (challengeIsFeatureUnlocked(g_MpArenas[i].requirefeature)) {
			numchallengescomplete++;
		}
	}

	if (numchallengescomplete <= 0) {
		// Every arena deselected: Random has nothing left to choose from, and
		// the list's floor is the match it has always fallen back to
		return STAGE_MP_SKEDAR;
	}

	index = rngRandom() % numchallengescomplete;

	for (i = 0; i < 16; i++) {
#ifndef PLATFORM_N64
		if (arenalistIsDisabled(g_MpArenas[i].stagenum)) {
			continue;
		}
#endif
		if (challengeIsFeatureUnlocked(g_MpArenas[i].requirefeature)) {
			if (index == 0) {
				return g_MpArenas[i].stagenum;
			}

			index--;
		}
	}

	return STAGE_MP_SKEDAR;
}

/**
 * Whether an arena is in the list: unlocked, and in GE Plus one of the
 * GoldenEye remake's.
 */
static bool mpArenaListed(s32 i)
{
#ifndef PLATFORM_N64
	if (g_GexPlusMode && !modloaderStageInGexPlusList(g_MpArenas[i].stagenum)) {
		return false;
	}

	// The Arena List page (Imperfect Settings): a deselected arena is out of
	// the list, as it is out of Random's picks (mpChooseRandomStage())
	if (arenalistIsDisabled(g_MpArenas[i].stagenum)) {
		return false;
	}

	// in tabs, the tab shown's alone (arenatabs.c)
	if (!arenaTabsRowShown(i)) {
		return false;
	}
#endif

	return challengeIsFeatureUnlocked(g_MpArenas[i].requirefeature);
}

MenuItemHandlerResult mpArenaMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	struct optiongroup groups[] = {
		{ 0,  L_MPMENU_116 }, // "Dark"
		{ 13, L_MPMENU_117 }, // "Classic"
		{ 16, L_MPMENU_118 }, // "Random"
	};

	s32 i;
	s32 count = 0;
	s32 groupindex;

#ifndef PLATFORM_N64
	// in tabs (arenatabs.c): a game's tab is listed there, and the game's own
	// here as it always was, its rows the tab's (mpArenaListed())
	arenaTabsSync();

	if (arenaTabsOwnList()) {
		return arenaTabsListHandler(operation, item, data);
	}
#endif

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		for (i = 0; i < mpGetNumStages(); i++) {
			if (mpArenaListed(i)) {
				count++;
			}
		}

		data->list.value = count;
		break;
	case MENUOP_GETOPTIONTEXT:
		for (i = 0; i < mpGetNumStages(); i++) {
			if (mpArenaListed(i)) {
				if (count == data->list.value) {
#ifndef PLATFORM_N64
					// GE Plus's own list needs no mod after the name
					if (g_GexPlusMode && modloaderGetStageMapName(g_MpArenas[i].stagenum)) {
						return (uintptr_t)modloaderGetStageMapName(g_MpArenas[i].stagenum);
					}
#endif

					return (uintptr_t)mpGetArenaName(i);
				}

				count++;
			}
		}
		break;
	case MENUOP_SET:
		for (i = 0; i < mpGetNumStages(); i++) {
			if (mpArenaListed(i)) {
				if (count == data->list.value) {
					break;
				}

				count++;
			}
		}

		// A row past the list's end (the list got shorter under the menu)
		// is an empty arena row, stage 0, which has no level to load
		if (i < mpGetNumStages() && g_MpArenas[i].stagenum > 0) {
			g_MpSetup.stagenum = g_MpArenas[i].stagenum;
		}
		break;
	case MENUOP_GETSELECTEDINDEX:
#ifndef PLATFORM_N64
		// in tabs: the chosen arena's row in Perfect Dark's, and none (past
		// any row) when it is another tab's
		if (arenaTabsActive()) {
			data->list.value = 0x10000;

			for (i = 0; i < mpGetNumStages(); i++) {
				if (mpArenaListed(i)) {
					if (g_MpSetup.stagenum == g_MpArenas[i].stagenum) {
						data->list.value = count;
						break;
					}

					count++;
				}
			}
			break;
		}
#endif

		for (i = 0; i < mpGetNumStages(); i++) {
			if (g_MpSetup.stagenum == g_MpArenas[i].stagenum) {
				data->list.value = count;
			}

			if (mpArenaListed(i)) {
				count++;
			}
		}
		break;
	case MENUOP_GETOPTGROUPCOUNT:
#ifndef PLATFORM_N64
		// GE Plus's list is one group, GoldenEye's
		if (g_GexPlusMode) {
			data->list.value = 1;
			break;
		}
#endif

		data->list.value = 3;

		if (!challengeIsFeatureUnlocked(MPFEATURE_STAGE_COMPLEX)
				&& !challengeIsFeatureUnlocked(MPFEATURE_STAGE_TEMPLE)
				&& !challengeIsFeatureUnlocked(MPFEATURE_STAGE_FELICITY)) {
			data->list.value--;
		}
		break;
	case MENUOP_GETOPTGROUPTEXT:
#ifndef PLATFORM_N64
		if (g_GexPlusMode) {
			return (uintptr_t)(g_GexPlusVariant ? g_GexPlusVariant : "GoldenEye");
		}
#endif

		count = data->list.value;

		if (!challengeIsFeatureUnlocked(MPFEATURE_STAGE_COMPLEX)
				&& !challengeIsFeatureUnlocked(MPFEATURE_STAGE_TEMPLE)
				&& !challengeIsFeatureUnlocked(MPFEATURE_STAGE_FELICITY)
				&& count > 0) {
			count++;
		}
		return (uintptr_t)langGet(groups[count].name);
	case MENUOP_GETGROUPSTARTINDEX:
#ifndef PLATFORM_N64
		if (g_GexPlusMode) {
			data->list.groupstartindex = 0;
			break;
		}
#endif

		groupindex = data->list.value;

		if (!challengeIsFeatureUnlocked(MPFEATURE_STAGE_COMPLEX)
				&& !challengeIsFeatureUnlocked(MPFEATURE_STAGE_TEMPLE)
				&& !challengeIsFeatureUnlocked(MPFEATURE_STAGE_FELICITY)
				&& groupindex == 1) {
			groupindex++;
		}

		for (i = 0; i < groups[groupindex].offset; i++) {
			if (mpArenaListed(i)) {
				count++;
			}
		}
		data->list.groupstartindex = count;
		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpControlStyle(s32 operation, struct menuitem *item, union handlerdata *data)
{
	u16 labels[] = {
		L_OPTIONS_239, // "1.1"
		L_OPTIONS_240, // "1.2"
		L_OPTIONS_241, // "1.3"
		L_OPTIONS_242, // "1.4"
	};

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = 5;
		break;
	case MENUOP_GETOPTIONTEXT:
		return (intptr_t) ((data->dropdown.value == 4) ? "Ext" : langGet(labels[data->dropdown.value]));
	case MENUOP_SET:
		optionsSetControlMode(g_MpPlayerNum, (data->dropdown.value == 4 ? CONTROLMODE_PC : data->dropdown.value));
#ifndef PLATFORM_N64
		g_PlayerExtCfg[g_MpPlayerNum & 3].extcontrols = (data->dropdown.value == 4);
#endif
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = optionsGetControlMode(g_MpPlayerNum);
		if (data->dropdown.value == CONTROLMODE_PC) {
			data->dropdown.value = 4;
		}
		break;
	}

	return 0;
}

/**
 * One of the arena's six weapon slots.
 *
 * The rows it offers are the game's - every row of the weapon table a player has
 * earned - and below them, in this fork, the random weapon groups they saved
 * (mpweaponfilters.c). Picking one of those makes the slot a random one: the page
 * says "RX: Automatics" and the arena gets a gun drawn from that group at the start
 * of each match (mpRollRandomWeaponSlots, mplayer.c). A dropdown's closed row shows
 * the text of the option it is on, so the slot's row needs nothing of its own to
 * carry the name.
 *
 * The group rows are asked for by the store's count, not by the weapon table's:
 * with no groups saved the list is exactly the game's, which is what every CI gate
 * runs with.
 */
MenuItemHandlerResult menuhandlerMpWeaponSlot(s32 operation, struct menuitem *item, union handlerdata *data)
{
	s32 numguns = mpGetNumWeaponOptions();
	s32 numoptions = numguns;

#ifndef PLATFORM_N64
	numoptions += mpWeaponFiltersNum();
#endif

	switch (operation) {
	case MENUOP_CHECKDISABLED:
		// Close Encounters uses only the first two slots (the survivors' guns); slots
		// 3-6 are the floor pickups this mode never places, so grey them out
		// rather than let a player set guns that do nothing. Dodge This uses
		// only slot 1, so slots 2-6 grey out instead. The scenario is the
		// authority here: the Weapons page is reached before a match starts,
		// while normmplayerisrunning is still false.
		return item
			&& ((g_MpSetup.scenario == MPSCENARIO_CLOSEENCOUNTERS && item->param3 >= 2)
				|| (g_MpSetup.scenario == MPSCENARIO_DODGETHIS && item->param3 >= 1));
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = numoptions;
		break;
	case MENUOP_GETOPTIONTEXT:
#ifndef PLATFORM_N64
		if (data->dropdown.value >= numguns) {
			return (uintptr_t) mpWeaponFiltersShown(data->dropdown.value - numguns);
		}

		// a GoldenEye conversion's gun marked among Perfect Dark's (geguns.c)
		return (uintptr_t) gexPlusMenuTagged(mpGetWeaponLabel(data->dropdown.value), gegunsMenuTagAtOption(data->dropdown.value));
#else
		return (uintptr_t) mpGetWeaponLabel(data->dropdown.value);
#endif
	case MENUOP_SET:
		// A greyed row can still be focused when the scenario changes under
		// it: refuse the set as well as greying the row (the lobby page does
		// the same for its whole-tab lock).
		if (item && ((g_MpSetup.scenario == MPSCENARIO_CLOSEENCOUNTERS && item->param3 >= 2)
				|| (g_MpSetup.scenario == MPSCENARIO_DODGETHIS && item->param3 >= 1))) {
			break;
		}

		if (mpWeaponSlotsAreLocked()) {
			// The gun is what they came for: the set the game shipped is a
			// starting point, and the number that says so is changed on the way
			// to the slot, not before it. WEAPONSET_CUSTOM keeps the six as they
			// stand - mpApplyWeaponSet only writes the slots for the game's own
			// sets - so the fill the stock set gave survives the switch.
			g_MpWeaponSetNum = WEAPONSET_CUSTOM;
		}

#ifndef PLATFORM_N64
		if (data->dropdown.value >= numguns) {
			mpSetWeaponSlotRandom(item->param3, data->dropdown.value - numguns);
			break;
		}
#endif

		mpSetWeaponSlot(item->param3, data->dropdown.value);
		break;
	case MENUOP_GETSELECTEDINDEX:
#ifndef PLATFORM_N64
		{
			s32 group = mpGetWeaponSlotGroup(item->param3);

			if (group >= 0) {
				data->dropdown.value = numguns + group;
				break;
			}
		}
#endif

		data->dropdown.value = mpGetWeaponSlot(item->param3);
	}

	return 0;
}

char *mpMenuTextWeaponNameForSlot(struct menuitem *item)
{
#ifndef PLATFORM_N64
	// A random slot says so wherever its gun would have been named, so the row that
	// is not the dropdown cannot quietly show the gun that happens to stand in for it
	s32 group = mpGetWeaponSlotGroup(item->param);

	if (group >= 0) {
		return (char *) mpWeaponFiltersShown(group);
	}
#endif

	return mpGetWeaponLabel(mpGetWeaponSlot(item->param));
}

#ifndef PLATFORM_N64
extern s32 g_MpWeaponSetNum;
#endif

MenuItemHandlerResult menuhandlerMpWeaponSetDropdown(s32 operation, struct menuitem *item, union handlerdata *data)
{
#ifndef PLATFORM_N64
	// GE Plus: GoldenEye's own weapon sets (the ROM's, gexplus.c) and
	// nothing else - Perfect Dark's sets are Perfect Dark's guns
	{
		s32 first = 0;
		const s32 num = g_GexPlusMode ? gexPlusWeaponSets(&first) : 0;

		if (num > 0) {
			switch (operation) {
			case MENUOP_GETOPTIONCOUNT:
				data->dropdown.value = num;
				return 0;
			case MENUOP_GETOPTIONTEXT:
				return (uintptr_t)langGet(g_MpWeaponSets[first + data->dropdown.value].name);
			case MENUOP_SET:
				g_MpWeaponSetNum = first + data->dropdown.value;
				mpApplyWeaponSet();
				return 0;
			case MENUOP_GETSELECTEDINDEX:
				data->dropdown.value = g_MpWeaponSetNum >= first && g_MpWeaponSetNum < first + num
					? g_MpWeaponSetNum - first : 0;
				return 0;
			}
		}
	}
#endif

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = func0f189058(item->param);
		break;
	case MENUOP_GETOPTIONTEXT:
#ifndef PLATFORM_N64
		// the whole list: GoldenEye's block marked among Perfect Dark's sets
		// (GE Plus's own list above is the block alone, unmarked)
		return (uintptr_t) gexPlusMenuTagged(mpGetWeaponSetName(data->dropdown.value), gexPlusWeaponSetTag(func0f188f9c(data->dropdown.value)));
#else
		return (uintptr_t) mpGetWeaponSetName(data->dropdown.value);
#endif
	case MENUOP_SET:
		mpSetWeaponSet(data->dropdown.value);
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = mpGetWeaponSet();
		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpControlCheckbox(s32 operation, struct menuitem *item, union handlerdata *data)
{
	s32 val;

	switch (operation) {
	case MENUOP_GET:
		if (item->param3 == OPTION_FORWARDPITCH) {
			if ((g_PlayerConfigsArray[g_MpPlayerNum].options & item->param3) == 0) {
				return true;
			}
			return false;
		}
		if ((g_PlayerConfigsArray[g_MpPlayerNum].options & item->param3) == 0) {
			return false;
		}
		return true;
	case MENUOP_SET:
		val = OPTION_FORWARDPITCH;

		if (item->param3 == val) {
			if (data->checkbox.value == 0) {
				data->checkbox.value = val;
			} else {
				data->checkbox.value = 0;
			}
		}

		g_PlayerConfigsArray[g_MpPlayerNum].options &= ~item->param3;

		if (data->checkbox.value) {
			g_PlayerConfigsArray[g_MpPlayerNum].options |= item->param3;
		}
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpAimControl(s32 operation, struct menuitem *item, union handlerdata *data)
{
	u16 labels[] = {
#if VERSION >= VERSION_PAL_FINAL
		L_MPWEAPONS_276, // "Hold"
		L_MPWEAPONS_277, // "Toggle"
#else
		L_MPMENU_213, // "Hold"
		L_MPMENU_214, // "Toggle"
#endif
	};

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = 2;
		break;
	case MENUOP_GETOPTIONTEXT:
		return (uintptr_t) langGet(labels[data->dropdown.value]);
	case MENUOP_SET:
		optionsSetAimControl(g_MpPlayerNum, data->dropdown.value);
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = optionsGetAimControl(g_MpPlayerNum);
		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpCheckboxOption(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GET:
		if ((g_MpSetup.options & item->param3) == 0) {
			return false;
		}
		return true;
	case MENUOP_SET:
		g_MpSetup.options = g_MpSetup.options & ~item->param3;
		if (data->checkbox.value) {
			g_MpSetup.options = g_MpSetup.options | item->param3;
		}
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpTeamsEnabled(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKDISABLED) {
		if (g_MpSetup.scenario == MPSCENARIO_CAPTURETHECASE ||
				g_MpSetup.scenario == MPSCENARIO_KINGOFTHEHILL) {
			return true;
		}

		return false;
	}

	return menuhandlerMpCheckboxOption(operation, item, data);
}

MenuItemHandlerResult menuhandlerMpDisplayOptionCheckbox(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GET:
		if ((g_PlayerConfigsArray[g_MpPlayerNum].base.displayoptions & item->param3) == 0) {
			return false;
		}
		return true;
	case MENUOP_SET:
		g_PlayerConfigsArray[g_MpPlayerNum].base.displayoptions &= ~(u8)item->param3;

		if (data->checkbox.value) {
			g_PlayerConfigsArray[g_MpPlayerNum].base.displayoptions |= (u8)item->param3;
		}
		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpConfirmSaveChr(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		menuPopDialog();
		filemgrPushSelectLocationDialog(6, FILETYPE_MPPLAYER);
	}

	return 0;
}

extern struct menudialogdef g_StatusErrorDialog;
MenuItemHandlerResult menuhandlerMpSetupName(s32 operation, struct menuitem *item, union handlerdata *data)
{
	char *name = data->keyboard.string;
	s32 err;

	switch (operation) {
	case MENUOP_GETTEXT:
		strcpy(name, g_MpSetup.name);
		break;
	case MENUOP_SETTEXT:
		strcpy(g_MpSetup.name, name);
		break;
	case MENUOP_SET:
		err = mpsetupSaveSetup(g_MpSetupFile.numsetups, true);
		if (!err) {
			menuPushDialog(&g_FilemgrFileSavedMenuDialog);
			g_MpCurrentSetup = g_MpSetupFile.numsetups - 1;
		}
		else {
			menuPushDialog(&g_StatusErrorDialog);
		}
		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpSaveSetupOverwrite(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		menuPopDialog();
		mpsetupSaveSetup(g_MpCurrentSetup, true);
		menuPushDialog(&g_FilemgrFileSavedMenuDialog);
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpSaveSetupCopy(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		menuPopDialog();
		menuPushDialog(&g_MpSaveSetupNameMenuDialog);
	}

	return 0;
}

#if VERSION >= VERSION_NTSC_1_0
char *mpMenuTextSetupName(struct menuitem *item)
{
	return g_MpSetup.name;
}
#endif

MenuItemHandlerResult func0f179b68(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETSLIDER:
		data->slider.value = g_PlayerConfigsArray[g_MpPlayerNum].base.unk18;
		break;
	case MENUOP_SET:
		g_PlayerConfigsArray[g_MpPlayerNum].base.unk18 = (u8) data->slider.value;
		break;
	case MENUOP_GETSLIDERLABEL:
		sprintf(data->slider.label, "%d%%\n", data->slider.value + 20);
		break;
	}

	return 0;
}

MenuItemHandlerResult func0f179c14(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETSLIDER:
		data->slider.value = g_PlayerConfigsArray[g_MpPlayerNum].base.unk1a;
		break;
	case MENUOP_SET:
		g_PlayerConfigsArray[g_MpPlayerNum].base.unk1a = (u8) data->slider.value;
		break;
	case MENUOP_GETSLIDERLABEL:
		sprintf(data->slider.label, "%d%%\n", data->slider.value + 20);
		break;
	}

	return 0;
}

MenuItemHandlerResult func0f179cc0(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETSLIDER:
		data->slider.value = g_PlayerConfigsArray[g_MpPlayerNum].base.unk1c;
		break;
	case MENUOP_SET:
		g_PlayerConfigsArray[g_MpPlayerNum].base.unk1c = data->slider.value;
		break;
	case MENUOP_GETSLIDERLABEL:
		sprintf(data->slider.label, "%d%%\n", data->slider.value + 25);
		break;
	}

	return 0;
}

MenuItemHandlerResult func0f179d6c(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		func0f187fbc(g_MpPlayerNum);
	}

	return 0;
}

/**
 * This function is used by both player body selection and bot body selection.
 */
MenuItemHandlerResult mpCharacterBodyMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data, s32 mpbodynum, s32 mpheadnum, bool isplayer)
{
	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->carousel.value = mpGetNumBodies();
		break;
	case MENUOP_11:
		g_Menus[g_MpPlayerNum].menumodel.newanimnum = ANIM_01FC;
		g_Menus[g_MpPlayerNum].menumodel.newparams = MENUMODELPARAMS_SET_MP_HEADBODY(mpheadnum, mpbodynum);
		g_Menus[g_MpPlayerNum].menumodel.zoomtimer60 += g_Vars.diffframe60;

		if (g_Menus[g_MpPlayerNum].menumodel.zoomtimer60 > TICKS(480)) {
			g_Menus[g_MpPlayerNum].menumodel.zoomtimer60 -= TICKS(480);
		}

		if (g_Menus[g_MpPlayerNum].menumodel.rottimer60 > 0) {
			g_Menus[g_MpPlayerNum].menumodel.rottimer60 -= g_Vars.diffframe60;
		} else {
#if VERSION >= VERSION_PAL_BETA
			f32 value = g_Menus[g_MpPlayerNum].menumodel.curroty + 0.01f * g_Vars.diffframe60freal;
#else
			f32 value = g_Menus[g_MpPlayerNum].menumodel.curroty + 0.01f * g_Vars.diffframe60f;
#endif
			g_Menus[g_MpPlayerNum].menumodel.newroty = value;
			g_Menus[g_MpPlayerNum].menumodel.curroty = value;
		}

		g_Menus[g_MpPlayerNum].menumodel.partvisibility = NULL;
		g_Menus[g_MpPlayerNum].menumodel.zoom = 30;
		break;
	case MENUOP_21:
		if (!challengeIsFeatureUnlocked(mpGetBodyRequiredFeature(data->carousel.value))) {
			return 1;
		}
		break;
#if VERSION >= VERSION_NTSC_1_0
	case MENUOP_FOCUS:
		g_Menus[g_MpPlayerNum].menumodel.loaddelay = 3;
		break;
#endif
	case MENUOP_GETSELECTEDINDEX:
		data->carousel.value = mpbodynum;
		break;
	case MENUOP_SET:
	case MENUOP_CHECKPREFOCUSED:
		g_Menus[g_MpPlayerNum].menumodel.removingpiece = false;

		menuConfigureModel(&g_Menus[g_MpPlayerNum].menumodel, 0, 0, 0, 0, 0, 0, 1, MENUMODELFLAG_HASSCALE);

		g_Menus[g_MpPlayerNum].menumodel.curposx = 8.2f;
		g_Menus[g_MpPlayerNum].menumodel.newposx = 8.2f;

		g_Menus[g_MpPlayerNum].menumodel.curposy = -4.1f;
		g_Menus[g_MpPlayerNum].menumodel.newposy = -4.1f;

		g_Menus[g_MpPlayerNum].menumodel.curscale = 0.002f;

		g_Menus[g_MpPlayerNum].menumodel.curroty = -0.2f;
		g_Menus[g_MpPlayerNum].menumodel.newroty = -0.2f;

		g_Menus[g_MpPlayerNum].menumodel.rottimer60 = TICKS(60);
		g_Menus[g_MpPlayerNum].menumodel.zoomtimer60 = TICKS(120);
		g_Menus[g_MpPlayerNum].menumodel.loaddelay = 8;

#if VERSION >= VERSION_NTSC_1_0
		if (operation == MENUOP_CHECKPREFOCUSED) {
			g_Menus[g_MpPlayerNum].menumodel.loaddelay = 16;
		}
#endif

		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpCharacterBody(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_SET:
		if (g_PlayerConfigsArray[g_MpPlayerNum].base.mpheadnum < mpGetNumHeads()) {
#if VERSION >= VERSION_NTSC_1_0
			if (!data->carousel.unk04)
#endif
			{
				g_PlayerConfigsArray[g_MpPlayerNum].base.mpheadnum = mpGetMpheadnumByMpbodynum(data->carousel.value);
			}
		}
		g_PlayerConfigsArray[g_MpPlayerNum].base.mpbodynum = data->carousel.value;
		func0f17b8f0();
		break;
	case MENUOP_CHECKPREFOCUSED:
#if VERSION >= VERSION_NTSC_1_0
		mpCharacterBodyMenuHandler(operation, item, data,
				g_PlayerConfigsArray[g_MpPlayerNum].base.mpbodynum,
				g_PlayerConfigsArray[g_MpPlayerNum].base.mpheadnum, true);
#endif
		return true;
	}

	return mpCharacterBodyMenuHandler(operation, item, data,
			g_PlayerConfigsArray[g_MpPlayerNum].base.mpbodynum,
			g_PlayerConfigsArray[g_MpPlayerNum].base.mpheadnum, true);
}

MenuDialogHandlerResult menudialog0017a174(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_OPEN:
		break;
	case MENUOP_CLOSE:
		break;
	case MENUOP_TICK:
		if (g_Menus[g_MpPlayerNum].curdialog->definition == dialogdef
				&& g_Menus[g_MpPlayerNum].curdialog->focuseditem != &dialogdef->items[1]
				&& g_Menus[g_MpPlayerNum].curdialog->focuseditem != &dialogdef->items[2]) {
			union handlerdata data;
			menuhandlerMpCharacterBody(MENUOP_11, &dialogdef->items[2], &data);
		}
	}

	return 0;
}

MenuItemHandlerResult mpChallengesListHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	Gfx *gdl;
	struct menuitemrenderdata *renderdata;
	s32 challengeindex;
	s32 x;
	s32 y;
	s32 loopx;
	s32 maxplayers;
	s32 i;
	char *name;
	s32 size = 11;

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->list.value = challengeGetAutoFocusedIndex(g_MpPlayerNum);
		break;
	case MENUOP_RENDER:
		maxplayers = 4;
		gdl = data->type19.gdl;
		renderdata = data->type19.renderdata2;
		challengeindex = data->list.unk04;

		if (IS4MB()) {
			maxplayers = 2;
		}

		x = renderdata->x + 10;
		y = renderdata->y + 1;

		gdl = text0f153628(gdl);

		name = challengeGetName2(g_MpPlayerNum, challengeindex);

		gdl = textRenderProjected(gdl, &x, &y, name,
				g_CharsHandelGothicSm, g_FontHandelGothicSm, renderdata->colour,
				viGetWidth(), viGetHeight(), 0, 0);

		gdl = text0f153780(gdl);

		gDPPipeSync(gdl++);
		gDPSetTexturePersp(gdl++, G_TP_NONE);
		gDPSetAlphaCompare(gdl++, G_AC_NONE);
		gDPSetTextureLOD(gdl++, G_TL_TILE);
		gDPSetTextureConvert(gdl++, G_TC_FILT);

		texSelect(&gdl, &g_TexGeneralConfigs[35], 2, 0, 2, 1, NULL);

		gDPSetCycleType(gdl++, G_CYC_1CYCLE);
		gDPSetTextureFilter(gdl++, G_TF_POINT);

		for (i = 0, loopx = 10; i < maxplayers; i++) {
#if VERSION >= VERSION_NTSC_1_0
			if (challengeIsCompletedByPlayerWithNumPlayers2(g_MpPlayerNum, challengeindex, i + 1)) {
				gDPSetEnvColorViaWord(gdl++, 0xb2efff00 | (renderdata->colour & 0xff) * 255 / 256);
			} else {
				gDPSetEnvColorViaWord(gdl++, 0x30407000 | (renderdata->colour & 0xff) * 255 / 256);
			}
#else
			if (challengeIsCompletedByPlayerWithNumPlayers2(g_MpPlayerNum, challengeindex, i + 1)) {
				gDPSetEnvColorViaWord(gdl++, 0xb2efffff);
			} else {
				gDPSetEnvColorViaWord(gdl++, 0x304070ff);
			}
#endif

			gDPSetCombineLERP(gdl++,
					TEXEL0, 0, ENVIRONMENT, 0,
					TEXEL0, 0, ENVIRONMENT, 0,
					TEXEL0, 0, ENVIRONMENT, 0,
					TEXEL0, 0, ENVIRONMENT, 0);

			gSPTextureRectangle(gdl++,
					((renderdata->x + loopx) << 2) * g_ScaleX,
					(renderdata->y + size) << 2,
					((renderdata->x + size + loopx) << 2) * g_ScaleX,
					(renderdata->y + size * 2) << 2,
					G_TX_RENDERTILE,
					0, 0x0160, 0x0400 / g_ScaleX, 0xfc00);

			loopx += 13;
		}

		return (uintptr_t) gdl;
	case MENUOP_GETOPTIONHEIGHT:
		data->list.value = 26;
		break;
	}

	return 0;
}

const char var7f1b7ea8[] = "Menu99 -> Calling Camera Module Start\n";
const char var7f1b7ed0[] = "Menu99 -> Calling Camera Module Finish\n";

char *mpMenuTextKills(struct menuitem *item)
{ \
	sprintf(g_StringPointer, "%d\n", g_PlayerConfigsArray[g_MpPlayerNum].kills);
	return g_StringPointer;
}

char *mpMenuTextDeaths(struct menuitem *item)
{ \
	sprintf(g_StringPointer, "%d\n", g_PlayerConfigsArray[g_MpPlayerNum].deaths);
	return g_StringPointer;
}

char *mpMenuTextGamesPlayed(struct menuitem *item)
{ \
	sprintf(g_StringPointer, "%d\n", g_PlayerConfigsArray[g_MpPlayerNum].gamesplayed);
	return g_StringPointer;
}

char *mpMenuTextGamesWon(struct menuitem *item)
{ \
	sprintf(g_StringPointer, "%d\n", g_PlayerConfigsArray[g_MpPlayerNum].gameswon);
	return g_StringPointer;
}

char *mpMenuTextGamesLost(struct menuitem *item)
{ \
	sprintf(g_StringPointer, "%d\n", g_PlayerConfigsArray[g_MpPlayerNum].gameslost);
	return g_StringPointer;
}

char *mpMenuTextHeadShots(struct menuitem *item)
{ \
	sprintf(g_StringPointer, "%d\n", g_PlayerConfigsArray[g_MpPlayerNum].headshots);
	return g_StringPointer;
}

char *mpMenuTextMedalAccuracy(struct menuitem *item)
{ \
	sprintf(g_StringPointer, "%d\n", g_PlayerConfigsArray[g_MpPlayerNum].accuracymedals);
	return g_StringPointer;
}

char *mpMenuTextMedalHeadShot(struct menuitem *item)
{ \
	sprintf(g_StringPointer, "%d\n", g_PlayerConfigsArray[g_MpPlayerNum].headshotmedals);
	return g_StringPointer;
}

char *mpMenuTextMedalKillMaster(struct menuitem *item)
{ \
	sprintf(g_StringPointer, "%d\n", g_PlayerConfigsArray[g_MpPlayerNum].killmastermedals);
	return g_StringPointer;
}

char *mpMenuTextMedalSurvivor(struct menuitem *item)
{ \
	sprintf(g_StringPointer, "%d\n", g_PlayerConfigsArray[g_MpPlayerNum].survivormedals);
	return g_StringPointer;
}

char *mpMenuTextAmmoUsed(struct menuitem *item)
{
	s32 value = g_PlayerConfigsArray[g_MpPlayerNum].ammoused;

	if (value > 100000) {
		value = value / 1000;

		if (value > 100000) {
			value = value / 1000;
			sprintf(g_StringPointer, "%dM\n", value);
		} else {
			sprintf(g_StringPointer, "%dK\n", value);
		}
	} else {
		sprintf(g_StringPointer, "%d\n", value);
	}

	return g_StringPointer;
}

char *mpMenuTextDistance(struct menuitem *item)
{
	sprintf(g_StringPointer, "%s%s%.1fkm\n", "", "", g_PlayerConfigsArray[g_MpPlayerNum].distance / 10.0f);
	return g_StringPointer;
}

char *mpMenuTextTime(struct menuitem *item)
{
	u32 raw = g_PlayerConfigsArray[g_MpPlayerNum].time;
	s32 secs = raw % 60;
	s32 hours;
	s32 days;

	if (raw == 0) {
		return "--:--\n";
	}

	if (raw >= 0x7fffffff) {
		return "==:==\n";
	}

	raw = raw / 60;
	hours = raw / 60;
	days = hours / 24;

	if (days == 0) {
		sprintf(g_StringPointer, "%d:%02d.%02d", hours % 24, raw % 60, secs);
	} else {
		sprintf(g_StringPointer, "%d:%02d:%02d", days, hours % 24, raw % 60);
	}

	return g_StringPointer;
}

char *mpMenuTextAccuracy(struct menuitem *item)
{
#if VERSION < VERSION_NTSC_1_0
	if (g_PlayerConfigsArray[g_MpPlayerNum].gamesplayed < 8) {
		return "-\n";
	}
#endif

	sprintf(g_StringPointer, "%s%s%.1f%%", "", "", g_PlayerConfigsArray[g_MpPlayerNum].accuracy / 10.0f);
	return g_StringPointer;
}

void mpFormatDamageValue(char *dst, f32 damage)
{
#if VERSION >= VERSION_NTSC_1_0
	if (damage < 1000) {
		sprintf(dst, "%s%s%.1f", "", "", damage);
	} else if (damage < 10000) {
		sprintf(dst, "%s%s%.0f", "", "", damage);
	} else if (damage < 100000) {
		damage = damage / 1000;
		sprintf(dst, "%s%s%.1fK", "", "", damage);
	} else if (damage < 1000000) {
		damage = damage / 1000;
		sprintf(dst, "%s%s%.0fK", "", "", damage);
	} else if (damage < 10000000) {
		damage = damage / 1000;
		damage = damage / 1000;
		sprintf(dst, "%s%s%.1fM", "", "", damage);
	} else {
		damage = damage / 1000;
		damage = damage / 1000;
		sprintf(dst, "%s%s%.0fM", "", "", damage);
	}
#else
	if (damage > 100000) {
		damage = damage / 1000;
		sprintf(dst, "%s%s%.1fKL", "", "", damage);
	} else {
		sprintf(dst, "%s%s%.1fL", "", "", damage);
	}
#endif
}

// Both totals are kept in tenths of a health bar - ten per whole life - and
// the lifetime records on the profile page displayed those tenths as bars,
// three kills reading "3.0". The in-match panel shows weapon-damage units
// (the engine's scale, eight to a bar), so these rows convert the same way:
// a tenth of a bar is 0.8 of a weapon-damage unit. The saved field is
// untouched - this is the same number in the friendlier unit.
char *mpMenuTextPainReceived(struct menuitem *item)
{
	mpFormatDamageValue(g_StringPointer, g_PlayerConfigsArray[g_MpPlayerNum].painreceived * 0.8f);
	return g_StringPointer;
}

char *mpMenuTextDamageDealt(struct menuitem *item)
{
	mpFormatDamageValue(g_StringPointer, g_PlayerConfigsArray[g_MpPlayerNum].damagedealt * 0.8f);
	return g_StringPointer;
}

MenuItemHandlerResult mpMedalMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_RENDER) {
		Gfx *gdl = data->type19.gdl;
		struct menuitemrenderdata *renderdata = data->type19.renderdata2;
		u32 colour;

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

		switch (item->param) {
		case 0: // KillMaster - red
			colour = 0xff7f7fff;
			break;
		case 1: // Headshot - yellow
			colour = 0xbfbf00ff;
			break;
		case 2: // Accuracy - green
			colour = 0x00ff00ff;
			break;
		case 3: // Survivor - blue
			colour = 0x00bfbfff;
			break;
		}

#if VERSION >= VERSION_NTSC_1_0
		colour = (colour & 0xffffff00) | (colour & 0xff) * (renderdata->colour & 0xff) >> 8;
#endif

		gDPSetEnvColorViaWord(gdl++, colour);

		gDPSetCombineLERP(gdl++,
				TEXEL0, 0, ENVIRONMENT, 0,
				TEXEL0, 0, ENVIRONMENT, 0,
				TEXEL0, 0, ENVIRONMENT, 0,
				TEXEL0, 0, ENVIRONMENT, 0);

		gSPTextureRectangle(gdl++,
				((renderdata->x + 9) << 2) * g_ScaleX, renderdata->y << 2,
				((renderdata->x + 20) << 2) * g_ScaleX, (renderdata->y + 11) << 2,
				G_TX_RENDERTILE, 0, 0x0160, 1024 / g_ScaleX, -1024);

		return (uintptr_t) gdl;
	}

	return 0;
}

char *mpMenuTitleStatsForPlayerName(struct menudialogdef *dialogdef)
{
	// "Stats for %s"
	sprintf(g_StringPointer, langGet(L_MPMENU_145), g_PlayerConfigsArray[g_MpPlayerNum].base.name);
	return g_StringPointer;
}

MenuItemHandlerResult menuhandlerMpUsernamePassword(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKHIDDEN) {
		if (g_PlayerConfigsArray[g_MpPlayerNum].title != MPPLAYERTITLE_PERFECT) {
			return true;
		}
	}

	return 0;
}

struct menuitem g_MpSavePlayerMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING,
		L_MPMENU_191, // "Your player file is always saved automatically."
		0,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING,
		L_MPMENU_192, // "Save a copy now?"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_193, // "No"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		0,
		L_MPMENU_194, // "Yes"
		0,
		menuhandlerMpConfirmSaveChr,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpSavePlayerMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_190, // "Confirm"
	g_MpSavePlayerMenuItems,
	NULL,
	0,
	NULL,
};

struct menuitem g_MpSaveSetupNameMenuItems[] = {
#if VERSION != VERSION_JPN_FINAL
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t)"Enter the setup name:\n",
		0,
		NULL,
	},
#endif
	{
		MENUITEMTYPE_KEYBOARD,
		MPSETUP_MAXNAME,
		0,
		0,
		1,
		menuhandlerMpSetupName,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpSaveSetupNameMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_188, // "Game File Name"
	g_MpSaveSetupNameMenuItems,
	NULL,
	0,
	NULL,
};

struct menuitem g_MpSaveSetupExistsMenuItems[] = {
#if VERSION >= VERSION_NTSC_1_0
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_SMALLFONT,
		L_MPWEAPONS_230, // "Name:"
		(uintptr_t)&mpMenuTextSetupName,
		NULL,
	},
	{
		MENUITEMTYPE_SEPARATOR,
		0,
		0,
		0,
		0,
		NULL,
	},
#endif
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Save over your\noriginal setup?\n",
		0,
		NULL,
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
		0,
		L_MPMENU_185, // "Save Over Original"
		0,
		menuhandlerMpSaveSetupOverwrite,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		0,
		L_MPMENU_186, // "Save Copy"
		0,
		menuhandlerMpSaveSetupCopy,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_187, // "Do Not Save"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpSaveSetupExistsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_183, // "Save Game Setup"
	g_MpSaveSetupExistsMenuItems,
	NULL,
	0,
	NULL,
};

#ifndef PLATFORM_N64
/**
 * The four selections the game ships with, as rules rather than as buttons.
 *
 * They were the last four rows of the checkbox list - Select Dark, Select
 * Classic, Select All, Select None - which meant four rows that set the whole
 * list and then vanished, and no way to keep what was left. The Random Weapons
 * page puts them in the same dropdown as the groups a player saves (below), so
 * one row picks the selection and the list has one meaning; these are what each
 * of them selects, spelled once.
 *
 * Dark is Perfect Dark's own rows, its Shield and its "Disabled" placeholder.
 * It used to end in a bare `i >= MPWEAPON_SHIELD`, written when Disabled was the
 * table's last row: that reaches on through GoldenEye's guns and the cheat guns,
 * so a rule called Dark switched on the guns it is named for not being (the
 * rows were invisible to the list at the time, which is how it survived).
 */
#define MPRANDOMGROUP_BUILTINS 4

static const char *const s_RandomGroupBuiltInLabels[] = {
	"Dark",
	"Classic",
	"All",
	"None",
};

static bool mpRandomGroupBuiltInBits(s32 which, s32 row)
{
	switch (which) {
	case 0:
		return (row >= MPWEAPON_NONE && row <= MPWEAPON_XRAYSCANNER)
				|| row == MPWEAPON_CLOAKINGDEVICE
				|| row == MPWEAPON_COMBATBOOST
				|| (row >= MPWEAPON_SHIELD && row < MPWEAPON_GE_FIRST);
	case 1:
		return row >= MPWEAPON_PP9I && row <= MPWEAPON_RCP45;
	case 2:
		return true;
	case 3:
		return false;
	}

	return false;
}

static void mpRandomGroupBuiltInApply(s32 which)
{
	for (s32 i = 0; i < ARRAYCOUNT(g_MpWeapons); i++) {
		g_MpWeaponSetRandomFilters[i] = mpRandomGroupBuiltInBits(which, i) ? 1 : 0;
	}
}

// The dropdown's rows are the built-ins, then the player's groups; this is what
// no group is in use reads as - the list was edited by hand
#define MPRANDOMGROUP_MANUAL (-1)

static s32 s_RandomGroup = MPRANDOMGROUP_MANUAL;

/**
 * Which row of the dropdown the curated list as it stands is.
 *
 * Asked when the page opens, so that a group applied before a restart is said to
 * be in use: the list itself comes back from the saved setup (mplayer.c) and
 * nothing remembers that a group was what wrote it. A hand-edited list matches
 * nothing and reads as manual, which is the truth rather than a lost pick.
 */
static s32 mpRandomGroupInUse(void)
{
	s32 saved = mpWeaponFiltersMatching();

	if (saved >= 0) {
		return MPRANDOMGROUP_BUILTINS + saved;
	}

	for (s32 which = 0; which < MPRANDOMGROUP_BUILTINS; which++) {
		bool same = true;

		for (s32 i = 0; i < ARRAYCOUNT(g_MpWeapons) && same; i++) {
			same = (g_MpWeaponSetRandomFilters[i] != 0) == mpRandomGroupBuiltInBits(which, i);
		}

		if (same) {
			return which;
		}
	}

	return MPRANDOMGROUP_MANUAL;
}

MenuItemHandlerResult mpSelectRandomWeaponListHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->list.value = mpGetNumWeaponOptions();
		break;
	case MENUOP_GETOPTIONTEXT:
		return (uintptr_t) gexPlusMenuTagged(mpGetWeaponLabel(data->list.value), gegunsMenuTagAtOption(data->list.value));
	case MENUOP_SET:
		{
			s32 mpweaponnum = data->list.value;
			s32 optionindex = mpweaponnum;
			s32 i;

			if (data->list.unk04 == 0) {
				for (i = 0; i <= mpweaponnum; i++) {
					if (challengeIsFeatureUnlocked(g_MpWeapons[i].unlockfeature) == 0) {
						mpweaponnum++;
					}

					optionindex = mpweaponnum;
				}

				g_MpWeaponSetRandomFilters[optionindex] = 1 - g_MpWeaponSetRandomFilters[optionindex];

				// A box ticked by hand is no longer whatever group was picked, and
				// the dropdown has to stop saying it is (mpRandomGroupInUse is what
				// the page reads again the next time it opens)
				s_RandomGroup = MPRANDOMGROUP_MANUAL;
			}
		}
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->list.value = 0x000fffff;
		break;
	case MENUOP_GETLISTITEMCHECKBOX:
		{
			s32 numweapons = mpGetNumWeaponOptions();
			s32 mpweaponnum = data->list.value;
			s32 optionindex = mpweaponnum;
			s32 i;

			if (data->list.value < numweapons) {

				for (i = 0; i <= mpweaponnum; i++) {
					if (challengeIsFeatureUnlocked(g_MpWeapons[i].unlockfeature) == 0) {
						mpweaponnum++;
					}

					optionindex = mpweaponnum;
				}

				data->list.unk04 = g_MpWeaponSetRandomFilters[optionindex];
			}
		}
		break;
	}

	return 0;
}

struct menuitem g_MpSelectRandomWeaponsMenuItems[] = {
	{
		MENUITEMTYPE_LIST,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		0x00000078,
		0x0000004d,
		mpSelectRandomWeaponListHandler,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpSelectRandomWeaponsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)"Select Weapons",
	g_MpSelectRandomWeaponsMenuItems,
	NULL,
	MENUDIALOGFLAG_LITERAL_TEXT,
	NULL,
};

/**
 * The Random Weapons page: the curated list, and the groups it can be kept as.
 *
 * Reached from the Combat Simulator's weapons page, from the same page in an
 * online room (netlobbymenu.c pushes this very dialog: handlerSetupWeapons) and
 * from Mods: Player next to Start Armed, because the list now decides what Start
 * Armed's Random hands out as well as what the "Random" set puts in the arena
 * (mpGetSpawnWeapon). One list, three doors, so the page has to make sense
 * standing on its own rather than as six rows of somebody's setup page.
 *
 * It is one level deeper than the row that opens it on purpose. The old shape
 * was a checkbox list with four buttons underneath it that set the whole list and
 * threw the result away; a selection a player built by hand could only be
 * rebuilt by hand. Buttons that set the list and a list that shows the buttons
 * cannot both live in one page without the list lying about what is in use, so
 * the buttons became the dropdown's rows and the page between says which one the
 * boxes currently spell (mpRandomGroupInUse).
 */

// Declared here because the page's self test runs above its own row's definition
MenuItemHandlerResult menuhandlerMpSelectRandomWeapons(s32 operation, struct menuitem *item, union handlerdata *data);
MenuItemHandlerResult menuhandlerMpStartArmed(s32 operation, struct menuitem *item, union handlerdata *data);
MenuItemHandlerResult menuhandlerMpAkimbo(s32 operation, struct menuitem *item, union handlerdata *data);
MenuItemHandlerResult menuhandlerMpAkimboStart(s32 operation, struct menuitem *item, union handlerdata *data);

// The pages below, declared here because their rows are written above them
extern struct menudialogdef g_MpSaveRandomGroupNameMenuDialog;
extern struct menudialogdef g_MpRemoveRandomGroupMenuDialog;
extern struct menudialogdef g_MpRandomWeaponsMenuDialog;
static MenuItemHandlerResult menuhandlerMpRandomGunsRow(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		menuPushDialog(&g_MpSelectRandomWeaponsMenuDialog);
	}

	return 0;
}

/**
 * The group dropdown: Manual, the four the game ships with, then the player's.
 *
 * Manual is a row because a dropdown cannot show "nothing" - and it is the
 * honest answer more often than it sounds: a list with a box ticked by hand is
 * not any of the named selections, and picking Manual changes nothing, which is
 * what "leave my boxes alone" has to mean from a dropdown.
 *
 * Display index is s_RandomGroup + 1, so the manual answer is the first row and
 * the arithmetic does not need a case of its own.
 */
static MenuItemHandlerResult menuhandlerMpRandomGroup(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = 1 + MPRANDOMGROUP_BUILTINS + mpWeaponFiltersNum();
		break;
	case MENUOP_GETOPTIONTEXT:
		if (data->dropdown.value == 0) {
			return (uintptr_t) "Manual";
		}

		if (data->dropdown.value <= MPRANDOMGROUP_BUILTINS) {
			return (uintptr_t) s_RandomGroupBuiltInLabels[data->dropdown.value - 1];
		}

		return (uintptr_t) mpWeaponFiltersShown(data->dropdown.value - 1 - MPRANDOMGROUP_BUILTINS);
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = s_RandomGroup != MPRANDOMGROUP_MANUAL ? s_RandomGroup + 1 : 0;
		break;
	case MENUOP_SET:
		s_RandomGroup = (s32) data->dropdown.value - 1;

		if (s_RandomGroup >= 0 && s_RandomGroup < MPRANDOMGROUP_BUILTINS) {
			mpRandomGroupBuiltInApply(s_RandomGroup);
		} else if (s_RandomGroup >= MPRANDOMGROUP_BUILTINS) {
			s32 stored = s_RandomGroup - MPRANDOMGROUP_BUILTINS;

			if (mpWeaponFiltersApply(stored) == 0) {
				// The group named guns this machine's table does not have, so the
				// list it wrote is empty - which Start Armed takes literally
				sysLogPrintf(LOG_NOTE, "menu: the random weapon group %d selected nothing here", stored);
			}
		}

		break;
	}

	return 0;
}

// What the player typed for the group, kept out of the row so an overwrite that
// went nowhere leaves their word in the field (the set name page does this:
// weapon-sets.md)
static char s_GroupNameDraft[MPSETUP_MAXNAME + 1];

static MenuItemHandlerResult menuhandlerMpSaveRandomGroupRow(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		const struct mpweaponfilterentry *entry = NULL;

		// Prefilled when a saved group is the one in use: leave the word as it
		// stands and this writes that group again, change it and both are kept.
		// A hand-edited list starts blank.
		if (s_RandomGroup >= MPRANDOMGROUP_BUILTINS) {
			entry = mpWeaponFiltersGet(s_RandomGroup - MPRANDOMGROUP_BUILTINS);
		}

		snprintf(s_GroupNameDraft, sizeof(s_GroupNameDraft), "%s", entry != NULL ? entry->name : "");

		// On top of the page that opened this one, never in its place: a keyboard
		// row cannot close the dialog it sits in, and closing the page under the
		// player is what the set name page used to do (setup.c, weapon-sets.md)
		menuPushDialog(&g_MpSaveRandomGroupNameMenuDialog);
	}

	return 0;
}

/**
 * The group name page's keyboard row.
 *
 * Only ever given MENUOP_SETTEXT - menuitem.c sends that from OK and from Start
 * and never sends MENUOP_SET to a keyboard row - and nothing here may pop the
 * page, because a pop from that operation takes the menu's frame down under
 * itself. So the page cannot ask about an overwrite and cannot close itself when
 * it has saved: it states the rule in the label under the keyboard and stays up.
 * All of that is what the weapon set's name page learned the hard way
 * (weapon-sets.md); this is the same page for the same reasons, with a different
 * store behind it.
 */
MenuItemHandlerResult menuhandlerMpSaveRandomGroupName(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETTEXT:
		snprintf(data->keyboard.string, MPSETUP_MAXNAME + 1, "%s", s_GroupNameDraft);
		break;
	case MENUOP_SETTEXT:
		{
			s32 found;

			snprintf(s_GroupNameDraft, sizeof(s_GroupNameDraft), "%s", data->keyboard.string);
			found = mpWeaponFiltersFind(s_GroupNameDraft);

			// The same line the set page has, for the same reason: reading the
			// screen got this wrong twice, so the run says what it read
			sysLogPrintf(LOG_NOTE, "menu: group name decision: typed `%s` found %d, groups %d, in use %d",
					s_GroupNameDraft, found, mpWeaponFiltersNum(), s_RandomGroup);

			if (s_GroupNameDraft[0] == '\0') {
				sysLogPrintf(LOG_NOTE, "menu: a random weapon group saved nothing");
			} else if (found >= 0) {
				mpWeaponFiltersUpdate(found);
				s_RandomGroup = MPRANDOMGROUP_BUILTINS + found;
			} else if (mpWeaponFiltersSave(s_GroupNameDraft) >= 0) {
				s_RandomGroup = MPRANDOMGROUP_BUILTINS + mpWeaponFiltersNum() - 1;
			} else {
				sysLogPrintf(LOG_NOTE, "menu: a random weapon group named `%s` saved nothing", s_GroupNameDraft);
			}
		}
		break;
	}

	return 0;
}

struct menuitem g_MpSaveRandomGroupNameMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t)"Enter the group name:\n",
		0,
		NULL,
	},
	{
		MENUITEMTYPE_KEYBOARD,
		MPSETUP_MAXNAME,
		0,
		0,
		1,
		menuhandlerMpSaveRandomGroupName,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_SMALLFONT | MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t)"Reusing a group's name\noverwrites that group.\n",
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpSaveRandomGroupNameMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)"Random Group Name",
	g_MpSaveRandomGroupNameMenuItems,
	NULL,
	MENUDIALOGFLAG_LITERAL_TEXT,
	NULL,
};

// Which group the Yes below is to delete: the row that asks knows, the row that
// answers is three rows away from it
static s32 s_GroupToDelete = MPRANDOMGROUP_MANUAL;

/**
 * The Yes of the delete confirm.
 *
 * A confirm is possible from here and was not from the name page: this is pushed
 * from a SELECTABLE row's MENUOP_SET, which can change the dialog stack, and the
 * texture pack delete has been doing exactly this since (optionsmenu.c). What
 * broke before was a keyboard row popping the page it sits in, which cannot work
 * in either direction.
 */
static MenuItemHandlerResult menuhandlerMpRemoveRandomGroupConfirm(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		const s32 deleted = s_GroupToDelete;

		if (mpWeaponFiltersDelete(deleted)) {
			sysLogPrintf(LOG_NOTE, "menu: the random weapon group %d was deleted", deleted);

			/**
			 * Every group above the one deleted moved down a row in the list, and a weapon
			 * slot that draws from a group holds its place in that list: so they are
			 * renumbered here, or a slot aiming at group 3 starts aiming at what group 4
			 * became. The slots that named the group itself keep the gun it last rolled and
			 * stop claiming it - a slot cannot draw from a list that is gone, and the arena
			 * is better off holding a gun it can name. Nothing saved is at risk: a setup and
			 * a saved set both hold the group's name, for exactly this reason (mplayer.c,
			 * mpweaponsets.c).
			 */
			for (s32 slot = 0; slot < NUM_MPWEAPONSLOTS; slot++) {
				const s32 marker = mpGetWeaponSlotGroup(slot);

				if (marker == deleted) {
					mpSetWeaponSlotGroup(slot, -1);
				} else if (marker > deleted) {
					mpSetWeaponSlotGroup(slot, marker - 1);
				}
			}

			// The list on screen stays as it was: a group going should not
			// silently re-arm anybody, and the boxes still show what they showed
			s_RandomGroup = MPRANDOMGROUP_MANUAL;
		} else {
			sysLogPrintf(LOG_NOTE, "menu: the random weapon group %d was not there to delete", deleted);
		}

		s_GroupToDelete = MPRANDOMGROUP_MANUAL;
	}

	return 0;
}

static MenuItemHandlerResult menuhandlerMpRemoveRandomGroupRow(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_CHECKDISABLED:
		// Nothing in use is one of the player's: the built-ins are the game's and
		// a hand-edited list is nobody's
		return s_RandomGroup < MPRANDOMGROUP_BUILTINS;
	case MENUOP_SET:
		s_GroupToDelete = s_RandomGroup - MPRANDOMGROUP_BUILTINS;
		menuPushDialog(&g_MpRemoveRandomGroupMenuDialog);
		break;
	}

	return 0;
}

static char s_RemoveGroupAsk[MPSETUP_MAXNAME + 32];

// The label that names what is about to be deleted. A text function, which is
// what param2 is without MENUITEMFLAG_LITERAL_TEXT - and it has to be one, since
// the group's name is not known when the table was written (optionsmenu.c says
// what happens when the flag is set on a function pointer: the menu is handed
// machine code to draw)
static char *menutextRemoveRandomGroup(struct menuitem *item)
{
	const struct mpweaponfilterentry *entry = mpWeaponFiltersGet(s_GroupToDelete);

	snprintf(s_RemoveGroupAsk, sizeof(s_RemoveGroupAsk), "Delete the group %s?\n",
			entry != NULL ? entry->name : "(gone)");

	return s_RemoveGroupAsk;
}

struct menuitem g_MpRemoveRandomGroupMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t) menutextRemoveRandomGroup,
		0,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t)"The guns it selects stay selected.\n",
		0,
		NULL,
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
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG | MENUITEMFLAG_SELECTABLE_CENTRE,
		L_OPTIONS_385, // "No"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG | MENUITEMFLAG_SELECTABLE_CENTRE,
		L_OPTIONS_386, // "Yes"
		0,
		menuhandlerMpRemoveRandomGroupConfirm,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpRemoveRandomGroupMenuDialog = {
	MENUDIALOGTYPE_DANGER,
	(uintptr_t)"Delete Random Group",
	g_MpRemoveRandomGroupMenuItems,
	NULL,
	MENUDIALOGFLAG_LITERAL_TEXT,
	NULL,
};

/**
 * The page itself.
 *
 * The group in use is re-read when it opens, which is the only moment the list
 * can be matched against the groups: it may have arrived from a saved setup, or
 * from a host's RULES, or from a checkbox pressed last week and left.
 */
static MenuDialogHandlerResult menudialogMpRandomWeapons(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	if (operation == MENUOP_OPEN) {
		s_RandomGroup = mpRandomGroupInUse();
	}

	return 0;
}

struct menuitem g_MpRandomWeaponsMenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Select guns\n",
		0,
		menuhandlerMpRandomGunsRow,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Group\n",
		0,
		menuhandlerMpRandomGroup,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Save group\n",
		0,
		menuhandlerMpSaveRandomGroupRow,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Remove group\n",
		0,
		menuhandlerMpRemoveRandomGroupRow,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpRandomWeaponsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)"Random Weapons",
	g_MpRandomWeaponsMenuItems,
	menudialogMpRandomWeapons,
	MENUDIALOGFLAG_LITERAL_TEXT,
	NULL,
};

/**
 * What the Random Weapons page has to get right, run once at startup under
 * --test-randomgroups (mpweaponfilters.c holds the store's half, mplayer.c the
 * roll's).
 *
 * Driven through the handlers rather than the screen, and only with the
 * operations the menu really sends them: MENUOP_SETTEXT on the keyboard row and
 * never MENUOP_SET (setup.c's own lesson, weapon-sets.md), and no row that would
 * push a dialog - the menu is not up here to receive one. The rows that push are
 * covered by their other half instead: the confirm's Yes is called directly, with
 * the stash the asking row would have left in it.
 */
void mpRandomGroupMenuSelfTest(void)
{
	union handlerdata d;
	struct menuitem item;
	char typed[MPSETUP_MAXNAME + 1];
	s32 checks = 0;
	s32 failed = 0;
	s32 stored;
	s32 i;
	u8 save[NUM_MPWEAPONS];

	memset(&item, 0, sizeof(item));

	for (i = 0; i < NUM_MPWEAPONS; i++) {
		save[i] = g_MpWeaponSetRandomFilters[i];
	}

	// 1. The dropdown's rows are the built-ins, and they differ
	memset(&d, 0, sizeof(d));
	d.dropdown.value = 2; // 0 is Manual, so this is Classic
	menuhandlerMpRandomGroup(MENUOP_SET, NULL, &d);

	{
		bool classic = true;

		for (i = 0; i < ARRAYCOUNT(g_MpWeapons); i++) {
			classic = classic && (g_MpWeaponSetRandomFilters[i] != 0) == (i >= MPWEAPON_PP9I && i <= MPWEAPON_RCP45);
		}

		checks++;
		if (classic) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   the dropdown's Classic row selects Classic");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL the dropdown's Classic row selected something else");
			failed++;
		}
	}

	memset(&d, 0, sizeof(d));
	d.dropdown.value = 1; // Dark
	menuhandlerMpRandomGroup(MENUOP_SET, NULL, &d);

	{
		bool dark = true;
		bool noGe = true;

		for (i = 0; i < ARRAYCOUNT(g_MpWeapons); i++) {
			dark = dark && (g_MpWeaponSetRandomFilters[i] != 0) == mpRandomGroupBuiltInBits(0, i);

			if (i >= MPWEAPON_GE_FIRST && g_MpWeaponSetRandomFilters[i]) {
				noGe = false;
			}
		}

		checks++;
		if (dark) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   Dark and Classic are different selections");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL Dark did not select what the rule says");
			failed++;
		}

		// The preset's old tail ran on through GoldenEye's rows; a group called
		// Dark must not switch them on (setup.c's comment says why it did)
		checks++;
		if (noGe) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   Dark selects no GoldenEye row");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL Dark selected a GoldenEye row");
			failed++;
		}
	}

	// 2. What the dropdown says, row by row
	memset(&d, 0, sizeof(d));
	d.dropdown.value = 0;

	checks++;
	if (strcmp((char *) (uintptr_t) menuhandlerMpRandomGroup(MENUOP_GETOPTIONTEXT, NULL, &d), "Manual") == 0) {
		sysLogPrintf(LOG_NOTE, "randomgroups test: ok   the dropdown's first row is Manual");
	} else {
		sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL the dropdown's first row is not Manual");
		failed++;
	}

	// 3. Saving what is on screen, through the keyboard row's own operation.
	// keyboard.string is the buffer the menu owns and the row writes back into on
	// MENUOP_GETTEXT, so the test lends it one of its own rather than pointing it
	// at a literal
	snprintf(typed, sizeof(typed), "%s", "Test Guns");
	memset(&d, 0, sizeof(d));
	d.keyboard.string = typed;
	menuhandlerMpSaveRandomGroupName(MENUOP_SETTEXT, &item, &d);

	stored = mpWeaponFiltersFind("Test Guns");

	checks++;
	if (stored >= 0) {
		sysLogPrintf(LOG_NOTE, "randomgroups test: ok   the name page saves the list as a group");
	} else {
		sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL the name page saved no group");
		failed++;
	}

	if (stored >= 0) {
		memset(&d, 0, sizeof(d));
		d.dropdown.value = 1 + MPRANDOMGROUP_BUILTINS + stored;
		menuhandlerMpRandomGroup(MENUOP_SET, NULL, &d);

		{
			const char *shown = (const char *) (uintptr_t) menuhandlerMpRandomGroup(MENUOP_GETOPTIONTEXT, NULL, &d);

			checks++;
			if (shown != NULL && strcmp(shown, "RX: Test Guns") == 0) {
				sysLogPrintf(LOG_NOTE, "randomgroups test: ok   the page marks a saved group as RX:");
			} else {
				sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL the page shows the group as `%s`",
						shown != NULL ? shown : "(null)");
				failed++;
			}
		}

		// 4. Remove: dead for the game's own selections, live for the player's
		memset(&d, 0, sizeof(d));
		d.dropdown.value = 1;
		menuhandlerMpRandomGroup(MENUOP_SET, NULL, &d);

		memset(&d, 0, sizeof(d));

		checks++;
		if (menuhandlerMpRemoveRandomGroupRow(MENUOP_CHECKDISABLED, NULL, &d) != 0) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   Remove is dead while a built-in is in use");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL Remove is live while a built-in is in use");
			failed++;
		}

		memset(&d, 0, sizeof(d));
		d.dropdown.value = 1 + MPRANDOMGROUP_BUILTINS + stored;
		menuhandlerMpRandomGroup(MENUOP_SET, NULL, &d);

		memset(&d, 0, sizeof(d));

		checks++;
		if (menuhandlerMpRemoveRandomGroupRow(MENUOP_CHECKDISABLED, NULL, &d) == 0) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   Remove is live while the player's own is in use");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL Remove is dead while the player's own is in use");
			failed++;
		}

		// 5. The confirm's Yes deletes the group the asking row stashed - and the
		// list the player was looking at stays as it was
		s_GroupToDelete = stored;
		memset(&d, 0, sizeof(d));
		menuhandlerMpRemoveRandomGroupConfirm(MENUOP_SET, NULL, &d);

		checks++;
		if (mpWeaponFiltersFind("Test Guns") < 0) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   the confirm's Yes deletes that group");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL the confirm's Yes left the group saved");
			failed++;
		}
	}

	// 6. A box ticked by hand is not a group any more
	memset(&d, 0, sizeof(d));
	d.dropdown.value = 3; // All: every row, so the one below has something to take off
	menuhandlerMpRandomGroup(MENUOP_SET, NULL, &d);

	memset(&d, 0, sizeof(d));
	d.list.value = 0;
	d.list.unk04 = 0;
	mpSelectRandomWeaponListHandler(MENUOP_SET, NULL, &d);

	{
		memset(&d, 0, sizeof(d));
		d.dropdown.value = 0;
		menuhandlerMpRandomGroup(MENUOP_GETSELECTEDINDEX, NULL, &d);

		checks++;
		if (d.dropdown.value == 0) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   ticking a box leaves no group in use");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL ticking a box left group %d in use", (s32) d.dropdown.value);
			failed++;
		}
	}

	/**
	 * 7. A weapon slot's own dropdown: the groups are rows under the guns, picking one
	 * makes the slot random, and the closed row names it.
	 *
	 * The dropdown shows the text of the option it is sitting on, so the last check is
	 * the one that says what the player sees: a slot that got a group out of the list
	 * must read back as that group's row, or the row would name a gun the arena is not
	 * holding.
	 */
	{
		s32 slotkeep[NUM_MPWEAPONSLOTS];
		s32 numguns = mpGetNumWeaponOptions();
		s32 low;
		s32 high;

		for (i = 0; i < NUM_MPWEAPONSLOTS; i++) {
			slotkeep[i] = g_MpSetup.weapons[i];
		}

		memset(&d, 0, sizeof(d));
		d.dropdown.value = 3; // All, so the group below has something to hold
		menuhandlerMpRandomGroup(MENUOP_SET, NULL, &d);

		if (mpWeaponFiltersFind("Slot Page") < 0) {
			mpWeaponFiltersSave("Slot Page");
		}

		memset(&item, 0, sizeof(item));
		item.param3 = 0;
		memset(&d, 0, sizeof(d));
		menuhandlerMpWeaponSlot(MENUOP_GETOPTIONCOUNT, &item, &d);

		checks++;
		if (d.dropdown.value == numguns + mpWeaponFiltersNum() && mpWeaponFiltersNum() > 0) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   a weapon slot offers its group below its guns (%d guns, %d groups)",
					numguns, mpWeaponFiltersNum());
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL a weapon slot offered %d rows, not %d guns plus %d groups",
					d.dropdown.value, numguns, mpWeaponFiltersNum());
			failed++;
		}

		{
			const s32 group = mpWeaponFiltersFind("Slot Page");
			const char *text;

			memset(&d, 0, sizeof(d));
			d.dropdown.value = numguns + group;
			text = (const char *) (uintptr_t) menuhandlerMpWeaponSlot(MENUOP_GETOPTIONTEXT, &item, &d);

			checks++;
			if (text != NULL && text[0] == 'R' && text[1] == 'X' && text[2] == ':') {
				sysLogPrintf(LOG_NOTE, "randomgroups test: ok   a group is marked in a weapon slot's list: %s", text);
			} else {
				sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL a group's row in a weapon slot's list reads `%s`",
						text != NULL ? text : "(nothing)");
				failed++;
			}

			memset(&d, 0, sizeof(d));
			d.dropdown.value = numguns + group;
			menuhandlerMpWeaponSlot(MENUOP_SET, &item, &d);

			memset(&d, 0, sizeof(d));
			menuhandlerMpWeaponSlot(MENUOP_GETSELECTEDINDEX, &item, &d);

			checks++;
			if (mpGetWeaponSlotGroup(0) == group && d.dropdown.value == numguns + group
					&& g_MpSetup.weapons[0] < NUM_MPWEAPONS) {
				sysLogPrintf(LOG_NOTE, "randomgroups test: ok   picking a group makes the slot random and the row names it");
			} else {
				sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL picking a group left marker %d, the row on %d, the slot on row %d",
						mpGetWeaponSlotGroup(0), d.dropdown.value, g_MpSetup.weapons[0]);
				failed++;
			}

			// A gun picked after that is a plain slot again
			memset(&d, 0, sizeof(d));
			d.dropdown.value = 0;
			menuhandlerMpWeaponSlot(MENUOP_SET, &item, &d);

			checks++;
			if (mpGetWeaponSlotGroup(0) == -1) {
				sysLogPrintf(LOG_NOTE, "randomgroups test: ok   picking a gun after a group leaves the slot plain");
			} else {
				sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL picking a gun after a group left the slot claiming one");
				failed++;
			}
		}

		/**
		 * 8. Deleting a group renumbers the slots that were drawing from the ones above
		 * it, and retires the one that named the group itself. The saved files hold
		 * names, so they are safe; these markers are the only place the numbers live.
		 */
		for (i = 0; i < NUM_MPWEAPONS; i++) {
			g_MpWeaponSetRandomFilters[i] = i % 3; // two selections that differ
		}

		if (mpWeaponFiltersFind("Renumber low") < 0) {
			mpWeaponFiltersSave("Renumber low");
		}

		g_MpWeaponSetRandomFilters[0] = 0;

		if (mpWeaponFiltersFind("Renumber high") < 0) {
			mpWeaponFiltersSave("Renumber high");
		}

		low = mpWeaponFiltersFind("Renumber low");
		high = mpWeaponFiltersFind("Renumber high");
		mpSetWeaponSlotRandom(1, high);

		s_GroupToDelete = low;
		memset(&d, 0, sizeof(d));
		menuhandlerMpRemoveRandomGroupConfirm(MENUOP_SET, NULL, &d);

		checks++;
		if (high > low && mpGetWeaponSlotGroup(1) == mpWeaponFiltersFind("Renumber high")) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   deleting a group moves the slots that drew from those above it");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL deleting a group left a slot on %d, where its group is now %d",
					mpGetWeaponSlotGroup(1), mpWeaponFiltersFind("Renumber high"));
			failed++;
		}

		mpSetWeaponSlotRandom(1, mpWeaponFiltersFind("Renumber high"));

		s_GroupToDelete = mpWeaponFiltersFind("Renumber high");
		memset(&d, 0, sizeof(d));
		menuhandlerMpRemoveRandomGroupConfirm(MENUOP_SET, NULL, &d);

		checks++;
		if (mpGetWeaponSlotGroup(1) == -1 && g_MpSetup.weapons[1] < NUM_MPWEAPONS) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   deleting the group a slot draws from leaves it a plain gun");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL deleting the group a slot drew from left it on marker %d",
					mpGetWeaponSlotGroup(1));
			failed++;
		}

		mpWeaponFiltersDelete(mpWeaponFiltersFind("Renumber low"));
		mpWeaponFiltersDelete(mpWeaponFiltersFind("Slot Page"));
		mpClearWeaponSlotGroups();

		for (i = 0; i < NUM_MPWEAPONSLOTS; i++) {
			g_MpSetup.weapons[i] = (u8) slotkeep[i];
		}
	}

	/**
	 * When the row is on the page at all.
	 *
	 * Either reader of the list brings it out. The weapons page carries the Start
	 * Armed row as well as the six slots (menuhandlerMpStartArmed), and that roll
	 * reads this same list (mpGetSpawnWeapon), so a player who set it to Random can
	 * see what it will draw from without leaving the page to find out - which the
	 * row used to hide, being written when the list only fed the arena's six slots.
	 */
	{
		s32 setkeep = g_MpWeaponSetNum;
		s32 armedkeep = g_ModOptions.spawnweapon;
		bool hiddenNeither;
		bool hiddenArmed;
		bool hiddenSet;

		memset(&d, 0, sizeof(d));

		g_MpWeaponSetNum = WEAPONSET_CUSTOM;
		g_ModOptions.spawnweapon = SPAWNWEAPON_OFF;
		hiddenNeither = menuhandlerMpSelectRandomWeapons(MENUOP_CHECKHIDDEN, &item, &d) != 0;

		g_MpWeaponSetNum = WEAPONSET_CUSTOM;
		g_ModOptions.spawnweapon = SPAWNWEAPON_RANDOM;
		hiddenArmed = menuhandlerMpSelectRandomWeapons(MENUOP_CHECKHIDDEN, &item, &d) != 0;

		g_MpWeaponSetNum = WEAPONSET_RANDOM;
		g_ModOptions.spawnweapon = SPAWNWEAPON_OFF;
		hiddenSet = menuhandlerMpSelectRandomWeapons(MENUOP_CHECKHIDDEN, &item, &d) != 0;

		g_MpWeaponSetNum = setkeep;
		g_ModOptions.spawnweapon = armedkeep;

		checks++;
		if (!hiddenArmed && !hiddenSet && hiddenNeither) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   the row shows for Start Armed's Random as well as for the Random set");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL the row's visibility: armed %d set %d neither %d (want 0 0 1)",
					hiddenArmed, hiddenSet, hiddenNeither);
			failed++;
		}
	}

	/**
	 * The row that opens the page says what the list is (mpMenuTextRandomWeaponGroup).
	 *
	 * Named from the list and not from the page's dropdown state, because this is the
	 * answer a weapons page gives after a restart, with the page never opened. A saved
	 * group that spells the same selection as a built-in is the honest answer instead
	 * (mpRandomGroupInUse asks the saved groups first), so each state below starts by
	 * clearing the store of anything that already matches it.
	 *
	 * The expected text is composed the way the row composes it, so a translated build
	 * is not failed for its own words: what is being checked is which name the row
	 * picked, which is the only part that is a decision rather than a string.
	 */
	{
		char expect[MPSETUP_MAXNAME + 48];
		const char *text;
		s32 group;

		for (i = 0; i < NUM_MPWEAPONS; i++) {
			g_MpWeaponSetRandomFilters[i] = 1;
		}

		// Bounded rather than a while on the lookup: a delete that does not take
		// would otherwise spin here forever
		for (s32 attempt = 0; attempt < MPWEAPONFILTER_MAXSAVED; attempt++) {
			if ((group = mpWeaponFiltersMatching()) < 0) {
				break;
			}

			if (!mpWeaponFiltersDelete(group)) {
				break;
			}
		}

		snprintf(expect, sizeof(expect), langTr("RX Selection: %s\n"), langTr("All"));
		text = mpMenuTextRandomWeaponGroup(NULL);

		checks++;
		if (strcmp(text, expect) == 0) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   the row names the built-in the list spells, All");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL the row said \"%s\", not \"%s\"", text, expect);
			failed++;
		}

		// One box off the built-in: no group's, so the row says so
		g_MpWeaponSetRandomFilters[0] = 0;

		snprintf(expect, sizeof(expect), langTr("RX Selection: %s\n"), langTr("Manual"));
		text = mpMenuTextRandomWeaponGroup(NULL);

		checks++;
		if (strcmp(text, expect) == 0) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   a hand-edited list reads as Manual on the row");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL a hand-edited list read as \"%s\", not \"%s\"", text, expect);
			failed++;
		}

		// And a saved group keeps its own name on the row - the "RX: " in front of it
		// is the store's, and is what says the name is one of these rather than a gun's
		g_MpWeaponSetRandomFilters[0] = 1;
		group = mpWeaponFiltersSave("Row test");

		snprintf(expect, sizeof(expect), langTr("RX Selection: %s\n"),
				group >= 0 ? mpWeaponFiltersShown(group) : "?");
		text = mpMenuTextRandomWeaponGroup(NULL);

		checks++;
		if (group >= 0 && strcmp(text, expect) == 0) {
			sysLogPrintf(LOG_NOTE, "randomgroups test: ok   the row names the saved group as RX: Row test");
		} else {
			sysLogPrintf(LOG_NOTE, "randomgroups test: FAIL the row said \"%s\", not \"%s\" (saved %d)", text, expect, group);
			failed++;
		}

		if (group >= 0) {
			mpWeaponFiltersDelete(group);
		}
	}

	for (i = 0; i < NUM_MPWEAPONS; i++) {
		g_MpWeaponSetRandomFilters[i] = save[i];
	}

	s_RandomGroup = mpRandomGroupInUse();

	if (failed == 0) {
		sysLogPrintf(LOG_NOTE, "randomgroups test: all %d page checks as expected", checks);
	} else {
		sysLogPrintf(LOG_NOTE, "randomgroups test: %d of %d page checks as expected: %d FAILED",
				checks - failed, checks, failed);
	}
}

/**
 * What a Start Armed spawn is handed, and how many of it (--test-startarmed).
 *
 * Two settings make the four ways to start armed: Start Armed says which gun -
 * the first slot's, or a fresh roll each spawn - and Akimbo Start? says whether
 * it comes twice, so the pair is not baked into the option list. Fiesta is the
 * option that fills the reserve; either First option starts with the arena's
 * hand-out and one crate of it, and leaves the rest on the map (the three mines
 * are the hand-out alone, because doubling them lands on their carrying limit).
 *
 * The tick's row hides when Start Armed is Off, and hiding it must not change
 * its value: a mission's own starting gun is doubled by that same key while the
 * row is nowhere to be seen (playerSpawnWeapons).
 *
 * The ammunition checks are of the rule and not of a table read back. Asked
 * the lazy way - is the answer within the carrying limit - a helper that just
 * returned the capacity for every row would pass, which is the same trap
 * mpRandomSlotSelfTest's numunoffered guard exists for.
 *
 * Mods: Player's copy of the tick row (optionsmenu.c) is not driven from here:
 * it is static in the port's file, and both rows answer the one predicate
 * modSpawnAkimboRowHidden(), so what is asserted is that predicate.
 */
void mpStartArmedSelfTest(void)
{
	const s32 armedkeep = g_ModOptions.spawnweapon;
	const s32 akimbokeep = g_ModOptions.akimbo;
	const s32 startkeep = g_ModOptions.spawnakimbo;
	struct menuitem item;
	union handlerdata d;
	s32 gunrow = -1;
	s32 checks = 0;
	s32 failed = 0;
	s32 i;

	memset(&item, 0, sizeof(item));
	memset(&d, 0, sizeof(d));

	for (i = 0; i < (s32) ARRAYCOUNT(g_MpWeapons); i++) {
		if (modCanAkimbo(g_MpWeapons[i].weaponnum)) {
			gunrow = i;
			break;
		}
	}

	if (gunrow < 0) {
		sysLogPrintf(LOG_NOTE, "startarmed test: FAIL the weapon table offers no gun that pairs: nothing to test");
		return;
	}

	/**
	 * The row is the page's to show when there is a handed-out gun to pair, and
	 * the key outlives the row.
	 */
	{
		bool hidden[4];
		bool live;

		for (i = SPAWNWEAPON_OFF; i <= SPAWNWEAPON_LOADOUT; i++) {
			g_ModOptions.spawnweapon = i;
			hidden[i] = menuhandlerMpAkimboStart(MENUOP_CHECKHIDDEN, &item, &d) != 0;
		}

		g_ModOptions.spawnweapon = SPAWNWEAPON_OFF;
		g_ModOptions.spawnakimbo = 1;
		live = menuhandlerMpAkimboStart(MENUOP_GET, &item, &d) != 0;

		checks++;
		if (hidden[SPAWNWEAPON_OFF] && !hidden[SPAWNWEAPON_FIRST] && !hidden[SPAWNWEAPON_RANDOM]
				&& hidden[SPAWNWEAPON_LOADOUT] && live) {
			sysLogPrintf(LOG_NOTE, "startarmed test: ok   Akimbo Start? hides on Off and Loadout, keeps its value while hidden");
		} else {
			sysLogPrintf(LOG_NOTE, "startarmed test: FAIL the row's visibility: off %d first %d fiesta %d loadout %d, hidden row's value %d (want 1 0 0 1 and 1)",
					hidden[SPAWNWEAPON_OFF], hidden[SPAWNWEAPON_FIRST], hidden[SPAWNWEAPON_RANDOM],
					hidden[SPAWNWEAPON_LOADOUT], live);
			failed++;
		}
	}

	/**
	 * The decision both spawn sites ask: the Akimbo setting, the player's tick,
	 * and the gun being one that pairs at all - and Guards alone is not the
	 * players being akimbo.
	 */
	{
		bool withall;
		bool akimbooff;
		bool tickoff;
		bool guardsonly;
		bool notagun;

		g_ModOptions.spawnweapon = SPAWNWEAPON_FIRST;
		g_ModOptions.akimbo = MODAKIMBO_EVERYONE;
		g_ModOptions.spawnakimbo = 1;
		withall = modSpawnIsAkimbo(g_MpWeapons[gunrow].weaponnum);

		g_ModOptions.akimbo = MODAKIMBO_OFF;
		akimbooff = modSpawnIsAkimbo(g_MpWeapons[gunrow].weaponnum);

		g_ModOptions.akimbo = MODAKIMBO_GUARDS;
		guardsonly = modSpawnIsAkimbo(g_MpWeapons[gunrow].weaponnum);

		g_ModOptions.akimbo = MODAKIMBO_PLAYERSANDSIMS;
		g_ModOptions.spawnakimbo = 0;
		tickoff = modSpawnIsAkimbo(g_MpWeapons[gunrow].weaponnum);

		g_ModOptions.spawnakimbo = 1;
		notagun = modSpawnIsAkimbo(WEAPON_NONE);

		checks++;
		if (withall && !akimbooff && !tickoff && !guardsonly && !notagun) {
			sysLogPrintf(LOG_NOTE, "startarmed test: ok   the pair follows Akimbo, the tick and the gun, and Guards alone is not the players");
		} else {
			sysLogPrintf(LOG_NOTE, "startarmed test: FAIL the pair: all %d akimbo off %d tick off %d guards only %d not a gun %d (want 1 0 0 0 0)",
					withall, akimbooff, tickoff, guardsonly, notagun);
			failed++;
		}
	}

	/**
	 * Four combinations, both halves of them, through the two functions the spawn
	 * sites call.
	 */
	{
		static const s32 armeds[] = { SPAWNWEAPON_FIRST, SPAWNWEAPON_FIRST, SPAWNWEAPON_RANDOM, SPAWNWEAPON_RANDOM,
				SPAWNWEAPON_LOADOUT, SPAWNWEAPON_LOADOUT };
		static const s32 ticks[] = { 0, 1, 0, 1, 0, 1 };
		s32 wrong = 0;

		g_ModOptions.akimbo = MODAKIMBO_EVERYONE;

		for (i = 0; i < (s32) ARRAYCOUNT(armeds); i++) {
			bool pair;
			bool maxed;

			g_ModOptions.spawnweapon = armeds[i];
			g_ModOptions.spawnakimbo = ticks[i];

			pair = modSpawnIsAkimbo(g_MpWeapons[gunrow].weaponnum);
			maxed = modSpawnWantsMaxAmmo();

			if (pair != (ticks[i] != 0) || maxed != (armeds[i] == SPAWNWEAPON_RANDOM || armeds[i] == SPAWNWEAPON_LOADOUT)) {
				wrong |= (1 << i);
			}
		}

		checks++;
		if (wrong == 0) {
			sysLogPrintf(LOG_NOTE, "startarmed test: ok   First and Fiesta, ticked and not, give the four pairs and the two reserves asked for");
		} else {
			sysLogPrintf(LOG_NOTE, "startarmed test: FAIL combination(s) %d of First/First-akimbo/Fiesta/Fiesta-akimbo", wrong);
			failed++;
		}
	}

	/**
	 * Every row's own ammunition type, both ways.
	 */
	{
		s32 over = 0;
		s32 notcapacity = 0;
		s32 sameside = 0;

		for (i = 0; i < (s32) ARRAYCOUNT(g_MpWeapons); i++) {
			const s32 type = g_MpWeapons[i].priammotype;
			const s32 capacity = bgunGetCapacityByAmmotype(type);
			s32 maxed;
			s32 shorthanded;

			if (type == 0) {
				continue;
			}

			maxed = bgunGetSpawnAmmoQuantity(&g_MpWeapons[i], type, true);
			shorthanded = bgunGetSpawnAmmoQuantity(&g_MpWeapons[i], type, false);

			if (shorthanded <= 0 || shorthanded > maxed) {
				over++;
			}

			if (capacity > 0 && maxed != capacity) {
				notcapacity++;
			}

			if (shorthanded != maxed) {
				sameside++;
			}
		}

		checks++;
		if (over == 0 && notcapacity == 0 && sameside > 0) {
			sysLogPrintf(LOG_NOTE, "startarmed test: ok   the reserve fills to the capacity and the hand-out sits under it for %d row(s)", sameside);
		} else {
			sysLogPrintf(LOG_NOTE, "startarmed test: FAIL the amounts: %d row(s) over or zero, %d not filled to the capacity, %d shorter than the capacity",
					over, notcapacity, sameside);
			failed++;
		}
	}

	/**
	 * The mines, by name: five in hand rather than ten, which is the difference
	 * the two First options are meant to make. Their hand-out is 5 and their
	 * carrying limit 10, so a doubled mine answers exactly what Fiesta does - and
	 * the Plastique row's doubling lands on its capacity too, which is why it is
	 * the mines this check can see rather than the detonator.
	 */
	{
		s32 mines = 0;
		s32 wrong = 0;

		for (i = 0; i < (s32) ARRAYCOUNT(g_MpWeapons); i++) {
			const s32 type = g_MpWeapons[i].priammotype;

			if (type != AMMOTYPE_TIMED_MINE && type != AMMOTYPE_PROXY_MINE && type != AMMOTYPE_REMOTE_MINE) {
				continue;
			}

			mines++;

			if (bgunGetSpawnAmmoQuantity(&g_MpWeapons[i], type, false) != g_MpWeapons[i].priammoqty) {
				wrong++;
			}

			if (bgunGetSpawnAmmoQuantity(&g_MpWeapons[i], type, true) == g_MpWeapons[i].priammoqty) {
				wrong++;
			}
		}

		checks++;
		if (mines >= 3 && wrong == 0) {
			sysLogPrintf(LOG_NOTE, "startarmed test: ok   %d mine row(s) start at the hand-out and not the doubled amount", mines);
		} else {
			sysLogPrintf(LOG_NOTE, "startarmed test: FAIL the mines: %d row(s), %d wrong",
					mines, wrong);
			failed++;
		}
	}

	/**
	 * The two dropdowns' rows, named: a rename that drops one is the kind of
	 * change nobody notices until the page offers two things it does not do.
	 */
	{
		const char *armed[4] = { "", "", "", "" };
		s32 armedcount;
		s32 akibocount;

		// GETOPTIONCOUNT answers through the union, not the return value, which is
		// how the menu reads it too; GETOPTIONTEXT answers by return
		memset(&d, 0, sizeof(d));
		menuhandlerMpStartArmed(MENUOP_GETOPTIONCOUNT, NULL, &d);
		armedcount = d.dropdown.value;

		for (i = 0; i < (s32) ARRAYCOUNT(armed) && i < armedcount; i++) {
			memset(&d, 0, sizeof(d));
			d.dropdown.value = i;
			armed[i] = (const char *) (uintptr_t) menuhandlerMpStartArmed(MENUOP_GETOPTIONTEXT, NULL, &d);
		}

		memset(&d, 0, sizeof(d));
		menuhandlerMpAkimbo(MENUOP_GETOPTIONCOUNT, NULL, &d);
		akibocount = d.dropdown.value;

		checks++;
		if (armedcount == 4 && strcmp(armed[0], "Off") == 0 && strcmp(armed[1], "First") == 0
				&& strcmp(armed[2], "Fiesta") == 0 && strcmp(armed[3], "Loadout") == 0 && akibocount == 4) {
			sysLogPrintf(LOG_NOTE, "startarmed test: ok   Start Armed offers Off, First, Fiesta and Loadout, and Akimbo its four");
		} else {
			sysLogPrintf(LOG_NOTE, "startarmed test: FAIL Start Armed offers %d row(s): %s, %s, %s, %s; Akimbo offers %d",
					armedcount, armed[0], armed[1], armed[2], armed[3], akibocount);
			failed++;
		}
	}

	g_ModOptions.spawnweapon = armedkeep;
	g_ModOptions.akimbo = akimbokeep;
	g_ModOptions.spawnakimbo = startkeep;

	if (failed == 0) {
		sysLogPrintf(LOG_NOTE, "startarmed test: all %d checks as expected", checks);
	} else {
		sysLogPrintf(LOG_NOTE, "startarmed test: %d of %d checks as expected: %d FAILED", checks - failed, checks, failed);
	}
}

/**
 * The row that opens the Random Weapons page, naming what the list is now.
 *
 * "RX Selection: All", "RX Selection: RX: Pistols", "RX Selection: Manual" - the
 * row is on two pages (the weapons page and Mods: Player) and both ask the same
 * question, so both ask this. Named from the list rather than from the page's own
 * dropdown state (`s_RandomGroup`), because the row is drawn on pages that never
 * opened the page it opens: the list is the thing that comes back from the saved
 * setup, and `mpRandomGroupInUse()` is what reads a group out of it.
 *
 * The format is the translatable key (`snprintf(buf, n, langTr("... %s\\n"), name)`,
 * languages.md), and the built-in names go through `langTr()` with it - but not a
 * saved group's: that is a name the player typed, and looking it up as a key would
 * let a translation replace somebody's group name.
 *
 * One static buffer, which is enough: the two rows want the same words, and the
 * menu keeps the pointer a text function hands it rather than a copy.
 *
 * `MENUITEMFLAG_LITERAL_TEXT` cannot stay on these rows: with it the menu code
 * translates `param2` as a string (`menuResolveParam2Text()`), and the label has to
 * be built here. Without it both the measuring pass and the draw pass call this
 * through `menuResolveText()` - see `menuhandlerMpSimulantSlot`'s rows for the same
 * shape, which put a text function in the value slot instead.
 */
char *mpMenuTextRandomWeaponGroup(struct menuitem *item)
{
	static char s_Buffer[MPSETUP_MAXNAME + 48];
	s32 group = mpRandomGroupInUse();
	const char *name;

	if (group == MPRANDOMGROUP_MANUAL) {
		name = langTr("Manual");
	} else if (group < MPRANDOMGROUP_BUILTINS) {
		name = langTr(s_RandomGroupBuiltInLabels[group]);
	} else {
		name = mpWeaponFiltersShown(group - MPRANDOMGROUP_BUILTINS);
	}

	snprintf(s_Buffer, sizeof(s_Buffer), langTr("RX Selection: %s\n"), name);

	return s_Buffer;
}

/**
 * The weapons page's row into that page.
 *
 * It used to push the checkbox list straight, which is why it only appeared while
 * a Random set was picked. The row is renamed for what it opens now, and the list
 * is a row inside it - same hidden rule, because on this page the list is what the
 * random set draws the arena's six slots from, and that is still the question this
 * page is standing on.
 *
 * It shows for either reader of the list, not just the one this page is about:
 * Start Armed's Random draws a spawn gun from the same curated list
 * (mpGetSpawnWeapon), and this page carries that row too - so a player who set
 * Start Armed to Random here, or in Mods: Player, can see what it will draw from
 * without walking off the page to find out. The other door, Mods: Player, hides
 * itself on the other half of that test (optionsmenu.c), which is where a solo or
 * co-op mission's player reaches the list from.
 */
MenuItemHandlerResult menuhandlerMpSelectRandomWeapons(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_CHECKDISABLED:
	case MENUOP_CHECKHIDDEN:
		if (g_MpWeaponSetNum == WEAPONSET_RANDOM
				|| g_MpWeaponSetNum == WEAPONSET_RANDOMFIVE
				|| modGetSpawnWeapon() == SPAWNWEAPON_RANDOM) {
			return false;
		}
		return true;
	case MENUOP_SET:
		menuPushDialog(&g_MpRandomWeaponsMenuDialog);
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpAutoRandomWeapon(s32 operation, struct menuitem *item, union handlerdata *data)
{
	static const char *labels[] = {
		"Off",
		"Start",
		"End",
	};

	switch (operation) {
	case MENUOP_CHECKDISABLED:
	case MENUOP_CHECKHIDDEN:
		if (g_MpWeaponSetNum == WEAPONSET_RANDOM
				|| g_MpWeaponSetNum == WEAPONSET_RANDOMFIVE) {
			return false;
		}
		return true;
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = ARRAYCOUNT(labels);
		break;
	case MENUOP_GETOPTIONTEXT:
		return (intptr_t)labels[data->dropdown.value];
	case MENUOP_SET:
		g_MpSetup.options &= ~(MPOPTION_AUTORANDOMWEAPON_START | MPOPTION_AUTORANDOMWEAPON_END);

		if (data->dropdown.value == AUTORANDOMWEAPON_START) {
			g_MpSetup.options |= MPOPTION_AUTORANDOMWEAPON_START;
		} else if (data->dropdown.value == AUTORANDOMWEAPON_END) {
			g_MpSetup.options |= MPOPTION_AUTORANDOMWEAPON_END;
		}
		break;
	case MENUOP_GETSELECTEDINDEX:
		if (g_MpSetup.options & MPOPTION_AUTORANDOMWEAPON_END) {
			data->dropdown.value = AUTORANDOMWEAPON_END;
		} else if (g_MpSetup.options & MPOPTION_AUTORANDOMWEAPON_START) {
			data->dropdown.value = AUTORANDOMWEAPON_START;
		} else {
			data->dropdown.value = AUTORANDOMWEAPON_OFF;
		}
		break;
	}

	return 0;
}

/**
 * A GoldenEye ROM hack's guns in Perfect Dark's Combat Simulator, on any
 * arena (Mod.CsHackGuns, gexplus.c): Off is GoldenEye's own; a hack's name
 * lists its weapon sets [GF]/[TND] where GoldenEye's were and plays its guns
 * in GoldenEye's slots. Not in GoldenEye's own Combat Simulator, whose mode
 * decides, nor where there is no hack converted or GoldenEye's guns are not
 * offered (a mod with a weapon list of its own).
 */
MenuItemHandlerResult menuhandlerMpCsHackGuns(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_CHECKHIDDEN:
		return g_GexPlusMode || modDataMpWeaponsImported() || gexPlusCsHackNumOptions() == 0
			|| g_MpWeapons[MPWEAPON_GE_FIRST].unlockfeature == MPFEATURE_NEVER;
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = 1 + gexPlusCsHackNumOptions();
		break;
	case MENUOP_GETOPTIONTEXT:
		return (intptr_t)(data->dropdown.value == 0 ? "Off" : gexPlusCsHackOptionName(data->dropdown.value));
	case MENUOP_SET:
		gexPlusCsHackOptionSet(data->dropdown.value);
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = gexPlusCsHackOptionSelected();
		break;
	}

	return 0;
}

/**
 * GoldenEye's cheat guns - the Silver PP7, the Gold PP7 and the taser - in
 * the weapon lists and three weapon sets of GoldenEye's (Mod.GePlusCheatGuns,
 * gexplus.c), shown where GoldenEye's guns are offered at all
 * (gegunsCheatGunsOffered()).
 */
MenuItemHandlerResult menuhandlerMpGeCheatGuns(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_CHECKHIDDEN:
		return !gegunsCheatGunsOffered();
	case MENUOP_GET:
		return gexPlusGetCheatGuns();
	case MENUOP_SET:
		gexPlusSetCheatGuns(data->checkbox.value);
		break;
	}

	return 0;
}


/**
 * The gun a player or simulant is holding when the match starts.
 *
 * The room rules page held this row, where it sat among the rules nobody
 * sorts by gun. It belongs beside the guns: the weapons page is the same
 * dialog online and in the Combat Simulator, so both pages get it from here.
 * The value is Mod.StartArmed, which netrules.c syncs by key, so moving the
 * row moves nothing on the wire.
 */
MenuItemHandlerResult menuhandlerMpStartArmed(s32 operation, struct menuitem *item, union handlerdata *data)
{
	// "Fiesta" rather than "Random": the page reads Random three ways already -
	// the set, the RX Selection row under it, Auto Random - and this row is the
	// one that hands out a gun rather than filling the six slots.
	static const char *opts[] = { "Off", "First", "Fiesta", "Loadout" };

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = ARRAYCOUNT(opts);
		break;
	case MENUOP_GETOPTIONTEXT:
		return (uintptr_t) opts[data->dropdown.value];
	case MENUOP_SET:
		g_ModOptions.spawnweapon = data->dropdown.value;
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = modGetSpawnWeapon();
		break;
	}

	return 0;
}

/**
 * Akimbo: who is handed two of a gun, and who may hold a pair of what they
 * pick up.
 *
 * It came off the room rules page to sit above Start Armed, the row whose
 * spawn it changes - the same move Start Armed itself made. Same value, same
 * key (netrules.c syncs Mod.Akimbo), so nothing on the wire came with it.
 */
MenuItemHandlerResult menuhandlerMpAkimbo(s32 operation, struct menuitem *item, union handlerdata *data)
{
	static const char *opts[] = { "Off", "Everyone", "Players & Sims", "Guards" };

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = ARRAYCOUNT(opts);
		break;
	case MENUOP_GETOPTIONTEXT:
		return (uintptr_t) opts[data->dropdown.value];
	case MENUOP_SET:
		g_ModOptions.akimbo = data->dropdown.value;
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = g_ModOptions.akimbo;
		break;
	}

	return 0;
}

/**
 * Falcon Punch: the unarmed punch as a lock-on lunge. Same value as the
 * checkbox in Dab's Mod Options, so no second setting or wire field is
 * needed. The Weapons page is shared by netplay and the Combat Simulator.
 */
MenuItemHandlerResult menuhandlerMpFalconPunch(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GET:
		return g_ModOptions.falconpunch;
	case MENUOP_SET:
		g_ModOptions.falconpunch = data->checkbox.value ? 1 : 0;
		break;
	}

	return 0;
}

/**
 * Melee Button: the punch on its own button (RB, or R), same value as the
 * checkbox in Dab's Mod Options. It is a control, not a match rule - every
 * machine keeps its own binds and this tickbox is the same local switch,
 * which is what the falcon's row above already does.
 */
MenuItemHandlerResult menuhandlerMpMeleeButton(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GET:
		return g_ModOptions.meleebutton;
	case MENUOP_SET:
		g_ModOptions.meleebutton = data->checkbox.value ? 1 : 0;
		break;
	}

	return 0;
}

/**
 * Akimbo Start?: whether the gun Start Armed hands out comes as a pair.
 *
 * Not the row above it: Mod.Akimbo also decides what a player may dual-wield
 * off the floor and which simulants and guards are given a pair, so the
 * spawn cannot be turned back to one gun through it. With Start Armed on Off
 * there is no handed-out gun to pair, so the row leaves the page - both pages
 * that carry it ask modSpawnAkimboRowHidden(), which the gate asserts.
 */
MenuItemHandlerResult menuhandlerMpAkimboStart(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_CHECKHIDDEN:
		return modSpawnAkimboRowHidden();
	case MENUOP_GET:
		return modGetSpawnAkimbo();
	case MENUOP_SET:
		g_ModOptions.spawnakimbo = data->checkbox.value ? 1 : 0;
		break;
	}

	return 0;
}


/**
 * "Save Custom Set": the six slots as they stand, under a name typed here.
 *
 * The store keeps the guns those rows are showing rather than the rows
 * themselves (mpweaponsets.c), so a set means the same thing with another mod
 * mounted. An empty name saves nothing, which is what the row does nothing
 * looking like.
 */
// What the player typed, and the set their last Enter collided with. No to the
// question leaves them here with their word in the field, which is the whole
// point of keeping it out of the row
static char s_SetNameDraft[MPSETUP_MAXNAME + 1];

/**
 * Putting the page's label on the set just saved.
 *
 * The number is written and nothing else: no mpSetWeaponSet, no menu refresh. This
 * runs from a keyboard row's own handler, which cannot change the dialog stack or
 * rebuild the page (weapon-sets.md), and the dropdown reads the number every frame
 * so it relabels itself - the six slots already hold what was just written.
 */
static void mpWeaponSetSelectStore(s32 index)
{
	g_MpWeaponSetNum = mpWeaponSetsFirst() + index;
}

MenuItemHandlerResult menuhandlerMpSaveCustomSet(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETTEXT:
		snprintf(data->keyboard.string, MPSETUP_MAXNAME + 1, "%s", s_SetNameDraft);
		break;
	case MENUOP_SETTEXT:
	{
		s32 found;

		// The whole decision lives here, because this is the only operation a
		// keyboard row is ever given: menuitem.c sends MENUOP_SETTEXT from OK and
		// from Start and never sends MENUOP_SET to one - whatever a MENUOP_SET case
		// in the game's own menuhandlerMpSetupName suggests. Two consequences, both
		// paid for here: the self-test drives MENUOP_SETTEXT, or it proves logic the
		// menu never reaches; and nothing here may pop the dialog, because a pop
		// from this operation takes the menu's frame down under itself
		// (weapon-sets.md)
		snprintf(s_SetNameDraft, sizeof(s_SetNameDraft), "%s", data->keyboard.string);
		found = mpWeaponSetsFind(s_SetNameDraft);

		// Every fact this decision could be wrong about, in one line, because two
		// rounds of reading the code got this wrong and the screen did not (owner
		// report, notes 84 build). Reading the bytes off a run: what was typed,
		// whether the store saw it, and what the store thought it held
		sysLogPrintf(LOG_NOTE, "menu: set name decision: typed `%s` found %d, set num %d, store %d",
				s_SetNameDraft, found, g_MpWeaponSetNum, mpWeaponSetsNum());

		for (s32 i = 0; i < mpWeaponSetsNum(); i++) {
			const struct mpweaponsetentry *e = mpWeaponSetsGet(i);

			sysLogPrintf(LOG_NOTE, "menu:   set %d `%s`", i, e != NULL ? e->name : "(null)");
		}

		if (s_SetNameDraft[0] == '\0') {
			// Nothing to name it by: leave the field as it is, which is the only
			// answer the player can act on
			sysLogPrintf(LOG_NOTE, "menu: a custom weapon set saved nothing");
		} else if (found >= 0) {
			// A name this player already used writes that set with the guns on
			// screen, and the page says as much above the keyboard. No question:
			// the store holds only this player's own sets, so the worst a name can
			// reach is a set they made themselves, and the name is the thing they
			// just typed on purpose. A name matching one of the game's own sets is
			// no different from a new one - those are not in the store, and the
			// player's set shows beside them as CX: whatever it is called.
			mpWeaponSetsUpdate(found, g_MpSetup.weapons);
			mpWeaponSetSelectStore(found);
		} else if (mpWeaponSetsSave(s_SetNameDraft, g_MpSetup.weapons) >= 0) {
			// Saved, and the page stays up: a keyboard row cannot close the dialog
			// it sits in - menuPopDialog walks the menu's layers and takes the frame
			// down under itself from here, in MENUOP_SET as much as in MENUOP_SETTEXT,
			// which the gate found by driving this very path. The game's own name
			// page leaves it up too, and Back now lands on the Weapons page rather
			// than the main menu, because this page went on top of it. Pressing OK
			// again with the same name asks about overwriting, which is the right
			// answer to that press.
			mpWeaponSetSelectStore(mpWeaponSetsNum() - 1);
		} else {
			sysLogPrintf(LOG_NOTE, "menu: a custom weapon set named `%s` saved nothing", s_SetNameDraft);
		}

		break;
	}
	}

	return 0;
}

// The name page below, declared here because its rows are written above it
extern struct menudialogdef g_MpSaveWeaponSetNameMenuDialog;

/**
 * Whether the slots are a set this player could save, or delete.
 *
 * Custom always is. One of the player's own sets is, until a slot moves away
 * from it - which is also the difference between a Save row that does
 * something and one that writes the same set out again, so that row is
 * disabled rather than hidden while the set stands as it was saved.
 */
static bool mpSaveWeaponSetRowShown(void)
{
	return g_MpWeaponSetNum == WEAPONSET_CUSTOM || mpWeaponSetsOwns(g_MpWeaponSetNum);
}

static MenuItemHandlerResult menuhandlerMpSaveSetRow(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKHIDDEN) {
		return !mpSaveWeaponSetRowShown();
	}

	if (operation == MENUOP_CHECKDISABLED) {
		return mpWeaponSetsOwns(g_MpWeaponSetNum) && !mpWeaponSetsIsDirty(g_MpWeaponSetNum);
	}

	if (operation == MENUOP_SET) {

		// The name page either way, prefilled when the set already has one: that
		// is what makes this Save (leave the word as it stands, overwrite) and
		// Save As (change it, and both sets are kept) one gesture instead of two
		// ideas the player has to already know. A fresh Custom starts blank.
		snprintf(s_SetNameDraft, sizeof(s_SetNameDraft), "%s",
				mpWeaponSetsOwns(g_MpWeaponSetNum)
					? mpWeaponSetsGet(g_MpWeaponSetNum - mpWeaponSetsFirst())->name : "");

		// On top of the Weapons page, not in its place. This used to put the page
		// down first, copied from "Save a Copy" (menuhandlerMpSaveSetupCopy), which
		// means leaving the page you were on: here it meant closing the name page
		// landed the player on the main menu with the Weapons page gone under them.
		// "Save Settings" two rows up is the right model, and pushes without
		// touching what is under it. Past menu.c's layer cap the push is refused and
		// said, which leaves the player on the Weapons page rather than anywhere
		// stranger (netplay.md)
		menuPushDialog(&g_MpSaveWeaponSetNameMenuDialog);
	}

	return 0;
}

static MenuItemHandlerResult menuhandlerMpRemoveSetRow(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKHIDDEN) {
		return !mpWeaponSetsOwns(g_MpWeaponSetNum);
	}

	if (operation == MENUOP_SET) {
		s32 index = g_MpWeaponSetNum - mpWeaponSetsFirst();

		if (mpWeaponSetsDelete(index)) {
			// The guns stay in the six slots and the name goes, which is what
			// a delete of the set being looked at has to mean: the page says
			// Custom, and Save Set comes back to give them another name.
			g_MpWeaponSetNum = WEAPONSET_CUSTOM;
		} else {
			sysLogPrintf(LOG_NOTE, "menu: the weapon set %d was not there to delete", index);
		}
	}

	return 0;
}

struct menuitem g_MpSaveWeaponSetNameMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t)"Enter the set name:\n",
		0,
		NULL,
	},
	{
		MENUITEMTYPE_KEYBOARD,
		MPSETUP_MAXNAME,
		0,
		0,
		1,
		menuhandlerMpSaveCustomSet,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_SMALLFONT | MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t)"Reusing a set's name\noverwrites that set.\n",
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpSaveWeaponSetNameMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)"Weapon Set Name",
	g_MpSaveWeaponSetNameMenuItems,
	NULL,
	MENUDIALOGFLAG_LITERAL_TEXT,
	NULL,
};


#endif

struct menuitem g_MpWeaponsMenuItems[] = {
	{
		MENUITEMTYPE_DROPDOWN,
		1,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_DROPDOWN_BELOW | MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_174, // "Set:"
		0,
		menuhandlerMpWeaponSetDropdown,
	},
#ifndef PLATFORM_N64
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"ROM Hack Guns\n",
		0,
		menuhandlerMpCsHackGuns,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		0,
		(uintptr_t)&mpMenuTextRandomWeaponGroup,
		0,
		menuhandlerMpSelectRandomWeapons,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Auto Random\n",
		0,
		menuhandlerMpAutoRandomWeapon,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Akimbo\n",
		0,
		menuhandlerMpAkimbo,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Start Armed\n",
		0,
		menuhandlerMpStartArmed,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Akimbo Start?\n",
		0,
		menuhandlerMpAkimboStart,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Falcon Punch\n",
		0,
		menuhandlerMpFalconPunch,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Melee Button\n",
		0,
		menuhandlerMpMeleeButton,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"GoldenEye Cheat Guns\n",
		0,
		menuhandlerMpGeCheatGuns,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Remove Set\n",
		0,
		menuhandlerMpRemoveSetRow,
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
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_00000002 | MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_SMALLFONT,
		L_MPMENU_175, // "Current Weapon Setup:"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW | MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_MPWEAPONSLOT,
		L_MPMENU_176, // "1:"
		0,
		menuhandlerMpWeaponSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW | MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_MPWEAPONSLOT,
		L_MPMENU_177, // "2:"
		1,
		menuhandlerMpWeaponSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW | MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_MPWEAPONSLOT,
		L_MPMENU_178, // "3:"
		2,
		menuhandlerMpWeaponSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW | MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_MPWEAPONSLOT,
		L_MPMENU_179, // "4:"
		3,
		menuhandlerMpWeaponSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW | MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_MPWEAPONSLOT,
		L_MPMENU_180, // "5:"
		4,
		menuhandlerMpWeaponSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_DROPDOWN_BELOW | MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_MPWEAPONSLOT,
		L_MPMENU_181, // "6:"
		5,
		menuhandlerMpWeaponSlot,
	},
#ifndef PLATFORM_N64
	// Under the six slots, where the set being saved is in view: the row
	// used to sit up with the set options, a long scroll from the guns it
	// saves. Remove Set stays with those options. (2026-11-29)
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Save Set\n",
		0,
		menuhandlerMpSaveSetRow,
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
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_182, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpWeaponsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_173, // "Weapons"
	g_MpWeaponsMenuItems,
	NULL,
	MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menuitem g_MpQuickTeamWeaponsMenuItems[] = {
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_DROPDOWN_BELOW | MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_174, // "Set:"
		0,
		menuhandlerMpWeaponSetDropdown,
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
		MENUITEMFLAG_00000002,
		L_MPMENU_176, // "1:"
		(uintptr_t)&mpMenuTextWeaponNameForSlot,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		1,
		MENUITEMFLAG_00000002,
		L_MPMENU_177, // "2:"
		(uintptr_t)&mpMenuTextWeaponNameForSlot,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		2,
		MENUITEMFLAG_00000002,
		L_MPMENU_178, // "3:"
		(uintptr_t)&mpMenuTextWeaponNameForSlot,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		3,
		MENUITEMFLAG_00000002,
		L_MPMENU_179, // "4:"
		(uintptr_t)&mpMenuTextWeaponNameForSlot,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		4,
		MENUITEMFLAG_00000002,
		L_MPMENU_180, // "5:"
		(uintptr_t)&mpMenuTextWeaponNameForSlot,
		NULL,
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
		L_MPMENU_182, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpQuickTeamWeaponsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_173, // "Weapons"
	g_MpQuickTeamWeaponsMenuItems,
	NULL,
	MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menuitem g_MpPlayerOptionsMenuItems[] = {
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_168, // "Highlight Pickups"
		MPDISPLAYOPTION_HIGHLIGHTPICKUPS,
		menuhandlerMpDisplayOptionCheckbox,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_169, // "Highlight Players"
		MPDISPLAYOPTION_HIGHLIGHTPLAYERS,
		menuhandlerMpDisplayOptionCheckbox,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_170, // "Highlight Teams"
		MPDISPLAYOPTION_HIGHLIGHTTEAMS,
		menuhandlerMpDisplayOptionCheckbox,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_171, // "Radar"
		MPDISPLAYOPTION_RADAR,
		menuhandlerMpDisplayOptionCheckbox,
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
		L_MPMENU_172, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpPlayerOptionsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_167, // "Options"
	g_MpPlayerOptionsMenuItems,
	NULL,
	0,
	NULL,
};

struct menuitem g_MpControlMenuItems[] = {
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		0,
		L_MPMENU_200, // "Control Style"
		0,
		menuhandlerMpControlStyle,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_201, // "Reverse Pitch"
		OPTION_FORWARDPITCH,
		menuhandlerMpControlCheckbox,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_202, // "Look Ahead"
		OPTION_LOOKAHEAD,
		menuhandlerMpControlCheckbox,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_203, // "Head Roll"
		OPTION_HEADROLL,
		menuhandlerMpControlCheckbox,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_204, // "Auto-Aim"
		OPTION_AUTOAIM,
		menuhandlerMpControlCheckbox,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		0,
		L_MPMENU_205, // "Aim Control"
		0,
		menuhandlerMpAimControl,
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
		0,
		L_MPMENU_206, // "Sight on Screen"
		OPTION_SIGHTONSCREEN,
		menuhandlerMpControlCheckbox,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_207, // "Show Target"
		OPTION_ALWAYSSHOWTARGET,
		menuhandlerMpControlCheckbox,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_208, // "Zoom Range"
		OPTION_SHOWZOOMRANGE,
		menuhandlerMpControlCheckbox,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_209, // "Ammo on Screen"
		OPTION_AMMOONSCREEN,
		menuhandlerMpControlCheckbox,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_210, // "Gun Function"
		OPTION_SHOWGUNFUNCTION,
		menuhandlerMpControlCheckbox,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		0,
		L_MPMENU_211, // "Paintball"
		OPTION_PAINTBALL,
		menuhandlerMpControlCheckbox,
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
		L_MPMENU_212, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpControlMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_199, // "Control"
	g_MpControlMenuItems,
	NULL,
	0,
	NULL,
};

struct menuitem g_MpCompletedChallengesMenuItems[] = {
	{
		MENUITEMTYPE_LIST,
		0,
		MENUITEMFLAG_LIST_CUSTOMRENDER,
		0x00000078,
		0x0000004d,
		mpChallengesListHandler,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpCompletedChallengesMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_165, // "Completed Challenges"
	g_MpCompletedChallengesMenuItems,
	NULL,
	MENUDIALOGFLAG_DISABLEITEMSCROLL | MENUDIALOGFLAG_SMOOTHSCROLLABLE,
	NULL,
};

#if VERSION >= VERSION_NTSC_1_0
char *mpMenuTextUsernamePassword(struct menuitem *item)
{
	// Phrases included here to assist people searching the code for them:
	// EnTROpIcDeCAy
	// ZeRo-Tau

	u8 username[] = {
		'E' + 9 * 1,
		'n' + 9 * 2,
		'T' + 9 * 3,
		'R' + 9 * 4,
		'O' + 9 * 5,
		'p' + 9 * 6,
		'I' + 9 * 7,
		'c' + 9 * 8,
		'D' + 9 * 9,
		'e' + 9 * 10,
		'C' + 9 * 11,
		'A' + 9 * 12,
		'y' + 9 * 13,
		'\n' + 9 * 14,
		'\0' + 9 * 15,
	};

	u8 password[] = {
		'Z' + 4 * 1,
		'e' + 4 * 2,
		'R' + 4 * 3,
		'o' + 4 * 4,
		'-' + 4 * 5,
		'T' + 4 * 6,
		'a' + 4 * 7,
		'u' + 4 * 8,
		'\n' + 4 * 9,
		'\0' + 4 * 10,
	};

	u32 stack;
	s32 i;

	if (item->param == 0) {
		for (i = 0; i < ARRAYCOUNT(username); i++) {
			g_StringPointer[i] = username[i] - i * 9 - 9;
		}
	} else {
		for (i = 0; i < ARRAYCOUNT(password); i++) {
			g_StringPointer[i] = password[i] - i * 4 - 4;
		}
	}

	return g_StringPointer;
}
#endif

struct menuitem g_MpPlayerStatsMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		0,
		L_MPMENU_146, // "Kills:"
		(uintptr_t)&mpMenuTextKills,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		0,
		L_MPMENU_147, // "Deaths:"
		(uintptr_t)&mpMenuTextDeaths,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		0,
		L_MPMENU_148, // "Accuracy:"
		(uintptr_t)&mpMenuTextAccuracy,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		0,
		L_MPMENU_149, // "Head Shots:"
		(uintptr_t)&mpMenuTextHeadShots,
		NULL,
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
		0,
		L_MPMENU_150, // "Ammo Used:"
		(uintptr_t)&mpMenuTextAmmoUsed,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		0,
		L_MPMENU_151, // "Damage Dealt:"
		(uintptr_t)&mpMenuTextDamageDealt,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		0,
		L_MPMENU_152, // "Pain Received:"
		(uintptr_t)&mpMenuTextPainReceived,
		NULL,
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
		0,
		L_MPMENU_153, // "Games Played:"
		(uintptr_t)&mpMenuTextGamesPlayed,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		0,
		L_MPMENU_154, // "Games Won:"
		(uintptr_t)&mpMenuTextGamesWon,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		0,
		L_MPMENU_155, // "Games Lost:"
		(uintptr_t)&mpMenuTextGamesLost,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		0,
		L_MPMENU_156, // "Time:"
		(uintptr_t)&mpMenuTextTime,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		0,
		L_MPMENU_157, // "Distance:"
		(uintptr_t)&mpMenuTextDistance,
		NULL,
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
		L_MPMENU_158, // "Medals Won:"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		2,
		MENUITEMFLAG_LIST_CUSTOMRENDER,
		L_MPMENU_159, // "Accuracy:"
		(uintptr_t)&mpMenuTextMedalAccuracy,
		mpMedalMenuHandler,
	},
	{
		MENUITEMTYPE_LABEL,
		1,
		MENUITEMFLAG_LIST_CUSTOMRENDER,
		L_MPMENU_160, // "Head Shot:"
		(uintptr_t)&mpMenuTextMedalHeadShot,
		mpMedalMenuHandler,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LIST_CUSTOMRENDER,
		L_MPMENU_161, // "KillMaster:"
		(uintptr_t)&mpMenuTextMedalKillMaster,
		mpMedalMenuHandler,
	},
	{
		MENUITEMTYPE_LABEL,
		3,
		MENUITEMFLAG_LIST_CUSTOMRENDER,
		L_MPMENU_162, // "Survivor:"
		(uintptr_t)&mpMenuTextMedalSurvivor,
		mpMedalMenuHandler,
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
		0,
		L_MPMENU_163, // "Your Title:"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_SELECTABLE_CENTRE,
		(uintptr_t)&mpMenuTextPlayerTitle,
		0,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_SMALLFONT,
		L_MPWEAPONS_219, // "USERNAME:"
		0,
		menuhandlerMpUsernamePassword,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_SELECTABLE_CENTRE | MENUITEMFLAG_SMALLFONT,
#if VERSION >= VERSION_NTSC_1_0
		(uintptr_t)&mpMenuTextUsernamePassword,
#else
		0x51f0,
#endif
		0,
		menuhandlerMpUsernamePassword,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_SMALLFONT,
		L_MPWEAPONS_220, // "PASSWORD:"
		0,
		menuhandlerMpUsernamePassword,
	},
	{
		MENUITEMTYPE_LABEL,
		(VERSION >= VERSION_NTSC_1_0 ? 1 : 0),
		MENUITEMFLAG_SELECTABLE_CENTRE | MENUITEMFLAG_SMALLFONT,
#if VERSION >= VERSION_NTSC_1_0
		(uintptr_t)&mpMenuTextUsernamePassword,
#else
		0x51f1,
#endif
		0,
		menuhandlerMpUsernamePassword,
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
		L_MPMENU_164, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpPlayerStatsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)&mpMenuTitleStatsForPlayerName,
	g_MpPlayerStatsMenuItems,
	NULL,
	MENUDIALOGFLAG_DISABLEITEMSCROLL | MENUDIALOGFLAG_SMOOTHSCROLLABLE,
	&g_MpCompletedChallengesMenuDialog,
};

MenuItemHandlerResult mpCharacterHeadMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data, s32 mpheadnum, bool arg4)
{
	f32 diffframe;
	s32 headnum;

	static struct modelpartvisibility visibility[] = {
		{ MODELPART_HEAD_SUNGLASSES, false },
		{ MODELPART_HEAD_EYESCLOSED, false },
		{ MODELPART_HEAD_HUDPIECE,   false },
		{ 255, false },
	};

	mpheadnum = mpHeadNumSafe(mpheadnum);

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->carousel.value = mpGetNumHeads2();
		break;
	case MENUOP_11:
#if VERSION >= VERSION_PAL_BETA
		diffframe = g_Menus[g_MpPlayerNum].menumodel.curroty + 0.01f * g_Vars.diffframe60freal;
#else
		diffframe = g_Menus[g_MpPlayerNum].menumodel.curroty + 0.01f * g_Vars.diffframe60f;
#endif

		g_Menus[g_MpPlayerNum].menumodel.newroty = diffframe;
		g_Menus[g_MpPlayerNum].menumodel.curroty = diffframe;

		if (mpheadnum < mpGetNumHeads2()) {
			headnum = mpGetHeadId(mpheadnum);

			g_Menus[g_MpPlayerNum].menumodel.newparams = MENUMODELPARAMS_SET_FILENUM(g_HeadsAndBodies[headnum].filenum);
			g_Menus[g_MpPlayerNum].menumodel.isperfecthead = false;
		} else {
			headnum = mpGetBeauHeadId(func0f14a9f8(mpheadnum - mpGetNumHeads2()));

			g_Menus[g_MpPlayerNum].menumodel.newparams = MENUMODELPARAMS_SET_FILENUM(g_HeadsAndBodies[headnum].filenum);
			g_Menus[g_MpPlayerNum].menumodel.isperfecthead = true;
			g_Menus[g_MpPlayerNum].menumodel.perfectheadnum = mpheadnum - mpGetNumHeads2();
		}

		g_Menus[g_MpPlayerNum].menumodel.zoomtimer60 = 0;
		g_Menus[g_MpPlayerNum].menumodel.partvisibility = visibility;
		g_Menus[g_MpPlayerNum].menumodel.zoom = 30;
		break;
	case MENUOP_21:
		if (!challengeIsFeatureUnlocked(mpGetHeadRequiredFeature(data->carousel.value))) {
			return 1;
		}
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->carousel.value = mpheadnum;
		break;
	case MENUOP_SET:
	case MENUOP_FOCUS:
#if VERSION >= VERSION_NTSC_1_0
		g_Menus[g_MpPlayerNum].menumodel.loaddelay = 3;
#endif

		mpGetNumHeads2();

		menuConfigureModel(&g_Menus[g_MpPlayerNum].menumodel, 0, 0, 0, 0, 0, 0, 1, MENUMODELFLAG_HASSCALE);

		g_Menus[g_MpPlayerNum].menumodel.curposx = 0;
		g_Menus[g_MpPlayerNum].menumodel.curposy = 0;

		g_Menus[g_MpPlayerNum].menumodel.newposx = 0;
		g_Menus[g_MpPlayerNum].menumodel.newposy = -3;

		g_Menus[g_MpPlayerNum].menumodel.curscale = 0.01f;

		g_Menus[g_MpPlayerNum].menumodel.curroty = -0.3f;
		g_Menus[g_MpPlayerNum].menumodel.newroty = -0.3f;

		g_Menus[g_MpPlayerNum].menumodel.newscale = 1;
		g_Menus[g_MpPlayerNum].menumodel.zoom = 30;
		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpCharacterHead(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		g_PlayerConfigsArray[g_MpPlayerNum].base.mpheadnum = data->carousel.value;
	}

	return mpCharacterHeadMenuHandler(operation, item, data, g_PlayerConfigsArray[g_MpPlayerNum].base.mpheadnum, 1);
}

char *mpMenuTextBodyName(struct menuitem *item)
{
#ifndef PLATFORM_N64
	return mpGetCharacterRowName(item, mpGetBodyName(g_PlayerConfigsArray[g_MpPlayerNum].base.mpbodynum),
			g_PlayerConfigsArray[g_MpPlayerNum].base.mpheadnum);
#else
	return mpGetBodyName(g_PlayerConfigsArray[g_MpPlayerNum].base.mpbodynum);
#endif
}

void func0f17b8f0(void)
{
	func0f0f139c(g_MpCharacterMenuItems, -0.4f);
}

MenuItemHandlerResult mpPlayerNameMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	char *name = data->keyboard.string;
	s32 i;

	switch (operation) {
	case MENUOP_GETTEXT:
		i = 0;

		while (g_PlayerConfigsArray[g_MpPlayerNum].base.name[i] != '\n'
				&& g_PlayerConfigsArray[g_MpPlayerNum].base.name[i] != '\0'
				&& i < 11) {
			name[i] = g_PlayerConfigsArray[g_MpPlayerNum].base.name[i];
			i++;
		}

		while (i < 11) {
			name[i] = '\0';
			i++;
		}
		break;
	case MENUOP_SETTEXT:
		i = 0;

		while (i < 11 && name[i] != '\0') {
			g_PlayerConfigsArray[g_MpPlayerNum].base.name[i] = name[i];
			i++;
		}

		g_PlayerConfigsArray[g_MpPlayerNum].base.name[i] = '\n';
		i++;

		while (i < 11) {
			g_PlayerConfigsArray[g_MpPlayerNum].base.name[i] = '\0';
			i++;
		}
		break;
	}

	return 0;
}

MenuItemHandlerResult mpLoadSettingsMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	u8 presets = g_Menus[g_MpPlayerNum].mpsetupext.showpresets;
	s32 numpresets = mpGetNumUnlockedPresets()*presets;

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->list.value = numpresets + g_MpSetupFile.numsetups;
		break;
	case MENUOP_GETOPTIONTEXT:
		if (presets && data->list.value < mpGetNumUnlockedPresets()) {
			return (uintptr_t)mpGetPresetNameBySlot(data->list.value);
		}
		if (g_MpSetupFile.numsetups > 0) {
			struct setupblock *block = &g_MpSetupFile.setups[data->list.value - numpresets];
			func0f0d564c_ext(block->bytes, g_StringPointer, false, MPSETUP_MAXNAME+1);
			return (uintptr_t)g_StringPointer;
		}
		break;
	case MENUOP_SET:
		mpCloseDialogsForNewSetup();

		if (presets && data->list.value < mpGetNumUnlockedPresets()) {
			mp0f18dec4(data->list.value);
			g_MpCurrentSetup = -1;
		} else {
			mpsetupLoadSetup(data->list.value - numpresets);
		}

		if (item->param == 1) {
			if (IS4MB()) {
				func0f0f820c(&g_MpQuickGo4MbMenuDialog, MENUROOT_4MBMAINMENU);
			} else {
				func0f0f820c(&g_MpQuickGoMenuDialog, MENUROOT_MPSETUP);
			}
		}
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->list.value = 0xfffff;
		break;
	case MENUOP_GETOPTGROUPCOUNT:
		data->list.value = presets ? 2 : 1;
		break;
	case MENUOP_GETOPTGROUPTEXT:
		if (presets && data->list.value == 0) {
			return (uintptr_t)langGet(L_MPMENU_141); // "Presets"
		}
		return (uintptr_t)"Custom";
	case MENUOP_GETGROUPSTARTINDEX:
		data->list.groupstartindex = data->list.value == 0 ? 0 : numpresets;
		break;
	case MENUOP_LISTITEMFOCUS:
		if (presets && data->list.value < mpGetNumUnlockedPresets()) {
			g_Menus[g_MpPlayerNum].mpsetup.slotindex = 0xffff;
		} else {
			g_Menus[g_MpPlayerNum].mpsetup.slotindex = data->list.value - numpresets;
		}
		break;
	}

	return 0;
}

char *mpMenuTextMpconfigMarquee(struct menuitem *item)
{
	char filename[MPSETUP_MAXNAME+1];
	u16 numsims;
	u16 stagenum;
	u16 scenarionum;
	s32 arenanum;
	s32 i;

	if (g_Menus[g_MpPlayerNum].mpsetup.slotindex < 0xffff && g_MpSetupFile.numsetups > 0) {
#if VERSION >= VERSION_NTSC_1_0
		arenanum = -1;
#else
		arenanum = 0;
#endif

		mpsetupfileGetOverview(g_MpSetupFile.setups[g_Menus[g_MpPlayerNum].mpsetup.slotindex].bytes,
				filename, &numsims, &stagenum, &scenarionum, g_MpSetupFile.version);

		for (i = 0; i < ARRAYCOUNT(g_MpArenas); i++) {
			if (g_MpArenas[i].stagenum == stagenum) {
				arenanum = i;
			}
		}

#if VERSION >= VERSION_NTSC_1_0
		if (scenarionum < NUM_MPSCENARIOS && arenanum != -1 && numsims >= 0 && filename[0] != '\0' && numsims <= MAX_BOTS) {
			// "%s:  Scenario: %s   Arena: %s    Simulants: %d"
			sprintf(g_StringPointer, langGet(L_MPMENU_140),
					filename,
					langGet(g_MpScenarioOverviews[scenarionum].name),
					mpGetArenaName(arenanum),
					numsims);
		} else {
			return "";
		}
#else
		// "%s:  Scenario: %s   Arena: %s    Simulants: %d"
		sprintf(g_StringPointer, langGet(L_MPMENU_140),
				filename,
				langGet(g_MpScenarioOverviews[scenarionum].name),
				mpGetArenaName(arenanum),
				numsims);
#endif

		return g_StringPointer;
	}

	return "";
}

MenuItemHandlerResult mpLoadPlayerMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	s32 i;
	struct fileguid guid;
	struct filelistfile *file;
	bool available;

	if (g_FileLists[0] == NULL) {
		return 0;
	}

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->list.value = g_FileLists[0]->numfiles;
		break;
	case MENUOP_GETOPTIONTEXT:
		filemgrGetSelectName(g_StringPointer, &g_FileLists[0]->files[data->list.value], FILETYPE_MPPLAYER);
		return (uintptr_t)g_StringPointer;
	case MENUOP_SET:
		file = &g_FileLists[0]->files[data->list.value];
		available = true;

		for (i = 0; i < MAX_LOCAL_PLAYERS; i++) {
			if (file->fileid == g_PlayerConfigsArray[i].fileguid.fileid
					&& file->deviceserial == g_PlayerConfigsArray[i].fileguid.deviceserial) {
				if ((g_MpSetup.chrslots & (1 << i)) == 0) {
					mpPlayerSetDefaults(i, true);
				} else {
					available = false;
				}
			}
		}

		if (available) {
			guid.fileid = file->fileid;
			guid.deviceserial = file->deviceserial;

			menuPopDialog();

			filemgrSaveOrLoad(&guid, FILEOP_LOAD_MPPLAYER, g_MpPlayerNum);
		} else {
			filemgrPushErrorDialog(FILEERROR_ALREADYLOADED);
		}
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->list.value = 0xfffff;
		break;
	case MENUOP_GETOPTGROUPCOUNT:
		data->list.value = g_FileLists[0]->numdevices;
		break;
	case MENUOP_GETOPTGROUPTEXT:
		return filemgrGetDeviceNameOrStartIndex(0, operation, data->list.value);
	case MENUOP_GETGROUPSTARTINDEX:
		data->list.groupstartindex = filemgrGetDeviceNameOrStartIndex(0, operation, data->list.value);
		return 0;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpTimeLimitSlider(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETSLIDER:
		data->slider.value = g_MpSetup.timelimit;
		break;
	case MENUOP_SET:
		g_MpSetup.timelimit = data->slider.value;
		break;
	case MENUOP_GETSLIDERLABEL:
		if (data->slider.value == 60) {
			sprintf(data->slider.label, langGet(L_MPMENU_112)); // "No Limit"
		} else {
			sprintf(data->slider.label, langGet(L_MPMENU_114), data->slider.value + 1); // "%d Min"
		}
	}
	return 0;
}

MenuItemHandlerResult menuhandlerMpScoreLimitSlider(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETSLIDER:
		data->slider.value = g_MpSetup.scorelimit;
		break;
	case MENUOP_SET:
		g_MpSetup.scorelimit = data->slider.value;
		break;
	case MENUOP_GETSLIDERLABEL:
		if (data->slider.value == 100) {
			sprintf(data->slider.label, langGet(L_MPMENU_112)); // "No Limit"
		} else {
			sprintf(data->slider.label, langGet(L_MPMENU_113), data->slider.value + 1); // "%d"
		}
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpTeamScoreLimitSlider(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETSLIDER:
		data->slider.value = mpCalculateTeamScoreLimit();
		break;
	case MENUOP_SET:
		g_MpSetup.teamscorelimit = data->slider.value;
		break;
	case MENUOP_GETSLIDERLABEL:
		if (data->slider.value == 400) {
			sprintf(data->slider.label, langGet(L_MPMENU_112)); // "No Limit"
		} else {
			sprintf(data->slider.label, langGet(L_MPMENU_113), data->slider.value + 1); // "%d"
		}
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpRestoreScoreDefaults(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		func0f187fec();
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpHandicapPlayer(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_CHECKHIDDEN:
		if ((g_MpSetup.chrslots & (1 << item->param)) == 0) {
			return 1;
		}
		break;
	case MENUOP_GETSLIDER:
		data->slider.value = g_PlayerConfigsArray[item->param].handicap;
		break;
	case MENUOP_SET:
		g_PlayerConfigsArray[item->param].handicap = (u16)data->slider.value;
		break;
	case MENUOP_GETSLIDERLABEL:
		sprintf(data->slider.label, "%s%s%.00f%%\n", "", "", mpHandicapToDamageScale(g_PlayerConfigsArray[item->param].handicap) * 100);
		break;
	}

	return 0;
}

char *mpMenuTextHandicapPlayerName(struct menuitem *item)
{
	if (g_MpSetup.chrslots & (1 << item->param)) {
		return g_PlayerConfigsArray[item->param].base.name;
	}

	return "";
}

MenuItemHandlerResult menuhandlerMpRestoreHandicapDefaults(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		s32 i;

		for (i = 0; i < MAX_LOCAL_PLAYERS; i++) {
			g_PlayerConfigsArray[i].handicap = 0x80;
		}
	}

	return 0;
}

MenuDialogHandlerResult menudialogMpReady(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	if (operation == MENUOP_OPEN) {
		if (g_PlayerConfigsArray[g_MpPlayerNum].fileguid.fileid && g_PlayerConfigsArray[g_MpPlayerNum].fileguid.deviceserial) {
			filemgrSaveOrLoad(&g_PlayerConfigsArray[g_MpPlayerNum].fileguid, FILEOP_SAVE_MPPLAYER, g_MpPlayerNum);
		}

		// Every way into this dialog is a request for an ordinary match, and
		// there are several of them: the Start Game items, the Start button
		// shortcut in menuTick(), Start Challenge. Spectator Start Game arms
		// the one-shot again immediately after pushing this, so it is the only
		// one that leaves it armed - and a player who arms it, backs out of
		// Ready and then starts the ordinary way gets the ordinary match.
		modSpectateClearStartNext();
	}

	return false;
}

MenuDialogHandlerResult menudialogMpSimulant(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	if (operation == MENUOP_TICK) {
		if ((u8)g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].base.name[0] == '\0') {
			menuPopDialog();
		}
	}

	return false;
}

MenuDialogHandlerResult mpLoadSettingsDialogHandler(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	if (operation == MENUOP_TICK) {
		if (menuAltAnyPressed(g_MpPlayerNum)) {
			u8 presets = g_Menus[g_MpPlayerNum].mpsetupext.showpresets;
			g_Menus[g_MpPlayerNum].mpsetupext.showpresets = 1 - presets;
		}
	}

	return false;
}

struct menuitem g_MpCharacterMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_SELECTABLE_CENTRE | MENUITEMFLAG_SMALLFONT | MENUITEMFLAG_DARKERBG,
		(uintptr_t)&mpMenuTextBodyName,
		0,
		NULL,
	},
	{
		MENUITEMTYPE_CAROUSEL,
		0,
		0,
		0,
		0x00000022,
		menuhandlerMpCharacterHead,
	},
	{
		MENUITEMTYPE_CAROUSEL,
		0,
		0,
		0,
		0x0000001b,
		menuhandlerMpCharacterBody,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpCharacterMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_143, // "Character"
	g_MpCharacterMenuItems,
	menudialog0017a174,
	MENUDIALOGFLAG_0002,
	NULL,
};

struct menuitem g_MpPlayerNameMenuItems[] = {
	{
		MENUITEMTYPE_KEYBOARD,
		0,
		0,
		0,
		0,
		mpPlayerNameMenuHandler,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpPlayerNameMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_142, // "Player Name"
	g_MpPlayerNameMenuItems,
	NULL,
	0,
	NULL,
};

struct menuitem g_MpLoadSettingsMenuItems[] = {
	{
		MENUITEMTYPE_LIST,
		0,
		0,
		0x00000078,
		0x00000042,
		mpLoadSettingsMenuHandler,
	},
	{
		MENUITEMTYPE_MARQUEE,
		0,
		MENUITEMFLAG_SMALLFONT | MENUITEMFLAG_MARQUEE_FADEBOTHSIDES,
		(uintptr_t)&mpMenuTextMpconfigMarquee,
		0,
		NULL,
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
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_SMALLFONT,
		(uintptr_t)"Menu Alt: Toggle Presets\n",
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpLoadSettingsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_139, // "Load Game Settings"
	g_MpLoadSettingsMenuItems,
	mpLoadSettingsDialogHandler,
	MENUDIALOGFLAG_CLOSEONSELECT,
	NULL,
};

struct menuitem g_MpLoadPresetMenuItems[] = {
	{
		MENUITEMTYPE_LIST,
		1,
		0,
		0x00000078,
		0x00000042,
		mpLoadSettingsMenuHandler,
	},
	{
		MENUITEMTYPE_MARQUEE,
		0,
		MENUITEMFLAG_SMALLFONT | MENUITEMFLAG_MARQUEE_FADEBOTHSIDES,
		(uintptr_t)&mpMenuTextMpconfigMarquee,
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpLoadPresetMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_139, // "Load Game Settings"
	g_MpLoadPresetMenuItems,
	NULL,
	0,
	NULL,
};

struct menuitem g_MpLoadPlayerMenuItems[] = {
	{
		MENUITEMTYPE_LIST,
		0,
		0,
		0x0000007e,
		0x00000042,
		mpLoadPlayerMenuHandler,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_SMALLFONT,
		L_MPMENU_138, // "B Button to cancel"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpLoadPlayerMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_137, // "Load Player"
	g_MpLoadPlayerMenuItems,
	NULL,
	0,
	NULL,
};

#ifndef PLATFORM_N64
/**
 * The Arena dialog opens on the tab of the arena chosen (arenatabs.c). Its
 * list was set up before this runs (dialogInitItems() comes first), from
 * whichever tab was shown last, so arenaTabsOpen() puts it on the right row.
 */
static MenuDialogHandlerResult menudialogMpArena(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	if (operation == MENUOP_OPEN) {
		arenaTabsOpen();
	}

	return false;
}
#endif

struct menuitem g_MpArenaMenuItems[] = {
#ifndef PLATFORM_N64
	// one tab a game, hidden while there is one (arenatabs.c)
	{
		MENUITEMTYPE_TABS,
		0,
		0,
		0x000000a0, // as wide as the games' names, from 160
		0x000000f0, // to 240, short names past it
		arenaTabsMenuHandler,
	},
#endif
	{
		MENUITEMTYPE_LIST,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		0x00000078,
		0x0000004d,
		mpArenaMenuHandler,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpArenaMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_115, // "Arena"
	g_MpArenaMenuItems,
#ifndef PLATFORM_N64
	menudialogMpArena,
#else
	NULL,
#endif
	MENUDIALOGFLAG_CLOSEONSELECT | MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menuitem g_MpLimitsMenuItems[] = {
	{
		MENUITEMTYPE_SLIDER,
		0,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_108, // "Time"
		0x0000003c,
		menuhandlerMpTimeLimitSlider,
	},
	{
		MENUITEMTYPE_SLIDER,
		0,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_109, // "Score"
		0x00000064,
		menuhandlerMpScoreLimitSlider,
	},
	{
		MENUITEMTYPE_SLIDER,
		0,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_LOCKABLEMINOR,
		L_MISC_447, // "Team Score"
		0x00000190,
		menuhandlerMpTeamScoreLimitSlider,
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
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LOCKABLEMAJOR,
		L_MPMENU_110, // "Restore Defaults"
		0,
		menuhandlerMpRestoreScoreDefaults,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_111, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpLimitsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_107, // "Limits"
	g_MpLimitsMenuItems,
	NULL,
	MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menuitem g_MpHandicapsMenuItems[] = {
	{
		MENUITEMTYPE_SLIDER,
		0,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextHandicapPlayerName,
		0x000000ff,
		menuhandlerMpHandicapPlayer,
	},
	{
		MENUITEMTYPE_SLIDER,
		1,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextHandicapPlayerName,
		0x000000ff,
		menuhandlerMpHandicapPlayer,
	},
	{
		MENUITEMTYPE_SLIDER,
		2,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextHandicapPlayerName,
		0x000000ff,
		menuhandlerMpHandicapPlayer,
	},
	{
		MENUITEMTYPE_SLIDER,
		3,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextHandicapPlayerName,
		0x000000ff,
		menuhandlerMpHandicapPlayer,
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
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LOCKABLEMAJOR,
		L_MPMENU_110, // "Restore Defaults"
		0,
		menuhandlerMpRestoreHandicapDefaults,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_111, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpHandicapsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPWEAPONS_184, // "Player Handicaps"
	g_MpHandicapsMenuItems,
	NULL,
	MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menuitem g_MpReadyMenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		0,
		L_MPMENU_106, // "...and waiting"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpReadyMenuDialog = {
	MENUDIALOGTYPE_SUCCESS,
	L_MPMENU_105, // "Ready!"
	g_MpReadyMenuItems,
	menudialogMpReady,
	MENUDIALOGFLAG_CLOSEONSELECT,
	NULL,
};

/**
 * The "Normal Simulants" group lists the ten difficulty profiles in the same
 * interleaved order as the difficulty dropdown. The four appended tiers sit
 * after Dark in the profile table (so saved setups and RULES keep their
 * numbers), which reads as an afterthought here. Translate between a list
 * position and a profile number; both count only unlocked rows, so a locked
 * tier leaves no hole in the list.
 */
static s32 mpSimListProfileAt(s32 position)
{
	s32 i;
	s32 count = 0;

	for (i = 0; i < ARRAYCOUNT(g_BotProfiles); i++) {
		s32 profile = i < NUM_BOTDIFFS ? mpGetDifficultyFromOrderIndex(i) : i;

		if (challengeIsFeatureUnlocked(g_BotProfiles[profile].requirefeature)) {
			if (count == position) {
				return profile;
			}

			count++;
		}
	}

	return 0;
}

static s32 mpSimListPositionOf(s32 profile)
{
	s32 i;
	s32 count = 0;
	s32 ordered = profile < NUM_BOTDIFFS ? mpGetDifficultyOrderIndex(profile) : profile;

	for (i = 0; i < ordered; i++) {
		s32 prev = i < NUM_BOTDIFFS ? mpGetDifficultyFromOrderIndex(i) : i;

		if (challengeIsFeatureUnlocked(g_BotProfiles[prev].requirefeature)) {
			count++;
		}
	}

	return count;
}

/**
 * A generated simulant name sits on one line of its row: exactly one newline,
 * at the very end, with the expected ending (a ":2" counter, say) before it.
 * The port-added profile names carry a trailing newline of their own, and
 * copying that into the middle of the generated name put the counter on a
 * second line, half covered by the next row.
 */
static bool mpGeneratedBotNameIsSingleLine(const char *name, const char *endwith)
{
	s32 len;
	s32 elen;
	s32 i;

	if (name == NULL || endwith == NULL) {
		return false;
	}

	len = (s32)strlen(name);
	elen = (s32)strlen(endwith);

	if (len < 1 || len < elen || name[len - 1] != '\n') {
		return false;
	}

	for (i = 0; i < len - 1; i++) {
		if (name[i] == '\n') {
			return false;
		}
	}

	return strcmp(name + len - elen, endwith) == 0;
}

/**
 * The Add/Change Simulant list's order, checked without opening a menu: the
 * ten difficulty rows read Meat, Casual, Easy, Novice, Normal, Intermediate,
 * Hard, Elite, Perfect, Dark, then the special sims in profile order. Both
 * directions of the position/profile mapping are checked so picking a row
 * cannot open a different simulant's page. Locked tiers leave no hole.
 */
void mpSimListSelfTest(void)
{
	static const u8 expected[NUM_BOTDIFFS] = {
		BOTDIFF_MEAT, BOTDIFF_CASUAL, BOTDIFF_EASY, BOTDIFF_NOVICE, BOTDIFF_NORMAL,
		BOTDIFF_INTERMEDIATE, BOTDIFF_HARD, BOTDIFF_ELITE, BOTDIFF_PERFECT, BOTDIFF_DARK,
	};
	s32 checks = 0;
	s32 failed = 0;
	s32 position = 0;
	s32 i;

#define SIMLIST_CHECK(cond, message) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "simlist test: ok   %s", message); \
		} else { \
			sysLogPrintf(LOG_NOTE, "simlist test: FAIL %s", message); \
			failed++; \
		} \
	} while (0)

	for (i = 0; i < NUM_BOTDIFFS; i++) {
		char name[80];
		s32 diff = expected[i];

		if (!challengeIsFeatureUnlocked(g_BotProfiles[diff].requirefeature)) {
			continue;
		}

		sprintf(name, "position %d is difficulty %d", position, diff);
		SIMLIST_CHECK(mpSimListProfileAt(position) == diff, name);
		sprintf(name, "difficulty %d is at position %d", diff, position);
		SIMLIST_CHECK(mpSimListPositionOf(diff) == position, name);
		position++;
	}

	for (i = NUM_BOTDIFFS; i < ARRAYCOUNT(g_BotProfiles); i++) {
		char name[80];

		if (!challengeIsFeatureUnlocked(g_BotProfiles[i].requirefeature)) {
			continue;
		}

		sprintf(name, "position %d is special simulant %d", position, i);
		SIMLIST_CHECK(mpSimListProfileAt(position) == i, name);
		sprintf(name, "special simulant %d is at position %d", i, position);
		SIMLIST_CHECK(mpSimListPositionOf(i) == position, name);
		position++;
	}

	// The names those rows show: two Novice and two Intermediate sims get
	// their counters on the name's own line, and a lone Elite keeps its whole
	// name. Made in empty slots, and put back off again after.
	{
		s32 slots[5];
		s32 nslots = 0;
		s32 s;

		for (s = 0; s < MAX_BOTS && nslots < 5; s++) {
			if (!mpIsSimSlotOn(s)) {
				slots[nslots++] = s;
			}
		}

		if (nslots == 5) {
			mpCreateBotFromProfile(slots[0], BOTDIFF_NOVICE);
			mpCreateBotFromProfile(slots[1], BOTDIFF_NOVICE);
			mpCreateBotFromProfile(slots[2], BOTDIFF_INTERMEDIATE);
			mpCreateBotFromProfile(slots[3], BOTDIFF_INTERMEDIATE);
			mpCreateBotFromProfile(slots[4], BOTDIFF_ELITE);
			mpGenerateBotNames();

			SIMLIST_CHECK(mpGeneratedBotNameIsSingleLine(g_BotConfigsArray[slots[0]].base.name, ":1\n"),
					"first of two Novice sims keeps its number on its own line");
			SIMLIST_CHECK(mpGeneratedBotNameIsSingleLine(g_BotConfigsArray[slots[1]].base.name, ":2\n"),
					"second of two Novice sims keeps its number on its own line");
			SIMLIST_CHECK(mpGeneratedBotNameIsSingleLine(g_BotConfigsArray[slots[2]].base.name, ":1\n"),
					"first of two Intermediate sims keeps its number on its own line");
			SIMLIST_CHECK(mpGeneratedBotNameIsSingleLine(g_BotConfigsArray[slots[3]].base.name, ":2\n"),
					"second of two Intermediate sims keeps its number on its own line");
			// No check on the names' contents here: the self-tests run
			// before langInit/mpInit (main.c, ahead of pdmain's mainInit),
			// so every profile name resolves empty at this stage and only
			// the generated suffix's placement can be pinned.

			for (s = 0; s < 5; s++) {
				mpSetSimSlotOn(slots[s], false);
				g_BotConfigsArray[slots[s]].base.name[0] = '\0';
			}

			mpGenerateBotNames();
		} else {
			SIMLIST_CHECK(false, "five empty sim slots to test generated names in");
		}
	}

	sysLogPrintf(LOG_NOTE, "simlist test: %d of %d checks as expected", checks - failed, checks);
#undef SIMLIST_CHECK
}

MenuItemHandlerResult mpAddChangeSimulantMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	s32 i;
	s32 count = 0;

	struct optiongroup groups[] = {
		{ 0, L_MPMENU_103 }, // "Normal Simulants"
		{ NUM_BOTDIFFS, L_MPMENU_104 }, // "Special Simulants"
	};

	s32 botnum;
	bool creating;

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		for (i = 0; i < ARRAYCOUNT(g_BotProfiles); i++) {
			if (challengeIsFeatureUnlocked(g_BotProfiles[i].requirefeature)) {
				count++;
			}
		}

		data->list.value = count;
		break;
	case MENUOP_GETOPTIONTEXT:
		return (uintptr_t) langGet(g_BotProfiles[mpSimListProfileAt(data->list.value)].name);
	case MENUOP_SET:
		botnum = g_Menus[g_MpPlayerNum].mpsetup.slotindex;
		creating = false;

		if (botnum < 0) {
			botnum = mpGetSlotForNewBot();
			creating = 1;
		} else if (!mpIsSimSlotOn(botnum)) {
			creating = 1;
		}

		i = mpSimListProfileAt(data->list.value);

		if (creating) {
			mpCreateBotFromProfile(botnum, i);
		} else {
			g_BotConfigsArray[botnum].type = g_BotProfiles[i].type;

			if (g_BotConfigsArray[botnum].type == BOTTYPE_GENERAL) {
				mpSetBotDifficulty(botnum, g_BotProfiles[i].difficulty);
			}
		}

		mpGenerateBotNames();
		g_Menus[g_MpPlayerNum].mpsetup.slotcount = data->list.value;
		break;
	case MENUOP_LISTITEMFOCUS:
		g_Menus[g_MpPlayerNum].mpsetup.unke24 = mpSimListProfileAt(data->list.value);
		// fall-through
	case MENUOP_GETSELECTEDINDEX:
		data->list.value = g_Menus[g_MpPlayerNum].mpsetup.slotcount;
		break;
	case MENUOP_GETOPTGROUPCOUNT:
		data->list.value = 2;
		break;
	case MENUOP_GETOPTGROUPTEXT:
		return (uintptr_t)langGet(groups[data->list.value].name);
	case MENUOP_GETGROUPSTARTINDEX:
		for (i = 0; i < groups[data->list.value].offset; i++) {
			if (challengeIsFeatureUnlocked(g_BotProfiles[i].requirefeature)) {
				count++;
			}
		}

		data->list.groupstartindex = count;
		break;
	}

	return 0;
}

char *mpMenuTextSimulantDescription(struct menuitem *item)
{
	return langGet(g_BotProfiles[g_Menus[g_MpPlayerNum].mpsetup.unke24].description);
}

MenuItemHandlerResult menuhandlerMpSimulantHead(s32 operation, struct menuitem *item, union handlerdata *data)
{
	s32 start = 0;

	if (item->param2 == 1) {
		start = mpGetNumHeads();
	}

	/**
	 * Rare developers forgot to add a break statement to the first case,
	 * and when they noticed a problem their fix was to add an additional
	 * MENUOP_FOCUS check in the next case.
	 */
	switch (operation) {
	case MENUOP_SET:
		g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].base.mpheadnum = start + data->carousel.value;
	case MENUOP_FOCUS:
		if (operation == MENUOP_FOCUS
				&& item->param2 == 1
				&& g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].base.mpheadnum < start) {
			g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].base.mpheadnum = start;
		}
		break;
	}

	return mpCharacterHeadMenuHandler(operation, item, data, g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].base.mpheadnum, 0);
}

MenuItemHandlerResult menuhandlerMpSimulantBody(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].base.mpbodynum = data->carousel.value;
	}

	return mpCharacterBodyMenuHandler(operation, item, data,
			g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].base.mpbodynum,
			g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].base.mpheadnum,
			false);
}

MenuDialogHandlerResult menudialog0017ccfc(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_TICK:
		if (g_Menus[g_MpPlayerNum].curdialog->definition == dialogdef
				&& g_Menus[g_MpPlayerNum].curdialog->focuseditem != &dialogdef->items[0]
				&& g_Menus[g_MpPlayerNum].curdialog->focuseditem != &dialogdef->items[1]) {
			union handlerdata data;
			menuhandlerMpCharacterBody(MENUOP_11, &dialogdef->items[1], &data);
		}
	}

	return menudialogMpSimulant(operation, dialogdef, data);
}

MenuItemHandlerResult mpBotDifficultyMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	s32 count = 0;
	s32 i;

	switch (operation) {
	case MENUOP_SET:
		mpSetBotDifficulty(g_Menus[g_MpPlayerNum].mpsetup.slotindex,
				mpGetDifficultyFromOrderIndex(data->dropdown.value));
		mpGenerateBotNames();
		break;
	case MENUOP_GETSELECTEDINDEX:
		if (g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].difficulty >= 0
				&& g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].difficulty < BOTDIFF_DISABLED) {
			data->dropdown.value = mpGetDifficultyOrderIndex(
					g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].difficulty);
		} else {
			data->dropdown.value = 0;
		}
		break;
	case MENUOP_GETOPTIONCOUNT:
		for (i = 0; i < NUM_BOTDIFFS; i++) {
			s32 diff = mpGetDifficultyFromOrderIndex(i);

			if (challengeIsFeatureUnlocked(g_BotProfiles[diff].requirefeature)) {
				count++;
			}
		}

		data->dropdown.value = count;
		break;
	case MENUOP_GETOPTIONTEXT:
		for (i = 0; i < NUM_BOTDIFFS; i++) {
			s32 diff = mpGetDifficultyFromOrderIndex(i);

			if (challengeIsFeatureUnlocked(g_BotProfiles[diff].requirefeature)) {
				if (count == data->dropdown.value) {
					return (uintptr_t) langGet(mpGetDifficultyLabel(diff));
				}

				count++;
			}
		}

		return (uintptr_t)"\n";
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpDeleteSimulant(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		mpRemoveSimulant(g_Menus[g_MpPlayerNum].mpsetup.slotindex);
		menuPopDialog();
	}

	return 0;
}

#ifndef PLATFORM_N64
MenuItemHandlerResult menuhandlerMpCopySimulant(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_SET:
		mpCopySimulant(g_Menus[g_MpPlayerNum].mpsetup.slotindex);
		menuPopDialog();
		break;
	case MENUOP_CHECKDISABLED:
		if (mpHasUnusedBotSlots() == 0) {
			return true;
		}
	}

	return 0;
}
#endif

#ifndef PLATFORM_N64
/**
 * One of the simulant's stat sliders; the item's param is the BOTSTAT. The
 * slider counts tenths up from 10%, and the config holds them either side of
 * stock so that a simulant nobody has touched is all zeroes.
 */
MenuItemHandlerResult menuhandlerMpSimulantStat(s32 operation, struct menuitem *item, union handlerdata *data)
{
	struct mpbotconfig *config = &g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex];

	switch (operation) {
	case MENUOP_GETSLIDER:
		data->slider.value = config->stats[item->param] - BOTSTAT_MIN;
		break;
	case MENUOP_SET:
		config->stats[item->param] = (s32)data->slider.value + BOTSTAT_MIN;
		break;
	case MENUOP_GETSLIDERLABEL:
		sprintf(data->slider.label, "%d%%\n", ((s32)data->slider.value + BOTSTAT_MIN + 10) * 10);
		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpSimulantResetStats(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		mpResetBotStats(g_Menus[g_MpPlayerNum].mpsetup.slotindex);
	}

	return 0;
}
#endif

char *mpMenuTitleEditSimulant(struct menudialogdef *dialogdef)
{
	sprintf(g_StringPointer, "%s", &g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].base.name);
	return g_StringPointer;
}

MenuItemHandlerResult menuhandlerMpChangeSimulantType(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		s32 profilenum = mpFindBotProfile(
				g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].type,
				g_BotConfigsArray[g_Menus[g_MpPlayerNum].mpsetup.slotindex].difficulty);

		g_Menus[g_MpPlayerNum].mpsetup.slotcount = mpSimListPositionOf(profilenum);

		menuPushDialog(&g_MpChangeSimulantMenuDialog);
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpClearAllSimulants(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		s32 i;
		for (i = 0; i < MAX_BOTS; i++) {
			mpRemoveSimulant(i);
		}
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpAddSimulant(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_SET:
		g_Menus[g_MpPlayerNum].mpsetup.slotindex = -1;
		menuPushDialog(&g_MpAddSimulantMenuDialog);
		break;
	case MENUOP_CHECKDISABLED:
		if (mpHasUnusedBotSlots() == 0) {
			return true;
		}
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpSimulantSlot(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_SET:
		g_Menus[g_MpPlayerNum].mpsetup.slotindex = item->param;

		if (!mpIsSimSlotOn(item->param)) {
			menuPushDialog(&g_MpAddSimulantMenuDialog);
		} else if (IS4MB()) {
			menuPushDialog(&g_MpEditSimulant4MbMenuDialog);
		} else {
			menuPushDialog(&g_MpEditSimulantMenuDialog);
		}
		break;
	case MENUOP_CHECKHIDDEN:
		if (item->param >= mpGetSimSlotCap()) {
			return true;
		}
		break;
	case MENUOP_CHECKDISABLED:
		if (!mpIsSimSlotEnabled(item->param)) {
			return true;
		}
	}

	return 0;
}

char *mpMenuTextSimulantName(struct menuitem *item)
{
	s32 index = item->param;

	if (g_BotConfigsArray[index].base.name[0] == '\0' || !mpIsSimSlotOn(index)) {
		return "";
	}

	return g_BotConfigsArray[index].base.name;
}

/**
 * Row label for simulant slots that have no ROM string. The ROM only has
 * "1:" through "8:" (L_MPMENU_085..092), so slots beyond MAX_BOTS_CONFIG get
 * their label built here.
 *
 * Each slot keeps its own buffer so that several rows can be laid out without
 * aliasing one shared string.
 */
char *mpMenuTextSimulantSlotLabel(struct menuitem *item)
{
	static char labels[MAX_BOTS][8];
	s32 index = item->param;

	if (index < 0 || index >= MAX_BOTS) {
		return "";
	}

	if (labels[index][0] == '\0') {
		// The trailing newline is required: textMeasure() only adds a line
		// of height when it sees one, so a label without it renders clipped.
		snprintf(labels[index], sizeof(labels[index]), "%d:\n", index + 1);
	}

	return labels[index];
}

char *func0f17d3dc(struct menuitem *item)
{
	s32 index = item->param;

	if (g_BotConfigsArray[index].base.name[0] == '\0'
			|| (!mpIsSimSlotOn(index))) {
		return "";
	}

	sprintf(g_StringPointer, "%d:\n", index + 1);
	return g_StringPointer;
}

MenuDialogHandlerResult menudialogMpSimulants(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	if (operation == MENUOP_OPEN) {
		g_Menus[g_MpPlayerNum].mpsetup.slotcount = 0;
	}

	return false;
}

struct menuitem g_MpAddChangeSimulantMenuItems[] = {
	{
		MENUITEMTYPE_LIST,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		0x00000078,
		0x00000042,
		mpAddChangeSimulantMenuHandler,
	},
	{
		MENUITEMTYPE_MARQUEE,
		0,
		MENUITEMFLAG_SMALLFONT | MENUITEMFLAG_MARQUEE_FADEBOTHSIDES,
		(uintptr_t)&mpMenuTextSimulantDescription,
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpAddSimulantMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_101, // "Add Simulant"
	g_MpAddChangeSimulantMenuItems,
	NULL,
	MENUDIALOGFLAG_CLOSEONSELECT | MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menudialogdef g_MpChangeSimulantMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_102, // "Change Simulant"
	g_MpAddChangeSimulantMenuItems,
	menudialogMpSimulant,
	MENUDIALOGFLAG_CLOSEONSELECT | MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menuitem g_MpSimulantCharacterMenuItems[] = {
	{
		MENUITEMTYPE_CAROUSEL,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		0,
		0x00000025,
		menuhandlerMpSimulantHead,
	},
	{
		MENUITEMTYPE_CAROUSEL,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		0,
		0x0000001b,
		menuhandlerMpSimulantBody,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpSimulantCharacterMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_100, // "Simulant Character"
	g_MpSimulantCharacterMenuItems,
	menudialog0017ccfc,
	MENUDIALOGFLAG_0002 | MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

#ifndef PLATFORM_N64
#define SIMSTAT_SLIDER(stat, label) \
	{ \
		MENUITEMTYPE_SLIDER, \
		stat, \
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT, \
		(uintptr_t)label, \
		BOTSTAT_MAX - BOTSTAT_MIN, \
		menuhandlerMpSimulantStat, \
	}

struct menuitem g_MpSimulantStatsMenuItems[] = {
	SIMSTAT_SLIDER(BOTSTAT_SPEED,     "Speed\n"),
	SIMSTAT_SLIDER(BOTSTAT_ACCURACY,  "Accuracy\n"),
	SIMSTAT_SLIDER(BOTSTAT_REACTION,  "Reaction\n"),
	SIMSTAT_SLIDER(BOTSTAT_DAMAGE,    "Damage\n"),
	SIMSTAT_SLIDER(BOTSTAT_TOUGHNESS, "Toughness\n"),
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
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Reset to Stock\n",
		0,
		menuhandlerMpSimulantResetStats,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_099, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpSimulantStatsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)&mpMenuTitleEditSimulant,
	g_MpSimulantStatsMenuItems,
	NULL,
	MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};
#endif

struct menuitem g_MpEditSimulantMenuItems[] = {
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_095, // "Difficulty:"
		0,
		mpBotDifficultyMenuHandler,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		0,
		L_MPMENU_096, // "Change Type..."
		0,
		menuhandlerMpChangeSimulantType,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_097, // "Character..."
		0,
		(void *)&g_MpSimulantCharacterMenuDialog,
	},
#ifndef PLATFORM_N64
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Stats...\n",
		0,
		(void *)&g_MpSimulantStatsMenuDialog,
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
#ifndef PLATFORM_N64
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Copy Simulant\n",
		0,
		menuhandlerMpCopySimulant,
	},
#endif
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_098, // "Delete Simulant"
		0,
		menuhandlerMpDeleteSimulant,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_099, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpEditSimulantMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)&mpMenuTitleEditSimulant,
	g_MpEditSimulantMenuItems,
	menudialogMpSimulant,
	MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menuitem g_MpSimulantsMenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_084, // "Add Simulant..."
		0,
		menuhandlerMpAddSimulant,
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
		0,
		L_MPMENU_085, // "1:"
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		1,
		0,
		L_MPMENU_086, // "2:"
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		2,
		0,
		L_MPMENU_087, // "3:"
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		3,
		0,
		L_MPMENU_088, // "4:"
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		4,
		0,
		L_MPMENU_089, // "5:"
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		5,
		0,
		L_MPMENU_090, // "6:"
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		6,
		0,
		L_MPMENU_091, // "7:"
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		7,
		0,
		L_MPMENU_092, // "8:"
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		8,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		9,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		10,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		11,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		12,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		13,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		14,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		15,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		16,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		17,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		18,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		19,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		20,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		21,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		22,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		23,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		24,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		25,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		26,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		27,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		28,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		29,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		30,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		31,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		32,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		33,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		34,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		35,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		36,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		37,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		38,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		39,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		40,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		41,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		42,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		43,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		44,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		45,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		46,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		47,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		48,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		49,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		50,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		51,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		52,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		53,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		54,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		55,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		56,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		57,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		58,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		59,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		60,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		61,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		62,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		63,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		64,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		65,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		66,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		67,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		68,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		69,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		70,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		71,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		72,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		73,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		74,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		75,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		76,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		77,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		78,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		79,
		0,
		(uintptr_t)&mpMenuTextSimulantSlotLabel,
		(uintptr_t)&mpMenuTextSimulantName,
		menuhandlerMpSimulantSlot,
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
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_093, // "Clear All"
		0,
		menuhandlerMpClearAllSimulants,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_094, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpSimulantsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_083, // "Simulants"
	g_MpSimulantsMenuItems,
	menudialogMpSimulants,
	MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

MenuItemHandlerResult menuhandlerMpNTeams(s32 operation, struct menuitem *item, union handlerdata *data, s32 numteams)
{
	if (operation == MENUOP_SET) {
		s32 numchrs = mpGetNumChrs();
		s32 array[] = {0, 0, 0, 0};
		s32 somevalue = (numchrs + numteams - 1) / numteams;
		s32 teamsremaining = numteams;
		s32 chrsremaining = numchrs;
		s32 start = rngRandom() % numchrs;

		s32 i;
		s32 teamnum;

#if VERSION >= VERSION_NTSC_1_0
		if (!numchrs) {
			return 0;
		}
#endif

		i = (start + 1) % numchrs;

		do {
			struct mpchrconfig *mpchr = mpGetChrConfigBySlotNum(i);

#if VERSION >= VERSION_NTSC_1_0
			if (teamsremaining);
#else
			if (start);
#endif

			if (teamsremaining >= chrsremaining) {
				teamnum = rngRandom() % numteams;

				while (true) {
					if (array[teamnum] == 0) {
						mpchr->team = teamnum;

						array[teamnum]++;
						teamsremaining--;
						chrsremaining--;
						break;
					} else {
						teamnum = (teamnum + 1) % numteams;
					}
				}
			} else {
				teamnum = rngRandom() % numteams;

				while (true) {
					if (array[teamnum] < somevalue) {
						mpchr->team = teamnum;

						if (array[teamnum] == 0) {
							teamsremaining--;
						}

						array[teamnum]++;
						chrsremaining--;
						break;
					} else {
						teamnum = (teamnum + 1) % numteams;
					}
				}
			}

			if (i == start) {
				break;
			}

			i = (i + 1) % numchrs;
		} while (true);

		menuPopDialog();
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpTwoTeams(s32 operation, struct menuitem *item, union handlerdata *data)
{
	return menuhandlerMpNTeams(operation, item, data, 2);
}

MenuItemHandlerResult menuhandlerMpThreeTeams(s32 operation, struct menuitem *item, union handlerdata *data)
{
	return menuhandlerMpNTeams(operation, item, data, 3);
}

MenuItemHandlerResult menuhandlerMpFourTeams(s32 operation, struct menuitem *item, union handlerdata *data)
{
	return menuhandlerMpNTeams(operation, item, data, 4);
}

MenuItemHandlerResult menuhandlerMpMaximumTeams(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		s32 i;
		u8 team = 0;

		for (i = 0; i != MAX_MPCHRS; i++) {
			if (mpIsChrSlotOn(i)) {
				struct mpchrconfig *mpchr = MPCHR(i);

				mpchr->team = team++;

				if (team >= scenarioGetMaxTeams()) {
					team = 0;
				}
			}
		}

		menuPopDialog();
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpHumansVsSimulants(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		s32 i;

		for (i = 0; i != MAX_MPCHRS; i++) {
			if (mpIsChrSlotOn(i)) {
				struct mpchrconfig *mpchr = MPCHR(i);

				mpchr->team = i < MAX_PLAYERS ? 0 : 1;
			}
		}

		menuPopDialog();
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpHumanSimulantPairs(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		u8 team_ids[4] = {0, 1, 2, 3};
		s32 i;
		s32 playerindex = 0;
		s32 simindex = 0;

		for (i = 0; i != MAX_MPCHRS; i++) {
			if (mpIsChrSlotOn(i)) {
				struct mpchrconfig *mpchr = MPCHR(i);

				if (i < MAX_PLAYERS) {
					mpchr->team = team_ids[playerindex++ % ARRAYCOUNT(team_ids)];
				} else {
					mpchr->team = team_ids[simindex++ % ARRAYCOUNT(team_ids)];

					if (simindex >= playerindex) {
						simindex = 0;
					}
				}
			}
		}

		menuPopDialog();
	}

	return 0;
}

char *mpMenuTextChrNameForTeamSetup(struct menuitem *item)
{
	struct mpchrconfig *mpchr = mpGetChrConfigBySlotNum(item->param);

	if (mpchr) {
		return mpchr->name;
	}

	return "";
}

MenuItemHandlerResult func0f17dac4(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->list.value = scenarioGetMaxTeams();
		break;
	case MENUOP_GETOPTIONTEXT:
		if ((g_MpSetup.options & MPOPTION_TEAMSENABLED) == 0) {
			return (uintptr_t) "\n";
		}

		return (uintptr_t) g_BossFile.teamnames[data->list.value];
	}

	return menuhandlerMpTeamsLabel(operation, item, data);
}

MenuItemHandlerResult menuhandlerMpTeamSlot(s32 operation, struct menuitem *item, union handlerdata *data)
{
	struct mpchrconfig *mpchr;

	switch (operation) {
	case MENUOP_SET:
		mpchr = mpGetChrConfigBySlotNum(item->param);
		mpchr->team = data->dropdown.value;
		break;
	case MENUOP_GETSELECTEDINDEX:
		mpchr = mpGetChrConfigBySlotNum(item->param);

		if (!mpchr) {
			data->dropdown.value = 0xff;
		} else {
			data->dropdown.value = mpchr->team;
		}

		break;
	case MENUOP_CHECKDISABLED:
		mpchr = mpGetChrConfigBySlotNum(item->param);

		if (!mpchr) {
			return 1;
		}

		return menuhandlerMpTeamsLabel(operation, item, data);
	}

	return func0f17dac4(operation, item, data);
}

char *mpMenuTextSelectTuneOrTunes(struct menuitem *item)
{
	if (mpGetUsingMultipleTunes()) {
		return langGet(L_MPMENU_069); // "Select Tune"
	}

	return langGet(L_MPMENU_068); // "Select Tunes"
}

struct menuitem g_MpAutoTeamMenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_076, // "Two Teams"
		0,
		menuhandlerMpTwoTeams,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_077, // "Three Teams"
		0,
		menuhandlerMpThreeTeams,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_078, // "Four Teams"
		0,
		menuhandlerMpFourTeams,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_079, // "Maximum Teams"
		0,
		menuhandlerMpMaximumTeams,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_080, // "Humans vs. Simulants"
		0,
		menuhandlerMpHumansVsSimulants,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_081, // "Human-Simulant Pairs"
		0,
		menuhandlerMpHumanSimulantPairs,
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
		L_MPMENU_082, // "Cancel"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpAutoTeamMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_075, // "Auto Team"
	g_MpAutoTeamMenuItems,
	NULL,
	MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menuitem g_MpTeamsMenuItems[] = {
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_071, // "Teams Enabled"
		0x00000002,
		menuhandlerMpTeamsEnabled,
	},
#if VERSION >= VERSION_PAL_FINAL
	{
		MENUITEMTYPE_SEPARATOR,
		0,
		0,
		0x85,
		0,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING,
		L_MPMENU_072, // "Teams:"
		0,
		menuhandlerMpTeamsLabel,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_ADJUSTWIDTH | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		1,
		MENUITEMFLAG_ADJUSTWIDTH | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		2,
		MENUITEMFLAG_ADJUSTWIDTH | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		3,
		MENUITEMFLAG_ADJUSTWIDTH | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		4,
		MENUITEMFLAG_ADJUSTWIDTH | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		5,
		MENUITEMFLAG_ADJUSTWIDTH | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		6,
		MENUITEMFLAG_ADJUSTWIDTH | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		7,
		MENUITEMFLAG_ADJUSTWIDTH | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		8,
		MENUITEMFLAG_ADJUSTWIDTH | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		9,
		MENUITEMFLAG_ADJUSTWIDTH | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		10,
		MENUITEMFLAG_ADJUSTWIDTH | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		11,
		MENUITEMFLAG_ADJUSTWIDTH | MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
#else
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
		MENUITEMFLAG_LESSLEFTPADDING,
		L_MPMENU_072, // "Teams:"
		0,
		menuhandlerMpTeamsLabel,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		1,
		MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		2,
		MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		3,
		MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		4,
		MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		5,
		MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		6,
		MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		7,
		MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		8,
		MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		9,
		MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		10,
		MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		11,
		MENUITEMFLAG_LOCKABLEMINOR,
		(uintptr_t)&mpMenuTextChrNameForTeamSetup,
		0,
		menuhandlerMpTeamSlot,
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
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_073, // "Auto Team..."
		0,
		(void *)&g_MpAutoTeamMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_074, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpTeamsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_070, // "Team Control"
	g_MpTeamsMenuItems,
	NULL,
	MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

u32 var80085ce8[] = {
	L_MISC_166, // "Random"
	L_MISC_167, // "Select All"
	L_MISC_168, // "Select None"
	L_MISC_169, // "Randomize"
};

/**
 * List handler for the select tune dialog.
 *
 * If multiple tracks are disabled, the listing contains the track listing plus
 * one item for Randomize.
 *
 * If multiple tracks are disabled, the listing contains the track listing plus
 * 3 items for Select All, Select None and Randomize.
 */
MenuItemHandlerResult mpSelectTuneListHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->list.value = mpGetNumUnlockedTracks();

		if (mpGetUsingMultipleTunes()) {
			data->list.value += 3;
		} else {
			data->list.value++;
		}
		break;
	case MENUOP_GETOPTIONTEXT:
		{
			s32 numtracks = mpGetNumUnlockedTracks();

			if (data->list.value < numtracks) {
				return (uintptr_t) mpGetTrackName(data->list.value);
			}

			if (mpGetUsingMultipleTunes()) {
				return (uintptr_t) langGet(var80085ce8[1 + data->list.value - numtracks]);
			}

			return (uintptr_t) langGet(var80085ce8[data->list.value - numtracks]);
		}
	case MENUOP_SET:
		{
			s32 numtracks = mpGetNumUnlockedTracks();

			if (data->list.value < numtracks) {
				if (data->list.unk04 == 0) {
					mpSetTrackSlotEnabled(data->list.value);
				}
				g_Vars.modifiedfiles |= MODFILE_MPSETUP;
			} else if (mpGetUsingMultipleTunes()) {
				s32 index = data->list.value - numtracks;

				switch (index) {
				case 0:
					mpEnableAllMultiTracks();
					g_Vars.modifiedfiles |= MODFILE_MPSETUP;
					break;
				case 1:
					mpDisableAllMultiTracks();
					g_Vars.modifiedfiles |= MODFILE_MPSETUP;
					break;
				case 2:
					mpRandomiseMultiTracks();
					g_Vars.modifiedfiles |= MODFILE_MPSETUP;
					break;
				}
			} else {
				mpSetTrackToRandom();
				g_Vars.modifiedfiles |= MODFILE_MPSETUP;
			}

			// The hover preview (LISTITEMFOCUS above) goes back to the
			// normal menu music on the click that selects, not just when
			// the page closes (owner, 2026-12-19): the preview rode the
			// MENU slot and nothing took it off.
			musicStartMenu();
		}
		break;
	case MENUOP_GETSELECTEDINDEX:
		if (mpGetUsingMultipleTunes()) {
			data->list.value = 0x000fffff;
		} else {
			s32 slotnum = mpGetCurrentTrackSlotNum();

			if (slotnum < 0) {
				data->list.value = mpGetNumUnlockedTracks();
			} else {
				data->list.value = slotnum;
			}
		}
		break;
	case MENUOP_LISTITEMFOCUS:
		if (data->list.value < mpGetNumUnlockedTracks()) {
			musicStartTrackAsMenu(mpGetTrackMusicNum(data->list.value));
		}
		break;
	case MENUOP_GETLISTITEMCHECKBOX:
		{
			s32 numtracks = mpGetNumUnlockedTracks();

			if (mpGetUsingMultipleTunes() && data->list.value < numtracks) {
				data->list.unk04 = mpIsMultiTrackSlotEnabled(data->list.value);
			}
		}
		break;
	}

	return 0;
}

MenuDialogHandlerResult menudialogMpSelectTune(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	if (operation == MENUOP_OPEN) {
		g_MusicInterval240 = 80;
	}

	if (operation == MENUOP_CLOSE) {
		g_MusicInterval240 = 15;
		// Closing without selecting (Back, or the page's own close) ends
		// the hover preview too: the MENU slot goes back to the normal
		// menu music, as it is on the click that selects (SET above).
		musicStartMenu();
	}

	return false;
}

char *mpMenuTextCurrentTrack(struct menuitem *item)
{
	s32 slotnum;

	if (mpGetUsingMultipleTunes()) {
		return langGet(L_MPMENU_066); // "Multiple Tunes"
	}

	slotnum = mpGetCurrentTrackSlotNum();

	if (slotnum >= 0) {
		return mpGetTrackName(slotnum);
	}

	return langGet(L_MPMENU_067); // "Random"
}

MenuItemHandlerResult menuhandlerMpMultipleTunes(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GET:
		return mpGetUsingMultipleTunes();
	case MENUOP_SET:
		mpSetUsingMultipleTunes(data->checkbox.value);
		g_Vars.modifiedfiles |= MODFILE_MPSETUP;
	}

	return 0;
}

/**
 * Music groups, the soundtrack page's half of mptrackfilters.c: the named
 * selections of the Multiple Tunes pool, the way the Random Weapons page
 * keeps its groups (above, menuhandlerMpRandomGroup and friends). Manual is
 * a row because a dropdown cannot show "nothing": a pool ticked by hand is
 * nobody's group, and picking Manual changes nothing.
 */
static s32 s_MusicGroup = -1; // a saved group index, -1 for Manual

extern struct menudialogdef g_MpSaveMusicGroupNameMenuDialog;
extern struct menudialogdef g_MpRemoveMusicGroupMenuDialog;

static MenuItemHandlerResult menuhandlerMpMusicGroup(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = 1 + mpTrackFiltersNum();
		break;
	case MENUOP_GETOPTIONTEXT:
		if (data->dropdown.value == 0) {
			return (uintptr_t) "Manual";
		}
		return (uintptr_t) mpTrackFiltersShown(data->dropdown.value - 1);
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = s_MusicGroup + 1;
		break;
	case MENUOP_SET:
		s_MusicGroup = (s32)data->dropdown.value - 1;
		if (s_MusicGroup >= 0 && mpTrackFiltersApply(s_MusicGroup) == 0) {
			sysLogPrintf(LOG_NOTE, "menu: the music group %d selected nothing here", s_MusicGroup);
		}
		break;
	}

	return 0;
}

static char s_MusicGroupNameDraft[MPSETUP_MAXNAME + 1];

static MenuItemHandlerResult menuhandlerMpSaveMusicGroupRow(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		const struct mptrackfilterentry *entry = mpTrackFiltersGet(s_MusicGroup);

		snprintf(s_MusicGroupNameDraft, sizeof(s_MusicGroupNameDraft), "%s", entry != NULL ? entry->name : "");
		menuPushDialog(&g_MpSaveMusicGroupNameMenuDialog);
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpSaveMusicGroupName(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETTEXT:
		snprintf(data->keyboard.string, MPSETUP_MAXNAME + 1, "%s", s_MusicGroupNameDraft);
		break;
	case MENUOP_SETTEXT:
		{
			s32 found;

			snprintf(s_MusicGroupNameDraft, sizeof(s_MusicGroupNameDraft), "%s", data->keyboard.string);
			found = mpTrackFiltersFind(s_MusicGroupNameDraft);

			sysLogPrintf(LOG_NOTE, "menu: music group name decision: typed `%s` found %d, groups %d, in use %d",
					s_MusicGroupNameDraft, found, mpTrackFiltersNum(), s_MusicGroup);

			if (s_MusicGroupNameDraft[0] == '\0') {
				sysLogPrintf(LOG_NOTE, "menu: a music group saved nothing");
			} else if (found >= 0) {
				mpTrackFiltersUpdate(found);
				s_MusicGroup = found;
			} else if (mpTrackFiltersSave(s_MusicGroupNameDraft) >= 0) {
				s_MusicGroup = mpTrackFiltersNum() - 1;
			} else {
				sysLogPrintf(LOG_NOTE, "menu: a music group named `%s` saved nothing", s_MusicGroupNameDraft);
			}
		}
		break;
	}

	return 0;
}

struct menuitem g_MpSaveMusicGroupNameMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t)"Enter the group name:\n",
		0,
		NULL,
	},
	{
		MENUITEMTYPE_KEYBOARD,
		MPSETUP_MAXNAME,
		0,
		0,
		1,
		menuhandlerMpSaveMusicGroupName,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_SMALLFONT | MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t)"Reusing a group's name\noverwrites that group.\n",
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpSaveMusicGroupNameMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)"Music Group Name",
	g_MpSaveMusicGroupNameMenuItems,
	NULL,
	MENUDIALOGFLAG_LITERAL_TEXT,
	NULL,
};

static s32 s_MusicGroupToDelete = -1;

static MenuItemHandlerResult menuhandlerMpRemoveMusicGroupConfirm(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		const s32 deleted = s_MusicGroupToDelete;

		if (mpTrackFiltersDelete(deleted)) {
			sysLogPrintf(LOG_NOTE, "menu: the music group %d was deleted", deleted);
			s_MusicGroup = -1;
		} else {
			sysLogPrintf(LOG_NOTE, "menu: the music group %d was not there to delete", deleted);
		}

		s_MusicGroupToDelete = -1;
	}

	return 0;
}

static MenuItemHandlerResult menuhandlerMpRemoveMusicGroupRow(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_CHECKDISABLED:
		return s_MusicGroup < 0;
	case MENUOP_SET:
		s_MusicGroupToDelete = s_MusicGroup;
		menuPushDialog(&g_MpRemoveMusicGroupMenuDialog);
		break;
	}

	return 0;
}

static char s_RemoveMusicGroupAsk[MPSETUP_MAXNAME + 32];

static char *menutextRemoveMusicGroup(struct menuitem *item)
{
	const struct mptrackfilterentry *entry = mpTrackFiltersGet(s_MusicGroupToDelete);

	snprintf(s_RemoveMusicGroupAsk, sizeof(s_RemoveMusicGroupAsk), "Delete the group %s?\n",
			entry != NULL ? entry->name : "(gone)");

	return s_RemoveMusicGroupAsk;
}

struct menuitem g_MpRemoveMusicGroupMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t) menutextRemoveMusicGroup,
		0,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_LESSLEFTPADDING,
		(uintptr_t)"The tunes it selects stay selected.\n",
		0,
		NULL,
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
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG | MENUITEMFLAG_SELECTABLE_CENTRE,
		L_OPTIONS_385, // "No"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG | MENUITEMFLAG_SELECTABLE_CENTRE,
		L_OPTIONS_386, // "Yes"
		0,
		menuhandlerMpRemoveMusicGroupConfirm,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpRemoveMusicGroupMenuDialog = {
	MENUDIALOGTYPE_DANGER,
	(uintptr_t)"Delete Music Group",
	g_MpRemoveMusicGroupMenuItems,
	NULL,
	MENUDIALOGFLAG_LITERAL_TEXT,
	NULL,
};

MenuItemHandlerResult mpTeamNameMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	char *name = data->keyboard.string;
	s32 i;

	switch (operation) {
	case MENUOP_GETTEXT:
		i = 0;

		while (g_BossFile.teamnames[g_Menus[g_MpPlayerNum].mpsetup.slotindex][i] != '\n'
				&& g_BossFile.teamnames[g_Menus[g_MpPlayerNum].mpsetup.slotindex][i] != '\0'
				&& i < 11) {
			name[i] = g_BossFile.teamnames[g_Menus[g_MpPlayerNum].mpsetup.slotindex][i];
			i++;
		}

		while (i < 11) {
			name[i] = '\0';
			i++;
		}
		break;
	case MENUOP_SETTEXT:
		i = 0;

		while (i < 11 && name[i] != '\0') {
			g_BossFile.teamnames[g_Menus[g_MpPlayerNum].mpsetup.slotindex][i] = name[i];
			i++;
		}

		g_BossFile.teamnames[g_Menus[g_MpPlayerNum].mpsetup.slotindex][i] = '\n';
		i++;

		while (i < 11) {
			g_BossFile.teamnames[g_Menus[g_MpPlayerNum].mpsetup.slotindex][i] = '\0';
			i++;
		}

		g_Vars.modifiedfiles |= MODFILE_MPSETUP;
		break;
	}

	return 0;
}

/**
 * item->param2 is a text ID for that team's colour. The text IDs for team
 * colours are consecutive, so the index of the team is determined by
 * subtracting the first team's colour text ID.
 */
char *mpMenuTextTeamName(struct menuitem *item)
{
	s32 index = item->param2;
	index -= L_OPTIONS_008;

	return g_BossFile.teamnames[index];
}

MenuItemHandlerResult menuhandlerMpTeamNameSlot(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		g_Menus[g_MpPlayerNum].mpsetup.slotindex = item->param2 - 0x5608;
		menuPushDialog(&g_MpChangeTeamNameMenuDialog);
	}

	return 0;
}

char *func0f17e318(struct menudialogdef *dialogdef)
{
	sprintf(g_StringPointer, langGet(L_MPMENU_056), challengeGetNameBySlot(g_Menus[g_MpPlayerNum].mpsetup.slotindex));
	return g_StringPointer;
}

/**
 * An "Accept" item somewhere. Probably accepting a challenge.
 */
MenuItemHandlerResult menuhandler0017e38c(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
#if VERSION >= VERSION_NTSC_1_0
		challengeUnsetCurrent();
#endif

		menuPopDialog();
		challengeSetCurrentBySlot(g_Menus[g_MpPlayerNum].mpsetup.slotindex);
	}

	return 0;
}

MenuDialogHandlerResult menudialog0017e3fc(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_OPEN:
		g_Menus[g_MpPlayerNum].menumodel.curparams = 0;

		g_Menus[g_MpPlayerNum].training.mpconfig = challengeLoadBySlot(
				g_Menus[g_MpPlayerNum].training.unke1c,
				g_Menus[g_MpPlayerNum].menumodel.allocstart,
				g_Menus[g_MpPlayerNum].menumodel.alloclen);
		break;
	case MENUOP_CLOSE:
		break;
	case MENUOP_TICK:
		if (g_BossFile.locktype == MPLOCKTYPE_CHALLENGE) {
			menuPopDialog();
		}
		break;
	}

	return 0;
}

struct menuitem g_MpSelectTunesMenuItems[] = {
	{
		MENUITEMTYPE_LIST,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		0x00000078,
		0x0000004d,
		mpSelectTuneListHandler,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpSelectTunesMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)&mpMenuTextSelectTuneOrTunes,
	g_MpSelectTunesMenuItems,
	menudialogMpSelectTune,
	MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menuitem g_MpSoundtrackMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		0,
		L_MPMENU_063, // "Current:"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_LABEL,
		0,
		0,
		L_OPTIONS_003, // ""
		(uintptr_t)&mpMenuTextCurrentTrack,
		NULL,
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
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		(uintptr_t)&mpMenuTextSelectTuneOrTunes,
		0,
		(void *)&g_MpSelectTunesMenuDialog,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_064, // "Multiple Tunes"
		0,
		menuhandlerMpMultipleTunes,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Music Group\n",
		0,
		menuhandlerMpMusicGroup,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Save music group\n",
		0,
		menuhandlerMpSaveMusicGroupRow,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Remove music group\n",
		0,
		menuhandlerMpRemoveMusicGroupRow,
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
		L_MPMENU_065, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

static MenuDialogHandlerResult menudialogMpSoundtrack(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	if (operation == MENUOP_OPEN) {
		// which group, if any, the pool as it stands spells: the pool may
		// have been ticked by hand, or restored at startup (above)
		s_MusicGroup = mpTrackFiltersMatching();
	}

	return 0;
}

struct menudialogdef g_MpSoundtrackMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_062, // "Soundtrack"
	g_MpSoundtrackMenuItems,
	menudialogMpSoundtrack,
	MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menuitem g_MpChangeTeamNameMenuItems[] = {
	{
		MENUITEMTYPE_KEYBOARD,
		0,
		0,
		0,
		0,
		mpTeamNameMenuHandler,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpChangeTeamNameMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_061, // "Change Team Name"
	g_MpChangeTeamNameMenuItems,
	NULL,
	0,
	NULL,
};

struct menuitem g_MpTeamNamesMenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_OPTIONS_008, // "Red"
		(uintptr_t)&mpMenuTextTeamName,
		menuhandlerMpTeamNameSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_OPTIONS_009, // "Yellow"
		(uintptr_t)&mpMenuTextTeamName,
		menuhandlerMpTeamNameSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_OPTIONS_010, // "Blue"
		(uintptr_t)&mpMenuTextTeamName,
		menuhandlerMpTeamNameSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_OPTIONS_011, // "Magenta"
		(uintptr_t)&mpMenuTextTeamName,
		menuhandlerMpTeamNameSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_OPTIONS_012, // "Cyan"
		(uintptr_t)&mpMenuTextTeamName,
		menuhandlerMpTeamNameSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_OPTIONS_013, // "Orange"
		(uintptr_t)&mpMenuTextTeamName,
		menuhandlerMpTeamNameSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_OPTIONS_014, // "Pink"
		(uintptr_t)&mpMenuTextTeamName,
		menuhandlerMpTeamNameSlot,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_OPTIONS_015, // "Brown"
		(uintptr_t)&mpMenuTextTeamName,
		menuhandlerMpTeamNameSlot,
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
		L_MPMENU_060, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpTeamNamesMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_059, // "Team Names"
	g_MpTeamNamesMenuItems,
	NULL,
	MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menuitem g_MpConfirmChallengeViaListOrDetailsMenuItems[] = {
	{
		MENUITEMTYPE_SCROLLABLE,
		DESCRIPTION_MPCONFIG,
		0,
		0x0000007c,
		PAL ? 0x78 : 0x68,
		NULL,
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
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LOCKABLEMAJOR,
		L_MPMENU_057, // "Accept"
		0,
		menuhandler0017e38c,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_058, // "Cancel"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpConfirmChallengeViaListOrDetailsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)&func0f17e318,
	g_MpConfirmChallengeViaListOrDetailsMenuItems,
	menudialog0017e3fc,
	MENUDIALOGFLAG_STARTSELECTS | MENUDIALOGFLAG_MPLOCKABLE,
	NULL,
};

struct menuitem g_MpChallengesListOrDetailsMenuItems[] = {
	{
		MENUITEMTYPE_LIST,
		0,
		MENUITEMFLAG_LIST_CUSTOMRENDER,
		0x00000078,
		0x00000068,
		mpChallengesListMenuHandler,
	},
#if VERSION < VERSION_NTSC_1_0
	{
		MENUITEMTYPE_LABEL,
		2,
		MENUITEMFLAG_LESSLEFTPADDING | MENUITEMFLAG_LABEL_ALTCOLOUR,
		0x7f179198,
		0,
		(void *)0x7f1790a8,
	},
#endif
	{
		MENUITEMTYPE_SCROLLABLE,
		DESCRIPTION_MPCHALLENGE,
		0,
		0x0000007c,
		PAL ? 0x78 : 0x68,
		menuhandler0017e9d8,
	},
	{
		MENUITEMTYPE_SEPARATOR,
		0,
		0,
		0,
		0,
		menuhandler0017e9d8,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		0,
		L_MPWEAPONS_171, // "Start Challenge"
		0,
		menuhandlerMpStartChallenge,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		0,
		L_MPMENU_051, // "Abort Challenge"
		0,
		menuhandlerMpAbortChallenge,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpChallengeListOrDetailsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
#if VERSION >= VERSION_NTSC_1_0
	(uintptr_t)&mpMenuTextChallengeName,
#else
	0x5032,
#endif
	g_MpChallengesListOrDetailsMenuItems,
	mpCombatChallengesMenuDialog,
#if VERSION >= VERSION_NTSC_1_0
	0x00000808,
#else
	MENUDIALOGFLAG_DROPOUTONCLOSE,
#endif
	NULL,
};

struct menudialogdef g_MpAdvancedSetupViaAdvChallengeMenuDialog;

struct menudialogdef g_MpChallengeListOrDetailsViaAdvChallengeMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
#if VERSION >= VERSION_NTSC_1_0
	(uintptr_t)&mpMenuTextChallengeName,
#else
	0x5032,
#endif
	g_MpChallengesListOrDetailsMenuItems,
	mpCombatChallengesMenuDialog,
#if VERSION >= VERSION_NTSC_1_0
	0x00000808,
	&g_MpAdvancedSetupViaAdvChallengeMenuDialog,
#else
	MENUDIALOGFLAG_DROPOUTONCLOSE,
	&g_MpAdvancedSetupMenuDialog,
#endif
};

struct menuitem g_MpConfirmChallengeMenuItems[] = {
	{
		MENUITEMTYPE_SCROLLABLE,
		DESCRIPTION_MPCONFIG,
		0,
		0x0000007c,
		PAL ? 0x78 : 0x68,
		NULL,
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
		0,
		L_MPMENU_057, // "Accept"
		0,
		menuhandler0017ec64,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_058, // "Cancel"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpConfirmChallengeMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)&func0f17e318,
	g_MpConfirmChallengeMenuItems,
	menudialog0017e3fc,
	MENUDIALOGFLAG_STARTSELECTS,
	NULL,
};

/**
 * Colour of a completed challenge star. Stock challenges stay gold as before;
 * a Plus challenge uses the medal level stored for that player-count tier.
 */
static u32 mpChallengeStarColour(s32 slot, s32 numplayers, u8 fade)
{
	u32 rgb;

	if (!g_ChallengeMode) {
		rgb = 0xffe56500;
	} else {
		switch (challengeGetMedalBySlot(slot, numplayers)) {
		case 3: {
			// Perfect: a bright holographic purple that shimmers.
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
	}

#if VERSION >= VERSION_NTSC_1_0
	rgb = (rgb & 0xffffff00) | ((fade * 0xff) >> 8);
#else
	rgb |= 0xff;
#endif
	return rgb;
}

MenuItemHandlerResult mpChallengesListMenuHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	Gfx *gdl;
	struct menuitemrenderdata *renderdata;
	s32 x;
	s32 y;
	s32 maxchrs;
	s32 marginleft;
	s32 i;

	switch (operation) {
	case MENUOP_CHECKHIDDEN:
		if (g_BossFile.locktype == MPLOCKTYPE_CHALLENGE) {
			return 1;
		}
		break;
	case MENUOP_GETOPTIONCOUNT:
		data->list.value = challengeGetNumAvailable();
		break;
	case MENUOP_SET:
		if (data->list.unk04 != 0) {
			data->list.unk04 = 2;
		}

		g_Menus[g_MpPlayerNum].mpsetup.slotindex = data->list.value;

		if (item->param == 0) {
			menuPushDialog(&g_MpConfirmChallengeViaListOrDetailsMenuDialog);
		} else if (IS4MB()) {
			menuPushDialog(&g_MpConfirmChallenge4MbMenuDialog);
		} else {
			menuPushDialog(&g_MpConfirmChallengeMenuDialog);
		}
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->list.value = 0xfffff;
		break;
	case MENUOP_GETOPTGROUPCOUNT:
		data->list.value = 0;
		break;
	case MENUOP_GETOPTGROUPTEXT:
		return 0;
	case MENUOP_GETGROUPSTARTINDEX:
		data->list.groupstartindex = 0;
		break;
	case MENUOP_RENDER:
		gdl = data->type19.gdl;
		renderdata = data->type19.renderdata2;
		marginleft = 10;
		maxchrs = 4;

		if (IS4MB()) {
			maxchrs = 2;
		}

		x = renderdata->x + 10;
		y = renderdata->y + 1;

		gdl = text0f153628(gdl);
		gdl = textRenderProjected(gdl, &x, &y, challengeGetNameBySlot(data->type19.unk04), g_CharsHandelGothicSm, g_FontHandelGothicSm, renderdata->colour, viGetWidth(), viGetHeight(), 0, 0);
		gdl = text0f153780(gdl);

		gDPPipeSync(gdl++);
		gDPSetTexturePersp(gdl++, G_TP_NONE);
		gDPSetAlphaCompare(gdl++, G_AC_NONE);
		gDPSetTextureLOD(gdl++, G_TL_TILE);
		gDPSetTextureConvert(gdl++, G_TC_FILT);

		texSelect(&gdl, &g_TexGeneralConfigs[35], 2, 0, 2, 1, NULL);

		gDPSetCycleType(gdl++, G_CYC_1CYCLE);
		gDPSetTextureFilter(gdl++, G_TF_POINT);

		for (i = 0; i < maxchrs; i++) {
			if (challengeIsCompletedByAnyChrWithNumPlayersBySlot(data->type19.unk04, i + 1)) {
				gDPSetEnvColorViaWord(gdl++,
						mpChallengeStarColour(data->type19.unk04, i + 1, renderdata->colour & 0xff));
			} else {
#if VERSION >= VERSION_NTSC_1_0
				gDPSetEnvColorViaWord(gdl++, (renderdata->colour & 0xff) * 0xff >> 8 | 0x43430000);
#else
				gDPSetEnvColorViaWord(gdl++, 0x434300ff);
#endif
			}

			gDPSetCombineLERP(gdl++,
				TEXEL0, 0, ENVIRONMENT, 0,
				TEXEL0, 0, ENVIRONMENT, 0,
				TEXEL0, 0, ENVIRONMENT, 0,
				TEXEL0, 0, ENVIRONMENT, 0);

			gSPTextureRectangle(gdl++,
				((renderdata->x + marginleft) << 2) * g_ScaleX, (renderdata->y + 11) << 2,
				((renderdata->x + marginleft + 11) << 2) * g_ScaleX, (renderdata->y + 22) << 2,
				G_TX_RENDERTILE, 0, 0x0160, 1024 / g_ScaleX, -1024);

			marginleft += 13;
		}
		return (uintptr_t)gdl;
	case MENUOP_GETOPTIONHEIGHT:
		data->list.value = 26;
		break;
	}

	return 0;
}

/**
 * This is for a separator and fixed height thing in the dialog at:
 * Combat Simulator > Advanced Setup > Challenges > pick one > Accept
 */
MenuItemHandlerResult menuhandler0017e9d8(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKHIDDEN) {
		if (g_BossFile.locktype != MPLOCKTYPE_CHALLENGE) {
			return true;
		}
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpAbortChallenge(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKHIDDEN) {
		if (g_BossFile.locktype != MPLOCKTYPE_CHALLENGE) {
			return true;
		}
	}

	if (operation == MENUOP_SET) {
		challengeRemovePlayerLock();
	}

	return 0;
}

#ifndef PLATFORM_N64
/**
 * Start Game, watching rather than playing.
 *
 * Readying up is the same act either way - this pushes the dialog the stock
 * item opens, and the match begins when every player has - so the only
 * difference is the one-shot armed afterwards. Afterwards because the push runs
 * menudialogMpReady()'s MENUOP_OPEN synchronously, and that clears it.
 *
 * The one-shot is global, so in splitscreen this starts every player
 * spectating rather than the one who chose it. That is the same limit
 * g_Vars.bondvisible already puts on splitscreen spectating.
 */
MenuItemHandlerResult menuhandlerMpSpectatorStartGame(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		menuPushDialog(&g_MpReadyMenuDialog);
		modSpectateStartNext();
	}

	return 0;
}
#endif

MenuItemHandlerResult menuhandlerMpStartChallenge(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKHIDDEN) {
		if (g_BossFile.locktype != MPLOCKTYPE_CHALLENGE) {
			return true;
		}
	}
	if (operation == MENUOP_SET) {
		menuPushDialog(&g_MpReadyMenuDialog);
	}

	return 0;
}

// The buffer behind the right-column description of the two entry lists.
static u8 s_MpChallengeDescCfg[0x1ca];

char *mpMenuTextChallengeName(struct menuitem *item)
{
#if VERSION >= VERSION_NTSC_1_0
	if (g_BossFile.locktype != MPLOCKTYPE_CHALLENGE) {
		return langGet(L_MPMENU_050); // "Combat Challenges"
	}
#endif

	sprintf(g_StringPointer, "%s:\n", challengeGetName(challengeGetCurrent()));
	return g_StringPointer;
}

MenuDialogHandlerResult mpCombatChallengesMenuDialog(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	if (operation == MENUOP_OPEN) {
		// the stock Challenges list always uses the standard dataset (the
		// Plus wrapper sets mode 1 after this returns - see below)
		g_ChallengeMode = 0;
		// LISTITEMFOCUS only fires on cursor movement, so seed the right column
		// with the first available challenge's description on open
		g_Menus[g_MpPlayerNum].training.mpconfig = challengeLoadBySlot(0, s_MpChallengeDescCfg,
				sizeof(s_MpChallengeDescCfg));
	}

	if (operation == MENUOP_TICK) {
		if (g_BossFile.locktype == MPLOCKTYPE_CHALLENGE
				&& g_Menus[g_MpPlayerNum].curdialog
				&& g_Menus[g_MpPlayerNum].curdialog->definition == dialogdef
				&& !challengeIsLoaded()) {
			g_Menus[g_MpPlayerNum].menumodel.curparams = 0x4fac5ace;

			challengeLoadAndStoreCurrent(
					g_Menus[g_MpPlayerNum].menumodel.allocstart,
					g_Menus[g_MpPlayerNum].menumodel.alloclen);
		}
	}

	if (operation == MENUOP_CLOSE) {
		if (g_Menus[g_MpPlayerNum].menumodel.curparams == 0x4fac5ace) {
			challengeUnsetCurrent();
		}
	}

	return 0;
}

MenuItemHandlerResult menuhandler0017ec64(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		challengeSetCurrentBySlot(g_Menus[g_MpPlayerNum].mpsetup.slotindex);
		func0f0f820c(&g_MpQuickGoMenuDialog, 3);
	}

	return 0;
}

// The entry lists (Challenges and Challenges+) share this handler. The stock
// one is used for everything except focus and selection: focus loads the
// highlighted challenge's description into the right column, and selecting a
// row is the choice - apply it and go to Ready, with no confirm popup. Back
// (B / Escape) closes the list without changing the selection.
static MenuItemHandlerResult mpChallengesEntryListHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKHIDDEN) {
		return 0;
	}

	if (operation == MENUOP_LISTITEMFOCUS) {
		g_Menus[g_MpPlayerNum].training.mpconfig = challengeLoadBySlot(data->list.value, s_MpChallengeDescCfg,
				sizeof(s_MpChallengeDescCfg));
		return 0;
	}

	if (operation == MENUOP_SET) {
		g_Menus[g_MpPlayerNum].mpsetup.slotindex = data->list.value;
		challengeSetCurrentBySlot(data->list.value);
		func0f0f820c(&g_MpQuickGoMenuDialog, 3);
		return 0;
	}

	return mpChallengesListMenuHandler(operation, item, data);
}

struct menuitem g_MpChallengesMenuItems[] = {
	{
		MENUITEMTYPE_LIST,
		1,
		MENUITEMFLAG_LIST_CUSTOMRENDER,
		0x00000078,
		0x00000068,
		mpChallengesEntryListHandler,
	},
#ifndef PLATFORM_N64
	{
		// right column: the player-count tabs above the description
		MENUITEMTYPE_TABS,
		0,
		MENUITEMFLAG_NEWCOLUMN,
		0x000000a0,
		0x000000f0,
		challengeTierTabsMenuHandler,
	},
#endif
	{
		// right column: the highlighted challenge's own description
		MENUITEMTYPE_SCROLLABLE,
		DESCRIPTION_MPCONFIG,
#ifndef PLATFORM_N64
		0,
#else
		MENUITEMFLAG_NEWCOLUMN,
#endif
		0x0000007c,
		PAL ? 0x78 : 0x68,
		NULL,
	},
	{
		// under the description: bonus stars need an in-time finish. The
		// handler draws its panel below the dialog; this row is 2 units.
		MENUITEMTYPE_LIST,
		0,
		MENUITEMFLAG_LIST_CUSTOMRENDER,
		0x000000a0,
		0x00000002,
		challengeTimeLimitNoteMenuHandler,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpChallengesMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_050, // "Combat Challenges"
	g_MpChallengesMenuItems,
	mpCombatChallengesMenuDialog,
	0,
	NULL,
};

// Challenges+: the same list widget and items, but its OPEN switches to the
// separate dataset. Do this AFTER the stock handler returns - that one sets
// mode 0 on open - and re-seed the right column from the Plus config.
static MenuDialogHandlerResult mpCombatChallengesPlusMenuDialog(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	MenuDialogHandlerResult result = mpCombatChallengesMenuDialog(operation, dialogdef, data);

	if (operation == MENUOP_OPEN) {
		g_ChallengeMode = 1;
		g_Menus[g_MpPlayerNum].training.mpconfig = challengeLoadBySlot(0, s_MpChallengeDescCfg,
				sizeof(s_MpChallengeDescCfg));
	}

	return result;
}

struct menudialogdef g_MpChallengesPlusMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t)"Challenges+",
	g_MpChallengesMenuItems,
	mpCombatChallengesPlusMenuDialog,
	MENUDIALOGFLAG_LITERAL_TEXT,
	NULL,
};

MenuItemHandlerResult menuhandlerMpLock(s32 operation, struct menuitem *item, union handlerdata *data)
{
	u16 labels[] = {
		L_MPMENU_045, // "None"
		L_MPMENU_046, // "Last Winner"
		L_MPMENU_047, // "Last Loser"
		L_MPMENU_048, // "Random"
	};

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = mpGetLockType() == MPLOCKTYPE_CHALLENGE ? 1 : 5;
		break;
	case MENUOP_GETOPTIONTEXT:
		if (mpGetLockType() == MPLOCKTYPE_CHALLENGE) {
			return (uintptr_t) langGet(L_MPMENU_049); // "Challenge"
		}
		if (data->dropdown.value <= 3) {
			return (uintptr_t) langGet(labels[data->dropdown.value]);
		}
		if (mpGetLockType() == MPLOCKTYPE_PLAYER) {
			return (uintptr_t) g_PlayerConfigsArray[mpGetLockPlayerNum()].base.name;
		}
		return (uintptr_t) mpGetCurrentPlayerName(item);
	case MENUOP_SET:
		if (mpGetLockType() != MPLOCKTYPE_CHALLENGE) {
			mpSetLock(data->dropdown.value, g_MpPlayerNum);
		}
		g_Vars.modifiedfiles |= MODFILE_MPSETUP;
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = mpGetLockType() == MPLOCKTYPE_CHALLENGE ? 0 : mpGetLockType();
		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpSavePlayer(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		if (g_PlayerConfigsArray[g_MpPlayerNum].fileguid.fileid == 0) {
			filemgrPushSelectLocationDialog(6, FILETYPE_MPPLAYER);
		} else {
			menuPushDialog(&g_MpSavePlayerMenuDialog);
		}
	}

	return 0;
}

char *mpMenuTextSavePlayerOrCopy(struct menuitem *item)
{
	if (g_PlayerConfigsArray[g_MpPlayerNum].fileguid.fileid == 0) {
		return langGet(L_MPMENU_038); // "Save Player"
	}

	return langGet(L_MPMENU_039); // "Save Copy of Player"
}

MenuItemHandlerResult menuhandler0017ef30(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		if (g_Vars.stagenum == STAGE_CITRAINING) {
			if (IS4MB()) {
				func0f0f820c(&g_CiMenuViaPauseMenuDialog, 2);
			} else {
				func0f0f820c(&g_CiMenuViaPcMenuDialog, 2);
			}
		} else {
			func0f0f820c(&g_SoloMissionPauseMenuDialog, 2);
		}
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpSaveSettings(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		if (g_MpCurrentSetup < 0) {
			menuPushDialog(&g_MpSaveSetupNameMenuDialog);
		}
		else {
			menuPushDialog(&g_MpSaveSetupExistsMenuDialog);
		}
	}

	return 0;
}

char *mpMenuTextArenaName(struct menuitem *item)
{
	s32 i;

	for (i = 0; i != ARRAYCOUNT(g_MpArenas); i++) {
		if (g_MpArenas[i].stagenum == g_MpSetup.stagenum) {
			return mpGetArenaName(i);
		}
	}

	return "\n";
}

char *mpMenuTextWeaponSetName(struct menuitem *item)
{
	return mpGetWeaponSetName(mpGetWeaponSet());
}

/**
 * Grey out the Weapons tab in every setup dialog while a fixed-loadout mode
 * owns the guns. Called both when a dialog opens and as soon as the scenario
 * changes in its child dialog, so the flag is correct whichever way the player
 * reaches the page. The Quick Start and 4MB dialogs have their own item arrays
 * and used to stay enterable.
 */
void mpUpdateSetupWeaponLocks(void)
{
	bool locked = mpScenarioHasFixedLoadout(g_MpSetup.scenario);
	u32 flag = MENUITEMFLAG_ALWAYSDISABLED;

	if (locked) {
		g_MpAdvancedSetupMenuItems[3].flags |= flag;
		g_MpQuickTeamGameSetupMenuItems[3].flags |= flag;
		g_AdvancedSetup4MbMenuItems[5].flags |= flag;
	} else {
		g_MpAdvancedSetupMenuItems[3].flags &= ~flag;
		g_MpQuickTeamGameSetupMenuItems[3].flags &= ~flag;
		g_AdvancedSetup4MbMenuItems[5].flags &= ~flag;
	}
}

MenuDialogHandlerResult menudialogMpGameSetup(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	if (operation == MENUOP_OPEN) {
		g_Vars.mpsetupmenu = MPSETUPMENU_ADVSETUP;
		g_Vars.usingadvsetup = true;

		mpUpdateSetupWeaponLocks();

		// Quick Start only holds a simulant *count*; the slots themselves are
		// not created until mpStartMatch(). Advanced Setup lists slots, and
		// saving a setup serialises slots, so materialise the roster here.
		// Clearing mpquickteam afterwards hands control to Advanced Setup and
		// stops mpConfigureQuickTeamSimulants() creating a second copy at
		// match start, or mpConfigureQuickTeamPlayers() wiping this one.
		if (g_Vars.mpquickteam != MPQUICKTEAM_NONE) {
			mpConfigureQuickTeamSimulants();
			g_Vars.mpquickteam = MPQUICKTEAM_NONE;
		}
	}

	return false;
}

MenuDialogHandlerResult menudialogMpQuickGo(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	if (operation == MENUOP_OPEN) {
		g_Vars.mpsetupmenu = MPSETUPMENU_QUICKGO;
	}

	return false;
}

void mpConfigureQuickTeamPlayers(void)
{
	s32 i;

	if (g_Vars.mpquickteam != MPQUICKTEAM_NONE) {
		for (i = 0; i < MAX_BOTS; i++) {
			mpRemoveSimulant(i);
		}

		switch (g_Vars.mpquickteam) {
		case MPQUICKTEAM_PLAYERSONLY:
			g_MpSetup.options &= ~MPOPTION_TEAMSENABLED;
			break;
		case MPQUICKTEAM_PLAYERSANDSIMS:
			g_MpSetup.options &= ~MPOPTION_TEAMSENABLED;
			break;
		case MPQUICKTEAM_PLAYERSTEAMS:
			g_MpSetup.options |= MPOPTION_TEAMSENABLED;

			for (i = 0; i < MAX_LOCAL_PLAYERS; i++) {
				g_PlayerConfigsArray[i].base.team = g_Vars.mpplayerteams[i];
			}

			break;
		case MPQUICKTEAM_PLAYERSVSSIMS:
			g_MpSetup.options |= MPOPTION_TEAMSENABLED;

			for (i = 0; i < MAX_LOCAL_PLAYERS; i++) {
				g_PlayerConfigsArray[i].base.team = 0;
			}

			break;
		case MPQUICKTEAM_PLAYERSIMTEAMS:
			g_MpSetup.options |= MPOPTION_TEAMSENABLED;

			for (i = 0; i < MAX_LOCAL_PLAYERS; i++) {
				g_PlayerConfigsArray[i].base.team = i;
			}

			break;
		}
	}
}

void mpConfigureQuickTeamSimulants(void)
{
	struct mpchrconfig *mpchr;
	s32 numchrs;
	s32 botnum;
	s32 i;
	s32 j;

	if (g_Vars.mpquickteam != MPQUICKTEAM_NONE) {
		switch (g_Vars.mpquickteam) {
		case MPQUICKTEAM_PLAYERSANDSIMS:
			for (i = 0; i < g_Vars.mpquickteamnumsims; i++) {
				botnum = mpGetSlotForNewBot();

				if (botnum >= 0) {
					mpCreateBotFromProfile(botnum, g_Vars.mpsimdifficulty);
				}
			}

			mpGenerateBotNames();
			break;
		case MPQUICKTEAM_PLAYERSVSSIMS:
			for (i = 0; i < g_Vars.mpquickteamnumsims; i++) {
				botnum = mpGetSlotForNewBot();

				if (botnum >= 0) {
					mpCreateBotFromProfile(botnum, g_Vars.mpsimdifficulty);
				}
			}

			mpGenerateBotNames();

			for (i = 0; i < ARRAYCOUNT(g_BotConfigsArray); i++) {
				g_BotConfigsArray[i].base.team = 1;
			}

			break;
		case MPQUICKTEAM_PLAYERSIMTEAMS:
			for (i = mpGetNumChrs() - 1; i >= 0; i--) {
				mpchr = mpGetChrConfigBySlotNum(i);

				for (j = 0; j < g_Vars.unk0004a0; j++) {
					botnum = mpGetSlotForNewBot();

					if (botnum >= 0) {
						mpCreateBotFromProfile(botnum, g_Vars.mpsimdifficulty);
						g_BotConfigsArray[botnum].base.team = mpchr->team;
					}
				}
			}

			mpGenerateBotNames();
			break;
		case MPQUICKTEAM_PLAYERSONLY:
		case MPQUICKTEAM_PLAYERSTEAMS:
			break;
		}
	}
}

void func0f17f428(void)
{
	mpConfigureQuickTeamPlayers();

	if (IS4MB()) {
		func0f0f820c(&g_MpQuickGo4MbMenuDialog, MENUROOT_4MBMAINMENU);
	} else {
		func0f0f820c(&g_MpQuickGoMenuDialog, MENUROOT_MPSETUP);
	}
}

MenuItemHandlerResult menuhandlerMpFinishedSetup(s32 operation, struct menuitem *item, union handlerdata *data)
{
#if VERSION >= VERSION_NTSC_1_0
	if (operation == MENUOP_CHECKPREFOCUSED) {
		return true;
	}
#endif

	if (operation == MENUOP_SET) {
		func0f17f428();
	}

	return 0;
}

MenuItemHandlerResult menuhandlerQuickTeamSeparator(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_CHECKHIDDEN) {
		if (g_Vars.mpquickteam == MPQUICKTEAM_PLAYERSONLY) {
			return true;
		}
	}

	return 0;
}

MenuItemHandlerResult menuhandlerPlayerTeam(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
#if VERSION >= VERSION_JPN_FINAL
		data->dropdown.value = scenarioGetMaxTeams();
#else
		data->dropdown.value = MAX_TEAMS;
#endif
		break;
	case MENUOP_GETOPTIONTEXT:
		return (uintptr_t) &g_BossFile.teamnames[data->dropdown.value];
	case MENUOP_SET:
		g_Vars.mpplayerteams[item->param] = data->dropdown.value;
		break;
	case MENUOP_GETSELECTEDINDEX:
#if VERSION >= VERSION_JPN_FINAL
		if (g_Vars.mpplayerteams[item->param] >= scenarioGetMaxTeams()) {
			g_Vars.mpplayerteams[item->param] %= scenarioGetMaxTeams();
		}
#endif
		data->dropdown.value = g_Vars.mpplayerteams[item->param];
		break;
	case MENUOP_CHECKHIDDEN:
		if (g_Vars.mpquickteam != MPQUICKTEAM_PLAYERSTEAMS) {
			return true;
		}
		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpNumberOfSimulants(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = mpGetSimSlotCap();
		break;
	case MENUOP_GETOPTIONTEXT:
		sprintf(g_StringPointer, "%d\n", data->dropdown.value + 1);
		return (uintptr_t) g_StringPointer;
	case MENUOP_SET:
		g_Vars.mpquickteamnumsims = data->dropdown.value + 1;
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = g_Vars.mpquickteamnumsims - 1;
		break;
	case MENUOP_CHECKHIDDEN:
		if (g_Vars.mpquickteam != MPQUICKTEAM_PLAYERSANDSIMS
				&& g_Vars.mpquickteam != MPQUICKTEAM_PLAYERSVSSIMS) {
			return true;
		}
		break;
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpSimulantsPerTeam(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		data->dropdown.value = 2;
		break;
	case MENUOP_GETOPTIONTEXT:
		sprintf(g_StringPointer, "%d\n", data->dropdown.value + 1);
		return (uintptr_t) g_StringPointer;
	case MENUOP_SET:
		g_Vars.unk0004a0 = data->dropdown.value + 1;
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = g_Vars.unk0004a0 - 1;
		break;
	case MENUOP_CHECKHIDDEN:
		if (g_Vars.mpquickteam != MPQUICKTEAM_PLAYERSIMTEAMS) {
			return true;
		}
		break;
	}

	return 0;
}

MenuItemHandlerResult mpQuickTeamSimulantDifficultyHandler(s32 operation, struct menuitem *item, union handlerdata *data)
{
	s32 count = 0;
	s32 i;

	switch (operation) {
	case MENUOP_GETOPTIONCOUNT:
		for (i = 0; i < NUM_BOTDIFFS; i++) {
			s32 diff = mpGetDifficultyFromOrderIndex(i);

			if (challengeIsFeatureUnlocked(g_BotProfiles[diff].requirefeature)) {
				count++;
			}
		}

		data->dropdown.value = count;
		break;
	case MENUOP_GETOPTIONTEXT:
		for (i = 0; i < NUM_BOTDIFFS; i++) {
			s32 diff = mpGetDifficultyFromOrderIndex(i);

			if (challengeIsFeatureUnlocked(g_BotProfiles[diff].requirefeature)) {
				if (count == data->dropdown.value) {
					return (uintptr_t) langGet(mpGetDifficultyLabel(diff));
				}

				count++;
			}
		}
		break;
	case MENUOP_SET:
		g_Vars.mpsimdifficulty = mpGetDifficultyFromOrderIndex(data->dropdown.value);
		break;
	case MENUOP_GETSELECTEDINDEX:
		data->dropdown.value = mpGetDifficultyOrderIndex(g_Vars.mpsimdifficulty);
		break;
	case MENUOP_CHECKHIDDEN:
		if (g_Vars.mpquickteam != MPQUICKTEAM_PLAYERSANDSIMS
				&& g_Vars.mpquickteam != MPQUICKTEAM_PLAYERSVSSIMS
				&& g_Vars.mpquickteam != MPQUICKTEAM_PLAYERSIMTEAMS) {
			return true;
		}
	}

	return 0;
}

MenuItemHandlerResult menuhandlerMpQuickTeamOption(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		g_Vars.mpquickteam = item->param;

		if (mpGetWeaponSet() >= func0f189058(0)) {
			// the game's first set, not the list's first: that is one of the
			// player's own whenever they have saved any
			mpSetWeaponSet(mpWeaponSetStockOfferedFirst());
		}

		if (g_Vars.mpquickteam == MPQUICKTEAM_PLAYERSONLY ||
				g_Vars.mpquickteam == MPQUICKTEAM_PLAYERSANDSIMS) {
			if (g_MpSetup.scenario == MPSCENARIO_KINGOFTHEHILL ||
					g_MpSetup.scenario == MPSCENARIO_CAPTURETHECASE) {
				g_MpSetup.scenario = MPSCENARIO_COMBAT;
			}
		}

		menuPushDialog(&g_MpQuickTeamGameSetupMenuDialog);
	}

	return 0;
}

MenuDialogHandlerResult menudialogCombatSimulator(s32 operation, struct menudialogdef *dialogdef, union handlerdata *data)
{
	if (operation == MENUOP_OPEN) {
		g_Vars.waitingtojoin[0] = false;
		g_Vars.waitingtojoin[1] = false;
		g_Vars.waitingtojoin[2] = false;
		g_Vars.waitingtojoin[3] = false;
	}

	if (g_Menus[g_MpPlayerNum].curdialog
			&& g_Menus[g_MpPlayerNum].curdialog->definition == &g_CombatSimulatorMenuDialog
			&& operation == MENUOP_TICK) {
		g_Vars.mpsetupmenu = MPSETUPMENU_GENERAL;
		g_Vars.mpquickteam = MPQUICKTEAM_NONE;
		g_Vars.usingadvsetup = false;
		challengeUnsetCurrent();
		challengeRemovePlayerLock();
	}

	return false;
}

MenuItemHandlerResult menuhandlerMpAdvancedSetup(s32 operation, struct menuitem *item, union handlerdata *data)
{
	if (operation == MENUOP_SET) {
		func0f0f820c(&g_MpAdvancedSetupMenuDialog, 3);
	}

	return 0;
}

/**
 * When a player is loading a saved setup, check which dialogs the other players
 * have open and close them if they no longer apply or need to be updated.
 */
void mpCloseDialogsForNewSetup(void)
{
	s32 i;
	s32 prevplayernum = g_MpPlayerNum;
	s32 j;
	s32 k;

	// Loop through each player
	for (i = 0; i < MAX_PLAYERS; i++) {
		g_MpPlayerNum = i;

		// If they have a menu open
		if (g_Menus[g_MpPlayerNum].curdialog) {
			bool ok = false;

			// Repeat the following steps until we've stopped finding dialogs
			// that should be closed
			while (!ok) {
				ok = true;

				// Loop through each layer of menus
				for (j = 0; j < g_Menus[g_MpPlayerNum].depth; j++) {
					// Loop through the siblings (left/right) in this layer
					for (k = 0; k < g_Menus[g_MpPlayerNum].layers[j].numsiblings; k++) {
						if (g_Menus[g_MpPlayerNum].layers[j].siblings[k]) {
							struct menudialogdef *dialogdef = g_Menus[g_MpPlayerNum].layers[j].siblings[k]->definition;

							if (dialogdef == &g_MpSaveSetupNameMenuDialog) ok = false;
							if (dialogdef == &g_MpSaveSetupExistsMenuDialog) ok = false;
							if (dialogdef == &g_MpAddSimulantMenuDialog) ok = false;
							if (dialogdef == &g_MpChangeSimulantMenuDialog) ok = false;
							if (dialogdef == &g_MpEditSimulantMenuDialog) ok = false;
							if (dialogdef == &g_MpCombatOptionsMenuDialog) ok = false;
							if (dialogdef == &g_HtbOptionsMenuDialog) ok = false;
							if (dialogdef == &g_CtcOptionsMenuDialog) ok = false;
							if (dialogdef == &g_KohOptionsMenuDialog) ok = false;
							if (dialogdef == &g_HtmOptionsMenuDialog) ok = false;
							if (dialogdef == &g_PacOptionsMenuDialog) ok = false;
						}
					}
				}

				// Close the leaf layer
				if (!ok) {
					menuPopDialog();
				}
			}
		}
	}

	g_MpPlayerNum = prevplayernum;
}

struct menudialogdef g_MpAbortMenuDialog;

struct menuitem g_MpStuffMenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_041, // "Soundtrack"
		0,
		(void *)&g_MpSoundtrackMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_042, // "Team Names"
		0,
		(void *)&g_MpTeamNamesMenuDialog,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_044, // "Lock"
		0,
		menuhandlerMpLock,
	},
	{
		MENUITEMTYPE_SEPARATOR,
		0,
		0,
		0,
		0,
		NULL,
	},
#ifdef PLATFORM_N64
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		0,
		L_OPTIONS_216, // "Ratio"
		0,
		menuhandlerScreenRatio,
	},
#endif
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		0,
		L_MPWEAPONS_154, // "Split"
		0,
		menuhandlerScreenSplit,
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
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_036, // "Start Game"
		0,
		(void *)&g_MpReadyMenuDialog,
	},
#ifndef PLATFORM_N64
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Spectator Start Game\n",
		0,
		menuhandlerMpSpectatorStartGame,
	},
#endif
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_037, // "Drop Out"
		0,
		(void *)&g_MpDropOutMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_027, // "Abort Game"
		0,
		(void *)&g_MpAbortMenuDialog,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpStuffMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_040, // "Stuff"
	g_MpStuffMenuItems,
	NULL,
	MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_DROPOUTONCLOSE,
	&g_MpChallengeListOrDetailsMenuDialog,
};

struct menudialogdef g_MpStuffViaAdvChallengeMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_040, // "Stuff"
	g_MpStuffMenuItems,
	NULL,
	MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_DROPOUTONCLOSE,
	NULL,
};

struct menuitem g_MpPlayerSetup234MenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_030, // "Name"
		(uintptr_t)&mpGetCurrentPlayerName,
		(void *)&g_MpPlayerNameMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_031, // "Character"
		0,
		(void *)&g_MpCharacterMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_033, // "Control"
		0,
		(void *)&g_MpControlMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_034, // "Player Options"
		0,
		(void *)&g_MpPlayerOptionsMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_035, // "Statistics"
		0,
		(void *)&g_MpPlayerStatsMenuDialog,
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
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_029, // "Load Player"
		0,
		(void *)&g_MpLoadPlayerMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		0,
		(uintptr_t)&mpMenuTextSavePlayerOrCopy,
		0,
		menuhandlerMpSavePlayer,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpPlayerSetupViaAdvMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_028, // "Player Setup"
	g_MpPlayerSetup234MenuItems,
	NULL,
	MENUDIALOGFLAG_DROPOUTONCLOSE,
	&g_MpStuffMenuDialog,
};

struct menudialogdef g_MpPlayerSetupViaAdvChallengeMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_028, // "Player Setup"
	g_MpPlayerSetup234MenuItems,
	NULL,
	MENUDIALOGFLAG_DROPOUTONCLOSE,
	&g_MpStuffViaAdvChallengeMenuDialog,
};

struct menudialogdef g_MpPlayerSetupViaQuickGoMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_028, // "Player Setup"
	g_MpPlayerSetup234MenuItems,
	NULL,
	0,
	NULL,
};

struct menuitem g_MpAbortMenuItems[] = {
	{
		MENUITEMTYPE_LABEL,
		0,
		MENUITEMFLAG_LESSLEFTPADDING,
		L_MPMENU_053, // "Are you sure you want to abort the game?"
		0,
		NULL,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		0,
		L_MPMENU_054, // "Abort"
		0,
		menuhandler0017ef30,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_055, // "Cancel"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpAbortMenuDialog = {
	MENUDIALOGTYPE_DANGER,
	L_MPMENU_052, // "Abort"
	g_MpAbortMenuItems,
	NULL,
	0,
	NULL,
};

struct menuitem g_MpAdvancedSetupMenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG | MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_019, // "Scenario"
		(uintptr_t)&mpMenuTextScenarioShortName,
		(void *)&g_MpScenarioMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		0,
		L_MPMENU_021, // "Options"
		0,
		menuhandlerMpOpenOptions,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_020, // "Arena"
		(uintptr_t)&mpMenuTextArenaName,
		(void *)&g_MpArenaMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_023, // "Weapons"
		0,
		(void *)&g_MpWeaponsMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_024, // "Limits"
		0,
		(void *)&g_MpLimitsMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPWEAPONS_184, // "Player Handicaps"
		0,
		(void *)&g_MpHandicapsMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_025, // "Simulants"
		0,
		(void *)&g_MpSimulantsMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_022, // "Teams"
		0,
		(void *)&g_MpTeamsMenuDialog,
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
		MENUITEMFLAG_LITERAL_TEXT | MENUITEMFLAG_SELECTABLE_OPENSDIALOG | MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LOCKABLEMAJOR,
		(uintptr_t)"Manage Settings\n",
		0,
		(void *)&g_ManageSettingsDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG | MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LOCKABLEMAJOR,
		L_MPMENU_018, // "Load Settings"
		0,
		(void *)&g_MpLoadSettingsMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LOCKABLEMAJOR,
		L_MPMENU_026, // "Save Settings"
		0,
		menuhandlerMpSaveSettings,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpAdvancedSetupMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_017, // "Game Setup"
	g_MpAdvancedSetupMenuItems,
	menudialogMpGameSetup,
	MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_DROPOUTONCLOSE,
	&g_MpPlayerSetupViaAdvMenuDialog,
};

struct menudialogdef g_MpAdvancedSetupViaAdvChallengeMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_017, // "Game Setup"
	g_MpAdvancedSetupMenuItems,
	menudialogMpGameSetup,
	MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_DROPOUTONCLOSE,
	&g_MpPlayerSetupViaAdvChallengeMenuDialog,
};

struct menuitem g_MpQuickGoMenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MISC_456, // "Start Game"
		0,
		(void *)&g_MpReadyMenuDialog,
	},
#ifndef PLATFORM_N64
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Spectator Start Game\n",
		0,
		menuhandlerMpSpectatorStartGame,
	},
#endif
#if VERSION >= VERSION_NTSC_1_0
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_029, // "Load Player"
		0,
		(void *)&g_MpLoadPlayerMenuDialog,
	},
#endif
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MISC_458, // "Player Settings"
		0,
		(void *)&g_MpPlayerSetupViaQuickGoMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MISC_457, // "Drop Out"
		0,
		(void *)&g_MpDropOutMenuDialog,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpQuickGoMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MISC_460, // "Quick Go"
	g_MpQuickGoMenuItems,
	menudialogMpQuickGo,
	0,
	NULL,
};

struct menuitem g_MpQuickTeamGameSetupMenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG | MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_019, // "Scenario"
		(uintptr_t)&mpMenuTextScenarioShortName,
		(void *)&g_MpQuickTeamScenarioMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		0,
		L_MPMENU_021, // "Options"
		0,
		menuhandlerMpOpenOptions,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_020, // "Arena"
		(uintptr_t)&mpMenuTextArenaName,
		(void *)&g_MpArenaMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_023, // "Weapons"
		(uintptr_t)&mpMenuTextWeaponSetName,
		(void *)&g_MpQuickTeamWeaponsMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG,
		L_MPMENU_024, // "Limits"
		0,
		(void *)&g_MpLimitsMenuDialog,
	},
	{
		MENUITEMTYPE_SEPARATOR,
		0,
		0,
		0x00000082,
		0,
		menuhandlerQuickTeamSeparator,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		0,
		L_MISC_449, // "Player 1 Team"
		0,
		menuhandlerPlayerTeam,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		1,
		0,
		L_MISC_450, // "Player 2 Team"
		0,
		menuhandlerPlayerTeam,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		2,
		0,
		L_MISC_451, // "Player 3 Team"
		0,
		menuhandlerPlayerTeam,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		3,
		0,
		L_MISC_452, // "Player 4 Team"
		0,
		menuhandlerPlayerTeam,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		0,
		L_MISC_453, // "Number Of Simulants"
		0,
		menuhandlerMpNumberOfSimulants,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		0,
		L_MISC_454, // "Simulants Per Team"
		0,
		menuhandlerMpSimulantsPerTeam,
	},
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		0,
		L_MISC_455, // "Simulant Difficulty"
		0,
		mpQuickTeamSimulantDifficultyHandler,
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
		0,
		L_MISC_448, // "Finished Setup"
		0,
		menuhandlerMpFinishedSetup,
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
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LOCKABLEMAJOR,
		L_MPMENU_026, // "Save Settings"
		0,
		menuhandlerMpSaveSettings,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpQuickTeamGameSetupMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MPMENU_017, // "Game Setup"
	g_MpQuickTeamGameSetupMenuItems,
	NULL,
	0,
	NULL,
};

struct menuitem g_MpQuickTeamMenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_BIGFONT,
		L_MISC_463, // "Players Only"
		0,
		menuhandlerMpQuickTeamOption,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		1,
		MENUITEMFLAG_BIGFONT,
		L_MISC_464, // "Players and Simulants"
		0,
		menuhandlerMpQuickTeamOption,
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
		2,
		MENUITEMFLAG_BIGFONT,
		L_MISC_465, // "Player Teams"
		0,
		menuhandlerMpQuickTeamOption,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		3,
		MENUITEMFLAG_BIGFONT,
		L_MISC_466, // "Players vs. Simulants"
		0,
		menuhandlerMpQuickTeamOption,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		4,
		MENUITEMFLAG_BIGFONT,
		L_MISC_467, // "Player-Simulant Teams"
		0,
		menuhandlerMpQuickTeamOption,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_MpQuickTeamMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MISC_462, // "Quick Team"
	g_MpQuickTeamMenuItems,
	NULL,
	MENUDIALOGFLAG_STARTSELECTS,
	NULL,
};

#ifndef PLATFORM_N64
// netplay's Online Game row (port/src/netlobbymenu.c)
char *netLobbyMenuTextOnline(struct menuitem *item);
MenuItemHandlerResult netLobbyMenuHandlerOnline(s32 operation, struct menuitem *item, union handlerdata *data);
#endif

struct menuitem g_CombatSimulatorMenuItems[] = {
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG | MENUITEMFLAG_BIGFONT,
		L_MISC_441, // "Challenges"
		0,
		(void *)&g_MpChallengesMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG | MENUITEMFLAG_BIGFONT | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Challenges+",
		0,
		(void *)&g_MpChallengesPlusMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG | MENUITEMFLAG_BIGFONT,
		L_MISC_442, // "Load/Preset Games"
		0x00000001,
		(void *)&g_MpLoadPresetMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_OPENSDIALOG | MENUITEMFLAG_BIGFONT,
		L_MISC_443, // "Quick Start"
		0x00000002,
		(void *)&g_MpQuickTeamMenuDialog,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_BIGFONT,
		L_MISC_444, // "Advanced Setup"
		0x00000003,
		menuhandlerMpAdvancedSetup,
	},
#ifndef PLATFORM_N64
	{
		// netplay: the lobby's rooms in the GoldenEye mode's and a ROM hack's
		// Combat Simulator; hidden in Perfect Dark's, whose main menu has the
		// row (port/src/netlobbymenu.c)
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_BIGFONT,
		(uintptr_t)&netLobbyMenuTextOnline,
		0x00000004,
		netLobbyMenuHandlerOnline,
	},
#endif
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_CombatSimulatorMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	L_MISC_445, // "Combat Simulator"
	g_CombatSimulatorMenuItems,
	menudialogCombatSimulator,
	MENUDIALOGFLAG_STARTSELECTS,
	NULL,
};

#ifndef PLATFORM_N64
/**
 * The Combat Simulator as GE Plus's or as Perfect Dark's: the arena list
 * (mpArenaListed()), the dialog's title, and the challenges, which are Perfect
 * Dark's own on Perfect Dark's arenas.
 */
void mpSetGexPlusMode(bool on)
{
	g_GexPlusMode = on;

	if (on) {
		s32 first = 0;
		const s32 num = gexPlusWeaponSets(&first);

		// onto GoldenEye's weapon sets, unless one of them is already chosen
		if (num > 0 && (g_MpWeaponSetNum < first || g_MpWeaponSetNum >= first + num)) {
			// GoldenEye's own list opens on Slappers Only, which is no guns
			// at all: start on the set after it
			g_MpWeaponSetNum = num > 1 && g_MpWeaponSets[first].slots[0] == WEAPON_DISABLED ? first + 1 : first;
			mpApplyWeaponSet();
		}

		// the setup's scenario and options as GoldenEye's scenario has them
		gexPlusSetScenario(gexPlusGetScenario());

		// (or the GoldenEye ROM hack's whose arenas it is: g_GexPlusVariant)
		g_CombatSimulatorMenuDialog.title = (uintptr_t)(g_GexPlusVariant ? g_GexPlusVariant : "GoldenEye");
		g_CombatSimulatorMenuDialog.flags |= MENUDIALOGFLAG_LITERAL_TEXT;
		g_CombatSimulatorMenuItems[0].flags |= MENUITEMFLAG_ALWAYSDISABLED;
	} else {
		g_CombatSimulatorMenuDialog.title = L_MISC_445;
		g_CombatSimulatorMenuDialog.flags &= ~MENUDIALOGFLAG_LITERAL_TEXT;
		g_CombatSimulatorMenuItems[0].flags &= ~MENUITEMFLAG_ALWAYSDISABLED;

		// GoldenEye's own sets back in the rows a ROM hack's mode had
		gexPlusWeaponSetsAppend();
	}

	// and its own pistols' rows, which its mode's sets hand out
	gegunsExtraRowsRefresh();
}
#endif

void func0f17fcb0(s32 silent)
{
	g_Menus[g_MpPlayerNum].playernum = g_MpPlayerNum;

	if (IS4MB()) {
		menuPushRootDialog(&g_AdvancedSetup4MbMenuDialog, MENUROOT_4MBMAINMENU);
		func0f0f8300();
	} else {
		if (g_BossFile.locktype == MPLOCKTYPE_CHALLENGE) {
			menuPushRootDialog(&g_MpChallengeListOrDetailsViaAdvChallengeMenuDialog, MENUROOT_MPSETUP);
		} else {
			menuPushRootDialog(&g_MpAdvancedSetupMenuDialog, MENUROOT_MPSETUP);
		}

		func0f0f8300();
	}

	if (!silent) {
		// Explosion sound
		sndStart(var80095200, SFX_EXPLOSION_809A, NULL, -1, -1, -1, -1, -1);
	}
}

// Start Armed and Jump used to be here. They are global settings now, in
// Extended Options -> Dab's Mod Options, because neither is really a rule of
// the arena and the jump is wanted in solo too.
struct menuitem g_MpExtGameOptionsMenuItems[] = {
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"No Drug Blur",
		MPOPTION_NODRUGBLUR,
		menuhandlerMpCheckboxOption,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_OPTIONS_257, // "Friendly Fire"
		MPOPTION_FRIENDLYFIRE,
		menuhandlerMpDisplayTeam,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"No Player on Radar",
		MPOPTION_NOPLAYERONRADAR,
		menuhandlerMpCheckboxOption,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"No Doors",
		MPOPTION_NODOORS,
		menuhandlerMpCheckboxOption,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_ExtGameOptionsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t) "More Options\n",
	g_MpExtGameOptionsMenuItems,
	NULL,
	MENUDIALOGFLAG_LITERAL_TEXT,
	NULL,
};
