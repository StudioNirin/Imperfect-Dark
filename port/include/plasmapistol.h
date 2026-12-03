#ifndef _IN_PLASMAPISTOL_H
#define _IN_PLASMAPISTOL_H

#include <ultra64.h>
#include "platform.h"
#include "types.h"

/**
 * The plasma pistol (WEAPON_PLASMAPISTOL, invitems.c's invitem_plasmapistol):
 * the tranquiliser gun's body with plasma work in it. The primary fires one
 * Bowcaster-style bolt a round from a ten-round magazine of the shared plasma
 * pool (AMMOTYPE_BOWCASTER). The secondary is the charge: pressing and holding
 * spends the magazine a round at a time, releasing spits a Shock-orb-style
 * ball worth half a damage per round that built it, and a charge interrupted
 * by reload, switch or death is spent, not refunded.
 *
 * The row lives in invitems.c; this file owns the charge - its tick beside the
 * Mauler's, the gate that holds the shot until the trigger lets go, the glow
 * at the muzzle while it builds, the names the language banks do not have -
 * and the self-test (--test-plasmapistol).
 */

/**
 * Whether a weapon number is the pistol's own. The gate, the tick and the
 * glow all ask this rather than comparing the number themselves.
 */
bool plasmaPistolOwn(s32 weaponnum);

/**
 * The shot gate, asked in SHOOT_0 (bgunTickIncAttackingShoot): whether the
 * hand's press is holding its shot - return true to keep the shot waiting.
 * The Rail-Laser's rule turned inside out: that gun fires mid-press when its
 * charge tops out; this one holds while the trigger is down, however much
 * charge the hold bought, and the released shot passes the frame it is
 * released. `charge` is hand->matmot1 (the rounds spent building it) and
 * `fired` hand->primetimer60, whose -1 marks a press that has already fired.
 * A charge of nothing also holds: the dedicated alt-fire button selects this
 * function and starts the shot without a trigger press, and that press is a
 * tap - plasmaPistolTick() buys its one round here, so the orb that passes is
 * never the free shot its zero charge byte would otherwise be.
 */
bool plasmaPistolCharging(s32 weaponnum, s32 weaponfunc, bool triggeron, f32 charge, s32 fired);

/**
 * The charge's tick, run beside bgunTickMaulerCharge(): the held press takes
 * the magazine's first round at once and one more every plasmaPistolCharge60()
 * ticks to the clip's ten, the release's shot carries the charge away through
 * the gset byte (gsetPopulateFromCurrentPlayer), and reload, switch and death
 * end a charge that has not fired with the rounds already spent. A held press
 * also sounds the Mauler's rising charge loop at the hand
 * (bgunHandChargeSound), pitched by the rounds and cut off by the release as
 * the orb leaves. Player hands
 * only: the act layer fires the pistol's primary, so no bot ever charges.
 */
void plasmaPistolTick(void);

/**
 * The ticks one charge round costs after the press's first (12: a full charge
 * of ten is a hold just under two seconds).
 */
s32 plasmaPistolCharge60(void);

/**
 * Rounds the full charge spends: the pistol's own clip size.
 */
s32 plasmaPistolChargeRounds(void);

/**
 * What a charge orb of `rounds` rounds does to what it hits: half a point
 * each, so a tap is 0.5 and a full charge is the Shock orb's own 5 less the
 * wait. gsetGetDamage() runs the shot's charge byte through this.
 */
f32 plasmaPistolOrbDamage(s32 rounds);

/**
 * The muzzle glow's radius at a charge: a ball the size of the muzzle at the
 * press's first round, swelling toward - never quite reaching - the flight
 * orb's own 45.
 */
f32 plasmaPistolGlowRadius(f32 charge);

/**
 * The charge at the muzzle, drawn in the beam pass (boltbeamsRender): the
 * engine's round glow sprite, blue, swelling with the charge, at the muzzle
 * the orb will leave from. Own gate inside: first-person, this gun, this
 * function, a charge in hand.
 */
Gfx *plasmaPistolChargeGlow(Gfx *gdl);

/**
 * The names the language banks do not have: "Plasma Pistol", "Plasma Bolt",
 * "Plasma Charge", and a description. Called from mpInit beside the other
 * port guns' names.
 */
void plasmaPistolInitNames(void);

/**
 * --test-plasmapistol: the rows, the shared pool, the trigger shape, the
 * gate's and the damage's rules, the arena row, the bot row, and the
 * saved-setup version that gained the pistol's curated-list bit.
 */
void plasmaPistolSelfTest(void);

#endif /* _IN_PLASMAPISTOL_H */
