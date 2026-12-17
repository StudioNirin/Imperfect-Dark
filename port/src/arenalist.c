#include "types.h"
#include "constants.h"
#include "bss.h"
#include "data.h"
#include <stdio.h>
#include <string.h>
#include "fs.h"
#include "system.h"
#include "game/mplayer/setup.h"
#include "arenalist.h"

/*
 * The arenas the player has deselected on the Arena List page (Imperfect
 * Settings, optionsmenu.c), in the same spirit as the saved Gun Game ladders
 * (gungameladders.c): a small file of our own in the save directory, the stage
 * numbers kept as they are rather than as the arena list's row indices, which
 * move as mods load and unload.
 *
 * An absent file starts from s_DefaultDisabled below - the playtesting's
 * selection, made the default on request (2026-12-17) - and a file of the
 * player's own is that file's list, whatever it says. The page ticks the
 * boxes, this writes, and the arena list (mpArenaListed(), the tabs) and
 * Random's picks (mpChooseRandomStage()) read.
 */

static s16 s_Disabled[ARENALIST_MAXDISABLED];
static s32 s_Num;

// The list a fresh install starts with: the arenas this fork's playtesting
// settled on leaving out of Random and the arena list - the selection made
// in the Arena List page on 2026-12-17, made the default on request. A save
// directory with an arenalist.bin of its own keeps that file's list; this is
// only for when there is no file. Stage numbers: Perfect Dark's and the
// loader's solo-stage arenas are built in; the GoldenEye Arenas mod's are
// inert where the mod is not installed.
static const s16 s_DefaultDisabled[] = {
	0x3e, 0x2d, 0x50, 0x3a, 0x1a, 0x18, 0x38, 0x34, 0x31, 0x33,
	0x30, 0x2f, 0x2c, 0x2a, 0x27, 0x21, 0x1e, 0x1d, 0x1c,
	0x13, 0x12, 0x11, 0x10, 0x0f, 0x0e, 0x0d, 0x0c,
	0x51, 0x53, 0x55, 0x56, 0x57,
};

// A file of our own, for --test-arenalist to write without touching the
// player's own list
static char s_Path[FS_MAXPATH + 1];

static const char *arenalistPath(void)
{
	return s_Path[0] ? s_Path : "$V/" ARENALIST_FILENAME ".bin";
}

void arenalistTestFile(void)
{
	snprintf(s_Path, sizeof(s_Path), "$V/%s-test.bin", ARENALIST_FILENAME);
	remove(fsFullPath(s_Path));
}

bool arenalistIsDisabled(s16 stagenum)
{
	for (s32 i = 0; i < s_Num; i++) {
		if (s_Disabled[i] == stagenum) {
			return true;
		}
	}

	return false;
}

static s32 arenalistWriteFile(void)
{
	const char *filename = fsFullPath(arenalistPath());
	u8 version = ARENALIST_VERSION;
	u16 num = (u16) s_Num;
	FILE *f;
	s32 written = 0;

	f = fsFileOpenWrite(filename);

	if (f == NULL) {
		sysLogPrintf(LOG_ERROR, "arenalist: cannot open %s", arenalistPath());
		return -1;
	}

	written += fwrite(&version, sizeof(version), 1, f);
	written += fwrite(&num, sizeof(num), 1, f);

	for (s32 i = 0; i < num; i++) {
		written += fwrite(&s_Disabled[i], sizeof(s_Disabled[i]), 1, f);
	}

	// One fwrite per field, so the count that says "all of it" is a count of
	// fwrites and not of bytes
	if (written != 2 + num) {
		sysLogPrintf(LOG_ERROR, "arenalist: wrote %d of the %d blocks of %d deselected arenas",
				written, 2 + num, num);
	}

	fsFileFree(f);

	return 0;
}

void arenalistInit(void)
{
	const char *filename = fsFullPath(arenalistPath());
	u8 version;
	u16 num;
	FILE *f;

	s_Num = 0;

	if (fsFileSize(filename) < 0) {
		// No file of the player's: the fresh install's list, held in memory
		// and written out with the first tick either way
		for (s32 i = 0; i < (s32) ARRAYCOUNT(s_DefaultDisabled); i++) {
			s_Disabled[s_Num++] = s_DefaultDisabled[i];
		}

		return;
	}

	f = fsFileOpenRead(filename);

	if (f == NULL) {
		sysLogPrintf(LOG_ERROR, "arenalist: cannot read %s", arenalistPath());
		return;
	}

	if (fread(&version, sizeof(version), 1, f) != 1 || fread(&num, sizeof(num), 1, f) != 1) {
		sysLogPrintf(LOG_NOTE, "arenalist: %s has no header", arenalistPath());
		fsFileFree(f);
		return;
	}

	// A version ahead of this build is a file from a newer one: read nothing
	// rather than write half of it back next time.
	if (version > ARENALIST_VERSION) {
		sysLogPrintf(LOG_NOTE, "arenalist: %s is version %d, this build writes %d: none read",
				arenalistPath(), version, ARENALIST_VERSION);
		fsFileFree(f);
		return;
	}

	if (num > ARENALIST_MAXDISABLED) {
		num = ARENALIST_MAXDISABLED;
	}

	for (s32 i = 0; i < num; i++) {
		if (fread(&s_Disabled[i], sizeof(s_Disabled[i]), 1, f) != 1) {
			break;
		}

		s_Num++;
	}

	fsFileFree(f);

	if (s_Num > 0) {
		sysLogPrintf(LOG_NOTE, "arenalist: %d arenas deselected", s_Num);
	}
}

void arenalistSetDisabled(s16 stagenum, bool disabled)
{
	s32 i;
	s32 at = -1;
	bool removed = false;

	for (i = 0; i < s_Num; i++) {
		if (s_Disabled[i] == stagenum) {
			at = i;
			break;
		}
	}

	if (at >= 0 && !disabled) {
		// Out of the list: the rest close up
		for (i = at; i < s_Num - 1; i++) {
			s_Disabled[i] = s_Disabled[i + 1];
		}

		s_Num--;
		removed = true;
	} else if (at < 0 && disabled) {
		if (s_Num >= ARENALIST_MAXDISABLED) {
			sysLogPrintf(LOG_NOTE, "arenalist: %d deselected arenas is the most this holds", s_Num);
			return;
		}

		s_Disabled[s_Num] = stagenum;
		s_Num++;
	} else {
		// Already in the state asked for
		return;
	}

	if (arenalistWriteFile() < 0) {
		// The list is the file's mirror: put it back the way it was
		if (removed) {
			for (i = s_Num; i > at; i--) {
				s_Disabled[i] = s_Disabled[i - 1];
			}

			s_Disabled[at] = stagenum;
			s_Num++;
		} else {
			s_Num--;
		}

		return;
	}

	sysLogPrintf(LOG_NOTE, "arenalist: arena 0x%02x %s (%d deselected)",
			stagenum, disabled ? "deselected" : "re-selected", s_Num);
}

// --- the self-test ----------------------------------------------------------

static s32 s_TestChecks;
static s32 s_TestFailed;

static void arenalistTestCheck(const char *what, bool ok)
{
	s_TestChecks++;

	if (!ok) {
		s_TestFailed++;
	}

	sysLogPrintf(LOG_NOTE, "arenalist test: %s %s", ok ? "ok  " : "FAIL", what);
}

/**
 * What the store has to get right, run once at startup under
 * --test-arenalist against a scratch file: a tick survives a restart, a
 * re-tick lifts it, one arena is kept once, and the bound holds.
 */
void arenalistSelfTest(void)
{
	s16 kept[ARENALIST_MAXDISABLED];
	s32 keptnum = s_Num;

	memcpy(kept, s_Disabled, sizeof(kept));

	// A fresh install - the test's scratch file, deleted before startup -
	// starts with the default list: the playtesting's selection off, the
	// rest on
	arenalistTestCheck("the default list is applied",
			s_Num == (s32) ARRAYCOUNT(s_DefaultDisabled)
			&& arenalistIsDisabled(0x2a) && !arenalistIsDisabled(0x32));

	// The mechanics checks start from an empty list of their own
	s_Num = 0;

	arenalistSetDisabled(0x32, true);
	arenalistTestCheck("a deselection is held", arenalistIsDisabled(0x32));
	arenalistTestCheck("an untouched arena is not", !arenalistIsDisabled(0x2a));

	// The file read back from scratch: what was ticked off is what comes back
	arenalistInit();
	arenalistTestCheck("a deselection survives a restart", arenalistIsDisabled(0x32));
	arenalistTestCheck("and the rest stay untouched", !arenalistIsDisabled(0x2a));

	arenalistSetDisabled(0x32, false);
	arenalistTestCheck("a re-selection is held", !arenalistIsDisabled(0x32));

	// One arena, kept once: a second tick of the same adds nothing
	arenalistSetDisabled(0x2a, true);
	arenalistSetDisabled(0x2a, true);
	arenalistTestCheck("a second deselection of one arena adds nothing", s_Num == 1);

	// The bound: the list is full, and one more is refused. The count to add
	// is taken before the loop: s_Num moves with every tick, and a bound read
	// inside the condition would shrink as it fills.
	{
		const s32 toadd = ARENALIST_MAXDISABLED - s_Num;

		for (s32 i = 0; i < toadd; i++) {
			arenalistSetDisabled((s16) (0x1000 + i), true);
		}
	}

	arenalistTestCheck("the list fills to the bound", s_Num == ARENALIST_MAXDISABLED);
	arenalistSetDisabled(0x7fff, true);
	arenalistTestCheck("one past the bound is refused", s_Num == ARENALIST_MAXDISABLED
			&& !arenalistIsDisabled(0x7fff));

	// The reader that matters most: Random's pick (mpChooseRandomStage()).
	// The stock list's sixteen rows are in place from startup, whatever the
	// mod loader adds later. One arena left on - Area 52, which no challenge
	// locks - and the pick must be it: not a ticked-off arena, and not the
	// empty list's floor.
	{
		// the sixteen stock arenas' stage numbers, in the list's order
		static const s16 stockstages[16] = {
			STAGE_MP_SKEDAR, STAGE_MP_PIPES, STAGE_MP_RAVINE, STAGE_MP_G5BUILDING,
			STAGE_MP_SEWERS, STAGE_MP_WAREHOUSE, STAGE_MP_GRID, STAGE_MP_RUINS,
			STAGE_MP_AREA52, STAGE_MP_BASE, STAGE_MP_FORTRESS, STAGE_MP_VILLA,
			STAGE_MP_CARPARK, STAGE_MP_TEMPLE, STAGE_MP_COMPLEX, STAGE_MP_FELICITY,
		};
		s_Num = 0;

		for (s32 i = 0; i < 16; i++) {
			if (stockstages[i] != STAGE_MP_AREA52) {
				arenalistSetDisabled(stockstages[i], true);
			}
		}

		arenalistTestCheck("Random's pick obeys the list", mpChooseRandomStage() == STAGE_MP_AREA52);

		// every arena ticked off: the pick has a floor, not a division by zero
		arenalistSetDisabled(STAGE_MP_AREA52, true);
		arenalistTestCheck("an empty list falls back", mpChooseRandomStage() == STAGE_MP_SKEDAR);
	}

	// The store back the way the test found it; the scratch file on disk is
	// the test's to leave, and the next run deletes it
	s_Num = keptnum;
	memcpy(s_Disabled, kept, sizeof(kept));

	sysLogPrintf(LOG_NOTE, "arenalist test: %d checks, %d failed", s_TestChecks, s_TestFailed);
}