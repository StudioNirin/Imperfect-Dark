#ifndef _IN_GUNGAMELADDERS_H
#define _IN_GUNGAMELADDERS_H

#include "types.h"

/*
Gun Game Ladders File Format
	# header
	[version{1}]
	[numladders{1}]
	# ladders
	[ladder_1{name + 1 + len + rungs}]
	...
	[ladder_n{...}]

Written by "Save Ladder" on the Gun Game ladder editor's page (gungame.inc),
read at startup. The rungs are WEAPON_* ids, as the live ladder holds them -
not the editor's dropdown indices, which move with the weapon table a mod
imports (the reason mpweaponsets.c keeps weapon numbers for the same reason).
Version 1 wrote GUNGAME_MAX_RUNGS (32) rungs a ladder; version 2 writes 33,
the rung the KL01313 joined. A version 1 file is read at 32 and its entry's
last rung reads back empty, which the stored length keeps out of play.
*/

#define GUNGAMELADDER_FILENAME "gungameladders"

#define GUNGAMELADDER_VERSION   2

#define GUNGAMELADDER_MAXSAVED  16

struct gungameladderentry {
	char name[MPSETUP_MAXNAME + 1];
	u8 len;
	u8 rungs[GUNGAME_MAX_RUNGS];
};

// The saved ladders read in, once, at startup
void mpGunGameLaddersInit(void);
s32 mpGunGameLaddersNum(void);
const struct gungameladderentry *mpGunGameLaddersGet(s32 index);
// Which saved ladder goes by that name, ignoring case; -1 when none does
s32 mpGunGameLaddersFind(const char *name);
// The live ladder (g_GunGameLadder) written out under a new name; -1 when it
// could not be saved
s32 mpGunGameLaddersSave(const char *name);
// The live ladder written again under the set that already has that name's
// place; false when the index is not a saved ladder
bool mpGunGameLaddersUpdate(s32 index);
bool mpGunGameLaddersDelete(s32 index);
// --test-gungameladders: a scratch file of our own, and what the store has to
// get right (tools/ci/gungameladders.sh)
void mpGunGameLaddersTestFile(void);
void mpGunGameLaddersSelfTest(void);

#endif