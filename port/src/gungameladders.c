#include "types.h"
#include "constants.h"
#include "bss.h"
#include "data.h"
#include "game/menu.h"
#include "game/lang.h"
#include "game/mplayer/scenarios.h"
#include <stdio.h>
#include <string.h>
#include "fs.h"
#include "system.h"
#include "gungameladders.h"

/*
 * The Gun Game ladders a player saved themselves on the ladder editor's page
 * (gungame.inc), in the same spirit as the weapon sets (mpweaponsets.c): a
 * name and the rungs, kept as WEAPON_* ids so a ladder means the same guns on
 * every machine and through any mod's weapon table.
 *
 * The store is the live ladder's mirror, not a second copy of it: Save and
 * Update write g_GunGameLadder out as it stands, and the editor loads a saved
 * ladder into the live one. Nothing here joins the Combat Simulator's weapon
 * set list - that list is six floor slots, a different shape - so the rows
 * live here alone and the editor tracks which one it is on.
 */

static struct gungameladderentry s_Ladders[GUNGAMELADDER_MAXSAVED];
static s32 s_Num;

// A file of our own, for --test-gungameladders to write without touching the
// player's saved ladders
static char s_Path[FS_MAXPATH + 1];

static const char *mpGunGameLaddersPath(void)
{
	return s_Path[0] ? s_Path : "$V/" GUNGAMELADDER_FILENAME ".bin";
}

void mpGunGameLaddersTestFile(void)
{
	snprintf(s_Path, sizeof(s_Path), "$V/%s-test.bin", GUNGAMELADDER_FILENAME);
	remove(fsFullPath(s_Path));
}

s32 mpGunGameLaddersNum(void)
{
	return s_Num;
}

const struct gungameladderentry *mpGunGameLaddersGet(s32 index)
{
	if (index < 0 || index >= s_Num) {
		return NULL;
	}

	return &s_Ladders[index];
}

// Case-insensitive equality, spelled out rather than strcasecmp: the same
// source builds against mingw, where the header that declares it has moved.
static bool mpGunGameLaddersNameEqual(const char *a, const char *b)
{
	while (*a != '\0' && *b != '\0') {
		char ca = (*a >= 'A' && *a <= 'Z') ? *a + ('a' - 'A') : *a;
		char cb = (*b >= 'A' && *b <= 'Z') ? *b + ('a' - 'A') : *b;

		if (ca != cb) {
			return false;
		}

		a++;
		b++;
	}

	return *a == '\0' && *b == '\0';
}

s32 mpGunGameLaddersFind(const char *name)
{
	s32 i;

	if (name == NULL) {
		return -1;
	}

	for (i = 0; i < s_Num; i++) {
		if (mpGunGameLaddersNameEqual(s_Ladders[i].name, name)) {
			return i;
		}
	}

	return -1;
}

static s32 mpGunGameLaddersWriteFile(void)
{
	const char *filename = fsFullPath(mpGunGameLaddersPath());
	u8 version = GUNGAMELADDER_VERSION;
	u8 num = (u8) s_Num;
	FILE *f;
	s32 written = 0;

	f = fsFileOpenWrite(filename);

	if (f == NULL) {
		sysLogPrintf(LOG_ERROR, "gungameladders: cannot open %s", mpGunGameLaddersPath());
		return -1;
	}

	written += fwrite(&version, sizeof(version), 1, f);
	written += fwrite(&num, sizeof(num), 1, f);

	for (s32 i = 0; i < num; i++) {
		written += fwrite(s_Ladders[i].name, sizeof(s_Ladders[i].name), 1, f);
		written += fwrite(&s_Ladders[i].len, sizeof(s_Ladders[i].len), 1, f);
		written += fwrite(s_Ladders[i].rungs, sizeof(s_Ladders[i].rungs), 1, f);
	}

	// One fwrite per field of a ladder, so the count that says "all of it" is
	// a count of fwrites and not of bytes
	if (written != 2 + 3 * num) {
		sysLogPrintf(LOG_ERROR, "gungameladders: wrote %d of the %d blocks of %d saved ladders",
				written, 2 + 3 * num, num);
	}

	fsFileFree(f);

	return 0;
}

/**
 * The built-in ladders' own presets: the list carries them under names of
 * their own, so they are one pick away from the Set row the way the editor's
 * Reset button is. Seeded in memory only, and only when the store does not
 * already carry the name - a store that has them keeps its own rungs, saved
 * over or not. Deleting one takes it out of the file but not of the next
 * start's list, which is the price of a preset that is always there.
 */
static void mpGunGameLaddersSeedPreset(const char *name, const u8 *rungs, s32 len)
{
	struct gungameladderentry *e;

	if (mpGunGameLaddersFind(name) >= 0 || s_Num >= GUNGAMELADDER_MAXSAVED) {
		return;
	}

	e = &s_Ladders[s_Num++];
	memset(e, 0, sizeof(*e));
	snprintf(e->name, sizeof(e->name), "%s", name);
	e->len = (u8)len;
	memcpy(e->rungs, rungs, (size_t)len);
}

static void mpGunGameLaddersSeedPresets(void)
{
	s32 pistolLen;
	const u8 *pistolRungs;

	// The accessor's out-parameter is read before the seed call it feeds:
	// passing both as arguments of one call would let the length be read
	// before it is written (unspecified argument order).
	pistolRungs = gungamePistolLadder(&pistolLen);
	mpGunGameLaddersSeedPreset("Gun Game", gungameDefaultLadder(), GUNGAME_MAX_RUNGS);
	mpGunGameLaddersSeedPreset("Pistol Game", pistolRungs, pistolLen);
}

void mpGunGameLaddersInit(void)
{
	const char *filename = fsFullPath(mpGunGameLaddersPath());
	u8 version;
	u8 num;
	FILE *f;

	s_Num = 0;

	if (fsFileSize(filename) < 0) {
		mpGunGameLaddersSeedPresets();
		return;
	}

	f = fsFileOpenRead(filename);

	if (f == NULL) {
		sysLogPrintf(LOG_ERROR, "gungameladders: cannot read %s", mpGunGameLaddersPath());
		mpGunGameLaddersSeedPresets();
		return;
	}

	if (fread(&version, sizeof(version), 1, f) != 1 || fread(&num, sizeof(num), 1, f) != 1) {
		sysLogPrintf(LOG_NOTE, "gungameladders: %s has no header", mpGunGameLaddersPath());
		fsFileFree(f);
		mpGunGameLaddersSeedPresets();
		return;
	}

	// A version ahead of this build is a file from a newer one: read nothing
	// rather than write half of it back next time.
	if (version > GUNGAMELADDER_VERSION) {
		sysLogPrintf(LOG_NOTE, "gungameladders: %s is version %d, this build writes %d: none read",
				mpGunGameLaddersPath(), version, GUNGAMELADDER_VERSION);
		fsFileFree(f);
		mpGunGameLaddersSeedPresets();
		return;
	}

	if (num > GUNGAMELADDER_MAXSAVED) {
		num = GUNGAMELADDER_MAXSAVED;
	}

	for (s32 i = 0; i < num; i++) {
		// Version 1 wrote 32 rungs a ladder, version 2 writes GUNGAME_MAX_RUNGS:
		// read each at its own width, the entry zeroed first so a version 1
		// file's last rung reads back empty rather than stale.
		const size_t rungwidth = version >= GUNGAMELADDER_VERSION ? sizeof(s_Ladders[i].rungs) : 32;

		memset(s_Ladders[i].rungs, 0, sizeof(s_Ladders[i].rungs));

		if (fread(s_Ladders[i].name, sizeof(s_Ladders[i].name), 1, f) != 1
				|| fread(&s_Ladders[i].len, sizeof(s_Ladders[i].len), 1, f) != 1
				|| fread(s_Ladders[i].rungs, rungwidth, 1, f) != 1) {
			break;
		}

		s_Ladders[i].name[MPSETUP_MAXNAME] = '\0';

		if (s_Ladders[i].len < 2 || s_Ladders[i].len > GUNGAME_MAX_RUNGS) {
			sysLogPrintf(LOG_NOTE, "gungameladders: ladder %d has length %d, out of bounds: dropped",
					i, s_Ladders[i].len);
			continue;
		}

		s_Num++;
	}

	fsFileFree(f);

	if (s_Num > 0) {
		sysLogPrintf(LOG_NOTE, "gungameladders: %d saved Gun Game ladders", s_Num);
	}

	// After the count above, so the log still says what the file held.
	mpGunGameLaddersSeedPresets();
}

s32 mpGunGameLaddersSave(const char *name)
{
	struct gungameladderentry *entry;
	s32 at;

	if (name == NULL || name[0] == '\0') {
		return -1;
	}

	if (s_Num >= GUNGAMELADDER_MAXSAVED) {
		sysLogPrintf(LOG_NOTE, "gungameladders: %d saved ladders is the most this holds", s_Num);
		return -1;
	}

	// One name, one ladder, as the weapon sets do: the page asks before it
	// gets here (a taken name opens the overwrite confirm), so arriving with a
	// taken name is a caller that skipped that question.
	if (mpGunGameLaddersFind(name) >= 0) {
		sysLogPrintf(LOG_NOTE, "gungameladders: a ladder named `%s` is already saved", name);
		return -1;
	}

	at = s_Num;
	entry = &s_Ladders[at];

	snprintf(entry->name, sizeof(entry->name), "%s", name);
	entry->len = (u8) g_GunGameLadderLength;
	memcpy(entry->rungs, g_GunGameLadder, sizeof(entry->rungs));

	s_Num++;

	if (mpGunGameLaddersWriteFile() < 0) {
		s_Num--;
		return -1;
	}

	sysLogPrintf(LOG_NOTE, "gungameladders: saved `%s` (%d rungs)", name, g_GunGameLadderLength);

	return at;
}

bool mpGunGameLaddersUpdate(s32 index)
{
	struct gungameladderentry *entry;

	if (index < 0 || index >= s_Num) {
		return false;
	}

	entry = &s_Ladders[index];
	entry->len = (u8) g_GunGameLadderLength;
	memcpy(entry->rungs, g_GunGameLadder, sizeof(entry->rungs));

	if (mpGunGameLaddersWriteFile() < 0) {
		return false;
	}

	sysLogPrintf(LOG_NOTE, "gungameladders: updated `%s` (%d rungs)", entry->name, g_GunGameLadderLength);

	return true;
}

bool mpGunGameLaddersDelete(s32 index)
{
	if (index < 0 || index >= s_Num) {
		return false;
	}

	sysLogPrintf(LOG_NOTE, "gungameladders: deleted `%s`", s_Ladders[index].name);

	for (s32 i = index; i < s_Num - 1; i++) {
		s_Ladders[i] = s_Ladders[i + 1];
	}

	s_Num--;

	return mpGunGameLaddersWriteFile() >= 0;
}

// --- the self-test ----------------------------------------------------------

static s32 s_TestChecks;
static s32 s_TestFailed;

static void mpGunGameLaddersTestCheck(const char *what, bool ok)
{
	s_TestChecks++;

	if (!ok) {
		s_TestFailed++;
	}

	sysLogPrintf(LOG_NOTE, "gungameladders test: %s %s", ok ? "ok  " : "FAIL", what);
}

/**
 * What the store has to get right, run once at startup under
 * --test-gungameladders against a scratch file: the ladder saved is the
 * ladder read back, a name is used once, and the bounds hold.
 */
void mpGunGameLaddersSelfTest(void)
{
	u8 keep[GUNGAME_MAX_RUNGS];
	s32 keeplen = g_GunGameLadderLength;
	s32 at;
	s32 found;

	memcpy(keep, g_GunGameLadder, sizeof(keep));

	// A named ladder of our own: three rungs, the last the punch.
	g_GunGameLadderLength = 3;
	g_GunGameLadder[0] = WEAPON_FALCON2;
	g_GunGameLadder[1] = WEAPON_MAULER;
	g_GunGameLadder[2] = WEAPON_UNARMED;

	at = mpGunGameLaddersSave("Ladder test");
	mpGunGameLaddersTestCheck("a ladder is saved", at >= 0);

	found = mpGunGameLaddersFind("Ladder test");
	mpGunGameLaddersTestCheck("a saved ladder is found by name", found == at);

	mpGunGameLaddersTestCheck("an empty name saves nothing", mpGunGameLaddersSave("") < 0);
	mpGunGameLaddersTestCheck("a taken name saves nothing", mpGunGameLaddersSave("Ladder test") < 0);

	// The store is the live ladder's mirror: move the ladder, update, and the
	// file holds the new rungs.
	g_GunGameLadderLength = 4;
	g_GunGameLadder[1] = WEAPON_PHOENIX;
	g_GunGameLadder[2] = WEAPON_MAULER;
	g_GunGameLadder[3] = WEAPON_UNARMED;
	mpGunGameLaddersTestCheck("a saved ladder updates", mpGunGameLaddersUpdate(at));

	// Read the file back from scratch: the saved ladder is the ladder read.
	{
		s32 keptnum = s_Num;
		s32 i;

		s_Num = 0;
		mpGunGameLaddersInit();

		for (i = 0; i < s_Num; i++) {
			if (mpGunGameLaddersNameEqual(s_Ladders[i].name, "Ladder test")) {
				break;
			}
		}

		mpGunGameLaddersTestCheck("the file reads back", i < s_Num);

		if (i < s_Num) {
			mpGunGameLaddersTestCheck("the ladder read back is the one saved",
					s_Ladders[i].len == 4 && s_Ladders[i].rungs[1] == WEAPON_PHOENIX
					&& s_Ladders[i].rungs[3] == WEAPON_UNARMED);
		} else {
			mpGunGameLaddersTestCheck("the ladder read back is the one saved", false);
		}

		// The store is whole again for whatever runs after
		(void) keptnum;
	}

	mpGunGameLaddersTestCheck("a saved ladder deletes", mpGunGameLaddersDelete(at));
	mpGunGameLaddersTestCheck("a deleted ladder is gone", mpGunGameLaddersFind("Ladder test") < 0);

	memcpy(g_GunGameLadder, keep, sizeof(keep));
	g_GunGameLadderLength = keeplen;

	// The scratch file is the test's own, and it does not outlive it
	remove(fsFullPath(s_Path));

	if (s_TestFailed == 0) {
		sysLogPrintf(LOG_NOTE, "gungameladders test: all %d checks as expected", s_TestChecks);
	} else {
		sysLogPrintf(LOG_NOTE, "gungameladders test: %d of %d checks as expected: %d FAILED",
				s_TestChecks - s_TestFailed, s_TestChecks, s_TestFailed);
	}
}