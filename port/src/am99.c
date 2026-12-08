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
#include "ammopickup.h"
#include "am99.h"

#ifndef PLATFORM_N64

/**
 * The AM-99 (WEAPON_AM99) is this fork's sixth own gun: a direct clone of the
 * DMR-392's edited XBLA sniper body with its own numbers - four damage a
 * shot, no auto aim on the unscoped shot, a five-round magazine of its own
 * pool (AMMOTYPE_AM99, ten in reserve), and one round a second.
 *
 * Like the DMR-392 it wears the sniper rifle's edited XBLA mesh, so it needs
 * three files of its own: the first-person view mesh, the held and floor mesh
 * a body's hand draws, and the LOD the game swaps to at range. Three aliases,
 * one per sniper file, is what lets the edited body exist at all: a weapon's
 * rows name file numbers, and the stock sniper still has to draw the ROM's
 * mesh wherever it appears, so the fork's mesh cannot simply overwrite
 * FILE_GSNIPERRIFLE. romdataRegisterAliasFile() gives one name a second file
 * number for the same host file, and the aliases are what the AM-99's rows
 * and its model state name instead - the same trick the DMR-392 uses, with
 * its own names so the two guns keep separate model states.
 *
 * The meshes ship inside the executable, so a player never has to find a model
 * pack to see the gun as it was drawn. What falls back to the stock files is a
 * build with no Python to compile them, and the frames before startup mounts
 * them.
 */

static const char s_PdAm99Prop[] = "PdAm99Z";    // first person, over FILE_GSNIPERRIFLE
static const char s_PdAm99ChrProp[] = "PdAm99Chr"; // held/floor, over FILE_PCHRSNIPERRIFLE
static const char s_PdAm99LodProp[] = "PdAm99Lod"; // the distant look, over FILE_GSNIPERLOD

void am99ModelsRefresh(void)
{
	struct modelstate *state = &g_ModelStates[MODEL_PD_AM99];
	// The viewmodel is drawn from the weapon's hi_model under the GUNDL list's
	// own matrix, the LOD from its lo_model, and the copy in a body's hand or on
	// the floor from this model state (playermgrGetModelOfWeapon answers it)
	// under the hand node's matrix. Three spaces, three files: the edited mesh
	// was exported once per space, each in its own rest pose.
	const s32 viewalias = romdataRegisterAliasFile(s_PdAm99Prop, FILE_GSNIPERRIFLE);
	const s32 chralias = romdataRegisterAliasFile(s_PdAm99ChrProp, FILE_PCHRSNIPERRIFLE);
	const s32 lodalias = romdataRegisterAliasFile(s_PdAm99LodProp, FILE_GSNIPERLOD);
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

	if (g_Weapons[WEAPON_AM99] != NULL) {
		g_Weapons[WEAPON_AM99]->hi_model = (u16) viewfileid;
		g_Weapons[WEAPON_AM99]->lo_model = (u16) lodfileid;
	}
}

#define AM99_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "am99 test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "am99 test: FAIL %s", what); \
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
static bool am99Gate(s32 weaponnum, s32 funcnum, s32 afterframes, bool released, bool on)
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

void am99SelfTest(void)
{
	const struct weapon *gun = g_Weapons[WEAPON_AM99];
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

	AM99_CHECK(gun != NULL && gun->functions[FUNC_PRIMARY] != NULL
			&& gun->functions[FUNC_SECONDARY] != NULL && sniper != NULL && ar34 != NULL,
			"the AM-99 exists with two firing modes, and the sniper and AR34 have rows");

	if (gun == NULL || gun->functions[FUNC_PRIMARY] == NULL
			|| gun->functions[FUNC_SECONDARY] == NULL || sniper == NULL || ar34 == NULL
			|| ar34->functions[FUNC_PRIMARY] == NULL) {
		sysLogPrintf(LOG_NOTE, "am99 test: %d of %d checks failed", failed + 1, checks);
		return;
	}

	single = (const struct weaponfunc_shoot *) gun->functions[FUNC_PRIMARY];
	scope = (const struct weaponfunc_shoot *) gun->functions[FUNC_SECONDARY];
	ar34single = (const struct weaponfunc_shoot *) ar34->functions[FUNC_PRIMARY];
	pref = AIBOTPREF(WEAPON_AM99);

	// What the gun is: a single shot, not the AR34's three-round burst, on both
	// modes, and one round to a press on both.
	AM99_CHECK(single->base.type == INVENTORYFUNCTYPE_SHOOT_SINGLE
			&& scope->base.type == INVENTORYFUNCTYPE_SHOOT_SINGLE,
			"both modes are the engine's single shot, not the AR34's automatic");
	AM99_CHECK((single->base.flags & (FUNCFLAG_BURST3 | FUNCFLAG_BURST2)) == 0
			&& (scope->base.flags & (FUNCFLAG_BURST3 | FUNCFLAG_BURST2)) == 0,
			"neither mode carries a burst flag: one trigger pull, one round");
	AM99_CHECK((single->base.flags & FUNCFLAG_ONEPRESS) != 0
			&& (scope->base.flags & FUNCFLAG_ONEPRESS) != 0,
			"both modes carry the one-press flag");

	// The rule itself, off the engine's ready gate. The frames are read as the
	// gate reads them: past the recoil cycle either way, so what separates the
	// answers below is the trigger's history and nothing else.
	AM99_CHECK(am99Gate(WEAPON_AM99, FUNC_PRIMARY, 60, true, true),
			"a fresh press past the recoil is ready");
	AM99_CHECK(!am99Gate(WEAPON_AM99, FUNC_PRIMARY, 60, false, true),
			"the same trigger still held from the last shot is not: it has to be let go");
	AM99_CHECK(!am99Gate(WEAPON_AM99, FUNC_PRIMARY, 10000, false, true),
			"and holding it forever never takes the next shot either");
	AM99_CHECK(am99Gate(WEAPON_AM99, FUNC_PRIMARY, 60, true, false),
			"letting go ends the attack once the round is out: the hand returns to idle, and a fresh press is what starts the next one");
	AM99_CHECK(am99Gate(WEAPON_AM99, FUNC_SECONDARY, 60, true, true)
			&& !am99Gate(WEAPON_AM99, FUNC_SECONDARY, 10000, false, true),
			"the scoped mode follows the same rule");
	// The control, on the same numbers: the stock sniper's single takes the same
	// recoil timing (unk24 6, unk25 10, recoverytime60 16) with nothing gating
	// it, so a held trigger there does repeat. What stops the AM-99 is the flag.
	AM99_CHECK(am99Gate(WEAPON_SNIPERRIFLE, FUNC_PRIMARY, 60, false, true),
			"the stock sniper's single, held, does keep firing: the gate is the flag, not the timing");
	AM99_CHECK((ar34single->base.flags & FUNCFLAG_ONEPRESS) == 0,
			"and the AR34's burst carries no one-press flag, so its own cadence is untouched");

	// The ammunition: the AM-99's own five-round magazine of its own pool
	// (AMMOTYPE_AM99, bondgun.c), ten in reserve, so no other gun's reserve is
	// touched by it.
	AM99_CHECK(gun->ammos[0] != NULL && gun->ammos[1] == NULL
			&& gun->ammos[0]->type == AMMOTYPE_AM99 && gun->ammos[0]->clipsize == 5,
			"the magazine holds five rounds of the AM-99's own ammunition");
	AM99_CHECK(bgunGetCapacityByAmmotype(AMMOTYPE_AM99) == 10,
			"the reserve is ten rounds, the pool's own capacity");

	// What a pickup hands over, from all three of propobj.c's tables. A type those
	// tables never named kept the `qty = 1` they start at, so a box of AM-99 rounds
	// was a single round (ammopickup.h); a box is a magazine now.
	{
		s32 crateqty = 0;
		s32 missionqty = 0;
		s32 matchqty = 0;

		ammopickupRead(AMMOTYPE_AM99, WEAPON_AM99, &crateqty, &missionqty, &matchqty);

		AM99_CHECK(crateqty == 5 && missionqty == 5 && matchqty == 5,
				"a crate is one magazine of five rounds, and an AM-99 off the floor comes with five in a mission and in a match");
	}

	// The scope. The stock sniper's own zoom is manual and stepped: its row
	// carries INVAIMFLAG_MANUALZOOM and a zero fixed angle. The AM-99 takes the
	// AR34's arrangement instead, one fixed angle held while the secondary is
	// the selected function (bondmove.c asks for it there).
	AM99_CHECK(gun->aimsettings != NULL && sniper->aimsettings != NULL
			&& ar34->aimsettings != NULL
			&& gun->aimsettings->zoomfov == ar34->aimsettings->zoomfov
			&& gun->aimsettings->zoomfov > 0
			&& (gun->aimsettings->flags & INVAIMFLAG_MANUALZOOM) == 0
			&& (sniper->aimsettings->flags & INVAIMFLAG_MANUALZOOM) != 0,
			"the zoom is the AR34's one fixed angle, not the sniper's manual stepped zoom");
	AM99_CHECK((gun->aimsettings->flags & INVAIMFLAG_ACCURATESINGLESHOT) != 0,
			"and it keeps the AR34's accurate-single-shot aim flag");
	AM99_CHECK((gun->aimsettings->flags & INVAIMFLAG_AUTOAIM) == 0,
			"and the unscoped shot carries no auto aim");
	AM99_CHECK((gun->flags3 & WEAPONFLAG3_SNIPERSCOPE) != 0,
			"and the body carries the sniper's scope-part flag, so its parts move with the zoom");

	// The firing numbers: four damage a shot, the AR34's spread, penetration 5
	// (through five targets, like the Farsight), and one round a second - the
	// one-press window is unk24 + unk25 + recoverytime60, 60 ticks here. The
	// sound is the DY357 Magnum's gunshot. The body is the sniper's.
	AM99_CHECK(single->damage == 4.0f && single->spread == ar34single->spread
			&& single->penetration == 5 && scope->penetration == 5,
			"the shot is the AR34's round with the AM-99's four damage and penetration 5: its spread");
	AM99_CHECK(single->unk24 + single->unk25 + single->recoverytime60 == 60,
			"one round a second: the one-press window is sixty ticks");
	AM99_CHECK(single->shootsound == SFX_8066 && scope->shootsound == SFX_8066,
			"and the shot's sound is the DY357 Magnum's gunshot");
	AM99_CHECK(gun->equip_animation == sniper->equip_animation
			&& gun->ammos[0]->reload_animation == sniper->ammos[0]->reload_animation
			&& gun->posx == sniper->posx && gun->posy == sniper->posy
			&& gun->posz == sniper->posz && gun->muzzlez == sniper->muzzlez,
			"the pose, the equip and the reload animation are the worn body's");
	AM99_CHECK(gun->gunviscmds == sniper->gunviscmds && gun->partvisibility == sniper->partvisibility,
			"and so are its part visibility and gun visibility commands");

	// The model: three aliases, one per space, and a dedicated model state for
	// what a body holds. The stock sniper's rows have to be the control.
	viewalias = romdataFileGetNumForName(s_PdAm99Prop);
	chralias = romdataFileGetNumForName(s_PdAm99ChrProp);
	lodalias = romdataFileGetNumForName(s_PdAm99LodProp);
	AM99_CHECK(chralias > 0 && chralias == (s32) g_ModelStates[MODEL_PD_AM99].fileid,
			"the chr alias fills the held and floor model state");
	AM99_CHECK(viewalias > 0 && (s32) gun->hi_model == viewalias,
			"the view alias fills the first-person row");
	AM99_CHECK(lodalias > 0 && (s32) gun->lo_model == lodalias,
			"and the LOD alias the distant row - all three spaces wear the edited mesh");
	AM99_CHECK((s32) g_ModelStates[MODEL_PD_AM99].fileid != gun->hi_model
			&& (s32) g_ModelStates[MODEL_PD_AM99].fileid != gun->lo_model,
			"the held mesh is its own file, in its own rest space");
	AM99_CHECK(MODEL_PD_AM99 == MODEL_PD_DMR392 + 1 && MODEL_PD_AM99 < MODEL_REMAKE_FIRST,
			"the model state is the next one after the DMR-392's and below the remake's");
	AM99_CHECK(playermgrGetModelOfWeapon(WEAPON_AM99) == MODEL_PD_AM99,
			"a body holding it holds the alias model, not nothing");
	AM99_CHECK(g_ModelStates[MODEL_PD_AM99].scale == g_ModelStates[MODEL_CHRSNIPERRIFLE].scale,
			"and it keeps the sniper's own scale");
	// All three ship inside the executable, so a player never has to find a
	// model pack or turn one on to see the body as this fork edited it.
	AM99_CHECK(g_EmbeddedModelNumFiles > 0
			&& modelpackFindN64(viewalias) != NULL && modelpackFindN64(chralias) != NULL
			&& modelpackFindN64(lodalias) != NULL,
			"all three meshes are built in and resolve without a model pack");

	// Simulants: AICANUSE for the third-person pose, and a preference row with
	// the AR34's scores and goals so the row is actually read.
	AM99_CHECK((gun->flags & WEAPONFLAG_AICANUSE) != 0 && weaponHost(WEAPON_AM99) == WEAPON_AM99,
			"a simulant can hold it and it behaves as its own number");
	AM99_CHECK(botinvGetNumWeaponPreferences() > WEAPON_AM99
			&& pref.unk00 > 0 && pref.unk01 > 0 && pref.haspriammogoal,
			"a simulant's preference table reaches it and gives its shot a score");
	// Read the way the game reads it, through the scorer rather than the struct:
	// the scorer is where a case for the host could answer instead of the row,
	// and this gun hosts itself, so the row has to be the whole decision.
	botinvScoreWeaponByItself(NULL, WEAPON_AM99, FUNC_PRIMARY, -1, false, &pri1, &pri2);
	botinvScoreWeaponByItself(NULL, WEAPON_AR34, FUNC_PRIMARY, -1, false, &ar34pri1, &ar34pri2);
	AM99_CHECK(pri1 > 0 && pri1 == ar34pri1,
			"a simulant's scorer wants it, on the AR34's figures rather than a borrowed case");
	AM99_CHECK(pref.targetammopri <= bgunGetCapacityByAmmotype(AMMOTYPE_AM99)
			&& pref.criticalammopri > 0
			&& pref.criticalammopri <= pref.targetammopri,
			"its ammunition goals sit inside the ten-round reserve, the critical one below the goal");
	AM99_CHECK(pref.reloaddelay > 0 && pref.reloaddelay <= 7,
			"and its reload wait is a real wait, inside the three bits it is stored in");

	// Combat Simulator: its own row, its own floor model, nothing unlocking it.
	// Its row was the last one until the KAR-98 was appended after it, so what
	// is asserted is that the row is still there and still its own gun; the
	// newest row is what gemodels.c pins the end of the list against.
	AM99_CHECK(g_MpWeapons[MPWEAPON_AM99].weaponnum == WEAPON_AM99
			&& (s32) g_MpWeapons[MPWEAPON_AM99].model == playermgrGetModelOfWeapon(WEAPON_AM99),
			"the Combat Simulator still has a row for it, on the same floor model");
	AM99_CHECK(g_MpWeapons[MPWEAPON_AM99].priammotype == AMMOTYPE_AM99
			&& g_MpWeapons[MPWEAPON_AM99].priammoqty == 10
			&& challengeIsFeatureUnlocked(g_MpWeapons[MPWEAPON_AM99].unlockfeature)
			&& mpCanSpawnWithWeapon(&g_MpWeapons[MPWEAPON_AM99]),
			"its spot stocks the ten-round reserve and nothing unlocks it");
	AM99_CHECK(bgunGetSpawnAmmoQuantity(&g_MpWeapons[MPWEAPON_AM99], AMMOTYPE_AM99, false) == 10,
			"a spawn hands over the whole reserve, not a clip and a half");

	// The two guns it is made of are the controls: neither lost a file, a clip
	// or a mode to the aliases.
	AM99_CHECK((s32) sniper->hi_model == FILE_GSNIPERRIFLE
			&& (s32) sniper->lo_model == FILE_GSNIPERLOD && sniper->ammos[0]->clipsize == 8,
			"the stock sniper keeps its own two files and its eight-round clip");
	AM99_CHECK(playermgrGetModelOfWeapon(WEAPON_SNIPERRIFLE) == MODEL_CHRSNIPERRIFLE
			&& (s32) g_MpWeapons[MPWEAPON_SNIPERRIFLE].model == MODEL_CHRSNIPERRIFLE,
			"and its own held and floor model");
	AM99_CHECK(sniper->functions[FUNC_SECONDARY] != NULL
			&& ((const struct weaponfunc *) sniper->functions[FUNC_SECONDARY])->type
					!= INVENTORYFUNCTYPE_SHOOT_SINGLE,
			"and its secondary is still the crouch toggle, not a second firing mode");
	AM99_CHECK((s32) ar34->hi_model == FILE_GAR34 && (s32) ar34->lo_model == FILE_GAR34LOD
			&& ar34->ammos[0]->clipsize == 30 && ar34->ammos[0]->type == AMMOTYPE_RIFLE,
			"the AR34 keeps its own two files, its thirty-round clip and the shared rifle pool");
	AM99_CHECK((ar34single->base.flags & FUNCFLAG_BURST3) != 0,
			"and it is still the three-round burst the fork borrowed its round from");

	// Saved setup: the curated list is one bit per row. The newest width keeps
	// every row; a version 12 file cannot name the AM-99's row, so it reads back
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

		AM99_CHECK(back, "the newest setup keeps the curated list row for row, the AM-99's included");
	}

	savebufferClear(&written);
	mpsetupfileSaveWad(&written, MPSETUP_VERSION_DMR392);
	savebufferClear(&readback);
	memcpy(readback.bytes, written.bytes, MPSETUP_BLOCKSIZE);
	memset(g_MpWeaponSetRandomFilters, 0, sizeof(keep));
	mpsetupfileLoadWad(&readback, MPSETUP_VERSION_DMR392);

	{
		bool shifted = false;

		// The older file is one bit narrower, so two things have to hold: every
		// row it does name comes back where it was written - otherwise the fields
		// after the list are read shifted - and the row it cannot name, which no
		// file at that version could have excluded, reads back selected.
		// A version 12 file names NUM_MPWEAPONS - 5 rows (the chain in
		// mpsetupfileLoadWad), so only those come from the file; the rows
		// newer than it are the loader's defaults, not the file's pattern.
		for (i = 0; i < NUM_MPWEAPONS - 5; i++) {
			if ((g_MpWeaponSetRandomFilters[i] != 0) != ((i % 3) != 0)) {
				shifted = true;
			}
		}

		AM99_CHECK(!shifted && g_MpWeaponSetRandomFilters[MPWEAPON_AM99] != 0,
				"a version 12 setup reads its own rows back unshifted, with the AM-99's selected");
	}

	memcpy(g_MpWeaponSetRandomFilters, keep, sizeof(keep));

	if (failed) {
		sysLogPrintf(LOG_NOTE, "am99 test: %d of %d checks failed", failed, checks);
	} else {
		sysLogPrintf(LOG_NOTE, "am99 test: all %d checks as expected", checks);
	}
}

#endif