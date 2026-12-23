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
#include "game/challenge.h"
#include "game/botinv.h"
#include "game/mplayer/mplayer.h"
#include "game/playermgr.h"
#include "system.h"
#include "romdata.h"
#include "modelpack.h"
#include "modelpackembed.h"
#include "energysword.h"

#ifndef PLATFORM_N64

/**
 * The Energy Sword (WEAPON_ENERGYSWORD): the combat knife's slash on the
 * knife's own edited XBLA mesh, melee only. Three
 * aliases, one per knife file, is what lets the edited mesh exist at all.
 * A weapon's rows name a file number, and the stock knife still has to draw
 * the ROM's mesh wherever it appears, so the fork's mesh cannot simply
 * overwrite FILE_GKNIFE. romdataRegisterAliasFile() gives one name a second
 * file number for the same host file, and the aliases are what the sword's
 * rows and its model state name instead - the same trick the DB-Shotgun
 * (dbshotgun.c) and the DMR-392 (dmr392.c) use.
 *
 * The meshes ship inside the executable, so a player never has to find a
 * model pack to see the sword as it was drawn. What falls back to the stock
 * files is a build with no Python to compile them, and the frames before
 * startup mounts them.
 */

static const char s_PdEnergySwordProp[] = "PdEnergySwordZ";    // first person, over FILE_GKNIFE
static const char s_PdEnergySwordChrProp[] = "PdEnergySwordChr"; // held/floor, over FILE_PCHRKNIFE
static const char s_PdEnergySwordLodProp[] = "PdEnergySwordLod"; // the distant look, over FILE_GKNIFELOD

void energyswordModelsRefresh(void)
{
	struct modelstate *state = &g_ModelStates[MODEL_PD_ENERGYSWORD];
	// The viewmodel is drawn from the weapon's hi_model under the GUNDL list's
	// own matrix, the LOD from its lo_model, and the copy in a body's hand or on
	// the floor from this model state (playermgrGetModelOfWeapon answers it)
	// under the hand node's matrix. The view and LOD are fitted separately;
	// the held pack carries an N64 `node0` and an XBLA `node1`, both turned
	// around the guard so the blade points up in the hand, and the pack
	// loader picks the group for the active look.
	const s32 viewalias = romdataRegisterAliasFile(s_PdEnergySwordProp, FILE_GKNIFE);
	const s32 chralias = romdataRegisterAliasFile(s_PdEnergySwordChrProp, FILE_PCHRKNIFE);
	const s32 lodalias = romdataRegisterAliasFile(s_PdEnergySwordLodProp, FILE_GKNIFELOD);
	const s32 viewfileid = viewalias ? viewalias : FILE_GKNIFE;
	const s32 chrfileid = chralias ? chralias : FILE_PCHRKNIFE;
	const s32 lodfileid = lodalias ? lodalias : FILE_GKNIFELOD;

	// A modeldef is cached against the file it was read from; a new alias slot
	// after a mod swap needs the old one dropped, as gebean.c does for its guns.
	if (state->fileid != chrfileid) {
		state->modeldef = NULL;
	}

	state->fileid = (u16) chrfileid;
	// The worn body is the knife's own mesh with its vertices moved, not a mesh
	// fitted into someone else's space, so it keeps the knife's scale.
	state->scale = g_ModelStates[MODEL_CHRKNIFE].scale;

	if (g_Weapons[WEAPON_ENERGYSWORD] != NULL) {
		g_Weapons[WEAPON_ENERGYSWORD]->hi_model = (u16) viewfileid;
		g_Weapons[WEAPON_ENERGYSWORD]->lo_model = (u16) lodfileid;
	}
}

#define ES_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "energysword test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "energysword test: FAIL %s", what); \
			failed++; \
		} \
	} while (0)

void energyswordSelfTest(void)
{
	const struct weapon *gun = g_Weapons[WEAPON_ENERGYSWORD];
	const struct weapon *knife = g_Weapons[WEAPON_COMBATKNIFE];
	const struct weaponfunc_melee *slash;
	struct aibotweaponpreference pref;
	s32 alias;
	s32 checks = 0;
	s32 failed = 0;

	ES_CHECK(gun != NULL && knife != NULL,
			"the Energy Sword and the stock combat knife both have rows");
	if (gun == NULL || knife == NULL) {
		sysLogPrintf(LOG_NOTE, "energysword test: %d of %d checks failed", failed + 1, checks);
		return;
	}

	ES_CHECK(gun->functions[FUNC_PRIMARY] != NULL && gun->functions[FUNC_SECONDARY] == NULL,
			"the sword is slash only, with no secondary function");
	ES_CHECK(gun->ammos[0] == NULL && gun->ammos[1] == NULL,
			"the sword has no ammunition");
	ES_CHECK(gun->pritosec_animation == NULL && gun->sectopri_animation == NULL,
			"the sword has no change-function animations");

	if (gun->functions[FUNC_PRIMARY] != NULL) {
		slash = (const struct weaponfunc_melee *) gun->functions[FUNC_PRIMARY];
		ES_CHECK((slash->base.type & 0xff) == INVENTORYFUNCTYPE_MELEE,
				"the primary is a melee function");
		ES_CHECK(slash->base.ammoindex == -1,
				"the slash spends no ammunition");
		ES_CHECK(slash->damage == 4.0f && slash->range == 70.0f,
				"the slash has its own damage and the combat knife's range");
		ES_CHECK(slash->base.fire_animation == ((const struct weaponfunc_melee *) knife->functions[FUNC_PRIMARY])->base.fire_animation,
				"the slash uses the combat knife's fire animation");
	}

	ES_CHECK(weaponHost(WEAPON_ENERGYSWORD) == WEAPON_ENERGYSWORD,
			"the sword hosts itself, not the combat knife");
	ES_CHECK((gun->flags & WEAPONFLAG_AICANUSE) != 0,
			"the sword carries the knife's AICANUSE flag");
	ES_CHECK((gun->flags2 & WEAPONFLAG2_BLADEHIT) != 0
			&& (gun->flags2 & WEAPONFLAG2_POISONS) == 0,
			"the sword rings on a blade hit and does not poison");

	ES_CHECK(WEAPON_ENERGYSWORD == 0x98 && weaponHost(WEAPON_ENERGYSWORD) == WEAPON_ENERGYSWORD,
			"the sword is the appended 0x98 and hosts itself");
	ES_CHECK(MODEL_PD_ENERGYSWORD == MODEL_PD_HUNTINGRIFLE + 1
			&& MODEL_PD_ENERGYSWORD < MODEL_REMAKE_FIRST,
			"the sword's model state is one past the hunting rifle's");

	alias = romdataRegisterAliasFile(s_PdEnergySwordProp, FILE_GKNIFE);
	ES_CHECK(alias > 0 && alias == (s32) gun->hi_model,
			"the view alias serves the sword's hi_model");
	alias = romdataRegisterAliasFile(s_PdEnergySwordLodProp, FILE_GKNIFELOD);
	ES_CHECK(alias > 0 && alias == (s32) gun->lo_model,
			"the LOD alias serves the sword's lo_model");
	ES_CHECK(g_ModelStates[MODEL_PD_ENERGYSWORD].fileid != gun->hi_model
			&& g_ModelStates[MODEL_PD_ENERGYSWORD].fileid != gun->lo_model,
			"the held alias is a file of its own, not the view or LOD file");
	ES_CHECK(playermgrGetModelOfWeapon(WEAPON_ENERGYSWORD) == MODEL_PD_ENERGYSWORD,
			"a body holding the sword wears its own model state");
	ES_CHECK(g_ModelStates[MODEL_PD_ENERGYSWORD].scale == g_ModelStates[MODEL_CHRKNIFE].scale,
			"the sword's model state keeps the knife's scale");

	pref = AIBOTPREF(WEAPON_ENERGYSWORD);
	ES_CHECK(botinvGetNumWeaponPreferences() > WEAPON_ENERGYSWORD
			&& pref.unk00 == 42 && pref.unk02 == 42 && pref.unk01 == 40,
			"the simulant preference row outscores the unarmed disarm (26) even at -15, single and dual");

	ES_CHECK(knife->hi_model == FILE_GKNIFE && knife->lo_model == FILE_GKNIFELOD
			&& knife->functions[FUNC_SECONDARY] != NULL,
			"the stock combat knife keeps its own files and its throw");

	ES_CHECK(MPWEAPON_ENERGYSWORD == NUM_MPWEAPONS - 1
			&& g_MpWeapons[MPWEAPON_ENERGYSWORD].weaponnum == WEAPON_ENERGYSWORD,
			"the Combat Simulator has its own row, last in the table");
	ES_CHECK(g_MpWeapons[MPWEAPON_ENERGYSWORD].priammotype == 0
			&& g_MpWeapons[MPWEAPON_ENERGYSWORD].priammoqty == 0
			&& challengeIsFeatureUnlocked(g_MpWeapons[MPWEAPON_ENERGYSWORD].unlockfeature)
			&& mpCanSpawnWithWeapon(&g_MpWeapons[MPWEAPON_ENERGYSWORD]),
			"the Combat Simulator row stocks nothing and nothing unlocks it");
	ES_CHECK((s32) g_MpWeapons[MPWEAPON_ENERGYSWORD].model == playermgrGetModelOfWeapon(WEAPON_ENERGYSWORD),
			"the Combat Simulator row names the sword's own floor model");

	sysLogPrintf(LOG_NOTE, "energysword test: %d of %d checks failed", failed, checks);
}

#endif
