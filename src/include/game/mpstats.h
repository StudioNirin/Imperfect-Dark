#ifndef IN_GAME_MPSTATS_H
#define IN_GAME_MPSTATS_H
#include <ultra64.h>
#include "data.h"
#include "types.h"

void mpstatsIncrementPlayerShotCount(struct gset *gset, s32 region);
void mpstatsIncrementPlayerShotCount2(struct gset *gset, s32 region);
void mpstatsRecordChrHit(struct gset *gset, struct prop *victim, s32 region);
void mpstats0f0b0520(void);
s32 mpstatsGetPlayerShotCountByRegion(u32 type);
// Whether this gset's function is a melee function (punch, whip, knife
// stroke). Melee never counts as a shot or a hit. Exported so chrDamage
// can skip its counting block rather than only its increments.
bool mpstatsGsetIsMelee(struct gset *gset);
// Shots that hit an enemy: head/body/limb/gun/hat. Gun and hat hits deal
// no damage but still count - the shot connected. Object hits struck a
// prop, not an enemy, so they do not count here (the region is still
// tallied for the solo breakdown). Melee is excluded at the counting
// points.
s32 mpstatsGetPlayerHitCount(void);
void mpstatsIncrementTotalKillCount(void);
void mpstatsIncrementTotalKnockoutCount(void);
void mpstatsDecrementTotalKnockoutCount(void);
u8 mpstatsGetTotalKnockoutCount(void);
u32 mpstatsGetTotalKillCount(void);
void mpstatsRecordPlayerKill(void);
s32 mpstatsGetPlayerKillCount(void);
// Enemy kills minus kills of teammates, for one chr. Unlike the scenario
// score this ignores objective points and suicides: it is the kills-only
// figure the KILLS bonus grades and the end screen shows as Kill score.
s32 mpstatsGetPlayerKillScore(s32 chrnum);
void mpstatsRecordPlayerDeath(void);
void mpstatsRecordPlayerSuicide(void);
void mpstatsRecordDeath(s32 aplayernum, s32 vplayernum);

// Assists (2026-12-18): team-mode credit for softening a victim up before
// someone else's kill. playerUpdateDamageStats() remembers every hit per
// (attacker, victim) pair; a death awards every attacker but the killer
// whose last hit is inside the window and whose totalled damage reaches
// the threshold. The host awards (a client has no damage simulation; its
// table crosses in MATCH_END's stats block, and DEATH carries the death's
// assist list for the feed lines under the kill).
#define MPSTATS_ASSIST_WINDOW 600   // 60ths: ten seconds, hit to death
#define MPSTATS_ASSIST_DAMAGE 3.0f  // weapon-damage units, the scale the panel
                                    // shows; doubles with Spartan Shield on
#define MPSTATS_MAX_FEED_ASSISTS 3  // what DEATH carries per death; further
                                    // awarders still count in stats, the feed truncates
void mpstatsNoteDamage(s32 aplayernum, s32 vplayernum, f32 damage);
s32 mpstatsAwardAssists(s32 aplayernum, s32 vplayernum);
void mpstatsResetAssists(void);
s32 mpstatsDeathAssistCount(void);
s32 mpstatsDeathAssist(s32 i);
void mpstatsAssistsSelfTest(void);

#endif
