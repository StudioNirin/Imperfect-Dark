#include <stdio.h>
#include <string.h>
#include <ultra64.h>
#include <PR/ultratypes.h>
#include "platform.h"
#include "constants.h"
#include "types.h"
#include "data.h"
#include "bss.h"
#include "game/lang.h"
#include "game/savebuffer.h"
#include "game/bondgun.h"
#include "game/challenge.h"
#include "game/playermgr.h"
#include "game/botinv.h"
#include "game/mplayer/mplayer.h"
#include "system.h"
#include "romdata.h"
#include "modelpack.h"
#include "modelpackembed.h"
#include "dmr392.h"

#ifndef PLATFORM_N64

/**
 * The DMR-392 (WEAPON_DMR392) is this fork's fifth own gun: the AR34's frame -
 * one round, a fixed zoom on the secondary - worn in the sniper rifle's body.
 * The body is not the ROM's sniper mesh but the XBLA one this fork edited, so
 * the gun needs three files of its own: the first-person view mesh, the held
 * and floor mesh a body's hand draws, and the LOD the game swaps to at range.
 *
 * Three aliases, one per sniper file, is what lets the edited body exist at
 * all. A weapon's rows name a file number, and the stock sniper still has to
 * draw the ROM's mesh wherever it appears, so the fork's mesh cannot simply
 * overwrite FILE_GSNIPERRIFLE. romdataRegisterAliasFile() gives one name a
 * second file number for the same host file, and the aliases are what the
 * DMR's rows and its model state name instead - the same trick the DB-Shotgun
 * uses for its two fits (dbshotgun.c), with a third file because the sniper
 * has a LOD and the Shotgun's replacement did not need one.
 *
 * The meshes ship inside the executable, so a player never has to find a model
 * pack to see the gun as it was drawn. What falls back to the stock files is a
 * build with no Python to compile them, and the frames before startup mounts
 * them.
 */

static const char s_PdDmr392Prop[] = "PdDmr392Z";    // first person, over FILE_GSNIPERRIFLE
static const char s_PdDmr392ChrProp[] = "PdDmr392Chr"; // held/floor, over FILE_PCHRSNIPERRIFLE
static const char s_PdDmr392LodProp[] = "PdDmr392Lod"; // the distant look, over FILE_GSNIPERLOD

void dmr392ModelsRefresh(void)
{
	struct modelstate *state = &g_ModelStates[MODEL_PD_DMR392];
	// The viewmodel is drawn from the weapon's hi_model under the GUNDL list's
	// own matrix, the LOD from its lo_model, and the copy in a body's hand or on
	// the floor from this model state (playermgrGetModelOfWeapon answers it)
	// under the hand node's matrix. Three spaces, three files: the edited mesh
	// was exported once per space, each in its own rest pose.
	const s32 viewalias = romdataRegisterAliasFile(s_PdDmr392Prop, FILE_GSNIPERRIFLE);
	const s32 chralias = romdataRegisterAliasFile(s_PdDmr392ChrProp, FILE_PCHRSNIPERRIFLE);
	const s32 lodalias = romdataRegisterAliasFile(s_PdDmr392LodProp, FILE_GSNIPERLOD);
	const s32 viewfileid = viewalias ? viewalias : FILE_GSNIPERRIFLE;
	const s32 chrfileid = chralias ? chralias : FILE_PCHRSNIPERRIFLE;
	const s32 lodfileid = lodalias ? lodalias : FILE_GSNIPERLOD;

	// A modeldef is cached against the file it was read from; a new alias slot
	// after a mod swap needs the old one dropped, as gebean.c does for its guns.
	if (state->fileid != chrfileid) {
		state->modeldef = NULL;
	}

	state->fileid = (u16) chrfileid;
	// The worn body is the sniper's own mesh with its vertices moved, not a mesh
	// fitted into someone else's space, so it keeps the sniper's scale.
	state->scale = g_ModelStates[MODEL_CHRSNIPERRIFLE].scale;

	if (g_Weapons[WEAPON_DMR392] != NULL) {
		g_Weapons[WEAPON_DMR392]->hi_model = (u16) viewfileid;
		g_Weapons[WEAPON_DMR392]->lo_model = (u16) lodfileid;
	}
}

#define DMR_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "dmr392 test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "dmr392 test: FAIL %s", what); \
			failed++; \
		} \
	} while (0)

/**
 * Is the gun ready to take a shot, `afterframes` after a shot was taken, with
 * the trigger in the given position?
 *
 * The engine's own readiness gate, bgun0f09aba4(), is asked directly, on a
 * zeroed hand: this is the one rule the gun exists for, and reading the row's
 * numbers back would only prove the row says what it says. The two trigger
 * signals are what the rule is written in - released and on is a fresh press,
 * on without released is a trigger still held down from the last shot, and
 * released without on is a player who has let go and not pressed again.
 *
 * The frames are asked for past the recoil cycle either way, so the walk stays
 * in the tail of the function where this rule lives: no recoil curve is fitted,
 * no arm is moved and no aiming position has to be invented.
 */
static bool dmr392Gate(s32 weaponnum, s32 funcnum, s32 afterframes, bool released, bool on)
{
	struct hand hand;
	struct handweaponinfo info;
	const struct weapon *gun = g_Weapons[weaponnum];
	struct weaponfunc_shoot *func;

	if (gun == NULL || gun->functions[funcnum] == NULL) {
		return false;
	}

	func = (struct weaponfunc_shoot *) gun->functions[funcnum];

	memset(&hand, 0, sizeof(hand));
	memset(&info, 0, sizeof(info));
	info.definition = (struct weapon *) gun;
	hand.gset.weaponnum = weaponnum;
	hand.stateframes = afterframes;
	hand.statevar1 = 0;
	hand.triggerreleased = released;
	hand.triggeron = on;

	return bgun0f09aba4(&hand, &info, HAND_RIGHT, func);
}

void dmr392SelfTest(void)
{
	const struct weapon *gun = g_Weapons[WEAPON_DMR392];
	const struct weapon *sniper = g_Weapons[WEAPON_SNIPERRIFLE];
	const struct weapon *ar34 = g_Weapons[WEAPON_AR34];
	const struct weaponfunc_shoot *single;
	const struct weaponfunc_shoot *scope;
	const struct weaponfunc_shoot *ar34single;
	struct aibotweaponpreference pref;
	struct savebuffer written;
	struct savebuffer readback;
	s32 pri1;
	s32 pri2;
	s32 ar34pri1;
	s32 ar34pri2;
	u8 keep[NUM_MPWEAPONS];
	s32 checks = 0;
	s32 failed = 0;
	s32 chralias;
	s32 viewalias;
	s32 lodalias;
	s32 i;

	DMR_CHECK(gun != NULL && gun->functions[FUNC_PRIMARY] != NULL
			&& gun->functions[FUNC_SECONDARY] != NULL && sniper != NULL && ar34 != NULL,
			"the DMR-392 exists with two firing modes, and the sniper and AR34 have rows");

	if (gun == NULL || gun->functions[FUNC_PRIMARY] == NULL
			|| gun->functions[FUNC_SECONDARY] == NULL || sniper == NULL || ar34 == NULL
			|| ar34->functions[FUNC_PRIMARY] == NULL) {
		sysLogPrintf(LOG_NOTE, "dmr392 test: %d of %d checks failed", failed + 1, checks);
		return;
	}

	single = (const struct weaponfunc_shoot *) gun->functions[FUNC_PRIMARY];
	scope = (const struct weaponfunc_shoot *) gun->functions[FUNC_SECONDARY];
	ar34single = (const struct weaponfunc_shoot *) ar34->functions[FUNC_PRIMARY];
	pref = AIBOTPREF(WEAPON_DMR392);

	// What the gun is: a single shot, not the AR34's three-round burst, on both
	// modes, and one round to a press on both.
	DMR_CHECK(single->base.type == INVENTORYFUNCTYPE_SHOOT_SINGLE
			&& scope->base.type == INVENTORYFUNCTYPE_SHOOT_SINGLE,
			"both modes are the engine's single shot, not the AR34's automatic");
	DMR_CHECK((single->base.flags & (FUNCFLAG_BURST3 | FUNCFLAG_BURST2)) == 0
			&& (scope->base.flags & (FUNCFLAG_BURST3 | FUNCFLAG_BURST2)) == 0,
			"neither mode carries a burst flag: one trigger pull, one round");
	DMR_CHECK((single->base.flags & FUNCFLAG_ONEPRESS) != 0
			&& (scope->base.flags & FUNCFLAG_ONEPRESS) != 0,
			"both modes carry the one-press flag");

	// The rule itself, off the engine's ready gate. The frames are read as the
	// gate reads them: past the recoil cycle either way, so what separates the
	// answers below is the trigger's history and nothing else.
	DMR_CHECK(dmr392Gate(WEAPON_DMR392, FUNC_PRIMARY, 60, true, true),
			"a fresh press past the recoil is ready");
	DMR_CHECK(!dmr392Gate(WEAPON_DMR392, FUNC_PRIMARY, 60, false, true),
			"the same trigger still held from the last shot is not: it has to be let go");
	DMR_CHECK(!dmr392Gate(WEAPON_DMR392, FUNC_PRIMARY, 10000, false, true),
			"and holding it forever never takes the next shot either");
	DMR_CHECK(dmr392Gate(WEAPON_DMR392, FUNC_PRIMARY, 60, true, false),
			"letting go ends the attack once the round is out: the hand returns to idle, and a fresh press is what starts the next one");
	DMR_CHECK(dmr392Gate(WEAPON_DMR392, FUNC_SECONDARY, 60, true, true)
			&& !dmr392Gate(WEAPON_DMR392, FUNC_SECONDARY, 10000, false, true),
			"the scoped mode follows the same rule");
	// The control, on the same numbers: the stock sniper's single takes the same
	// recoil timing (unk24 6, unk25 10, recoverytime60 16) with nothing gating
	// it, so a held trigger there does repeat. What stops the DMR is the flag.
	DMR_CHECK(dmr392Gate(WEAPON_SNIPERRIFLE, FUNC_PRIMARY, 60, false, true),
			"the stock sniper's single, held, does keep firing: the gate is the flag, not the timing");
	DMR_CHECK((ar34single->base.flags & FUNCFLAG_ONEPRESS) == 0,
			"and the AR34's burst carries no one-press flag, so its own cadence is untouched");

	// The ammunition: the DMR-392's own fifteen-round magazine of its own pool
	// (AMMOTYPE_DMR, bondgun.c), so no other gun's reserve is touched by it.
	DMR_CHECK(gun->ammos[0] != NULL && gun->ammos[1] == NULL
			&& gun->ammos[0]->type == AMMOTYPE_DMR && gun->ammos[0]->clipsize == 15,
			"the magazine holds fifteen rounds of the DMR-392's own ammunition");
	DMR_CHECK(bgunGetCapacityByAmmotype(AMMOTYPE_DMR) == 75,
			"the reserve is seventy-five rounds, the pool's own capacity");

	// The scope. The stock sniper's own zoom is manual and stepped: its row
	// carries INVAIMFLAG_MANUALZOOM and a zero fixed angle. The DMR takes the
	// AR34's arrangement instead, one fixed angle held while the secondary is
	// the selected function (bondmove.c asks for it there).
	DMR_CHECK(gun->aimsettings != NULL && sniper->aimsettings != NULL
			&& ar34->aimsettings != NULL
			&& gun->aimsettings->zoomfov == ar34->aimsettings->zoomfov
			&& gun->aimsettings->zoomfov > 0
			&& (gun->aimsettings->flags & INVAIMFLAG_MANUALZOOM) == 0
			&& (sniper->aimsettings->flags & INVAIMFLAG_MANUALZOOM) != 0,
			"the zoom is the AR34's one fixed angle, not the sniper's manual stepped zoom");
	DMR_CHECK((gun->aimsettings->flags & INVAIMFLAG_ACCURATESINGLESHOT) != 0,
			"and it keeps the AR34's accurate-single-shot aim flag");
	DMR_CHECK((gun->flags3 & WEAPONFLAG3_SNIPERSCOPE) != 0,
			"and the body carries the sniper's scope-part flag, so its parts move with the zoom");

	// The firing numbers are the AR34's per-round ones, with two exceptions:
	// the damage, which is the Magnum's 2 rather than the AR34's per-round 1.4
	// (the DMR is meant to hit like the Magnum, not like a burst), and the
	// sound. The DMR wears the Dragon and Superdragon's gunshot, not the
	// AR34's. The body is the sniper's.
	DMR_CHECK(single->damage == 2.0f && single->spread == ar34single->spread
			&& single->penetration == ar34single->penetration,
			"the shot is the AR34's round with the Magnum's damage: its spread and penetration");
	DMR_CHECK(single->shootsound == SFX_8049 && scope->shootsound == SFX_8049,
			"and the shot's sound is the Dragon and Superdragon's gunshot");
	DMR_CHECK(gun->equip_animation == sniper->equip_animation
			&& gun->ammos[0]->reload_animation == sniper->ammos[0]->reload_animation
			&& gun->posx == sniper->posx && gun->posy == sniper->posy
			&& gun->posz == sniper->posz && gun->muzzlez == sniper->muzzlez,
			"the pose, the equip and the reload animation are the worn body's");
	DMR_CHECK(gun->gunviscmds == sniper->gunviscmds && gun->partvisibility == sniper->partvisibility,
			"and so are its part visibility and gun visibility commands");

	// The model: three aliases, one per space, and a dedicated model state for
	// what a body holds. The stock sniper's rows have to be the control.
	viewalias = romdataFileGetNumForName(s_PdDmr392Prop);
	chralias = romdataFileGetNumForName(s_PdDmr392ChrProp);
	lodalias = romdataFileGetNumForName(s_PdDmr392LodProp);
	DMR_CHECK(chralias > 0 && chralias == (s32) g_ModelStates[MODEL_PD_DMR392].fileid,
			"the chr alias fills the held and floor model state");
	DMR_CHECK(viewalias > 0 && (s32) gun->hi_model == viewalias,
			"the view alias fills the first-person row");
	DMR_CHECK(lodalias > 0 && (s32) gun->lo_model == lodalias,
			"and the LOD alias the distant row - all three spaces wear the edited mesh");
	DMR_CHECK((s32) g_ModelStates[MODEL_PD_DMR392].fileid != gun->hi_model
			&& (s32) g_ModelStates[MODEL_PD_DMR392].fileid != gun->lo_model,
			"the held mesh is its own file, in its own rest space");
	DMR_CHECK(MODEL_PD_DMR392 == MODEL_PD_GESHOTGUN + 1 && MODEL_PD_DMR392 < MODEL_REMAKE_FIRST,
			"the model state is the next one after the DB-Shotgun's and below the remake's");
	DMR_CHECK(playermgrGetModelOfWeapon(WEAPON_DMR392) == MODEL_PD_DMR392,
			"a body holding it holds the alias model, not nothing");
	DMR_CHECK(g_ModelStates[MODEL_PD_DMR392].scale == g_ModelStates[MODEL_CHRSNIPERRIFLE].scale,
			"and it keeps the sniper's own scale");
	// All three ship inside the executable, so a player never has to find a
	// model pack or turn one on to see the body as this fork edited it.
	DMR_CHECK(g_EmbeddedModelNumFiles > 0
			&& modelpackFindN64(viewalias) != NULL && modelpackFindN64(chralias) != NULL
			&& modelpackFindN64(lodalias) != NULL,
			"all three meshes are built in and resolve without a model pack");

	// Simulants: AICANUSE for the third-person pose, and a preference row with
	// the AR34's scores and goals so the row is actually read.
	DMR_CHECK((gun->flags & WEAPONFLAG_AICANUSE) != 0 && weaponHost(WEAPON_DMR392) == WEAPON_DMR392,
			"a simulant can hold it and it behaves as its own number");
	DMR_CHECK(botinvGetNumWeaponPreferences() > WEAPON_DMR392
			&& pref.unk00 > 0 && pref.unk01 > 0 && pref.haspriammogoal,
			"a simulant's preference table reaches it and gives its shot a score");
	// Read the way the game reads it, through the scorer rather than the struct:
	// the scorer is where a case for the host could answer instead of the row,
	// and this gun hosts itself, so the row has to be the whole decision.
	botinvScoreWeaponByItself(NULL, WEAPON_DMR392, FUNC_PRIMARY, -1, false, &pri1, &pri2);
	botinvScoreWeaponByItself(NULL, WEAPON_AR34, FUNC_PRIMARY, -1, false, &ar34pri1, &ar34pri2);
	DMR_CHECK(pri1 > 0 && pri1 == ar34pri1,
			"a simulant's scorer wants it, on the AR34's figures rather than a borrowed case");
	DMR_CHECK(pref.targetammopri <= bgunGetCapacityByAmmotype(AMMOTYPE_DMR)
			&& pref.criticalammopri > 0
			&& pref.criticalammopri <= pref.targetammopri,
			"its ammunition goals sit inside the seventy-five-round reserve, the critical one below the goal");
	DMR_CHECK(pref.reloaddelay > 0 && pref.reloaddelay <= 7,
			"and its reload wait is a real wait, inside the three bits it is stored in");

	// Combat Simulator: its own row, its own floor model, nothing unlocking it.
	// Its row was the last one until the AM-99 was appended after it, so what is
	// asserted is that the row is still there and still its own gun; the newest
	// row is what am99.c pins the end of the list against.
	DMR_CHECK(g_MpWeapons[MPWEAPON_DMR392].weaponnum == WEAPON_DMR392
			&& (s32) g_MpWeapons[MPWEAPON_DMR392].model == playermgrGetModelOfWeapon(WEAPON_DMR392),
			"the Combat Simulator still has a row for it, on the same floor model");
	DMR_CHECK(g_MpWeapons[MPWEAPON_DMR392].priammotype == AMMOTYPE_DMR
			&& g_MpWeapons[MPWEAPON_DMR392].priammoqty == 75
			&& challengeIsFeatureUnlocked(g_MpWeapons[MPWEAPON_DMR392].unlockfeature)
			&& mpCanSpawnWithWeapon(&g_MpWeapons[MPWEAPON_DMR392]),
			"its spot stocks the seventy-five-round reserve and nothing unlocks it");
	DMR_CHECK(bgunGetSpawnAmmoQuantity(&g_MpWeapons[MPWEAPON_DMR392], AMMOTYPE_DMR, false) == 75,
			"a spawn hands over the whole reserve, not a clip and a half");

	// The two guns it is made of are the controls: neither lost a file, a clip
	// or a mode to the aliases.
	DMR_CHECK((s32) sniper->hi_model == FILE_GSNIPERRIFLE
			&& (s32) sniper->lo_model == FILE_GSNIPERLOD && sniper->ammos[0]->clipsize == 8,
			"the stock sniper keeps its own two files and its eight-round clip");
	DMR_CHECK(playermgrGetModelOfWeapon(WEAPON_SNIPERRIFLE) == MODEL_CHRSNIPERRIFLE
			&& (s32) g_MpWeapons[MPWEAPON_SNIPERRIFLE].model == MODEL_CHRSNIPERRIFLE,
			"and its own held and floor model");
	DMR_CHECK(sniper->functions[FUNC_SECONDARY] != NULL
			&& ((const struct weaponfunc *) sniper->functions[FUNC_SECONDARY])->type
					!= INVENTORYFUNCTYPE_SHOOT_SINGLE,
			"and its secondary is still the crouch toggle, not a second firing mode");
	DMR_CHECK((s32) ar34->hi_model == FILE_GAR34 && (s32) ar34->lo_model == FILE_GAR34LOD
			&& ar34->ammos[0]->clipsize == 30 && ar34->ammos[0]->type == AMMOTYPE_RIFLE,
			"the AR34 keeps its own two files, its thirty-round clip and the shared rifle pool");
	DMR_CHECK((ar34single->base.flags & FUNCFLAG_BURST3) != 0,
			"and it is still the three-round burst the fork borrowed its round from");

	// Saved setup: the curated list is one bit per row. The newest width keeps
	// every row; a version 10 file cannot name the DMR's row, so it reads back
	// selected while the rows before it still come from the file.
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

		DMR_CHECK(back, "the newest setup keeps the curated list row for row, the DMR's included");
	}

	savebufferClear(&written);
	mpsetupfileSaveWad(&written, MPSETUP_VERSION_GESHOTGUN);
	savebufferClear(&readback);
	memcpy(readback.bytes, written.bytes, MPSETUP_BLOCKSIZE);
	memset(g_MpWeaponSetRandomFilters, 0, sizeof(keep));
	mpsetupfileLoadWad(&readback, MPSETUP_VERSION_GESHOTGUN);

	{
		bool shifted = false;

		// The older file is one bit narrower, so two things have to hold: every
		// row it does name comes back where it was written - otherwise the fields
		// after the list are read shifted - and the row it cannot name, which no
		// file at that version could have excluded, reads back selected.
		// A version 10 file names NUM_MPWEAPONS - 4 rows (the chain in
		// mpsetupfileLoadWad), so only those come from the file; the rows
		// after it read back selected.
		for (i = 0; i < NUM_MPWEAPONS - 4; i++) {
			if ((g_MpWeaponSetRandomFilters[i] != 0) != ((i % 3) != 0)) {
				shifted = true;
			}
		}

		DMR_CHECK(!shifted && g_MpWeaponSetRandomFilters[MPWEAPON_DMR392] != 0,
				"a version 10 setup reads its own rows back unshifted, with the DMR-392's selected");
	}

	memcpy(g_MpWeaponSetRandomFilters, keep, sizeof(keep));

	if (failed) {
		sysLogPrintf(LOG_NOTE, "dmr392 test: %d of %d checks failed", failed, checks);
	} else {
		sysLogPrintf(LOG_NOTE, "dmr392 test: all %d checks as expected", checks);
	}
}

#endif
