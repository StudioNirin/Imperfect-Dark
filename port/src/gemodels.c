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
#include "gemodels.h"

#ifndef PLATFORM_N64

/**
 * The built-in GoldenEye XBLA meshes (model-packs/moonraker, model-packs/kar98),
 * mounted by modelpackInitBuiltin() and drawn through the pack mesh path on
 * aliases of the guns' host files - so the Moonrailer and the KAR-98 draw their
 * own mesh with or without the GoldenEye XBLA release installed. The aliases
 * are what the guns' rows name; the KAR-98's model state names the held alias.
 */

static const char s_PdMoonrakerProp[] = "PdMoonrakerZ";    // first person, over FILE_GLASER
static const char s_PdMoonrakerLodProp[] = "PdMoonrakerLod"; // the distant look, over FILE_GLASERLOD
static const char s_PdKar98Prop[] = "PdKar98Z";    // first person, over FILE_GSNIPERRIFLE
static const char s_PdKar98ChrProp[] = "PdKar98Chr"; // held/floor, over FILE_PCHRSNIPERRIFLE
static const char s_PdKar98LodProp[] = "PdKar98Lod"; // the distant look, over FILE_GSNIPERLOD
static const char s_PdHuntingRifleProp[] = "PdHuntingRifleZ";    // first person, over FILE_GSNIPERRIFLE
static const char s_PdHuntingRifleChrProp[] = "PdHuntingRifleChr"; // held/floor, over FILE_PCHRSNIPERRIFLE
static const char s_PdHuntingRifleLodProp[] = "PdHuntingRifleLod"; // the distant look, over FILE_GSNIPERLOD

void gemodelsRefresh(void)
{
	// The Moonrailer: the Moonraker laser's own mesh, on aliases of the
	// GoldenEye files its row names. With the release installed the modeldef
	// is the release's own (the alias resolves to the same host file); without
	// it the host file is Perfect Dark's own Laser, which is always present -
	// either way the built-in mesh draws and the gun never vanishes.
	const s32 moonrakeralias = romdataRegisterAliasFile(s_PdMoonrakerProp, FILE_GLASER);
	const s32 moonrakerlodalias = romdataRegisterAliasFile(s_PdMoonrakerLodProp, FILE_GLASERLOD);

	if (g_Weapons[WEAPON_RAILLASER] != NULL) {
		g_Weapons[WEAPON_RAILLASER]->hi_model = (u16)(moonrakeralias ? moonrakeralias : FILE_GLASER);
		g_Weapons[WEAPON_RAILLASER]->lo_model = (u16)(moonrakerlodalias ? moonrakerlodalias : FILE_GLASERLOD);
	}

	// The KAR-98: the GoldenEye sniper rifle's own mesh, on aliases of the
	// sniper files its row names, with its own model state for what a body
	// holds (the held alias over the sniper's held file, always present).
	const s32 kar98alias = romdataRegisterAliasFile(s_PdKar98Prop, FILE_GSNIPERRIFLE);
	const s32 kar98chralias = romdataRegisterAliasFile(s_PdKar98ChrProp, FILE_PCHRSNIPERRIFLE);
	const s32 kar98lodalias = romdataRegisterAliasFile(s_PdKar98LodProp, FILE_GSNIPERLOD);
	const s32 kar98viewfileid = kar98alias ? kar98alias : FILE_GSNIPERRIFLE;
	const s32 kar98chrfileid = kar98chralias ? kar98chralias : FILE_PCHRSNIPERRIFLE;
	const s32 kar98lodfileid = kar98lodalias ? kar98lodalias : FILE_GSNIPERLOD;
	struct modelstate *state = &g_ModelStates[MODEL_PD_KAR98];

	// A modeldef is cached against the file it was read from; a new alias slot
	// after a mod swap needs the old one dropped, as gebean.c does for its guns.
	if (state->fileid != kar98chrfileid) {
		state->modeldef = NULL;
	}

	state->fileid = (u16) kar98chrfileid;
	// The worn body is the sniper's own mesh, so it keeps the sniper's scale.
	state->scale = g_ModelStates[MODEL_CHRSNIPERRIFLE].scale;

	if (g_Weapons[WEAPON_KAR98] != NULL) {
		g_Weapons[WEAPON_KAR98]->hi_model = (u16) kar98viewfileid;
		g_Weapons[WEAPON_KAR98]->lo_model = (u16) kar98lodfileid;
	}

	// The hunting rifle: the scope-less GoldenEye sniper's own mesh, on
	// aliases of the sniper files its row names, with its own model state for
	// what a body holds (the held alias over the sniper's held file, always
	// present).
	const s32 huntingriflealias = romdataRegisterAliasFile(s_PdHuntingRifleProp, FILE_GSNIPERRIFLE);
	const s32 huntingriflechralias = romdataRegisterAliasFile(s_PdHuntingRifleChrProp, FILE_PCHRSNIPERRIFLE);
	const s32 huntingriflelodalias = romdataRegisterAliasFile(s_PdHuntingRifleLodProp, FILE_GSNIPERLOD);
	const s32 huntingrifleviewfileid = huntingriflealias ? huntingriflealias : FILE_GSNIPERRIFLE;
	const s32 huntingriflechrfileid = huntingriflechralias ? huntingriflechralias : FILE_PCHRSNIPERRIFLE;
	const s32 huntingriflelodfileid = huntingriflelodalias ? huntingriflelodalias : FILE_GSNIPERLOD;
	struct modelstate *huntingriflestate = &g_ModelStates[MODEL_PD_HUNTINGRIFLE];

	if (huntingriflestate->fileid != huntingriflechrfileid) {
		huntingriflestate->modeldef = NULL;
	}

	huntingriflestate->fileid = (u16) huntingriflechrfileid;
	huntingriflestate->scale = g_ModelStates[MODEL_CHRSNIPERRIFLE].scale;

	if (g_Weapons[WEAPON_HUNTINGRIFLE] != NULL) {
		g_Weapons[WEAPON_HUNTINGRIFLE]->hi_model = (u16) huntingrifleviewfileid;
		g_Weapons[WEAPON_HUNTINGRIFLE]->lo_model = (u16) huntingriflelodfileid;
	}

	// The battle rifle needs no alias: it wears FILE_GM16 directly, Perfect
	// Dark's own M16 file - the model the AR53 carries, in the ROM, in the
	// XBLA look's HD swap, and in every mod. Its checks live in
	// battlerifleSelfTest() below.
}

#define KAR98_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "kar98 test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "kar98 test: FAIL %s", what); \
			failed++; \
		} \
	} while (0)

#define HUNTINGRIFLE_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "huntingrifle test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "huntingrifle test: FAIL %s", what); \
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
static bool kar98Gate(s32 weaponnum, s32 funcnum, s32 afterframes, bool released, bool on)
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

static bool huntingrifleGate(s32 weaponnum, s32 funcnum, s32 afterframes, bool released, bool on)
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

void kar98SelfTest(void)
{
	const struct weapon *gun = g_Weapons[WEAPON_KAR98];
	const struct weapon *sniper = g_Weapons[WEAPON_SNIPERRIFLE];
	const struct weapon *ar34 = g_Weapons[WEAPON_AR34];
	const struct weapon *raillaser = g_Weapons[WEAPON_RAILLASER];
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
	s32 moonrakeralias;
	s32 moonrakerlodalias;
	s32 i;

	KAR98_CHECK(gun != NULL && gun->functions[FUNC_PRIMARY] != NULL
			&& gun->functions[FUNC_SECONDARY] != NULL && sniper != NULL && ar34 != NULL
			&& raillaser != NULL,
			"the KAR-98 exists with two firing modes, and the sniper, AR34 and Moonrailer have rows");

	if (gun == NULL || gun->functions[FUNC_PRIMARY] == NULL
			|| gun->functions[FUNC_SECONDARY] == NULL || sniper == NULL || ar34 == NULL
			|| ar34->functions[FUNC_PRIMARY] == NULL || raillaser == NULL) {
		sysLogPrintf(LOG_NOTE, "kar98 test: %d of %d checks failed", failed + 1, checks);
		return;
	}

	single = (const struct weaponfunc_shoot *) gun->functions[FUNC_PRIMARY];
	scope = (const struct weaponfunc_shoot *) gun->functions[FUNC_SECONDARY];
	ar34single = (const struct weaponfunc_shoot *) ar34->functions[FUNC_PRIMARY];
	pref = AIBOTPREF(WEAPON_KAR98);

	// What the gun is: a single shot, not the AR34's three-round burst, on both
	// modes, and one round to a press on both.
	KAR98_CHECK(single->base.type == INVENTORYFUNCTYPE_SHOOT_SINGLE
			&& scope->base.type == INVENTORYFUNCTYPE_SHOOT_SINGLE,
			"both modes are the engine's single shot, not the AR34's automatic");
	KAR98_CHECK((single->base.flags & (FUNCFLAG_BURST3 | FUNCFLAG_BURST2)) == 0
			&& (scope->base.flags & (FUNCFLAG_BURST3 | FUNCFLAG_BURST2)) == 0,
			"neither mode carries a burst flag: one trigger pull, one round");
	KAR98_CHECK((single->base.flags & FUNCFLAG_ONEPRESS) != 0
			&& (scope->base.flags & FUNCFLAG_ONEPRESS) != 0,
			"both modes carry the one-press flag");

	// The rule itself, off the engine's ready gate. The frames are read as the
	// gate reads them: past the recoil cycle either way, so what separates the
	// answers below is the trigger's history and nothing else.
	KAR98_CHECK(kar98Gate(WEAPON_KAR98, FUNC_PRIMARY, 60, true, true),
			"a fresh press past the recoil is ready");
	KAR98_CHECK(!kar98Gate(WEAPON_KAR98, FUNC_PRIMARY, 60, false, true),
			"the same trigger still held from the last shot is not: it has to be let go");
	KAR98_CHECK(!kar98Gate(WEAPON_KAR98, FUNC_PRIMARY, 10000, false, true),
			"and holding it forever never takes the next shot either");
	KAR98_CHECK(kar98Gate(WEAPON_KAR98, FUNC_PRIMARY, 60, true, false),
			"letting go ends the attack once the round is out: the hand returns to idle, and a fresh press is what starts the next one");
	KAR98_CHECK(kar98Gate(WEAPON_KAR98, FUNC_SECONDARY, 60, true, true)
			&& !kar98Gate(WEAPON_KAR98, FUNC_SECONDARY, 10000, false, true),
			"the scoped mode follows the same rule");
	// The control, on the same numbers: the stock sniper's single takes the same
	// recoil timing (unk24 6, unk25 10, recoverytime60 16) with nothing gating
	// it, so a held trigger there does repeat. What stops the KAR-98 is the flag.
	KAR98_CHECK(kar98Gate(WEAPON_SNIPERRIFLE, FUNC_PRIMARY, 60, false, true),
			"the stock sniper's single, held, does keep firing: the gate is the flag, not the timing");
	KAR98_CHECK((ar34single->base.flags & FUNCFLAG_ONEPRESS) == 0,
			"and the AR34's burst carries no one-press flag, so its own cadence is untouched");

	// The ammunition: the KAR-98's own one-round magazine of its own pool
	// (AMMOTYPE_KAR98, bondgun.c), ten in reserve, so no other gun's reserve is
	// touched by it.
	KAR98_CHECK(gun->ammos[0] != NULL && gun->ammos[1] == NULL
			&& gun->ammos[0]->type == AMMOTYPE_KAR98 && gun->ammos[0]->clipsize == 1,
			"the magazine holds one round of the KAR-98's own ammunition");
	KAR98_CHECK(bgunGetCapacityByAmmotype(AMMOTYPE_KAR98) == 10,
			"the reserve is ten rounds, the pool's own capacity");

	// What a pickup hands over. propobj.c's three tables - an ammunition crate, a
	// rifle off the floor in a mission, and the same in the Combat Simulator -
	// each start at one round and say otherwise only for the types they name, so a
	// type added after the ROM's shipped handing out a single shot per crate
	// (ammopickup.h). Half the reserve here, where the magazine is one round.
	{
		s32 crateqty = 0;
		s32 missionqty = 0;
		s32 matchqty = 0;

		ammopickupRead(AMMOTYPE_KAR98, WEAPON_KAR98, &crateqty, &missionqty, &matchqty);

		KAR98_CHECK(crateqty == 5 && missionqty == 5 && matchqty == 5,
				"a crate is five rounds, and a KAR-98 off the floor comes with five in a mission and in a match");
	}

	// The scope. The stock sniper's own zoom is manual and stepped: its row
	// carries INVAIMFLAG_MANUALZOOM and a zero fixed angle. The KAR-98 takes the
	// AR34's arrangement instead, one fixed angle held while the secondary is
	// the selected function (bondmove.c asks for it there).
	KAR98_CHECK(gun->aimsettings != NULL && sniper->aimsettings != NULL
			&& ar34->aimsettings != NULL
			&& gun->aimsettings->zoomfov == ar34->aimsettings->zoomfov
			&& gun->aimsettings->zoomfov > 0
			&& (gun->aimsettings->flags & INVAIMFLAG_MANUALZOOM) == 0
			&& (sniper->aimsettings->flags & INVAIMFLAG_MANUALZOOM) != 0,
			"the zoom is the AR34's one fixed angle, not the sniper's manual stepped zoom");
	KAR98_CHECK((gun->aimsettings->flags & INVAIMFLAG_ACCURATESINGLESHOT) != 0,
			"and it keeps the AR34's accurate-single-shot aim flag");
	KAR98_CHECK((gun->aimsettings->flags & INVAIMFLAG_AUTOAIM) == 0,
			"and the unscoped shot carries no auto aim");
	KAR98_CHECK((gun->flags3 & WEAPONFLAG3_SNIPERSCOPE) != 0,
			"and the body carries the sniper's scope-part flag, so its parts move with the zoom");

	// The firing numbers: four damage a shot, the AR34's spread, penetration 5
	// (through five targets, like the Farsight), and one round to a press. The
	// sound is the DY357 Magnum's gunshot. The body is the sniper's.
	KAR98_CHECK(single->damage == 4.0f && single->spread == ar34single->spread
			&& single->penetration == 5 && scope->penetration == 5,
			"the shot is the AR34's round with the KAR-98's four damage and penetration 5: its spread");
	KAR98_CHECK(single->shootsound == SFX_8066 && scope->shootsound == SFX_8066,
			"and the shot's sound is the DY357 Magnum's gunshot");
	KAR98_CHECK(gun->equip_animation == sniper->equip_animation
			&& gun->ammos[0]->reload_animation == NULL
			&& gun->posx == 21 && gun->posy == -21 && gun->posz == -31.5
			&& gun->muzzlez == sniper->muzzlez,
			"the equip is the worn body's, the reload is the GE lower/raise (no animation), and the pose matches the hunting rifle's");
	KAR98_CHECK(gun->gunviscmds == sniper->gunviscmds && gun->partvisibility == sniper->partvisibility,
			"and so are its part visibility and gun visibility commands");

	// The model: three aliases, one per space, and a dedicated model state for
	// what a body holds. The stock sniper's rows have to be the control.
	viewalias = romdataFileGetNumForName(s_PdKar98Prop);
	chralias = romdataFileGetNumForName(s_PdKar98ChrProp);
	lodalias = romdataFileGetNumForName(s_PdKar98LodProp);
	KAR98_CHECK(chralias > 0 && chralias == (s32) g_ModelStates[MODEL_PD_KAR98].fileid,
			"the chr alias fills the held and floor model state");
	KAR98_CHECK(viewalias > 0 && (s32) gun->hi_model == viewalias,
			"the view alias fills the first-person row");
	KAR98_CHECK(lodalias > 0 && (s32) gun->lo_model == lodalias,
			"and the LOD alias the distant row - all three spaces wear the GoldenEye mesh");
	KAR98_CHECK((s32) g_ModelStates[MODEL_PD_KAR98].fileid != gun->hi_model
			&& (s32) g_ModelStates[MODEL_PD_KAR98].fileid != gun->lo_model,
			"the held mesh is its own file, in its own rest space");
	KAR98_CHECK(MODEL_PD_KAR98 == MODEL_PD_AM99 + 1 && MODEL_PD_KAR98 < MODEL_REMAKE_FIRST,
			"the model state is the next one after the AM-99's and below the remake's");
	KAR98_CHECK(playermgrGetModelOfWeapon(WEAPON_KAR98) == MODEL_PD_KAR98,
			"a body holding the KAR-98 holds the alias model");
	KAR98_CHECK(g_ModelStates[MODEL_PD_KAR98].scale == g_ModelStates[MODEL_CHRSNIPERRIFLE].scale,
			"and it keeps the sniper's own scale");
	// All three ship inside the executable, so a player never has to find a
	// model pack or the GoldenEye release to see the body as it was drawn.
	KAR98_CHECK(g_EmbeddedModelNumFiles > 0
			&& modelpackFindN64(viewalias) != NULL && modelpackFindN64(chralias) != NULL
			&& modelpackFindN64(lodalias) != NULL,
			"all three meshes are built in and resolve without a model pack");

	// The Moonrailer: its own built-in aliases over the GoldenEye files, so
	// the gun never vanishes without the release installed.
	moonrakeralias = romdataFileGetNumForName(s_PdMoonrakerProp);
	moonrakerlodalias = romdataFileGetNumForName(s_PdMoonrakerLodProp);
	KAR98_CHECK(moonrakeralias > 0 && (s32) raillaser->hi_model == moonrakeralias,
			"the Moonrailer's first-person row wears the built-in Moonraker alias");
	KAR98_CHECK(moonrakerlodalias > 0 && (s32) raillaser->lo_model == moonrakerlodalias,
			"and its distant row the built-in LOD alias");
	KAR98_CHECK(modelpackFindN64(moonrakeralias) != NULL && modelpackFindN64(moonrakerlodalias) != NULL,
			"the Moonrailer's meshes are built in and resolve without a model pack");

	// Simulants: AICANUSE for the third-person pose, and a preference row with
	// the AR34's scores and goals so the row is actually read.
	KAR98_CHECK((gun->flags & WEAPONFLAG_AICANUSE) != 0 && weaponHost(WEAPON_KAR98) == WEAPON_KAR98,
			"a simulant can hold it and it behaves as its own number");
	KAR98_CHECK(botinvGetNumWeaponPreferences() > WEAPON_KAR98
			&& pref.unk00 > 0 && pref.unk01 > 0 && pref.haspriammogoal,
			"a simulant's preference table reaches it and gives its shot a score");
	// Read the way the game reads it, through the scorer rather than the struct:
	// the scorer is where a case for the host could answer instead of the row,
	// and this gun hosts itself, so the row has to be the whole decision.
	botinvScoreWeaponByItself(NULL, WEAPON_KAR98, FUNC_PRIMARY, -1, false, &pri1, &pri2);
	botinvScoreWeaponByItself(NULL, WEAPON_AR34, FUNC_PRIMARY, -1, false, &ar34pri1, &ar34pri2);
	KAR98_CHECK(pri1 > 0 && pri1 == ar34pri1,
			"a simulant's scorer wants it, on the AR34's figures rather than a borrowed case");
	KAR98_CHECK(pref.targetammopri <= bgunGetCapacityByAmmotype(AMMOTYPE_KAR98)
			&& pref.criticalammopri > 0
			&& pref.criticalammopri <= pref.targetammopri,
			"its ammunition goals sit inside the ten-round reserve, the critical one below the goal");
	KAR98_CHECK(pref.reloaddelay > 0 && pref.reloaddelay <= 7,
			"and its reload wait is a real wait, inside the three bits it is stored in");

	// Combat Simulator: its own row, its own floor model, nothing unlocking it.
	// Its row was the last one until the hunting rifle was appended after it, so
	// what is asserted is that the row is still there and still its own gun; the
	// later self-tests pin their own appended rows.
	KAR98_CHECK(g_MpWeapons[MPWEAPON_KAR98].weaponnum == WEAPON_KAR98
			&& (s32) g_MpWeapons[MPWEAPON_KAR98].model == playermgrGetModelOfWeapon(WEAPON_KAR98),
			"the Combat Simulator still has a row for it, on the same floor model");
	KAR98_CHECK(g_MpWeapons[MPWEAPON_KAR98].priammotype == AMMOTYPE_KAR98
			&& g_MpWeapons[MPWEAPON_KAR98].priammoqty == 10
			&& challengeIsFeatureUnlocked(g_MpWeapons[MPWEAPON_KAR98].unlockfeature)
			&& mpCanSpawnWithWeapon(&g_MpWeapons[MPWEAPON_KAR98]),
			"its spot stocks the ten-round reserve and nothing unlocks it");
	KAR98_CHECK(bgunGetSpawnAmmoQuantity(&g_MpWeapons[MPWEAPON_KAR98], AMMOTYPE_KAR98, false) == 10,
			"a spawn hands over the whole reserve");

	// The two guns it is made of are the controls: neither lost a file, a clip
	// or a mode to the aliases.
	KAR98_CHECK((s32) sniper->hi_model == FILE_GSNIPERRIFLE
			&& (s32) sniper->lo_model == FILE_GSNIPERLOD && sniper->ammos[0]->clipsize == 8,
			"the stock sniper keeps its own two files and its eight-round clip");
	KAR98_CHECK(playermgrGetModelOfWeapon(WEAPON_SNIPERRIFLE) == MODEL_CHRSNIPERRIFLE
			&& (s32) g_MpWeapons[MPWEAPON_SNIPERRIFLE].model == MODEL_CHRSNIPERRIFLE,
			"and its own held and floor model");
	KAR98_CHECK(sniper->functions[FUNC_SECONDARY] != NULL
			&& ((const struct weaponfunc *) sniper->functions[FUNC_SECONDARY])->type
					!= INVENTORYFUNCTYPE_SHOOT_SINGLE,
			"and its secondary is still the crouch toggle, not a second firing mode");
	KAR98_CHECK((s32) ar34->hi_model == FILE_GAR34 && (s32) ar34->lo_model == FILE_GAR34LOD
			&& ar34->ammos[0]->clipsize == 30 && ar34->ammos[0]->type == AMMOTYPE_RIFLE,
			"the AR34 keeps its own two files, its thirty-round clip and the shared rifle pool");
	KAR98_CHECK((ar34single->base.flags & FUNCFLAG_BURST3) != 0,
			"and it is still the three-round burst the fork borrowed its round from");

	// Saved setup: the curated list is one bit per row. The newest width keeps
	// every row; a version 13 file cannot name the KAR-98's row, so it reads back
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

		KAR98_CHECK(back, "the newest setup keeps the curated list row for row, the KAR-98's included");
	}

	savebufferClear(&written);
	mpsetupfileSaveWad(&written, MPSETUP_VERSION_AM99);
	savebufferClear(&readback);
	memcpy(readback.bytes, written.bytes, MPSETUP_BLOCKSIZE);
	memset(g_MpWeaponSetRandomFilters, 0, sizeof(keep));
	mpsetupfileLoadWad(&readback, MPSETUP_VERSION_AM99);

	{
		bool shifted = false;

		// The older file is one bit narrower, so two things have to hold: every
		// row it does name comes back where it was written - otherwise the fields
		// after the list are read shifted - and the row it cannot name, which no
		// file at that version could have excluded, reads back selected.
		// A version 13 file names NUM_MPWEAPONS - 8 rows (the chain in
		// mpsetupfileLoadWad). The KAR-98 and every row after it postdate it,
		// so only the rows before the KAR-98 come from the file; the rest are
		// the loader's selected-by-default.
		for (i = 0; i < NUM_MPWEAPONS - 8; i++) {
			if ((g_MpWeaponSetRandomFilters[i] != 0) != ((i % 3) != 0)) {
				shifted = true;
			}
		}

		KAR98_CHECK(!shifted && g_MpWeaponSetRandomFilters[MPWEAPON_KAR98] != 0,
				"a version 13 setup reads its own rows back unshifted, with the KAR-98's selected");
	}

	memcpy(g_MpWeaponSetRandomFilters, keep, sizeof(keep));

	if (failed) {
		sysLogPrintf(LOG_NOTE, "kar98 test: %d of %d checks failed", failed, checks);
	} else {
		sysLogPrintf(LOG_NOTE, "kar98 test: all %d checks as expected", checks);
	}
}

void huntingrifleSelfTest(void)
{
	const struct weapon *gun = g_Weapons[WEAPON_HUNTINGRIFLE];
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

	HUNTINGRIFLE_CHECK(gun != NULL && gun->functions[FUNC_PRIMARY] != NULL
			&& gun->functions[FUNC_SECONDARY] != NULL && sniper != NULL && ar34 != NULL,
			"the hunting rifle exists with two firing modes, and the sniper and AR34 have rows");

	if (gun == NULL || gun->functions[FUNC_PRIMARY] == NULL
			|| gun->functions[FUNC_SECONDARY] == NULL || sniper == NULL || ar34 == NULL
			|| ar34->functions[FUNC_PRIMARY] == NULL) {
		sysLogPrintf(LOG_NOTE, "huntingrifle test: %d of %d checks failed", failed + 1, checks);
		return;
	}

	single = (const struct weaponfunc_shoot *) gun->functions[FUNC_PRIMARY];
	scope = (const struct weaponfunc_shoot *) gun->functions[FUNC_SECONDARY];
	ar34single = (const struct weaponfunc_shoot *) ar34->functions[FUNC_PRIMARY];
	pref = AIBOTPREF(WEAPON_HUNTINGRIFLE);

	// What the gun is: a single shot, not the AR34's three-round burst, on both
	// modes, and one round to a press on both.
	HUNTINGRIFLE_CHECK(single->base.type == INVENTORYFUNCTYPE_SHOOT_SINGLE
			&& scope->base.type == INVENTORYFUNCTYPE_SHOOT_SINGLE,
			"both modes are the engine's single shot, not the AR34's automatic");
	HUNTINGRIFLE_CHECK((single->base.flags & (FUNCFLAG_BURST3 | FUNCFLAG_BURST2)) == 0
			&& (scope->base.flags & (FUNCFLAG_BURST3 | FUNCFLAG_BURST2)) == 0,
			"neither mode carries a burst flag: one trigger pull, one round");
	HUNTINGRIFLE_CHECK((single->base.flags & FUNCFLAG_ONEPRESS) != 0
			&& (scope->base.flags & FUNCFLAG_ONEPRESS) != 0,
			"both modes carry the one-press flag");

	// The rule itself, off the engine's ready gate.
	HUNTINGRIFLE_CHECK(huntingrifleGate(WEAPON_HUNTINGRIFLE, FUNC_PRIMARY, 60, true, true),
			"a fresh press past the recoil is ready");
	HUNTINGRIFLE_CHECK(!huntingrifleGate(WEAPON_HUNTINGRIFLE, FUNC_PRIMARY, 60, false, true),
			"the same trigger still held from the last shot is not: it has to be let go");
	HUNTINGRIFLE_CHECK(!huntingrifleGate(WEAPON_HUNTINGRIFLE, FUNC_PRIMARY, 10000, false, true),
			"and holding it forever never takes the next shot either");
	HUNTINGRIFLE_CHECK(huntingrifleGate(WEAPON_HUNTINGRIFLE, FUNC_PRIMARY, 60, true, false),
			"letting go ends the attack once the round is out: the hand returns to idle, and a fresh press is what starts the next one");
	HUNTINGRIFLE_CHECK(huntingrifleGate(WEAPON_HUNTINGRIFLE, FUNC_SECONDARY, 60, true, true)
			&& !huntingrifleGate(WEAPON_HUNTINGRIFLE, FUNC_SECONDARY, 10000, false, true),
			"the ADS mode follows the same rule");
	HUNTINGRIFLE_CHECK(huntingrifleGate(WEAPON_SNIPERRIFLE, FUNC_PRIMARY, 60, false, true),
			"the stock sniper's single, held, does keep firing: the gate is the flag, not the timing");
	HUNTINGRIFLE_CHECK((ar34single->base.flags & FUNCFLAG_ONEPRESS) == 0,
			"and the AR34's burst carries no one-press flag, so its own cadence is untouched");

	// The ammunition: the hunting rifle's own five-round magazine of its own
	// pool (AMMOTYPE_HUNTINGRIFLE, bondgun.c), fifteen in reserve.
	HUNTINGRIFLE_CHECK(gun->ammos[0] != NULL && gun->ammos[1] == NULL
			&& gun->ammos[0]->type == AMMOTYPE_HUNTINGRIFLE && gun->ammos[0]->clipsize == 5,
			"the magazine holds five rounds of the hunting rifle's own ammunition");
	HUNTINGRIFLE_CHECK(bgunGetCapacityByAmmotype(AMMOTYPE_HUNTINGRIFLE) == 15,
			"the reserve is fifteen rounds, the pool's own capacity");

	// What a pickup hands over, from all three of propobj.c's tables: ten, which
	// is a box you would stop for, rather than the single round a type the tables
	// do not name falls back to (ammopickup.h). Two boxes and a bit fill the
	// reserve, and the magazine holds five of them.
	{
		s32 crateqty = 0;
		s32 missionqty = 0;
		s32 matchqty = 0;

		ammopickupRead(AMMOTYPE_HUNTINGRIFLE, WEAPON_HUNTINGRIFLE, &crateqty, &missionqty, &matchqty);

		HUNTINGRIFLE_CHECK(crateqty == 10 && missionqty == 10 && matchqty == 10,
				"a crate is ten rounds, and a hunting rifle off the floor comes with ten in a mission and in a match");
	}

	// The ADS. The stock sniper's own zoom is manual and stepped; the hunting
	// rifle takes the AR34's arrangement, one fixed angle held while the
	// secondary is the selected function - a slight 1.5x, zoomfov 40.
	HUNTINGRIFLE_CHECK(gun->aimsettings != NULL && sniper->aimsettings != NULL
			&& ar34->aimsettings != NULL
			&& gun->aimsettings->zoomfov == 40
			&& gun->aimsettings->zoomfov > 0
			&& (gun->aimsettings->flags & INVAIMFLAG_MANUALZOOM) == 0
			&& (sniper->aimsettings->flags & INVAIMFLAG_MANUALZOOM) != 0,
			"the zoom is a slight 1.5x (zoomfov 40), not the sniper's manual stepped zoom");
	HUNTINGRIFLE_CHECK((gun->aimsettings->flags & INVAIMFLAG_ACCURATESINGLESHOT) != 0,
			"and it keeps the accurate-single-shot aim flag");
	HUNTINGRIFLE_CHECK((gun->aimsettings->flags & INVAIMFLAG_AUTOAIM) == 0,
			"and the unscoped shot carries no auto aim");
	HUNTINGRIFLE_CHECK((gun->flags3 & WEAPONFLAG3_SNIPERSCOPE) != 0,
			"and the body carries the sniper's scope-part flag, so its parts move with the zoom");

	// The firing numbers: two damage a shot, the AR34's spread and penetration,
	// a 45-tick one-press window (0.75 s), and the DMR-392's gunshot.
	HUNTINGRIFLE_CHECK(single->damage == 2.0f && single->spread == ar34single->spread
			&& single->penetration == ar34single->penetration,
			"the shot is the AR34's round with the hunting rifle's two damage: its spread and penetration");
	HUNTINGRIFLE_CHECK(single->unk24 + single->unk25 + single->recoverytime60 == 45,
			"a 45-tick window (0.75 s): the one-press rate is unk24 6 + unk25 10 + recovery 29");
	HUNTINGRIFLE_CHECK(single->shootsound == SFX_8049 && scope->shootsound == SFX_8049,
			"and the shot's sound is the Dragon and Superdragon's gunshot, as the DMR-392's");
	HUNTINGRIFLE_CHECK(gun->equip_animation == sniper->equip_animation
			&& gun->ammos[0]->reload_animation == NULL
			&& gun->posx == 21 && gun->posy == -21 && gun->posz == -31.5
			&& gun->muzzlez == sniper->muzzlez,
			"the equip is the worn body's, the reload is the GE lower/raise (no animation), and the pose is the sniper's x and z with the y raised");
	HUNTINGRIFLE_CHECK(gun->gunviscmds == sniper->gunviscmds && gun->partvisibility == sniper->partvisibility,
			"and so are its part visibility and gun visibility commands");

	// The model: three aliases, one per space, and a dedicated model state for
	// what a body holds.
	viewalias = romdataFileGetNumForName(s_PdHuntingRifleProp);
	chralias = romdataFileGetNumForName(s_PdHuntingRifleChrProp);
	lodalias = romdataFileGetNumForName(s_PdHuntingRifleLodProp);
	HUNTINGRIFLE_CHECK(chralias > 0 && chralias == (s32) g_ModelStates[MODEL_PD_HUNTINGRIFLE].fileid,
			"the chr alias fills the held and floor model state");
	HUNTINGRIFLE_CHECK(viewalias > 0 && (s32) gun->hi_model == viewalias,
			"the view alias fills the first-person row");
	HUNTINGRIFLE_CHECK(lodalias > 0 && (s32) gun->lo_model == lodalias,
			"and the LOD alias the distant row - all three spaces wear the scope-less mesh");
	HUNTINGRIFLE_CHECK((s32) g_ModelStates[MODEL_PD_HUNTINGRIFLE].fileid != gun->hi_model
			&& (s32) g_ModelStates[MODEL_PD_HUNTINGRIFLE].fileid != gun->lo_model,
			"the held mesh is its own file, in its own rest space");
	HUNTINGRIFLE_CHECK(MODEL_PD_HUNTINGRIFLE == MODEL_PD_KAR98 + 1 && MODEL_PD_HUNTINGRIFLE < MODEL_REMAKE_FIRST,
			"the model state is the next one after the KAR-98's and below the remake's");
	HUNTINGRIFLE_CHECK(playermgrGetModelOfWeapon(WEAPON_HUNTINGRIFLE) == MODEL_PD_HUNTINGRIFLE,
			"a body holding the hunting rifle holds the alias model");
	HUNTINGRIFLE_CHECK(g_ModelStates[MODEL_PD_HUNTINGRIFLE].scale == g_ModelStates[MODEL_CHRSNIPERRIFLE].scale,
			"and it keeps the sniper's own scale");
	HUNTINGRIFLE_CHECK(g_EmbeddedModelNumFiles > 0
			&& modelpackFindN64(viewalias) != NULL && modelpackFindN64(chralias) != NULL
			&& modelpackFindN64(lodalias) != NULL,
			"all three meshes are built in and resolve without a model pack");

	// Simulants: AICANUSE for the third-person pose, and a preference row.
	HUNTINGRIFLE_CHECK((gun->flags & WEAPONFLAG_AICANUSE) != 0 && weaponHost(WEAPON_HUNTINGRIFLE) == WEAPON_HUNTINGRIFLE,
			"a simulant can hold it and it behaves as its own number");
	HUNTINGRIFLE_CHECK(botinvGetNumWeaponPreferences() > WEAPON_HUNTINGRIFLE
			&& pref.unk00 > 0 && pref.unk01 > 0 && pref.haspriammogoal,
			"a simulant's preference table reaches it and gives its shot a score");
	botinvScoreWeaponByItself(NULL, WEAPON_HUNTINGRIFLE, FUNC_PRIMARY, -1, false, &pri1, &pri2);
	botinvScoreWeaponByItself(NULL, WEAPON_AR34, FUNC_PRIMARY, -1, false, &ar34pri1, &ar34pri2);
	HUNTINGRIFLE_CHECK(pri1 > 0 && pri1 == ar34pri1,
			"a simulant's scorer wants it, on the AR34's figures rather than a borrowed case");
	HUNTINGRIFLE_CHECK(pref.targetammopri <= bgunGetCapacityByAmmotype(AMMOTYPE_HUNTINGRIFLE)
			&& pref.criticalammopri > 0
			&& pref.criticalammopri <= pref.targetammopri,
			"its ammunition goals sit inside the fifteen-round reserve, the critical one below the goal");
	HUNTINGRIFLE_CHECK(pref.reloaddelay > 0 && pref.reloaddelay <= 7,
			"and its reload wait is a real wait, inside the three bits it is stored in");

	// Combat Simulator: its own row, one below the plasma pistol's and before
	// the battle rifle, Phaser and sentry variants, its own floor model,
	// nothing unlocking it.
	HUNTINGRIFLE_CHECK(MPWEAPON_HUNTINGRIFLE == NUM_MPWEAPONS - 7
			&& g_MpWeapons[MPWEAPON_HUNTINGRIFLE].weaponnum == WEAPON_HUNTINGRIFLE
			&& (s32) g_MpWeapons[MPWEAPON_HUNTINGRIFLE].model == playermgrGetModelOfWeapon(WEAPON_HUNTINGRIFLE),
			"the Combat Simulator has its own row, one below the pistol's, on the same floor model");
	HUNTINGRIFLE_CHECK(g_MpWeapons[MPWEAPON_HUNTINGRIFLE].priammotype == AMMOTYPE_HUNTINGRIFLE
			&& g_MpWeapons[MPWEAPON_HUNTINGRIFLE].priammoqty == 15
			&& challengeIsFeatureUnlocked(g_MpWeapons[MPWEAPON_HUNTINGRIFLE].unlockfeature)
			&& mpCanSpawnWithWeapon(&g_MpWeapons[MPWEAPON_HUNTINGRIFLE]),
			"its spot stocks the fifteen-round reserve and nothing unlocks it");
	HUNTINGRIFLE_CHECK(bgunGetSpawnAmmoQuantity(&g_MpWeapons[MPWEAPON_HUNTINGRIFLE], AMMOTYPE_HUNTINGRIFLE, false) == 15,
			"a spawn hands over the whole reserve");

	// The two guns it is made of are the controls.
	HUNTINGRIFLE_CHECK((s32) sniper->hi_model == FILE_GSNIPERRIFLE
			&& (s32) sniper->lo_model == FILE_GSNIPERLOD && sniper->ammos[0]->clipsize == 8,
			"the stock sniper keeps its own two files and its eight-round clip");
	HUNTINGRIFLE_CHECK(playermgrGetModelOfWeapon(WEAPON_SNIPERRIFLE) == MODEL_CHRSNIPERRIFLE
			&& (s32) g_MpWeapons[MPWEAPON_SNIPERRIFLE].model == MODEL_CHRSNIPERRIFLE,
			"and its own held and floor model");
	HUNTINGRIFLE_CHECK(sniper->functions[FUNC_SECONDARY] != NULL
			&& ((const struct weaponfunc *) sniper->functions[FUNC_SECONDARY])->type
					!= INVENTORYFUNCTYPE_SHOOT_SINGLE,
			"and its secondary is still the crouch toggle, not a second firing mode");
	HUNTINGRIFLE_CHECK((s32) ar34->hi_model == FILE_GAR34 && (s32) ar34->lo_model == FILE_GAR34LOD
			&& ar34->ammos[0]->clipsize == 30 && ar34->ammos[0]->type == AMMOTYPE_RIFLE,
			"the AR34 keeps its own two files, its thirty-round clip and the shared rifle pool");
	HUNTINGRIFLE_CHECK((ar34single->base.flags & FUNCFLAG_BURST3) != 0,
			"and it is still the three-round burst the fork borrowed its round from");

	// Saved setup: the curated list is one bit per row.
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

		HUNTINGRIFLE_CHECK(back, "the newest setup keeps the curated list row for row, the hunting rifle's included");
	}

	savebufferClear(&written);
	mpsetupfileSaveWad(&written, MPSETUP_VERSION_HUNTINGRIFLE - 1);
	savebufferClear(&readback);
	memcpy(readback.bytes, written.bytes, MPSETUP_BLOCKSIZE);
	memset(g_MpWeaponSetRandomFilters, 0, sizeof(keep));
	mpsetupfileLoadWad(&readback, MPSETUP_VERSION_HUNTINGRIFLE - 1);

	{
		bool shifted = false;

		// A version 14 file names NUM_MPWEAPONS - 7 rows (the chain in
		// mpsetupfileLoadWad); only those come from the file, and the rows
		// after them - the hunting rifle's own included - read back as the
		// loader's selected-by-default.
		for (i = 0; i < NUM_MPWEAPONS - 7; i++) {
			if ((g_MpWeaponSetRandomFilters[i] != 0) != ((i % 3) != 0)) {
				shifted = true;
			}
		}

		HUNTINGRIFLE_CHECK(!shifted && g_MpWeaponSetRandomFilters[MPWEAPON_HUNTINGRIFLE] != 0,
				"a version 14 setup reads its own rows back unshifted, with the hunting rifle's selected");
	}

	memcpy(g_MpWeaponSetRandomFilters, keep, sizeof(keep));

	if (failed) {
		sysLogPrintf(LOG_NOTE, "huntingrifle test: %d of %d checks failed", failed, checks);
	} else {
		sysLogPrintf(LOG_NOTE, "huntingrifle test: all %d checks as expected", checks);
	}
}

#define BATTLERIFLE_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "battlerifle test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "battlerifle test: FAIL %s", what); \
			failed++; \
		} \
	} while (0)

/**
 * The burst gate, asked directly: how many rounds the engine will take before
 * it ends this press's burst. `beforeshots` is the engine's own counter of
 * rounds already out of this press; `sinceprev` is the frames since the last
 * round, which the gate's own three-tick gap checks against; `cliprounds` is
 * what the magazine holds. The answers: 1 fire, 0 wait, 2 the burst is over,
 * -1 the magazine cannot pay.
 */
static s32 battlerifleBurst(s32 weaponnum, s32 funcnum, s32 beforeshots, s32 sinceprev, s32 cliprounds)
{
	struct hand hand;
	static struct player fake;
	struct player *realscene = g_Vars.currentplayer;
	const struct weapon *gun = g_Weapons[weaponnum];
	struct weaponfunc *func;

	if (gun == NULL || gun->functions[funcnum] == NULL) {
		return -99;
	}

	func = gun->functions[funcnum];

	memset(&hand, 0, sizeof(hand));
	hand.gset.weaponnum = weaponnum;
	hand.gset.weaponfunc = funcnum;
	hand.burstbullets = beforeshots;
	hand.stateframes = sinceprev;
	hand.triggeron = true;
	hand.stateflags = HANDSTATEFLAG_00000010;
	hand.loadedammo[0] = cliprounds;
	hand.ammotypes[0] = gun->ammos[0] != NULL ? gun->ammos[0]->type : -1;

	// The gate reads the scene for two things - whether the shot is aimed and
	// whose gun controller to time - and the self-test runs before a level has
	// made one. A zeroed player answers both innocently: not aiming, no
	// controller state. It is put back before the call returns.
	if (realscene == NULL) {
		memset(&fake, 0, sizeof(fake));
		g_Vars.currentplayer = &fake;
	}

	{
		const s32 verdict = bgun0f09a3f8(&hand, func);

		g_Vars.currentplayer = realscene;
		return verdict;
	}
}

/**
 * Is the gun ready to take a shot? The same question huntingrifleGate() asks
 * of the ready gate, for this gun's window: 30 ticks between presses, with
 * the trigger's release as the price of the next one.
 */
static bool battlerifleGate(s32 weaponnum, s32 funcnum, s32 afterframes, bool released, bool on)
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
	hand.triggerreleased = released;
	hand.triggeron = on;

	return bgun0f09aba4(&hand, &info, HAND_RIGHT, func);
}

// The AR53's part visibility list, defined in invitems.c beside the rows that
// name it; the battle rifle's self-test checks that its row names the same one.
extern struct modelpartvisibility invpartvisibility_classic[];

void battlerifleSelfTest(void)
{
	const struct weapon *gun = g_Weapons[WEAPON_BATTLERIFLE];
	const struct weapon *ar34 = g_Weapons[WEAPON_AR34];
	const struct weapon *ar53 = g_Weapons[WEAPON_AR53];
	const struct weaponfunc_shoot *burst;
	const struct weaponfunc_shoot *ads;
	const struct weaponfunc_shoot *ar34auto;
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
	s32 burstgap = 7;
	s32 i;

	BATTLERIFLE_CHECK(gun != NULL && gun->functions[FUNC_PRIMARY] != NULL
			&& gun->functions[FUNC_SECONDARY] != NULL && ar34 != NULL
			&& ar34->functions[FUNC_PRIMARY] != NULL && ar53 != NULL,
			"the battle rifle exists with two firing modes, and the AR34 and AR53 have rows");

	if (gun == NULL || gun->functions[FUNC_PRIMARY] == NULL
			|| gun->functions[FUNC_SECONDARY] == NULL || ar34 == NULL
			|| ar34->functions[FUNC_PRIMARY] == NULL || ar53 == NULL) {
		sysLogPrintf(LOG_NOTE, "battlerifle test: %d of %d checks failed", failed + 1, checks);
		return;
	}

	burst = (const struct weaponfunc_shoot *) gun->functions[FUNC_PRIMARY];
	ads = (const struct weaponfunc_shoot *) gun->functions[FUNC_SECONDARY];
	ar34auto = (const struct weaponfunc_shoot *) ar34->functions[FUNC_PRIMARY];

	// The cadence the battle rifle fires at: the AR53's own 550 rpm, rounded
	// to the nearest whole tick, same as bondgun.c.
	{
		const struct weaponfunc_shootauto *ar53shot = (const struct weaponfunc_shootauto *) ar53->functions[FUNC_PRIMARY];
		if (ar53shot != NULL && ar53shot->maxrpm > 0.0f) {
			burstgap = (s32)(3600.0f / ar53shot->maxrpm + 0.5f);
		}
	}

	BATTLERIFLE_CHECK(burstgap == 7,
			"the gap is the AR53's own pace: 550 rpm rounds to seven ticks");

	pref = AIBOTPREF(WEAPON_BATTLERIFLE);

	// The number: the fork's tenth gun, appended past the plasma pistol's, and
	// its own host rather than an alias of the AR34's - which is why every
	// site that keys the AR34 names this one too.
	BATTLERIFLE_CHECK(WEAPON_BATTLERIFLE == 0x93 && weaponHost(WEAPON_BATTLERIFLE) == WEAPON_BATTLERIFLE
			&& MPWEAPON_BATTLERIFLE == NUM_MPWEAPONS - 5,
			"the number is 0x93, it hosts itself, and its Combat Simulator row precedes the Phaser and sentry variants");

	// What the gun is: a three-round burst (FUNCFLAG_BURST3) to one press of
	// the trigger (FUNCFLAG_ONEPRESS), on both modes. The burst rule lives in
	// the single-shot machinery - the gate returns before it for automatics,
	// which is why the AR34's own BURST3 flag does nothing on its row.
	BATTLERIFLE_CHECK(burst->base.type == INVENTORYFUNCTYPE_SHOOT_SINGLE
			&& ads->base.type == INVENTORYFUNCTYPE_SHOOT_SINGLE,
			"both modes are the engine's single shot: the burst gate only counts on this type");
	BATTLERIFLE_CHECK((burst->base.flags & FUNCFLAG_BURST3) != 0
			&& (ads->base.flags & FUNCFLAG_BURST3) != 0,
			"both modes carry the three-round burst flag");
	BATTLERIFLE_CHECK((burst->base.flags & FUNCFLAG_ONEPRESS) != 0
			&& (ads->base.flags & FUNCFLAG_ONEPRESS) != 0,
			"and both carry the one-press flag: the trigger has to be let go");

	// The burst itself, off the engine's own gate. Rounds go the AR53's own
	// spacing apart (burstgap); the third ends the burst; a short magazine
	// spends what is left.
	BATTLERIFLE_CHECK(battlerifleBurst(WEAPON_BATTLERIFLE, FUNC_PRIMARY, 0, 30, 36) == 1
			&& battlerifleBurst(WEAPON_BATTLERIFLE, FUNC_PRIMARY, 1, burstgap, 36) == 1,
			"the first round fires, and the second fires once the gap is out");
	BATTLERIFLE_CHECK(battlerifleBurst(WEAPON_BATTLERIFLE, FUNC_PRIMARY, 1, 0, 36) == 0,
			"the second round waits while the gap is still running");
	BATTLERIFLE_CHECK(battlerifleBurst(WEAPON_BATTLERIFLE, FUNC_PRIMARY, 2, burstgap, 36) == 2,
			"the third round ends the burst: a held trigger takes no fourth");
	BATTLERIFLE_CHECK(battlerifleBurst(WEAPON_BATTLERIFLE, FUNC_PRIMARY, 0, 30, 2) == 1
			&& battlerifleBurst(WEAPON_BATTLERIFLE, FUNC_PRIMARY, 1, burstgap, 1) == 1
			&& battlerifleBurst(WEAPON_BATTLERIFLE, FUNC_PRIMARY, 2, burstgap, 0) == -1,
			"a burst of two rounds left spends two and stops, and an empty clip is refused");
	BATTLERIFLE_CHECK(battlerifleBurst(WEAPON_AR34, FUNC_PRIMARY, 2, 30, 30) == 1,
			"and the AR34's row, being an automatic, is past the burst gate altogether: its own cadence is untouched");

	// The window between presses: unk24 6 + unk25 10 + recoverytime60 14 = 30
	// ticks, a half second at 60; and with ONEPRESS that window is the price
	// of the next press, which only a released trigger pays.
	BATTLERIFLE_CHECK(burst->unk24 + burst->unk25 + burst->recoverytime60 == 30
			&& ads->unk24 + ads->unk25 + ads->recoverytime60 == 30,
			"a 30-tick window (0.5 s) between presses, on both modes");
	BATTLERIFLE_CHECK(battlerifleGate(WEAPON_BATTLERIFLE, FUNC_PRIMARY, 60, true, true),
			"a fresh press past the window is ready");
	BATTLERIFLE_CHECK(!battlerifleGate(WEAPON_BATTLERIFLE, FUNC_PRIMARY, 60, false, true),
			"the same trigger still held from the last burst is not: it has to be let go");
	BATTLERIFLE_CHECK(!battlerifleGate(WEAPON_BATTLERIFLE, FUNC_PRIMARY, 10000, false, true),
			"and holding it forever never takes the next burst either");
	BATTLERIFLE_CHECK(battlerifleGate(WEAPON_BATTLERIFLE, FUNC_SECONDARY, 60, true, true)
			&& !battlerifleGate(WEAPON_BATTLERIFLE, FUNC_SECONDARY, 10000, false, true),
			"the ADS mode follows the same rule");
	BATTLERIFLE_CHECK((ar34auto->base.flags & FUNCFLAG_ONEPRESS) == 0,
			"and the AR34 carries no one-press flag of its own");

	// The shot's numbers: 1.5 damage a round, the AR34's spread and
	// penetration, and the AR53's own report.
	BATTLERIFLE_CHECK(burst->damage == 1.5f && ads->damage == 1.5f
			&& burst->spread == ar34auto->spread && burst->penetration == ar34auto->penetration,
			"the round is the AR34's with 1.5 damage: a clean burst carries four and a half");
	BATTLERIFLE_CHECK(burst->shootsound == SFX_806F && ads->shootsound == SFX_806F
			&& burst->shootsound == ((const struct weaponfunc_shoot *) ar53->functions[FUNC_PRIMARY])->shootsound,
			"and its report is the AR53's own");

	// The ammunition: thirty-six rounds of its own pool in the magazine, a
	// hundred and twenty in reserve, and a crate of a full magazine.
	BATTLERIFLE_CHECK(gun->ammos[0] != NULL && gun->ammos[1] == NULL
			&& gun->ammos[0]->type == AMMOTYPE_BATTLERIFLE && gun->ammos[0]->clipsize == 36,
			"the magazine holds thirty-six rounds of the battle rifle's own ammunition");
	BATTLERIFLE_CHECK(bgunGetCapacityByAmmotype(AMMOTYPE_BATTLERIFLE) == 120,
			"the reserve is a hundred and twenty rounds, the pool's own capacity");
	{
		s32 crateqty = 0;
		s32 missionqty = 0;
		s32 matchqty = 0;

		ammopickupRead(AMMOTYPE_BATTLERIFLE, WEAPON_BATTLERIFLE, &crateqty, &missionqty, &matchqty);

		BATTLERIFLE_CHECK(crateqty == 36 && missionqty == 36 && matchqty == 36,
				"a crate is a magazine of thirty-six rounds, and a battle rifle off the floor comes with thirty-six in a mission and in a match");
	}

	// The ADS: the hunting rifle's slight 1.5x (zoomfov 40), held while the
	// secondary is selected, with no scope overlay - and the AR34's auto aim,
	// which the hunting rifle deliberately dropped and this gun keeps.
	BATTLERIFLE_CHECK(gun->aimsettings != NULL && ar34->aimsettings != NULL
			&& gun->aimsettings->zoomfov == 40
			&& (gun->aimsettings->flags & INVAIMFLAG_MANUALZOOM) == 0,
			"the zoom is a slight 1.5x (zoomfov 40), with no scope overlay");
	BATTLERIFLE_CHECK((gun->aimsettings->flags & INVAIMFLAG_AUTOAIM) != 0,
			"and the shot keeps the AR34's auto aim");
	BATTLERIFLE_CHECK((gun->flags3 & WEAPONFLAG3_CHRSHOTBEAM) != 0,
			"the row carries the flag that lets a remote player's burst draw tracers");

	// The reload: nothing at all - the M16 file has no magazine node to swap,
	// and the AR53 equips without an animation either. The pose is the AR53's
	// own, since it is the AR53's file.
	BATTLERIFLE_CHECK(gun->ammos[0]->reload_animation == NULL
			&& gun->equip_animation == NULL && gun->unequip_animation == NULL
			&& gun->pritosec_animation == NULL && gun->sectopri_animation == NULL
			&& gun->gunviscmds == NULL && gun->partvisibility == invpartvisibility_classic,
			"no reload, no equip animation, no visibility script - as the AR53's row has them");
	BATTLERIFLE_CHECK(gun->posx == ar53->posx && gun->posy == ar53->posy
			&& gun->posz == ar53->posz && gun->muzzlez == ar53->muzzlez,
			"the pose is the AR53's own, since it is the AR53's file");

	// The model: Perfect Dark's own M16 file, the one the AR53 wears - no
	// alias, no pack, no model state of its own. What the XBLA look swaps in
	// for the AR53 it swaps in for this gun too, because they name one file.
	BATTLERIFLE_CHECK((s32) gun->hi_model == FILE_GM16 && (s32) gun->lo_model == FILE_GM16,
			"the first-person and distant rows name the PD M16 file, as the AR53's do");
	BATTLERIFLE_CHECK(playermgrGetModelOfWeapon(WEAPON_BATTLERIFLE) == MODEL_CHRM16,
			"a body holding the battle rifle holds the M16's held model");

	// Simulants: AICANUSE for the third-person pose, and a preference row.
	BATTLERIFLE_CHECK((gun->flags & WEAPONFLAG_AICANUSE) != 0,
			"a simulant can hold it");
	BATTLERIFLE_CHECK(botinvGetNumWeaponPreferences() > WEAPON_BATTLERIFLE
			&& pref.unk00 > 0 && pref.unk01 > 0 && pref.haspriammogoal,
			"a simulant's preference table reaches it and gives its shot a score");
	botinvScoreWeaponByItself(NULL, WEAPON_BATTLERIFLE, FUNC_PRIMARY, -1, false, &pri1, &pri2);
	botinvScoreWeaponByItself(NULL, WEAPON_AR34, FUNC_PRIMARY, -1, false, &ar34pri1, &ar34pri2);
	BATTLERIFLE_CHECK(pri1 > 0 && pri1 == ar34pri1,
			"a simulant's scorer wants it, on the AR34's figures rather than a borrowed case");
	BATTLERIFLE_CHECK(pref.targetammopri <= bgunGetCapacityByAmmotype(AMMOTYPE_BATTLERIFLE)
			&& pref.criticalammopri > 0
			&& pref.criticalammopri <= pref.targetammopri,
			"its ammunition goals sit inside the hundred-and-twenty-round reserve, the critical one below the goal");

	// Combat Simulator: its own row, before the Phaser and sentry variants,
	// its own floor model, and half the reserve at the spawn.
	BATTLERIFLE_CHECK(MPWEAPON_BATTLERIFLE == NUM_MPWEAPONS - 5
			&& g_MpWeapons[MPWEAPON_BATTLERIFLE].weaponnum == WEAPON_BATTLERIFLE
			&& (s32) g_MpWeapons[MPWEAPON_BATTLERIFLE].model == playermgrGetModelOfWeapon(WEAPON_BATTLERIFLE),
			"the Combat Simulator has its own row, on the same floor model");
	BATTLERIFLE_CHECK(g_MpWeapons[MPWEAPON_BATTLERIFLE].priammotype == AMMOTYPE_BATTLERIFLE
			&& challengeIsFeatureUnlocked(g_MpWeapons[MPWEAPON_BATTLERIFLE].unlockfeature)
			&& mpCanSpawnWithWeapon(&g_MpWeapons[MPWEAPON_BATTLERIFLE]),
			"its spot stocks its own pool and nothing unlocks it");
	BATTLERIFLE_CHECK(g_MpWeapons[MPWEAPON_BATTLERIFLE].priammoqty == 60
			&& bgunGetSpawnAmmoQuantity(&g_MpWeapons[MPWEAPON_BATTLERIFLE], AMMOTYPE_BATTLERIFLE, false)
					== bgunGetCapacityByAmmotype(AMMOTYPE_BATTLERIFLE),
			"a spawn hands over the row's sixty doubled to the whole hundred-and-twenty-round reserve, which the magazine then fills itself from");

	// Its host is the control: the AR34 keeps its own files, its clip, the
	// shared rifle pool and its automatic row.
	BATTLERIFLE_CHECK((s32) ar34->hi_model == FILE_GAR34 && (s32) ar34->lo_model == FILE_GAR34LOD
			&& ar34->ammos[0]->clipsize == 30 && ar34->ammos[0]->type == AMMOTYPE_RIFLE,
			"the AR34 keeps its own two files, its thirty-round clip and the shared rifle pool");
	BATTLERIFLE_CHECK((ar34auto->base.type & 0xff00) == (INVENTORYFUNCTYPE_SHOOT_AUTOMATIC & 0xff00),
			"and its primary is still the automatic the burst gate ignores");

	// Saved setup: the curated list is one bit per row, this one included.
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
		bool shifted = false;

		for (i = 0; i < NUM_MPWEAPONS; i++) {
			if ((g_MpWeaponSetRandomFilters[i] != 0) != ((i % 3) != 0)) {
				shifted = true;
			}
		}

		BATTLERIFLE_CHECK(!shifted,
				"a current setup saves and reads every row back at its own place");
	}

	savebufferClear(&written);
	mpsetupfileSaveWad(&written, MPSETUP_VERSION_BATTLERIFLE - 1);
	savebufferClear(&readback);
	memcpy(readback.bytes, written.bytes, MPSETUP_BLOCKSIZE);
	memset(g_MpWeaponSetRandomFilters, 0, sizeof(keep));
	mpsetupfileLoadWad(&readback, MPSETUP_VERSION_BATTLERIFLE - 1);

	{
		bool shifted = false;

		// A version 16 file names NUM_MPWEAPONS - 5 rows (the chain in
		// mpsetupfileLoadWad). The battle rifle, Phaser and sentry variants
		// postdate it and read back selected.
		for (i = 0; i < NUM_MPWEAPONS - 5; i++) {
			if ((g_MpWeaponSetRandomFilters[i] != 0) != ((i % 3) != 0)) {
				shifted = true;
			}
		}

		BATTLERIFLE_CHECK(!shifted && g_MpWeaponSetRandomFilters[MPWEAPON_BATTLERIFLE] != 0,
				"a version 16 setup reads its own rows back unshifted, with the battle rifle's selected");
	}

	memcpy(g_MpWeaponSetRandomFilters, keep, sizeof(keep));

	if (failed) {
		sysLogPrintf(LOG_NOTE, "battlerifle test: %d of %d checks failed", failed, checks);
	} else {
		sysLogPrintf(LOG_NOTE, "battlerifle test: all %d checks as expected", checks);
	}
}

#endif