/**
 * Attrition
 *
 * A team mode where every team shares one pool of lives (fifteen by
 * default, one to ninety-nine). Every death of a team member - human or
 * simulant - spends one pool life; a member respawns while the pool
 * lasts, and once it is gone the dead stay out, watching their surviving
 * teammates through the spectator cameras (netspec.c, as One Shall
 * Stand...'s eliminated players do). A team is eliminated when its pool
 * is empty and its last member is down; the match ends when one team is
 * left, or by the clock, with the rankings on remaining pool lives and
 * kills breaking a tie.
 *
 * The pool is the scenario's 32-bit save word, the way One Shall Stand...
 * carries its life count, so it travels to clients in RULES'
 * scenariobits. A Challenge+ Attrition challenge may author its own pool
 * instead (the template's Lives row, generated into
 * g_MpPlusChallengeLives): under the challenge lock that value wins over
 * the word, on host and client alike.
 *
 * Lives are derived from the members' numdeaths, which
 * mpstatsRecordDeath() already keeps up to date for players and
 * simulants: pool left is the starting pool minus the team's deaths.
 * Score is the pool left (counted once per team in the team rankings -
 * see mplayer.c), not kills.
 */

extern struct menudialogdef g_ExtGameOptionsMenuDialog;

extern s32 g_AttritionStartingLives;

#ifndef PLATFORM_N64
// A client's pool figures, filled from the host's NETSCEN block: the pool
// left per team. A client's local numdeaths are not the match's (its sims
// do not die locally), so the published pool is the only read there.
u8 g_AttritionNetPool[MAX_TEAMS];
bool g_AttritionNetBlockSeen = false;
#endif

static bool g_AttritionTeamAnnounced[MAX_TEAMS];

/**
 * A seat nobody plays (an open seat on a host): out of play, and not a
 * player for the round's sake - no deaths spent on its team's pool. The
 * same seam One Shall Stand... uses. The host is the only one where the
 * seat state is known; a client reads the published pool.
 */
static bool attritionOutOfPlay(s32 mpchrnum)
{
#ifndef PLATFORM_N64
	if (mpchrnum >= 0 && mpchrnum < PLAYERCOUNT() && netPlayerOutOfPlay(mpchrnum)) {
		return true;
	}
#endif
	return false;
}

/**
 * The standard option rows, with the lives slider above them, as One
 * Shall Stand... offers them.
 */
MenuItemHandlerResult menuhandlerMpAttritionLives(s32 operation, struct menuitem *item, union handlerdata *data)
{
	switch (operation) {
	case MENUOP_GETSLIDER:
		data->slider.value = g_AttritionStartingLives - 1;
		break;
	case MENUOP_SET:
		g_AttritionStartingLives = data->slider.value + 1;
		break;
	case MENUOP_GETSLIDERLABEL:
		sprintf(data->slider.label, "%d", data->slider.value + 1);
		break;
	}

	return 0;
}

struct menuitem g_AttritionOptionsMenuItems[] = {
	{
		MENUITEMTYPE_SLIDER,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t) "Lives\n",
		98,
		menuhandlerMpAttritionLives,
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

struct menudialogdef g_AttritionOptionsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t) "Attrition Options\n",
	g_AttritionOptionsMenuItems,
	mpOptionsMenuDialog,
	MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_LITERAL_TEXT,
	&g_ExtGameOptionsMenuDialog,
};

/**
 * Set up Attrition when the mode is picked, a setup naming it loads, or a
 * client takes the host's rules. A Challenge+ Attrition challenge's
 * authored pool (its template's Lives row) wins over the scenario word
 * under the challenge lock, on host and client alike. Score limits are
 * ignored for this mode in lv.c, because its score column is lives left.
 */
void attritionInit(void)
{
	s32 i;

	// Teams are the mode (King of the Hill / Capture the Case do the same):
	// without the option its own pool accounting still runs, but simulants
	// treat teammates as enemies and spend the shared pool on friendly
	// kills, and no team scoreboard is ever drawn.
	g_MpSetup.options |= MPOPTION_TEAMSENABLED;

#ifndef PLATFORM_N64
	g_AttritionNetBlockSeen = false;
#endif

	for (i = 0; i < MAX_TEAMS; i++) {
		g_AttritionTeamAnnounced[i] = false;
	}

	if (g_BossFile.locktype == MPLOCKTYPE_CHALLENGE && g_ChallengeMode && g_MpChallengeIndex < 30) {
		const s32 tier = challengeRecordTier(challengeHumanCount()) - 1;
		const s32 lives = g_MpPlusChallengeLives[g_MpChallengeIndex][tier];

		if (lives >= 1 && lives <= 99) {
			g_AttritionStartingLives = lives;
		}
	}
}

/**
 * The whole 32-bit scenario word is the pool size, as One Shall Stand...
 * carries its life count.
 */
void attritionWriteSave(struct savebuffer *buffer)
{
	savebufferOr(buffer, g_AttritionStartingLives, 32);
}

void attritionReadSave(struct savebuffer *buffer, u8 version)
{
	g_AttritionStartingLives = savebufferReadBits(buffer, 32);

	// A hand-edited setup or a host's rules can carry anything. No pool is
	// not playable, and ninety-nine is the slider's top.
	if (g_AttritionStartingLives < 1 || g_AttritionStartingLives > 99) {
		g_AttritionStartingLives = 15;
	}
}
/**
 * Find the mpchr slot a chr belongs to, as One Shall Stand... does: humans
 * occupy the low slots and simulants the rest, so the slot index is also
 * what killcounts and the net scenario block are keyed by.
 */
static s32 attritionChrIndex(struct chrdata *chr)
{
	s32 i;

	for (i = 0; i < g_MpNumChrs; i++) {
		if (g_MpAllChrPtrs[i] == chr) {
			return i;
		}
	}

	return -1;
}

/**
 * How many pool lives the team still has to spend, as a nonnegative
 * number: the starting pool minus every death of every member since the
 * match started. On a client the host's published pool is the read.
 */
s32 attritionPoolLeft(s32 teamnum)
{
	s32 deaths = 0;
	s32 left;
	s32 i;

#ifndef PLATFORM_N64
	if (NET_CLIENT && teamnum >= 0 && teamnum < MAX_TEAMS && g_AttritionNetBlockSeen) {
		return g_AttritionNetPool[teamnum];
	}
#endif

	if (teamnum < 0 || teamnum >= MAX_TEAMS) {
		return 0;
	}

	for (i = 0; i < g_MpNumChrs; i++) {
		if (!attritionOutOfPlay(i) && g_MpAllChrConfigPtrs[i]->team == teamnum) {
			deaths += g_MpAllChrConfigPtrs[i]->numdeaths;
		}
	}

	left = g_AttritionStartingLives - deaths;

	return left > 0 ? left : 0;
}

/**
 * Is this seat dead right now? A human's death shows in the player record,
 * not the chr's state: a dead human's chr stays ACT_STAND (seen 2026-12-18),
 * so a state test reads it as alive. A simulant's chr does go ACT_DEAD.
 */
static bool attritionSeatDead(s32 index)
{
	struct chrdata *chr;

	if (index < 0 || index >= g_MpNumChrs || !g_MpAllChrConfigPtrs[index]) {
		return false;
	}

	if (index < PLAYERCOUNT() && g_Vars.players[index]) {
		return g_Vars.players[index]->isdead;
	}

	chr = g_MpAllChrPtrs[index];
	return chr && (chr->actiontype == ACT_DEAD || chr->actiontype == ACT_DIE);
}

/**
 * True once this chr is dead with its team's pool spent. player.c,
 * chraction.c and modbodies.c ask this in place of gexPlusLivesSpent()
 * when Attrition is selected, so a spent player never respawns (and
 * spectates their teammates instead - netspec.c's dead camera asks the
 * same question) and a spent simulant stays down.
 * A chr still alive is never spent, even at an empty pool: the pool
 * gates respawns, not the living. Null on a client without the host's
 * block yet reads the local deaths, as One Shall Stand... does.
 */
bool attritionLivesSpent(struct chrdata *chr)
{
	s32 index;

	if (!chr || g_MpSetup.scenario != MPSCENARIO_ATTRITION) {
		return false;
	}

	index = attritionChrIndex(chr);
	if (index < 0) {
		return false;
	}

	if (attritionOutOfPlay(index)) {
		return true;
	}

	return attritionSeatDead(index) && attritionPoolLeft(g_MpAllChrConfigPtrs[index]->team) <= 0;
}

/**
 * True when one or fewer teams still have a member in the match: its pool
 * unspent, or any member still standing. lv.c adds a reason to end the
 * match on this, just as it does for One Shall Stand...
 */
s32 attritionMatchOver(void)
{
	bool inn[MAX_TEAMS];
	s32 teamsin = 0;
	s32 i;
	s32 t;

	if (g_MpSetup.scenario != MPSCENARIO_ATTRITION || g_MpNumChrs < 2) {
		return 0;
	}

	for (t = 0; t < MAX_TEAMS; t++) {
		inn[t] = false;
	}

	for (i = 0; i < g_MpNumChrs; i++) {
		struct chrdata *chr;
		s32 team;

		if (attritionOutOfPlay(i)) {
			continue;
		}

		team = g_MpAllChrConfigPtrs[i]->team;
		if (team < 0 || team >= MAX_TEAMS || inn[team]) {
			continue;
		}

		chr = g_MpAllChrPtrs[i];

		if (attritionPoolLeft(team) > 0 || (chr && chr->actiontype != ACT_DEAD && !(chr->chrflags & CHRCFLAG_HIDDEN))) {
			inn[team] = true;
		}
	}

	for (t = 0; t < MAX_TEAMS; t++) {
		if (inn[t]) {
			teamsin++;
		}
	}

	return teamsin <= 1;
}

/**
 * Score is the team's remaining pool. mpGetPlayerRankings() breaks a tie
 * on the score with kills for this mode as it does for One Shall
 * Stand... (see mplayer.c), and the team rankings count the pool once
 * per team there.
 */
void attritionCalculatePlayerScore(struct mpchrconfig *mpchr, s32 mpchrnum, s32 *score, s32 *deaths)
{
	s32 left;

	if (mpchrnum >= 0 && mpchrnum < g_MpNumChrs && attritionOutOfPlay(mpchrnum)) {
		left = 0;
	} else {
		left = attritionPoolLeft(mpchr->team);
	}

	*score = left;
	*deaths = mpchr->numdeaths;
}

/**
 * The local player's team pool, in the same numeric font and position as
 * King of the Hill's hill timer. An eliminated player (dead at an empty
 * pool) reads OUT; a player still fighting at an empty pool reads 0.
 */
Gfx *attritionRenderHud(Gfx *gdl)
{
	s32 textwidth;
	s32 textheight;
	s32 x;
	s32 y;
	s32 lives;
	s32 index;
	char text[32];
	struct player *player = g_Vars.currentplayer;

	if (!player || !player->prop || !player->prop->chr) {
		return gdl;
	}

	index = attritionChrIndex(player->prop->chr);
	lives = index >= 0 ? attritionPoolLeft(g_MpAllChrConfigPtrs[index]->team) : 0;

	if (lives == 0 && attritionLivesSpent(player->prop->chr)) {
		sprintf(text, "OUT");
	} else {
		sprintf(text, "%d %s", lives, lives == 1 ? "LIFE" : "LIVES");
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
	gdl = textRender(gdl, &x, &y, text, g_CharsNumeric, g_FontNumeric, g_ModColours[MODCOLOUR_KOHHUD], 0xa0, viGetWidth(), viGetHeight(), 0, 0);
#else
	gdl = text0f153858(gdl, &x, &y, &textwidth, &textheight);
	gdl = textRender(gdl, &x, &y, text, g_CharsNumeric, g_FontNumeric, g_ModColours[MODCOLOUR_KOHHUD], 0x88, viGetWidth(), viGetHeight(), 0, 0);
#endif
	gdl = text0f153780(gdl);

#ifndef PLATFORM_N64
	gSPClearExtraGeometryModeEXT(gdl++, G_ASPECT_MODE_EXT);
#endif

	return gdl;
}

/**
 * Announce losses in the feed. mpstatsRecordDeath() calls this for every
 * death, human or simulant, after the victim's numdeaths has gone up.
 * Only the pool-empty moments are news: the chr that spent the last life
 * is out personally, and its team is out of lives, since teammates still
 * standing fight on a spent pool until they fall.
 */
void attritionHandleDeath(s32 attackerindex, s32 victimindex)
{
	struct mpchrconfig *victim;
	char text[80];
	s32 team;

	if (g_MpSetup.scenario != MPSCENARIO_ATTRITION || victimindex < 0 || victimindex >= g_MpNumChrs) {
		return;
	}

	victim = g_MpAllChrConfigPtrs[victimindex];
	team = victim->team;

	if (team < 0 || team >= MAX_TEAMS || attritionPoolLeft(team) > 0) {
		return;
	}

	sprintf(text, "%s is out\n", victim->name);
	hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);

	if (!g_AttritionTeamAnnounced[team]) {
		g_AttritionTeamAnnounced[team] = true;
		sprintf(text, "%s is out of lives\n", g_BossFile.teamnames[team]);
		hudmsgCreateWithFlags(text, HUDMSGTYPE_MPSCENARIO, HUDMSGFLAG_NOWRAP);
	}
}
