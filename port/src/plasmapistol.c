#include <stdio.h>
#include <string.h>
#include <ultra64.h>
#include <PR/ultratypes.h>
#include "platform.h"
#include "constants.h"
#include "types.h"
#include "data.h"
#include "bss.h"
#include "system.h"
#include "game/bondgun.h"
#include "game/botact.h"
#include "game/botinv.h"
#include "game/gunfx.h"
#include "game/inv.h"
#include "game/lang.h"
#include "game/mplayer/mplayer.h"
#include "game/playermgr.h"
#include "game/savebuffer.h"
#include "plasmapistol.h"
#include "shock.h"

#ifndef PLATFORM_N64

/**
 * The plasma pistol's charge (invitems.c's invitem_plasmapistol).
 *
 * The gun wears the tranquiliser's body and fires the Bowcaster's bolt - the
 * one-handed plasma pistol the roster was missing sits on pieces the game
 * already has. What is new here is the secondary: a Mauler-shaped hold that
 * spends the magazine a round at a time, and an orb on release worth half a
 * damage per round that built it. Three pieces of existing machinery make it,
 * and this file is where their join shows:
 *
 * - The charge itself lives in hand->matmot1, the Mauler's field, counted in
 *   whole rounds (1..10) rather than the Mauler's continuous 0..5. It rides
 *   to the shot through the gset byte gsetPopulateFromCurrentPlayer() fills
 *   for the Mauler, and gsetGetDamage() reads it back as half a point a round
 *   - so the damage is the shot's, not the row's, and a simulant's uncharged
 *   orb falls back to the row's figure rather than reading a zero.
 * - The shot waits in bgunTickIncAttackingShoot()'s SHOOT_0 behind
 *   plasmaPistolCharging(): the Rail-Laser's gate turned inside out. That gun
 *   fires mid-press at the top of its charge; this one holds to the release,
 *   so the press buys exactly the charge the hold got, however little.
 * - The release bill is nothing (shockAmmoCostForFunc() answers zero for this
 *   gun's secondary): the rounds were spent building the charge, and a full
 *   charge of ten must fire from an empty clip.
 *
 * Interrupted charges are spent, not refunded - reload, switch and death
 * clear the field with the rounds already out of the magazine (the user's
 * rule, and the simplest one that survives the hand state machine's many ways
 * out of an attack).
 *
 * The charge is the player's own press: the act layer hands simulants the
 * primary (bot.c keeps their gunfunc at FUNC_PRIMARY and the botinv row asks
 * for no secondary ammo), so nothing here reads a bot's hand.
 */

// The drain's cadence: the press takes the magazine's first round at once and
// one more every this many 60ths, so a full charge of ten is a hold of nine
// twelfths of a second past the first round - just under two seconds. Long
// enough that a full charge is a commitment, short enough that a scramble
// reaches three or four rounds on the run.
#define PLASMAPISTOL_DRAIN60 12

// A charge round's damage. Full (ten) is five - double the Shock orb's direct
// hit is not on offer; five matches it, and the pistol pays for it in charge
// time its cousin does not spend.
#define PLASMAPISTOL_ROUND_DAMAGE 0.5f

// The muzzle glow: the ball starts a hand's width across on the press's first
// round and swells two and a half units more per round. At the full ten it is
// 35 units - still under the flight orb's 45, so the shot that leaves is
// always bigger than the light that promised it.
#define PLASMAPISTOL_GLOW_BASE 10.0f
#define PLASMAPISTOL_GLOW_STEP 2.5f

// The glow's blue: the orb's own colour word, so the light at the muzzle is
// the same light the shot will be.
#define PLASMAPISTOL_GLOW_COLOUR 0xb0e0ffff

// The tick of the last drained round, per hand, to the 60th. The charge is
// the current player's own press - one player's two hands, as
// bgunTickMaulerCharge() sees it - so two slots are the whole state.
static s32 s_drainframe60[2];

bool plasmaPistolOwn(s32 weaponnum)
{
	return weaponnum == WEAPON_PLASMAPISTOL;
}

bool plasmaPistolCharging(s32 weaponnum, s32 weaponfunc, bool triggeron, f32 charge, s32 fired)
{
	if (!plasmaPistolOwn(weaponnum) || weaponfunc != FUNC_SECONDARY) {
		return false;
	}

	if (fired == -1) {
		// This press has fired its orb (bgunTickIncAttackingShoot marks it):
		// there is nothing left to hold, and a trigger still held past the
		// shot must not start a second one either - the hand's own state
		// machine walks the shot out and the next SHOOT_0 only comes round
		// after the next press, which clears the marker.
		return false;
	}

	if (triggeron) {
		// Held: the press is charging, and nothing leaves until it lets go.
		return true;
	}

	// Released with a charge: the gate opens and the shot goes with whatever
	// the hold bought. Released with nothing: this is the dedicated
	// alt-fire button selecting the charge and starting the shot without any
	// trigger press - plasmaPistolTick() buys that press's one round on the
	// next tick, and the orb that passes is a 0.5 tap. Blocking on nothing is
	// what keeps the selection from firing the row's damage for free; the
	// state can never strand, because a SHOOT_0 only starts with a round in
	// the magazine, and the tick's tap-buy needs no more than that.
	return charge <= 0.0f;
}

s32 plasmaPistolCharge60(void)
{
	return PLASMAPISTOL_DRAIN60;
}

s32 plasmaPistolChargeRounds(void)
{
	const struct weapon *gun = g_Weapons[WEAPON_PLASMAPISTOL];
	const struct inventory_ammo *ammo = gun ? gun->ammos[FUNC_PRIMARY] : NULL;

	return (ammo && ammo->clipsize > 0) ? ammo->clipsize : 10;
}

f32 plasmaPistolOrbDamage(s32 rounds)
{
	return (f32) rounds * PLASMAPISTOL_ROUND_DAMAGE;
}

f32 plasmaPistolGlowRadius(f32 charge)
{
	if (charge < 0.0f) {
		charge = 0.0f;
	}

	return PLASMAPISTOL_GLOW_BASE + charge * PLASMAPISTOL_GLOW_STEP;
}

/**
 * One hand's charge for this tick. Returns whether the press is live - held,
 * and not yet fired - which is the charge loop's cue: the sound runs while it
 * is true, and the release cuts it off with the shot rather than letting the
 * sample play out, so the orb lands as the end of a hold.
 */
static bool plasmaPistolChargeStep(s32 handnum, struct hand *hand)
{
	struct player *player = g_Vars.currentplayer;

	if (!plasmaPistolOwn(hand->gset.weaponnum)
			|| hand->gset.weaponfunc != FUNC_SECONDARY) {
		// The charge belongs to this gun's charge mode. Anything else in
		// the hand - another gun, or the primary back again - ends it,
		// and an interrupt pays nothing of what was spent back.
		hand->matmot1 = 0.0f;
		return false;
	}

	if (player->isdead || bgunIsReloading(hand)) {
		hand->matmot1 = 0.0f;
		return false;
	}

	if (hand->primetimer60 == -1) {
		// This press has fired: the orb carries its rounds in the byte
		// the projectile system ferried at spawn. Sweep the field back -
		// the Mauler's render paths read it too, and it is their values
		// they must find if the hand changes gun this tick - and the
		// marker with it, so the next press starts clean.
		hand->matmot1 = 0.0f;
		hand->primetimer60 = 0;
		return false;
	}

	if (!hand->triggeron) {
		// Released. The gate is open and the shot waits only on the
		// hand's own tick with the charge as it stands - do not touch
		// the field, the spawn reads it. One thing does belong here: a
		// shot that started without a trigger press at all (the
		// dedicated alt-fire button selecting the charge) has never
		// paid, so the tap buys its single round now.
		if (hand->state == HANDSTATE_ATTACK
				&& hand->stateminor == HANDSTATEMINOR_ATTACK_SHOOT_0
				&& hand->matmot1 <= 0.0f
				&& hand->loadedammo[0] > 0) {
			hand->loadedammo[0] -= 1;
			hand->matmot1 = 1.0f;
		}

		return false;
	}

	// Held: the charge eats the magazine a round at a time.
	if (hand->matmot1 <= 0.0f) {
		if (hand->loadedammo[0] > 0) {
			hand->loadedammo[0] -= 1;
			hand->matmot1 = 1.0f;
			s_drainframe60[handnum] = g_Vars.lvframe60;
		}

		return true;
	}

	if (hand->matmot1 >= (f32) plasmaPistolChargeRounds()
			|| hand->loadedammo[0] <= 0) {
		// Full, or the magazine gone: the charge holds as it is until
		// the trigger lets go. The loop keeps sounding - the Mauler's own
		// stops at the top of its range, but this gun's hold can sit at
		// the top for as long as the finger does, and silence there would
		// read as the charge having gone away.
		return true;
	}

	if (g_Vars.lvframe60 - s_drainframe60[handnum] >= plasmaPistolCharge60()) {
		hand->loadedammo[0] -= 1;
		hand->matmot1 += 1.0f;
		s_drainframe60[handnum] = g_Vars.lvframe60;
	}

	return true;
}

void plasmaPistolTick(void)
{
	struct player *player = g_Vars.currentplayer;
	s32 i;

	for (i = 0; i < 2; i++) {
		struct hand *hand = &player->hands[i];
		bool charging = false;

		// The Mauler's rising loop, read through the hand's own audio handle.
		// The rounds scale onto the Mauler's 0..5 field by the half, so the
		// tenth round tops out where the Mauler's fifth does and a tap starts
		// a little above its bottom hum. bgunHandChargeSound retires the handle
		// at the stop, which is what lets the next press sound at all.
		//
		// The handle is the Mauler's and the Rail-Laser's field too, so it is
		// touched only while this gun is the one in the hand: a hand holding a
		// gun that charges like the Mauler is answered by
		// bgunTickMaulerCharge(); the switch itself stops whatever the hand
		// was playing (bgunTickSwitch2()). Death, reload and a switch of the
		// firing function all still leave the pistol named in the hand, so they
		// come through here and the loop is retired with the charge.
		if (hand->inuse && plasmaPistolOwn(hand->gset.weaponnum)) {
			charging = plasmaPistolChargeStep(i, hand);
			bgunHandChargeSound(hand, hand->matmot1 * 0.5f, charging);
		}
	}
}

Gfx *plasmaPistolChargeGlow(Gfx *gdl)
{
	struct player *player = g_Vars.currentplayer;
	struct hand *hand;
	f32 charge;
	struct coord pos;

	// The charge is the first-person view model's: in third person the hand
	// is not drawn and its muzzle is not kept fresh, so there is nothing to
	// hang the light on.
	if (player == NULL || player->isdead
			|| player->cameramode == CAMERAMODE_THIRDPERSON) {
		return gdl;
	}

	hand = &player->hands[HAND_RIGHT];

	if (!hand->inuse || !plasmaPistolOwn(hand->gset.weaponnum)
			|| hand->gset.weaponfunc != FUNC_SECONDARY) {
		return gdl;
	}

	charge = hand->matmot1;

	if (charge <= 0.0f) {
		return gdl;
	}

	pos = hand->muzzlepos;

	return gunfxOrbGlow(gdl, &pos, plasmaPistolGlowRadius(charge), PLASMAPISTOL_GLOW_COLOUR);
}

/**
 * Give the pistol and its two modes the names the language banks do not
 * have, and a description that explains the hold - the one rule the HUD
 * cannot show a player.
 */
void plasmaPistolInitNames(void)
{
	static bool done = false;
	struct weapon *gun;
	u16 name;

	if (done) {
		return;
	}

	done = true;

	gun = g_Weapons[WEAPON_PLASMAPISTOL];

	if (gun == NULL) {
		return;
	}

	name = langAddPortText("Plasma Pistol\n");
	gun->shortname = name;
	gun->name = name;

	name = langAddPortText("A tranquiliser gun's body with plasma work "
			"in it. The primary fires a Bowcaster-style bolt a round. "
			"The secondary charges while the trigger is held: the "
			"magazine goes to it a round at a time, all ten at the "
			"full, and letting go spits a ball worth half a damage "
			"per round that built it. A charge cut short - reloading, "
			"switching, dying - is spent. Bolts, beams and orbs all "
			"draw from the one plasma pool.\n");
	gun->description = name;

	if (gun->functions[FUNC_PRIMARY]) {
		name = langAddPortText("Plasma Bolt");
		((struct weaponfunc *) gun->functions[FUNC_PRIMARY])->name = name;
	}

	if (gun->functions[FUNC_SECONDARY]) {
		name = langAddPortText("Plasma Charge");
		((struct weaponfunc *) gun->functions[FUNC_SECONDARY])->name = name;
	}
}

#define PLASMA_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "plasma pistol test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "plasma pistol test: FAIL %s", what); \
			failed++; \
		} \
	} while (0)

void plasmaPistolSelfTest(void)
{
	const struct weapon *gun = g_Weapons[WEAPON_PLASMAPISTOL];
	const struct weapon *orb = g_Weapons[WEAPON_PLASMAORB];
	const struct weaponfunc_shootprojectile *bolt;
	const struct weaponfunc_shootprojectile *charge;
	const struct weaponfunc_shootprojectile *shockorb;
	struct aibotweaponpreference pref;
	struct savebuffer written;
	struct savebuffer readback;
	u8 keep[NUM_MPWEAPONS];
	s32 checks = 0;
	s32 failed = 0;
	s32 i;

	PLASMA_CHECK(gun != NULL && orb != NULL
			&& gun->functions[FUNC_PRIMARY] != NULL && gun->functions[FUNC_SECONDARY] != NULL,
			"the plasma pistol exists with its two modes, and its orb has a row of its own");

	if (gun == NULL || orb == NULL || gun->functions[FUNC_PRIMARY] == NULL
			|| gun->functions[FUNC_SECONDARY] == NULL) {
		sysLogPrintf(LOG_NOTE, "plasma pistol test: %d of %d checks failed", failed + 1, checks);
		return;
	}

	bolt = (const struct weaponfunc_shootprojectile *) gun->functions[FUNC_PRIMARY];
	charge = (const struct weaponfunc_shootprojectile *) gun->functions[FUNC_SECONDARY];
	shockorb = (const struct weaponfunc_shootprojectile *)
			g_Weapons[WEAPON_SHOCKRIFLE]->functions[FUNC_SECONDARY];

	// Both modes throw objects; neither is a hitscan. The bolt is the
	// Bowcaster's - powered flat, and the glow is its picture, not a model
	// flash the tranquiliser body has no node to draw anyway.
	PLASMA_CHECK(bolt->base.base.type == INVENTORYFUNCTYPE_SHOOT_PROJECTILE
			&& charge->base.base.type == INVENTORYFUNCTYPE_SHOOT_PROJECTILE,
			"both modes fire objects, neither is a beam");
	PLASMA_CHECK((bolt->base.base.flags & FUNCFLAG_PROJECTILE_POWERED) != 0
			&& (bolt->base.base.flags & FUNCFLAG_NOMUZZLEFLASH) != 0,
			"the bolt flies flat and keeps the glow as its muzzle picture");
	PLASMA_CHECK(bolt->base.damage == 1.0f, "a bolt is one damage, a rifle shot, not a sniper's two");
	PLASMA_CHECK(bolt->base.shootsound == SFX_8043,
			"and it fires with the Laser's pulse, not the crossbow's release it was cut on");
	PLASMA_CHECK(bolt->reflectangle == 1.0f, "the bolt bounces with no speed lost");
	PLASMA_CHECK(charge->reflectangle == 1.0f, "the charge orb bounces with no speed lost");

	// The Falcon 2's trigger: the timed repeat answers a held trigger, and
	// unk27 = 0 leaves the quicker re-press a tap gets. No ONEPRESS: that is
	// the snipers' rule, and this is the pistol that answers faster.
	PLASMA_CHECK(bolt->base.recoverytime60 == 16 && bolt->base.unk27 == 0,
			"the bolt repeats on the Falcon 2's figure, quick re-press included");
	PLASMA_CHECK((bolt->base.base.flags & FUNCFLAG_ONEPRESS) == 0,
			"and a held trigger repeats it - one round to a press is the sniper's rule, not this one");

	// The charge orb: between the Shock's lob and the bolt's flat line, so
	// a charged shot closes on its target but stays readable in flight. And
	// its own flight time outlives the Shock's, for the longer road.
	PLASMA_CHECK(charge->traveldist > shockorb->traveldist
			&& charge->traveldist < bolt->traveldist,
			"the orb flies faster than the Shock Rifle's, slower than a bolt");
	PLASMA_CHECK(charge->timer60 == 240 && bolt->timer60 == 180,
			"four seconds of orb and three of bolt to land or fizzle");
	PLASMA_CHECK(charge->scale == 0.01f && bolt->scale == 0.01f,
			"both borrow the round-ball mesh hidden under their glow, as the Bowcaster's does");
	PLASMA_CHECK(charge->base.recoverytime60 == 16,
			"released charges wait the bolt's own beat before the next press");
	// The release wears the bolt's voice: the orb's own launch (SFX_8073, the
	// Devastator's grenade) is a full lob's weight and reads wrong on the taps
	// most charges are. The ball keeps its own flight voice.
	PLASMA_CHECK(charge->base.shootsound == bolt->base.shootsound,
			"the release fires with the bolt's voice rather than a full lob's");

	// One pool, four guns: pistol bolts and charges both draw the shared
	// plasma, the ten-round magazine is the whole charge, and the row pays
	// the ordinary one-each reload - only the Shock's orb row is priced up.
	// The secondary's magazine is read the way the hand reads it - through
	// the function's ammoindex - because a one-magazine gun leaves ammos[1]
	// empty and the table helper answers 0 for it, as it does for the
	// tranquiliser this body came from.
	PLASMA_CHECK(gun->ammos[FUNC_PRIMARY] != NULL
			&& gun->ammos[FUNC_PRIMARY]->type == AMMOTYPE_BOWCASTER
			&& charge->base.base.ammoindex == 0 && gun->ammos[FUNC_SECONDARY] == NULL
			&& bgunGetAmmoTypeForWeapon(WEAPON_PLASMAPISTOL, FUNC_PRIMARY) == AMMOTYPE_BOWCASTER,
			"both modes draw the shared plasma pool through the one magazine");
	PLASMA_CHECK(gun->ammos[FUNC_PRIMARY]->clipsize == 10
			&& gun->ammos[FUNC_PRIMARY]->reloadcost == 0,
			"ten rounds to the magazine - the full charge - reloaded one for one");
	PLASMA_CHECK(bgunGetCapacityByAmmotype(AMMOTYPE_BOWCASTER) == 100,
			"a hundred plasma carried, whichever of the four guns spends it");

	// The charge's rule, as the file describes it. gsetGetDamage() itself is
	// off the table this early - it asks whether both hands are firing, and
	// there is no live player yet, which is how raillaserSelfTest() learned
	// the same - so the byte the shot carries is pinned against the damage
	// helper here, and the CI gate pins the three source sites that must
	// agree with it (the spawn's * 10, the gset's * 10, the * 0.05 read).
	PLASMA_CHECK(plasmaPistolCharge60() == 12
			&& plasmaPistolChargeRounds() == gun->ammos[FUNC_PRIMARY]->clipsize,
			"a round every twelfth tick, to a full charge of every round the clip holds");
	PLASMA_CHECK(plasmaPistolOrbDamage(1) == 0.5f && plasmaPistolOrbDamage(10) == 5.0f,
			"half a damage per round charged: a tap is 0.5, the full ten are the Shock orb's own five");
	{
		bool byte_reads_back = true;

		for (i = 1; i <= plasmaPistolChargeRounds(); i++) {
			if ((f32) (i * 10) * 0.05f != plasmaPistolOrbDamage(i)) {
				byte_reads_back = false;
			}
		}

		PLASMA_CHECK(byte_reads_back,
				"the charge byte the shot carries - rounds times ten - reads back as half a point a round");
	}
	PLASMA_CHECK(charge->base.damage == 1.0f,
			"the row's fallback damage - what an uncharged, simulant-made orb does - is the pistol's own one");

	// The gate, as the hold plays: held blocks, released passes with its
	// charge, and an unpaid selection blocks until the tick buys its round.
	PLASMA_CHECK(!plasmaPistolCharging(WEAPON_FALCON2, FUNC_SECONDARY, true, 5.0f, 0)
			&& !plasmaPistolCharging(WEAPON_PLASMAPISTOL, FUNC_PRIMARY, true, 5.0f, 0),
			"the gate holds nothing that is not the pistol's charge mode");
	PLASMA_CHECK(plasmaPistolCharging(WEAPON_PLASMAPISTOL, FUNC_SECONDARY, true, 1.0f, 0)
			&& plasmaPistolCharging(WEAPON_PLASMAPISTOL, FUNC_SECONDARY, true, 10.0f, 0),
			"a held press is held, one round in or fully charged");
	PLASMA_CHECK(!plasmaPistolCharging(WEAPON_PLASMAPISTOL, FUNC_SECONDARY, false, 3.0f, 0),
			"the release passes with whatever the hold bought");
	PLASMA_CHECK(plasmaPistolCharging(WEAPON_PLASMAPISTOL, FUNC_SECONDARY, false, 0.0f, 0),
			"a shot selected without a press waits for the tick's tap-round, not a free one");
	PLASMA_CHECK(!plasmaPistolCharging(WEAPON_PLASMAPISTOL, FUNC_SECONDARY, true, 0.0f, -1),
			"and a press that has fired holds nothing - the marker's sweep hands the hand back");

	// The release bill: nothing, because the charge already paid. This is
	// what lets the full ten fire from the empty clip the draining left.
	PLASMA_CHECK(shockAmmoCostForFunc(WEAPON_PLASMAPISTOL, FUNC_SECONDARY) == 0,
			"the charge orb bills nothing at the shot - the magazine paid on the way up");
	PLASMA_CHECK(shockAmmoCostForFunc(WEAPON_PLASMAPISTOL, FUNC_PRIMARY) == 1,
			"and the bolt still pays its one");

	// The orb's identity: not a gun. Never in the cycle, never handed to the
	// inventory by a landed shot.
	PLASMA_CHECK(orb->functions[FUNC_PRIMARY] == NULL && orb->functions[FUNC_SECONDARY] == NULL
			&& !INV_CYCLEABLE(WEAPON_PLASMAORB) && INV_CYCLEABLE(WEAPON_PLASMAPISTOL),
			"the pistol cycles and its orb never does");
	PLASMA_CHECK(!invGiveSingleWeapon(WEAPON_PLASMAORB),
			"and the orb can never become an inventory item");

	// The body: the tranquiliser's, which ships in the executable - the
	// first fork gun that needs no model pack at all.
	PLASMA_CHECK(playermgrGetModelOfWeapon(WEAPON_PLASMAPISTOL) == MODEL_CHRDRUGGUN,
			"a body holding it holds the tranquiliser, whose files need no pack");

	// The Combat Simulator row: the gun, its share of the pool, and the
	// model a body holds - the hand-out of fifty doubling to the whole
	// hundred the way the Shock Rifle row above it does.
	PLASMA_CHECK(g_MpWeapons[MPWEAPON_PLASMAPISTOL].weaponnum == WEAPON_PLASMAPISTOL
			&& g_MpWeapons[MPWEAPON_PLASMAPISTOL].priammotype == AMMOTYPE_BOWCASTER
			&& g_MpWeapons[MPWEAPON_PLASMAPISTOL].secammotype == 0,
			"the arena row is the pistol, stocked from the shared pool alone");
	PLASMA_CHECK(bgunGetSpawnAmmoQuantity(&g_MpWeapons[MPWEAPON_PLASMAPISTOL],
			AMMOTYPE_BOWCASTER, false) == bgunGetCapacityByAmmotype(AMMOTYPE_BOWCASTER),
			"and a spawned pistol asks for the whole pool, capped by the carrying capacity");

	// The bot row: the bolt and nothing else. No secondary ammo goal means
	// the act layer never scores the charge, and the act layer's own gunfunc
	// is the primary wherever it hands a bot a gun (bot.c).
	pref = AIBOTPREF(WEAPON_PLASMAPISTOL);
	PLASMA_CHECK(botinvGetNumWeaponPreferences() > WEAPON_PLASMAPISTOL
			&& pref.unk00 > 0 && pref.haspriammogoal && !pref.hassecammogoal,
			"a simulant's row wants it for the bolt and asks for no secondary at all");
	PLASMA_CHECK(!botactIsWeaponThrowable(WEAPON_PLASMAPISTOL, FUNC_SECONDARY),
			"and no simulant throws the pistol to make a charge appear");
	PLASMA_CHECK(botactGetAmmoTypeByFunction(WEAPON_PLASMAPISTOL, FUNC_PRIMARY) == AMMOTYPE_BOWCASTER
			&& botactGetAmmoTypeByFunction(WEAPON_PLASMAPISTOL, FUNC_SECONDARY) == AMMOTYPE_BOWCASTER,
			"both modes' ammunition type fits the arrays a bot indexes by type");
	PLASMA_CHECK(pref.targetammopri <= bgunGetCapacityByAmmotype(AMMOTYPE_BOWCASTER)
			&& pref.criticalammopri > 0 && pref.criticalammopri <= pref.targetammopri,
			"its plasma goals sit inside the shared hundred, the critical one below the goal");

	// The merger's neighbours, re-pinned from this side: the Shock Rifle's
	// magazines as the merger left them. (Its own test owns the rest.)
	PLASMA_CHECK(g_Weapons[WEAPON_SHOCKRIFLE]->ammos[FUNC_PRIMARY]->clipsize == 20
			&& g_Weapons[WEAPON_SHOCKRIFLE]->ammos[FUNC_SECONDARY]->clipsize == 5
			&& g_Weapons[WEAPON_SHOCKRIFLE]->ammos[FUNC_SECONDARY]->reloadcost == 5,
			"the Shock Rifle kept its side of the merger: twenty beams, five orbs at five plasma each");

	// The names. mpInit installs the live ones; the test installs its own
	// first (idempotent) and reads what the rows end up carrying.
	plasmaPistolInitNames();
	PLASMA_CHECK(gun->name != 0 && gun->name == gun->shortname
			&& ((struct weaponfunc *) gun->functions[FUNC_PRIMARY])->name != 0
			&& ((struct weaponfunc *) gun->functions[FUNC_SECONDARY])->name != 0,
			"the pistol, its bolt and its charge carry names of their own, not the tranquiliser's");

	// The saved setup: the newest file keeps the pistol's curated-list bit,
	// and the version before it - which cannot name the row - reads the row
	// selected, on the rule that a file that cannot name a row cannot have
	// excluded it either.
	memcpy(keep, g_MpWeaponSetRandomFilters, sizeof(keep));

	for (i = 0; i < NUM_MPWEAPONS; i++) {
		g_MpWeaponSetRandomFilters[i] = (i % 3) != 0;
	}

	savebufferClear(&written);
	mpsetupfileSaveWad(&written, MPSETUP_VERSION_LATEST);
	savebufferClear(&readback);
	memcpy(readback.bytes, written.bytes, MPSETUP_BLOCKSIZE);
	memset(g_MpWeaponSetRandomFilters, 0, sizeof(keep));
	mpsetupfileLoadWad(&readback, MPSETUP_VERSION_LATEST);

	{
		bool back = true;

		for (i = 0; i < NUM_MPWEAPONS; i++) {
			if ((g_MpWeaponSetRandomFilters[i] != 0) != ((i % 3) != 0)) {
				back = false;
			}
		}

		PLASMA_CHECK(back, "a version 16 setup keeps the curated list row for row, the pistol's included");
	}

	savebufferClear(&written);
	mpsetupfileSaveWad(&written, MPSETUP_VERSION_HUNTINGRIFLE);
	savebufferClear(&readback);
	memcpy(readback.bytes, written.bytes, MPSETUP_BLOCKSIZE);
	memset(g_MpWeaponSetRandomFilters, 0, sizeof(keep));
	mpsetupfileLoadWad(&readback, MPSETUP_VERSION_HUNTINGRIFLE);

	PLASMA_CHECK(g_MpWeaponSetRandomFilters[MPWEAPON_PLASMAPISTOL] != 0,
			"a version 15 setup reads with the pistol selected");
	PLASMA_CHECK(g_MpWeaponSetRandomFilters[MPWEAPON_PLASMAPISTOL - 2] == 0,
			"and the rows the version does store still come from the file, not from the default");

	memcpy(g_MpWeaponSetRandomFilters, keep, sizeof(keep));

	if (failed) {
		sysLogPrintf(LOG_NOTE, "plasma pistol test: %d of %d checks failed", failed, checks);
	} else {
		sysLogPrintf(LOG_NOTE, "plasma pistol test: all %d checks as expected", checks);
	}
}

#endif
