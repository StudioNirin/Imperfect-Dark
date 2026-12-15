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

#endif
