#include <ultra64.h>
#include <PR/ultratypes.h>
#include "platform.h"
#include "constants.h"
#include "types.h"
#include "data.h"
#include "bss.h"
#include "game/propobj.h"
#include "ammopickup.h"

#ifndef PLATFORM_N64

/**
 * Every gun of this fork's own brings ammunition of its own type with it, and
 * three switches in propobj.c decide what a pickup hands over for a type: an
 * ammunition crate's, a gun picked up in a mission's, and a gun picked up in the
 * Combat Simulator's. Each begins at `qty = 1` and only says otherwise for the
 * types it names, and the mod's own override cannot reach past the ROM's last
 * type either, so a fork type that a table does not name gives exactly one round
 * however empty the reserve is. The Moonrailer, the AM-99, the KAR-98 and the
 * hunting rifle all shipped that way, and no self-test caught it because none of
 * them had ever asked a pickup anything: a gun's magazine, its reserve and its
 * Combat Simulator spot were all read directly, and those were right.
 *
 * So the reading lives here, in one place the guns' self-tests can call, with the
 * difficulty's multiplier pinned at one so the figure is the table's own.
 */

void ammopickupRead(s32 ammotype, s32 weaponnum, s32 *crateqty, s32 *missionqty, s32 *matchqty)
{
	struct ammocrateobj crate = {0};
	struct weaponobj gun = {0};
	f32 scale = g_AmmoQuantityScale;
	bool wasmatch = g_Vars.normmplayerisrunning;

	crate.ammotype = ammotype;
	gun.weaponnum = weaponnum;

	g_AmmoQuantityScale = 1.0f;

	g_Vars.normmplayerisrunning = false;

	if (crateqty != NULL) {
		*crateqty = ammocrateGetPickupAmmoQty(&crate);
	}

	if (missionqty != NULL) {
		*missionqty = weaponGetPickupAmmoQty(&gun);
	}

	g_Vars.normmplayerisrunning = true;

	if (matchqty != NULL) {
		*matchqty = weaponGetPickupAmmoQty(&gun);
	}

	g_Vars.normmplayerisrunning = wasmatch;
	g_AmmoQuantityScale = scale;
}

#endif
