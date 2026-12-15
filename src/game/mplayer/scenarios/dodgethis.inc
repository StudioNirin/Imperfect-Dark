/**
 * Dodge This
 *
 * A free-for-all of one bullet: every seat spawns with the gun in weapon
 * slot 1 (the DMR-392 by default, host-selectable) and exactly one bullet.
 * There are no guns or ammunition on the map, one-hit kills are forced, and
 * every credited kill banks one more bullet in reserve. Miss, and you are
 * down to melee - which is also one-hit, and earns the bullet back the same
 * way. The unarmed's second function (the disarm) is locked out in this
 * mode: there is no gun on the floor to take back up, so a disarm would
 * strand its victim on fists. Scoring and the match end are ordinary
 * deathmatch (most kills, or first to the score limit).
 *
 * Bullets stack: a melee kill made while still loaded banks a second shot in
 * reserve. The engine auto-reloads from reserve when the gun empties, so no
 * manual reload is ever needed; reserve only ever comes from kills.
 *
 * Everything is host-authoritative. A net client mirrors its own seats'
 * bullet counts from the NETSCEN block (see netscen.c's DT_BULLETS offset)
 * so a granted bullet lands event-ordered with the death, the same way Gun
 * Game mirrors ladder levels. Bots are simulated on the host alone.
 */

#include <string.h>
#ifndef PLATFORM_N64
#include "system.h"
#endif
#include "game/player.h"
#include "game/playermgr.h"
#include "game/bot.h"
#include "game/botact.h"
#include "game/botinv.h"
#include "game/game_0b0fd0.h"
#include "game/inv.h"
#include "data.h"

extern struct menudialogdef g_ExtGameOptionsMenuDialog;

#ifndef PLATFORM_N64
// Published by the host, indexed by chr index (not net slot): each seat's
// total bullets (loaded + reserve, primary pool). The host reads live ammo
// structs at capture; these arrays are the client's mirror.
u8 g_DodgeThisNetBullets[MAX_MPCHRS];
bool g_DodgeThisNetBlockSeen = false;
#endif

/**
 * Whether this gun can be the mode's gun: a real firearm with a primary
 * ammo pool a reload can draw on. Gadgets (cloak, combat boost), scanners,
 * the shield and melee-only rows are not.
 */
static bool dodgeThisWeaponIsUsable(s32 weaponnum)
{
	struct weaponfunc *func;
	struct inventory_ammo *ammo;

	if (weaponnum <= WEAPON_UNARMED || weaponnum >= NUM_WEAPONS) {
		return false;
	}

	func = weaponGetFunctionById(weaponnum, FUNC_PRIMARY);

	if (!func || func->ammoindex < 0 || (func->type & 0xff) == INVENTORYFUNCTYPE_MELEE) {
		return false;
	}

	ammo = weaponGetAmmoByFunction(weaponnum, FUNC_PRIMARY);

	if (!ammo || ammo->type <= 0 || ammo->clipsize <= 0) {
		return false;
	}

	if (ammo->flags & AMMOFLAG_NORESERVE) {
		return false;
	}

	return true;
}

/**
 * The mode's gun: weapon slot 1 ("1:" on the Weapons page), resolved against
 * the live table exactly as the spawn hand-outs resolve it on every machine.
 * An unset, disabled or unusable row falls back to the DMR-392, so the mode
 * always hands out a gun that can hold the bullet.
 */
s32 dodgeThisWeapon(void)
{
	const s32 row = g_MpSetup.weapons[0];

	if (row > 0 && row < (s32) ARRAYCOUNT(g_MpWeapons)) {
		const s32 weaponnum = g_MpWeapons[row].weaponnum;

		if (dodgeThisWeaponIsUsable(weaponnum)) {
			return weaponnum;
		}
	}

	return WEAPON_DMR392;
}

s32 dodgeThisBulletAmmoType(void)
{
	struct inventory_ammo *ammo = weaponGetAmmoByFunction(dodgeThisWeapon(), FUNC_PRIMARY);

	return ammo ? ammo->type : 0;
}

static s32 dodgeThisLoadedForType(s32 ammotype)
{
	struct player *player = g_Vars.currentplayer;
	s32 total = 0;
	s32 h;
	s32 pool;

	if (!player) {
		return 0;
	}

	for (h = 0; h < 2; h++) {
		if (!player->hands[h].inuse) {
			continue;
		}

		for (pool = 0; pool < 2; pool++) {
			if (player->hands[h].ammotypes[pool] == ammotype) {
				total += player->hands[h].loadedammo[pool];
			}
		}
	}

	return total;
}

/**
 * Set one human seat's total bullets (loaded + reserve in the primary pool).
 * Runs on the machine that owns the seat: the host for its seats, a client
 * for its own (from the NETSCEN mirror). A distinct secondary pool is zeroed
 * so an alt-fire with its own ammunition can never spend or earn bullets;
 * a shared pool simply serves both functions.
 */
void dodgeThisSetPlayerBullets(s32 playernum, s32 total)
{
	const s32 weaponnum = dodgeThisWeapon();
	const s32 ammotype = dodgeThisBulletAmmoType();
	struct inventory_ammo *secammo;
	s32 prev;
	s32 loaded;
	s32 reserve;

	if (playernum < 0 || playernum >= PLAYERCOUNT() || !g_Vars.players[playernum] || ammotype <= 0) {
		return;
	}

	prev = g_Vars.currentplayernum;
	setCurrentPlayerNum(playernum);

	secammo = weaponGetAmmoByFunction(weaponnum, FUNC_SECONDARY);

	if (secammo && secammo->type > 0 && secammo->type != ammotype) {
		bgunSetAmmoQuantity(secammo->type, 0);
	}

	loaded = dodgeThisLoadedForType(ammotype);
	reserve = total - loaded;

	if (reserve < 0) {
		reserve = 0;
	}

	bgunSetAmmoQuantity(ammotype, reserve);

	setCurrentPlayerNum(prev);
}

static s32 dodgeThisPlayerBullets(s32 playernum)
{
	const s32 ammotype = dodgeThisBulletAmmoType();
	s32 prev;
	s32 total;

	if (ammotype <= 0) {
		return 0;
	}

	prev = g_Vars.currentplayernum;
	setCurrentPlayerNum(playernum);
	total = bgunGetAmmoCount(ammotype);
	setCurrentPlayerNum(prev);

	return total;
}

static void dodgeThisGrantPlayerBullet(s32 playernum)
{
	dodgeThisSetPlayerBullets(playernum, dodgeThisPlayerBullets(playernum) + 1);
}

static void dodgeThisGrantBotBullet(struct chrdata *chr)
{
	struct aibot *aibot;
	const s32 ammotype = dodgeThisBulletAmmoType();

	if (!chr || !chr->aibot) {
		return;
	}

	aibot = chr->aibot;

	if (ammotype > 0) {
		botactGiveAmmoByType(aibot, ammotype, 1);
	}

	// Chamber promptly when the gun is empty: the engine would do it on the
	// next reload tick anyway, and a kill should hand the bullet straight back.
	if (aibot->loadedammo[HAND_RIGHT] <= 0
			&& !botactIsWeaponThrowable(aibot->weaponnum, aibot->gunfunc == FUNC_SECONDARY)) {
		botactReload(chr, HAND_RIGHT, false);
	}
}

void dodgeThisStageReset(void)
{
#ifndef PLATFORM_N64
	memset(g_DodgeThisNetBullets, 0, sizeof(g_DodgeThisNetBullets));
	g_DodgeThisNetBlockSeen = false;
#endif
}

void dodgeThisInit(void)
{
	s32 i;

	// No teams: the winner is one player on points. One-hit kills are the
	// mode, not an option (the dialog has no row for it).
	g_MpSetup.options &= ~MPOPTION_TEAMSENABLED;
	g_MpSetup.options |= MPOPTION_ONEHITKILLS;

	// Slot 1 is the mode's gun, seeded to the DMR-392 and then editable on
	// the Weapons page. Slots 2-6 are never placed and never handed out.
	// mpSetWeaponSlotRow also retires any random-group marker on the slot,
	// so a group chosen for another mode cannot re-roll slot 1 over the seed.
	for (i = 0; i < NUM_MPWEAPONSLOTS; i++) {
		mpSetWeaponSlotRow(i, i == 0 ? mpLoadoutRowForWeapon(WEAPON_DMR392, MPWEAPON_NONE) : MPWEAPON_NONE);
	}

	dodgeThisStageReset();
}

/**
 * The kill hook, called from mpstatsRecordDeath(). One credited kill banks
 * one bullet for the attacker.
 *
 * Credit comes from the death itself (mpstatsRecordDeath passes the
 * attacker), not from a weapon name: the Devastator's blast is a grenade
 * explosion whose kill-feed label is not a weapon number, and "every time
 * you make a kill" is the mode's rule. Suicides never reach this hook (the
 * caller only calls it from the normal-kill branch), and the host is the
 * only caller: the NET_CLIENT path already returned before the call site.
 */
void dodgeThisHandleKill(s32 attackernum, s32 victimnum)
{
	struct chrdata *attackerchr;

	if (attackernum < 0 || attackernum == victimnum || attackernum >= g_MpNumChrs) {
		return;
	}

	attackerchr = g_MpAllChrPtrs[attackernum];

	if (!attackerchr) {
		return;
	}

	if (attackerchr->aibot) {
		const s32 ammotype = dodgeThisBulletAmmoType();

		dodgeThisGrantBotBullet(attackerchr);
		sysLogPrintf(LOG_NOTE, "dodgethis: grant chr %d bullets %d", attackernum,
				ammotype > 0 ? botactGetAmmoQuantityByType(attackerchr->aibot, ammotype, true) : 0);
		return;
	}

	{
		const s32 pn = playermgrGetPlayerNumByProp(attackerchr->prop);

		if (pn < 0 || pn >= PLAYERCOUNT() || !g_Vars.players[pn]) {
			return;
		}

		dodgeThisGrantPlayerBullet(pn);
		sysLogPrintf(LOG_NOTE, "dodgethis: grant chr %d bullets %d", attackernum, dodgeThisPlayerBullets(pn));
	}
}

/**
 * The resolver's own checks: the seeded default, host choices that stand,
 * and rows that must fall back to the DMR. Slot 1 and its markers are put
 * back afterwards.
 */
void dodgeThisSelfTest(void)
{
	const u8 savedrow = g_MpSetup.weapons[0];
	s32 checks = 0;
	s32 failed = 0;
#define DODGE_CHECK(cond, what) \
	do { \
		checks++; \
		if (cond) { \
			sysLogPrintf(LOG_NOTE, "dodgethis test: ok   %s", what); \
		} else { \
			sysLogPrintf(LOG_NOTE, "dodgethis test: FAIL %s", what); \
			failed++; \
		} \
	} while (0)

	g_MpSetup.weapons[0] = (u8) mpLoadoutRowForWeapon(WEAPON_DMR392, MPWEAPON_NONE);
	DODGE_CHECK(dodgeThisWeapon() == WEAPON_DMR392, "the seeded row is the DMR-392");
	DODGE_CHECK(dodgeThisBulletAmmoType() == AMMOTYPE_DMR, "the DMR's pool is its own");

	g_MpSetup.weapons[0] = (u8) mpLoadoutRowForWeapon(WEAPON_FALCON2, MPWEAPON_NONE);
	DODGE_CHECK(dodgeThisWeapon() == WEAPON_FALCON2, "a chosen gun stands");

	g_MpSetup.weapons[0] = MPWEAPON_NONE;
	DODGE_CHECK(dodgeThisWeapon() == WEAPON_DMR392, "Nothing falls back to the DMR-392");

	g_MpSetup.weapons[0] = (u8) mpLoadoutRowForWeapon(WEAPON_CLOAKINGDEVICE, MPWEAPON_NONE);
	DODGE_CHECK(dodgeThisWeapon() == WEAPON_DMR392, "a no-reserve gadget falls back to the DMR-392");

	g_MpSetup.weapons[0] = (u8) mpLoadoutRowForWeapon(WEAPON_COMBATKNIFE, MPWEAPON_NONE);
	DODGE_CHECK(dodgeThisWeapon() == WEAPON_DMR392, "a melee row falls back to the DMR-392");

	g_MpSetup.weapons[0] = (u8) mpLoadoutRowForWeapon(WEAPON_MPSHIELD, MPWEAPON_NONE);
	DODGE_CHECK(dodgeThisWeapon() == WEAPON_DMR392, "the shield row falls back to the DMR-392");

	g_MpSetup.weapons[0] = savedrow;

#undef DODGE_CHECK

	if (failed == 0) {
		sysLogPrintf(LOG_NOTE, "dodgethis test: all %d checks as expected", checks);
	} else {
		sysLogPrintf(LOG_NOTE, "dodgethis test: %d of %d checks as expected: %d FAILED", checks - failed, checks, failed);
	}
}

struct menuitem g_DodgeThisOptionsMenuItems[] = {
	{
		MENUITEMTYPE_DROPDOWN,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_223, // "Slow Motion"
		0,
		menuhandlerMpSlowMotion,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_224, // "Fast Movement"
		MPOPTION_FASTMOVEMENT,
		menuhandlerMpCheckboxOption,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_225, // "Display Team"
		MPOPTION_DISPLAYTEAM,
		menuhandlerMpDisplayTeam,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_226, // "No Radar"
		MPOPTION_NORADAR,
		menuhandlerMpCheckboxOption,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR,
		L_MPMENU_227, // "No Auto-Aim"
		MPOPTION_NOAUTOAIM,
		menuhandlerMpCheckboxOption,
	},
	{
		MENUITEMTYPE_CHECKBOX,
		0,
		MENUITEMFLAG_LOCKABLEMINOR | MENUITEMFLAG_LITERAL_TEXT,
		(uintptr_t)"Disable GE Armour",
		MPOPTION_NOGEARMOUR,
		menuhandlerMpCheckboxOption,
	},
	{
		MENUITEMTYPE_SEPARATOR,
		0,
		0,
		0,
		0,
		NULL,
	},
	{
		MENUITEMTYPE_SELECTABLE,
		0,
		MENUITEMFLAG_SELECTABLE_CLOSESDIALOG,
		L_MPMENU_239, // "Back"
		0,
		NULL,
	},
	{ MENUITEMTYPE_END },
};

struct menudialogdef g_DodgeThisOptionsMenuDialog = {
	MENUDIALOGTYPE_DEFAULT,
	(uintptr_t) "Dodge This Options\n",
	g_DodgeThisOptionsMenuItems,
	mpOptionsMenuDialog,
	MENUDIALOGFLAG_MPLOCKABLE | MENUDIALOGFLAG_LITERAL_TEXT,
	&g_ExtGameOptionsMenuDialog,
};
