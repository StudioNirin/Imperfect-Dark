#ifndef _IN_GAME_MPLAYER_SCENARIOS_H
#define _IN_GAME_MPLAYER_SCENARIOS_H
#include <ultra64.h>
#include "data.h"
#include "types.h"

extern struct menudialogdef g_MpScenarioMenuDialog;
extern struct menudialogdef g_MpQuickTeamScenarioMenuDialog;

struct mpscenariooverview {
	u16 name;
	u16 shortname;
	u8 requirefeature;
	u8 teamonly;
};

extern struct mpscenariooverview g_MpScenarioOverviews[];

MenuItemHandlerResult menuhandlerMpOpenOptions(s32 operation, struct menuitem *item, union handlerdata *data);
void scenarioReadSave(struct savebuffer *buffer, u8 version);
void scenarioWriteSave(struct savebuffer *buffer);
void scenarioInit(void);
bool mpScenarioHasFixedLoadout(s32 scenario);
void scenarioFixedLoadoutInvalidate(void);
void mpUpdateSetupWeaponLocks(void);
void scenarioSelect(s32 scenario);
void fixedLoadoutSelfTest(void);
s32 scenarioNumProps(void);
void scenarioInitProps(void);
void scenarioTick(void);
void scenarioTickChr(struct chrdata *chr);
Gfx *scenarioRadarExtra(Gfx *gdl);
bool scenarioRadarChr(Gfx **gdl, struct prop *prop);
f32 scenarioChooseSpawnLocation(f32 chrradius, struct coord *pos, RoomNum *rooms, struct prop *prop);
s32 scenarioGetMaxTeams(void);
void scenarioHighlightRoom(RoomNum room, s32 *arg1, s32 *arg2, s32 *arg3);

// One Shall Stand...: elimination, match end and the death feed message.
// Defined in scenarios/lastmanstanding.inc (included into scenarios.c).
extern s32 g_LmsStartingLives;
bool lmsLivesSpent(struct chrdata *chr);
s32 lmsMatchOver(void);
void lmsHandleDeath(s32 attackerindex, s32 victimindex);
#ifndef PLATFORM_N64
extern u8 g_LmsNetLives[MAX_MPCHRS];
extern u8 g_LmsNetOut[MAX_MPCHRS];
extern bool g_LmsNetBlockSeen;
#endif

// Attrition: the shared team pool, elimination, match end and the death
// feed message. Defined in scenarios/attrition.inc (included into
// scenarios.c).
extern s32 g_AttritionStartingLives;
bool attritionLivesSpent(struct chrdata *chr);
s32 attritionMatchOver(void);
void attritionHandleDeath(s32 attackerindex, s32 victimindex);
s32 attritionPoolLeft(s32 teamnum);
#ifndef PLATFORM_N64
extern u8 g_AttritionNetPool[MAX_TEAMS];
extern bool g_AttritionNetBlockSeen;

extern u8 g_CloseEncountersNetRole[MAX_MPCHRS];
extern s16 g_CloseEncountersNetScore[MAX_MPCHRS];
extern u8 g_CloseEncountersNetRound;
extern u8 g_CloseEncountersNetPhase;
extern u16 g_CloseEncountersNetTime60;
extern bool g_CloseEncountersNetBlockSeen;
extern bool g_CloseEncountersTrace; // --close-encounters-trace: role, body and conversion log lines
#endif

// CounterStrike: rounds of one life each, best-of majority. Defined in
// scenarios/counterstrike.inc (included into scenarios.c).
extern s32 g_CounterStrikeRounds;
bool counterStrikeRoundSpent(struct chrdata *chr);
bool counterStrikeRoundInProgress(void);
bool counterStrikeCountdownActive(void);
s32 counterStrikeRoundsWon(s32 teamnum);
void counterStrikeHandleDeath(s32 attackerindex, s32 victimindex);
void counterStrikeStageReset(void);
s32 counterStrikeMatchOver(void);
void counterStrikeSelfTest(void);
#ifndef PLATFORM_N64
extern u8 g_CounterStrikeNetRoundsWon[MAX_TEAMS];
extern u8 g_CounterStrikeNetRound;
extern u8 g_CounterStrikeNetPhase;
extern u16 g_CounterStrikeNetTime60;
extern s8 g_CounterStrikeNetWinner;
extern bool g_CounterStrikeNetBlockSeen;
#endif

// VIP: one protected player per team, points for killing the enemy VIP.
// Defined in scenarios/vip.inc (included into scenarios.c).
s32 vipWeapon(void);
bool vipSeatIsVip(s32 chrindex);
bool vipIsVipChr(struct chrdata *chr);
bool vipAssignIfVacant(s32 chrindex, struct chrdata *chr);
void vipHandleDeath(s32 attackerindex, s32 victimindex);
void vipStageReset(void);
void vipSelfTest(void);
s32 vipPoints(s32 teamnum);
void vipNotifyChrSpawn(struct chrdata *chr, s32 *bodynum, s32 *headnum, bool *sp60);
void vipPrepareBotSpawn(struct chrdata *chr);
bool vipBodyStaleIs(s32 playernum);
bool vipBodyStaleTake(void);
bool vipBodyStaleTakeForPlayer(s32 playernum);
#ifndef PLATFORM_N64
extern s16 g_VipNetVip[MAX_TEAMS];
extern u16 g_VipNetPoints[MAX_TEAMS];
extern bool g_VipNetBlockSeen;
#endif

// Gun Game: the ladder every seat climbs, per-seat progress and the win.
// The ladder itself lives in scenarios.c (the built-in default beside the
// live copy the editor, a setup's tail and a host's RULES all replace);
// the mode's hooks are defined in scenarios/gungame.inc (included into
// scenarios.c).
extern u8 g_GunGameLadder[GUNGAME_MAX_RUNGS];
extern s32 g_GunGameLadderLength;
void gungameLadderLoadDefault(void);
void gungameLadderNormalize(void);
void gungameLadderSetLength(s32 newlen);
s32 gungameWeaponAt(s32 level);
s32 gungameSeatLevel(s32 playernum);
const u8 *gungameDefaultLadder(void);
const u8 *gungamePistolLadder(s32 *len);
void gungameEquipLevel(s32 playernum, s32 level);
void gungameEquipBot(struct chrdata *chr, s32 level);
void gungameHandleKill(s32 attackernum, s32 victimnum);
void gungameHandleSuicide(s32 playernum);
s32 gungameTeamPoints(s32 teamnum);
s32 gungameWinner(void);
void gungameStageReset(void);
s32 gungameMatchOver(void);
void gungameSelfTest(void);
#ifndef PLATFORM_N64
extern u8 g_GunGameNetLevel[MAX_MPCHRS];
extern s16 g_GunGameNetPoints[MAX_TEAMS];
extern u8 g_GunGameNetWinner;
extern bool g_GunGameNetBlockSeen;
#endif

// Dodge This: one bullet per seat, banked by kills. Defined in
// scenarios/dodgethis.inc (included into scenarios.c).
s32 dodgeThisWeapon(void);
s32 dodgeThisBulletAmmoType(void);
void dodgeThisSetPlayerBullets(s32 playernum, s32 total);
void dodgeThisHandleKill(s32 attackernum, s32 victimnum);
void dodgeThisStageReset(void);
void dodgeThisSelfTest(void);
#ifndef PLATFORM_N64
extern u8 g_DodgeThisNetBullets[MAX_MPCHRS];
extern bool g_DodgeThisNetBlockSeen;
#endif

// Close Encounters: rounds, roles, scoring and the body rebuild request.
// Defined in scenarios/closeencounters.inc (included into scenarios.c).
extern s32 g_CloseEncountersRounds;
extern bool g_CloseEncountersRadarInfected;
s32 closeEncountersMatchOver(void);
void closeEncountersHandleDeath(s32 attackerindex, s32 victimindex);
void closeEncountersSeedLoadout(void);
bool closeEncountersBodyStaleIs(s32 playernum);
bool closeEncountersBodyStaleTakeForPlayer(s32 playernum);
bool closeEncountersIsInfected(struct chrdata *chr);
bool closeEncountersSeatIsInfected(s32 playernum);
void closeEncountersSeatWokeUp(s32 playernum);
bool closeEncountersRoundInProgress(void);
bool closeEncountersCountdownActive(void);
bool closeEncountersRadarChr(Gfx **gdl, struct prop *prop);
bool closeEncountersBodyStaleTake(void);
void closeEncountersNotifyChrSpawn(struct chrdata *chr, s32 *bodynum, s32 *headnum, bool *sp60);
s32 closeEncountersBodyNumForChr(struct chrdata *chr);
void closeEncountersPrepareBotSpawn(struct chrdata *chr);

// Juggernaut: one holder at a time, the kill transfers the role and its kit.
// Defined in scenarios/juggernaut.inc (included into scenarios.c).
bool juggernautSeatIsJugg(s32 chrindex);
bool juggernautIsJuggChr(struct chrdata *chr);
void juggernautApplyKit(s32 chrindex);
void juggernautHandleKill(s32 attackerindex, s32 victimindex);
void juggernautHandleSuicide(s32 victimindex);
void juggernautStageReset(void);
void juggernautSelfTest(void);
#ifndef PLATFORM_N64
extern s8 g_JuggNetWho;
extern bool g_JuggNetBlockSeen;
#endif

#endif
