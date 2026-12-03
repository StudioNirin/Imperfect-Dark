#ifndef _IN_AMMOPICKUP_H
#define _IN_AMMOPICKUP_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * The engine's three ammunition hand-outs, read for one type.
 *
 * propobj.c decides what a pickup gives from three switches - one for an
 * ammunition crate, and one each for a gun picked up in the Combat Simulator and
 * in a mission. All three start at `qty = 1` and only say otherwise for types
 * they name, so an ammunition type added by this fork that a table does not name
 * hands over a single round and looks, in play, like a gun that refuses to be
 * resupplied. That is how the Moonrailer, the AM-99, the KAR-98 and the hunting
 * rifle all started out.
 *
 * The difficulty's multiplier is held at one while these are read, so the figures
 * a self-test compares are the tables' own rather than those figures times the
 * mode's generosity, and both branches of the gun path are read because they are
 * separate tables. Whatever the caller had set is put back.
 *
 * Pass the ammunition type, the gun that uses it, and three answers to fill: the
 * crate, the mission gun and the match gun. Any of the three may be NULL.
 */
void ammopickupRead(s32 ammotype, s32 weaponnum, s32 *crateqty, s32 *missionqty, s32 *matchqty);

#ifdef __cplusplus
}
#endif

#endif
