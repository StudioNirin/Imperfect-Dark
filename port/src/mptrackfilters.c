/**
 * Named music groups and the remembered pool: see mptrackfilters.h.
 *
 * The store is mpweaponfilters.c's shape with track identities where gun
 * numbers were, saved to $V/mptrackfilters.bin; the pool is a second file,
 * $V/mptrackpool.bin, holding the selection as it stands by the same
 * identities, because the boss file has no bits past its 48 tracks and the
 * port's overflow array is RAM only. Both files are written through the
 * paths the test's scratch mode overrides, so --test-musicgroups never
 * touches the player's own groups or pool.
 */

#include <stdio.h>
#include <string.h>
#include "types.h"
#include "fs.h"
#include "system.h"
#include "mptrackfilters.h"
#include "filemusic.h"
#include "game/lang.h"
#include "lib/snd.h"

#define MPTRACKFILTER_FILENAME "mptrackfilters"
#define MPTRACKPOOL_FILENAME   "mptrackpool"

extern struct mptrack g_MpTracks[];

static struct mptrackfilterentry s_Groups[MPTRACKFILTER_MAXSAVED];
static s32 s_Num;

// Scratch paths for --test-musicgroups, empty for the player's own files
static char s_Path[FS_MAXPATH + 1];
static char s_PoolPath[FS_MAXPATH + 1];

static const char *groupsPath(void)
{
	return s_Path[0] ? s_Path : "$V/" MPTRACKFILTER_FILENAME ".bin";
}

static const char *poolPath(void)
{
	return s_PoolPath[0] ? s_PoolPath : "$V/" MPTRACKPOOL_FILENAME ".bin";
}

void mpTrackFiltersTestFile(void)
{
	snprintf(s_Path, sizeof(s_Path), "$V/%s-test.bin", MPTRACKFILTER_FILENAME);
	snprintf(s_PoolPath, sizeof(s_PoolPath), "$V/%s-test.bin", MPTRACKPOOL_FILENAME);
	remove(fsFullPath(s_Path));
	remove(fsFullPath(s_PoolPath));
}

void mpTrackFiltersUseRealFiles(void)
{
	remove(fsFullPath(s_Path));
	remove(fsFullPath(s_PoolPath));
	s_Path[0] = '\0';
	s_PoolPath[0] = '\0';
}

/* ---- a tune's identity ---------------------------------------------------- */

/**
 * The key a tune is kept by, in the table as it stands (see the header):
 * S:<sequence>, F:<filename>, N:<displayed name>. The name is trimmed of the
 * newline every lang string ends in. A key is an identity, not a row: two
 * rows holding the same tune share one.
 */
static void trackKey(s32 row, char *out, u32 outsize)
{
	struct mptrack *track = &g_MpTracks[row];

	if (filemusicIsFileTrack(track->musicnum)) {
		char filename[64];

		filemusicFilename(track->musicnum, filename, sizeof(filename));
		snprintf(out, outsize, "F:%s", filename);
	} else if (track->musicnum >= SEQ_EXTRA_BASE) {
		char name[40];
		const char *text = langGet(track->name);
		u32 len;

		snprintf(name, sizeof(name), "%s", text ? text : "");
		len = (u32)strlen(name);
		while (len > 0 && (name[len - 1] == '\n' || name[len - 1] == '\r')) {
			name[--len] = '\0';
		}
		snprintf(out, outsize, "N:%s", name);
	} else {
		snprintf(out, outsize, "S:%d", track->musicnum);
	}
}

static s32 keysContain(const char keys[][MPTRACKKEY_SIZE], s32 num, const char *key)
{
	s32 i;

	for (i = 0; i < num; i++) {
		if (strcmp(keys[i], key) == 0) {
			return 1;
		}
	}
	return 0;
}

static s32 keysEqualSets(const char a[][MPTRACKKEY_SIZE], s32 na, const char b[][MPTRACKKEY_SIZE], s32 nb)
{
	s32 i;

	if (na != nb) {
		return 0;
	}
	for (i = 0; i < na; i++) {
		if (!keysContain(b, nb, a[i])) {
			return 0;
		}
	}
	return 1;
}

/**
 * The pool as it stands, as tune keys: every unlocked row whose slot is
 * enabled, in row order, duplicates collapsed. Locked rows are not the
 * pool's to name - the menu never shows them (mpGetNumUnlockedTracks).
 */
static void currentKeys(char keys[][MPTRACKKEY_SIZE], s32 *num)
{
	s32 row;
	s32 n = 0;

	for (row = 0; row < mpGetNumTracks(); row++) {
		char key[MPTRACKKEY_SIZE];

		if (!mpIsTrackUnlocked(row)) {
			continue;
		}
		trackKey(row, key, sizeof(key));
		if (!mpIsMultiTrackSlotEnabled(mpGetTrackSlotIndex(row))) {
			continue;
		}
		if (keysContain(keys, n, key)) {
			continue;
		}
		snprintf(keys[n++], MPTRACKKEY_SIZE, "%s", key);
	}

	*num = n;
}

/* ---- the groups file ------------------------------------------------------ */

static s32 writeGroupsFile(void)
{
	const char *filename = fsFullPath(groupsPath());
	u8 version = MPTRACKFILTER_VERSION;
	u8 num = (u8)s_Num;
	s32 i;
	FILE *f;
	long written = 0;
	long expected = 2;

	// "wb" below creates the file; no separate create-and-close pass, whose
	// unchecked result fclose(NULL)'d when the save folder was not there yet
	f = fsFileOpenWrite(filename);
	if (!f) {
		sysLogPrintf(LOG_ERROR, "mptrackfilters: cannot open %s", groupsPath());
		return -1;
	}

	written += (long)fwrite(&version, 1, 1, f);
	written += (long)fwrite(&num, 1, 1, f);

	for (i = 0; i < num; i++) {
		expected += (long)sizeof(s_Groups[i].name) + 1 + (long)s_Groups[i].numkeys * MPTRACKKEY_SIZE;
		written += (long)fwrite(s_Groups[i].name, 1, sizeof(s_Groups[i].name), f);
		{
			u8 count = (u8)s_Groups[i].numkeys;

			written += (long)fwrite(&count, 1, 1, f);
		}
		written += (long)fwrite(s_Groups[i].keys, MPTRACKKEY_SIZE, (size_t)s_Groups[i].numkeys, f);
	}

	if (written != expected) {
		sysLogPrintf(LOG_ERROR, "mptrackfilters: wrote %ld of the %ld bytes of %d saved groups",
				written, expected, num);
	}

	fsFileFree(f);
	return 0;
}

void mpTrackFiltersLoad(void)
{
	const char *filename = fsFullPath(groupsPath());
	u8 version;
	u8 num;
	u8 i;

	s_Num = 0;

	if (fsFileSize(filename) < 0) {
		return;
	}

	{
		FILE *f = fsFileOpenRead(filename);

		if (!f) {
			sysLogPrintf(LOG_NOTE, "mptrackfilters: would not open %s", groupsPath());
			return;
		}

		if (fread(&version, 1, 1, f) != 1 || fread(&num, 1, 1, f) != 1) {
			sysLogPrintf(LOG_NOTE, "mptrackfilters: %s has no header", groupsPath());
			fsFileFree(f);
			return;
		}

		if (version != MPTRACKFILTER_VERSION) {
			sysLogPrintf(LOG_NOTE, "mptrackfilters: %s is version %d, this build writes %d: none read",
					groupsPath(), version, MPTRACKFILTER_VERSION);
			fsFileFree(f);
			return;
		}

		if (num > MPTRACKFILTER_MAXSAVED) {
			num = MPTRACKFILTER_MAXSAVED;
		}

		for (i = 0; i < num; i++) {
			u8 count;
			s32 got;

			if (fread(s_Groups[i].name, sizeof(s_Groups[i].name), 1, f) != 1 || fread(&count, 1, 1, f) != 1) {
				break;
			}
			s_Groups[i].name[MPSETUP_MAXNAME] = '\0';

			if (count > MP_MAX_TRACKS) {
				sysLogPrintf(LOG_NOTE, "mptrackfilters: `%s` names %d tunes, more than the list's %d rows: none read",
						s_Groups[i].name, count, MP_MAX_TRACKS);
				break;
			}

			got = (s32)fread(s_Groups[i].keys, MPTRACKKEY_SIZE, count, f);
			if (got != count) {
				break;
			}
			s_Groups[i].numkeys = count;
			s_Num++;
		}

		fsFileFree(f);
	}

	if (s_Num > 0) {
		sysLogPrintf(LOG_NOTE, "mptrackfilters: %d saved music groups", s_Num);
	}
}

s32 mpTrackFiltersNum(void)
{
	return s_Num;
}

const struct mptrackfilterentry *mpTrackFiltersGet(s32 index)
{
	return index >= 0 && index < s_Num ? &s_Groups[index] : NULL;
}

static bool namesEqual(const char *a, const char *b)
{
	while (*a && *b) {
		char ca = *a;
		char cb = *b;

		if (ca >= 'A' && ca <= 'Z') {
			ca += 'a' - 'A';
		}
		if (cb >= 'A' && cb <= 'Z') {
			cb += 'a' - 'A';
		}
		if (ca != cb) {
			return false;
		}
		a++;
		b++;
	}
	return *a == *b;
}

s32 mpTrackFiltersFind(const char *name)
{
	s32 i;

	if (!name || !name[0]) {
		return -1;
	}
	for (i = 0; i < s_Num; i++) {
		if (namesEqual(s_Groups[i].name, name)) {
			return i;
		}
	}
	return -1;
}

s32 mpTrackFiltersSave(const char *name)
{
	struct mptrackfilterentry *entry;
	s32 at;
	char keys[MP_MAX_TRACKS][MPTRACKKEY_SIZE];
	s32 num;

	if (!name || !name[0]) {
		return -1;
	}
	if (s_Num >= MPTRACKFILTER_MAXSAVED) {
		sysLogPrintf(LOG_NOTE, "mptrackfilters: %d saved groups is the most this holds", s_Num);
		return -1;
	}
	if (mpTrackFiltersFind(name) >= 0) {
		sysLogPrintf(LOG_NOTE, "mptrackfilters: a group named `%s` is already saved", name);
		return -1;
	}

	at = s_Num;
	entry = &s_Groups[at];
	memset(entry, 0, sizeof(*entry));
	snprintf(entry->name, sizeof(entry->name), "%s", name);
	currentKeys(keys, &num);
	memcpy(entry->keys, keys, (size_t)num * MPTRACKKEY_SIZE);
	entry->numkeys = num;
	s_Num++;

	if (writeGroupsFile() < 0) {
		s_Num--;
		return -1;
	}

	sysLogPrintf(LOG_NOTE, "mptrackfilters: saved group `%s` with %d tunes", entry->name, entry->numkeys);
	return at;
}

bool mpTrackFiltersUpdate(s32 index)
{
	struct mptrackfilterentry *entry = (struct mptrackfilterentry *)mpTrackFiltersGet(index);
	char keys[MP_MAX_TRACKS][MPTRACKKEY_SIZE];
	s32 num;

	if (!entry) {
		return false;
	}

	currentKeys(keys, &num);
	memset(entry->keys, 0, sizeof(entry->keys));
	memcpy(entry->keys, keys, (size_t)num * MPTRACKKEY_SIZE);
	entry->numkeys = num;

	return writeGroupsFile() == 0;
}

bool mpTrackFiltersDelete(s32 index)
{
	s32 i;

	if (index < 0 || index >= s_Num) {
		return false;
	}

	for (i = index; i < s_Num - 1; i++) {
		s_Groups[i] = s_Groups[i + 1];
	}
	s_Num--;

	if (writeGroupsFile() < 0) {
		return false;
	}

	sysLogPrintf(LOG_NOTE, "mptrackfilters: %d saved groups left", s_Num);
	return true;
}

static char s_Shown[MPTRACKFILTER_MAXSAVED][MPSETUP_MAXNAME + 8];

const char *mpTrackFiltersShown(s32 index)
{
	const struct mptrackfilterentry *entry = mpTrackFiltersGet(index);

	if (!entry) {
		return "";
	}
	snprintf(s_Shown[index], sizeof(s_Shown[index]), "MX: %s", entry->name);
	return s_Shown[index];
}

/* ---- the remembered pool --------------------------------------------------- */

/**
 * Version 2 (2026-12-19) records every unlocked row's on/off state, not
 * just the on rows: version 1's "named means on, absent means off" turned
 * every tune added since the last save off on the next boot (the owner's
 * pool never showed the new songs until ticked by hand). A row the file
 * does not name is a tune the file predates, and defaults to on.
 */
static s32 writePoolFile(const char keys[][MPTRACKKEY_SIZE], const u8 *on, s32 num)
{
	const char *filename = fsFullPath(poolPath());
	u8 version = MPTRACKPOOL_VERSION;
	u8 count = (u8)num;
	FILE *f;
	s32 i;

	// "wb" below creates the file; no separate create-and-close pass, whose
	// unchecked result fclose(NULL)'d when the save folder was not there yet
	f = fsFileOpenWrite(filename);
	if (!f) {
		return -1;
	}

	fwrite(&version, 1, 1, f);
	fwrite(&count, 1, 1, f);

	for (i = 0; i < num; i++) {
		fwrite(&keys[i], MPTRACKKEY_SIZE, 1, f);
		fwrite(&on[i], 1, 1, f);
	}

	fsFileFree(f);
	return 0;
}

void mpTrackPoolSaveCurrent(void)
{
	char keys[MP_MAX_TRACKS][MPTRACKKEY_SIZE];
	u8 on[MP_MAX_TRACKS];
	s32 num = 0;
	s32 row;

	for (row = 0; row < mpGetNumTracks(); row++) {
		if (!mpIsTrackUnlocked(row)) {
			continue;
		}
		trackKey(row, keys[num], MPTRACKKEY_SIZE);
		on[num] = mpIsMultiTrackSlotEnabled(mpGetTrackSlotIndex(row)) ? 1 : 0;
		num++;
	}

	writePoolFile(keys, on, num);
}

/** The remembered pool back into the bits, by identity. 1 when a file was read. */
static s32 loadPoolFile(void)
{
	const char *filename = fsFullPath(poolPath());
	char keys[MP_MAX_TRACKS][MPTRACKKEY_SIZE];
	u8 on[MP_MAX_TRACKS];
	u8 version;
	u8 count;
	s32 row;

	if (fsFileSize(filename) < 0) {
		return 0;
	}

	{
		FILE *f = fsFileOpenRead(filename);
		s32 got;

		if (!f) {
			return 0;
		}
		if (fread(&version, 1, 1, f) != 1 || fread(&count, 1, 1, f) != 1 || version != MPTRACKPOOL_VERSION) {
			fsFileFree(f);
			return 0;
		}
		if (count > MP_MAX_TRACKS) {
			count = MP_MAX_TRACKS;
		}

		for (got = 0; got < (s32)count; got++) {
			s32 k = (s32)fread(&keys[got], MPTRACKKEY_SIZE, 1, f);
			s32 o = (s32)fread(&on[got], 1, 1, f);

			if (k != 1 || o != 1) {
				fsFileFree(f);
				return 0;
			}
		}

		fsFileFree(f);
	}

	for (row = 0; row < mpGetNumTracks(); row++) {
		char key[MPTRACKKEY_SIZE];
		s32 k = -1;
		s32 i;

		if (!mpIsTrackUnlocked(row)) {
			continue;
		}
		trackKey(row, key, sizeof(key));

		for (i = 0; i < (s32)count; i++) {
			if (strcmp(keys[i], key) == 0) {
				k = i;
				break;
			}
		}

		// Named: its recorded state. Unnamed: the file predates this tune,
		// and a tune nobody ever switched off is on.
		mpSetMultiTrackSlotEnabled(mpGetTrackSlotIndex(row), k < 0 ? 1 : on[k] != 0);
	}

	return 1;
}

void mpTrackFiltersInit(void)
{
	mpTrackFiltersLoad();

	if (loadPoolFile()) {
		sysLogPrintf(LOG_NOTE, "mptrackfilters: the remembered music pool is back (%s)", poolPath());
	}
}

/* ---- applying -------------------------------------------------------------- */

/**
 * Keys into the pool's bits, clearing every other unlocked row - the one
 * place a selection by identity becomes this machine's bits, shared by a
 * group's Apply (which then remembers them) and the wire's host selection
 * (which must not: a client's own remembered pool is its own).
 */
static s32 applyPoolKeys(const char keys[][MPTRACKKEY_SIZE], s32 numkeys, const char *what)
{
	char rowkeys[MP_MAX_TRACKS][MPTRACKKEY_SIZE];
	s32 unlocked = 0;
	s32 row;
	s32 set = 0;
	s32 missing = 0;
	s32 k;

	if (!keys || numkeys < 0) {
		numkeys = 0;
	}

	for (row = 0; row < mpGetNumTracks(); row++) {
		if (!mpIsTrackUnlocked(row)) {
			continue;
		}
		trackKey(row, rowkeys[unlocked], MPTRACKKEY_SIZE);
		unlocked++;
	}

	for (row = 0; row < mpGetNumTracks(); row++) {
		s32 slot;

		if (!mpIsTrackUnlocked(row)) {
			continue;
		}
		slot = mpGetTrackSlotIndex(row);
		if (keysContain(keys, numkeys, rowkeys[slot])) {
			mpSetMultiTrackSlotEnabled(slot, 1);
			set++;
		} else {
			mpSetMultiTrackSlotEnabled(slot, 0);
		}
	}

	for (k = 0; k < numkeys; k++) {
		s32 found = 0;
		s32 u;

		for (u = 0; u < unlocked; u++) {
			if (strcmp(rowkeys[u], keys[k]) == 0) {
				found = 1;
				break;
			}
		}
		if (!found) {
			missing++;
		}
	}

	if (missing > 0) {
		sysLogPrintf(LOG_NOTE, "mptrackfilters: %s names %d tune(s) this list does not have; %d row(s) selected",
				what, missing, set);
	}

	return set;
}

s32 mpTrackFiltersApply(s32 index)
{
	const struct mptrackfilterentry *entry = mpTrackFiltersGet(index);
	char what[MPSETUP_MAXNAME + 16];
	s32 set;

	if (!entry) {
		return 0;
	}

	snprintf(what, sizeof(what), "group `%s`", entry->name);
	set = applyPoolKeys(entry->keys, entry->numkeys, what);
	mpTrackPoolSaveCurrent();
	return set;
}

void mpTrackKeyOfRow(s32 row, char *out, u32 outsize)
{
	if (out && outsize > 0) {
		out[0] = '\0';
	}

	if (!out || row < 0 || row >= mpGetNumTracks()) {
		return;
	}

	trackKey(row, out, outsize);
}

void mpTrackPoolKeys(char keys[][MPTRACKKEY_SIZE], s32 *numkeys)
{
	currentKeys(keys, numkeys);
}

s32 mpTrackRowByKey(const char *key)
{
	s32 row;

	if (!key) {
		return -1;
	}

	for (row = 0; row < mpGetNumTracks(); row++) {
		char rowkey[MPTRACKKEY_SIZE];

		trackKey(row, rowkey, sizeof(rowkey));
		if (strcmp(rowkey, key) == 0) {
			return row;
		}
	}

	return -1;
}

s32 mpTrackApplyPoolKeys(const char keys[][MPTRACKKEY_SIZE], s32 numkeys, const char *what)
{
	return applyPoolKeys(keys, numkeys, what ? what : "the given selection");
}

bool mpTrackFiltersIsCurrent(s32 index)
{
	const struct mptrackfilterentry *entry = mpTrackFiltersGet(index);
	char keys[MP_MAX_TRACKS][MPTRACKKEY_SIZE];
	s32 num;

	if (!entry) {
		return false;
	}

	currentKeys(keys, &num);
	return keysEqualSets(keys, num, entry->keys, entry->numkeys);
}

s32 mpTrackFiltersMatching(void)
{
	s32 i;

	for (i = 0; i < s_Num; i++) {
		if (mpTrackFiltersIsCurrent(i)) {
			return i;
		}
	}
	return -1;
}

/* ---- --test-musicgroups ------------------------------------------------------ */

static s32 s_TestChecks;
static s32 s_TestFailed;

static void testCheck(const char *what, s32 ok)
{
	s_TestChecks++;
	if (!ok) {
		s_TestFailed++;
	}
	sysLogPrintf(LOG_NOTE, "mptrackfilters test: %s %s", ok ? "ok  " : "FAIL", what);
}

// Rows of the list as it stands, by slot: the test speaks slots, the store rows
static s32 rowAtSlot(s32 slot)
{
	return mpGetTrackNumAtSlotIndex(slot);
}

static void setRowEnabled(s32 row, s32 on)
{
	mpSetMultiTrackSlotEnabled(mpGetTrackSlotIndex(row), on);
}

static s32 rowEnabled(s32 row)
{
	return mpIsMultiTrackSlotEnabled(mpGetTrackSlotIndex(row));
}

static void disableAllRows(void)
{
	s32 slot;

	for (slot = 0; slot < mpGetNumUnlockedTracks(); slot++) {
		mpSetMultiTrackSlotEnabled(slot, 0);
	}
}

void mpTrackFiltersSelfTest(void)
{
	s32 unlocked = mpGetNumUnlockedTracks();
	s32 savedBits[MP_MAX_TRACKS];
	s32 slot;
	s32 at;
	s32 second;
	s32 first;

	s_TestChecks = 0;
	s_TestFailed = 0;

	for (slot = 0; slot < unlocked; slot++) {
		savedBits[slot] = mpIsMultiTrackSlotEnabled(slot);
	}

	testCheck("the scratch store starts empty", mpTrackFiltersNum() == 0);
	testCheck("a group with no name is refused", mpTrackFiltersSave("") < 0);
	testCheck("unlocked tracks exist to select", unlocked >= 8);

	if (unlocked >= 8) {
		// select the first four unlocked rows, and only those
		disableAllRows();
		for (slot = 0; slot < 4; slot++) {
			setRowEnabled(rowAtSlot(slot), 1);
		}

		at = mpTrackFiltersSave("My Tunes");
		testCheck("a group is saved", at == 0);
		if (at == 0) {
			const struct mptrackfilterentry *entry = mpTrackFiltersGet(at);

			testCheck("the group keeps four tunes", entry != NULL && entry->numkeys == 4);
			testCheck("the list is recognised as the group", mpTrackFiltersMatching() == at);
			testCheck("the page marks the group as the player's own",
					strcmp(mpTrackFiltersShown(at), "MX: My Tunes") == 0);
			testCheck("a taken name is refused, not added",
					mpTrackFiltersSave("My Tunes") < 0 && mpTrackFiltersNum() == 1);

			// scramble, then apply: the four come back and nothing else
			disableAllRows();
			setRowEnabled(rowAtSlot(5), 1);
			first = mpTrackFiltersApply(at);
			testCheck("applying selects the group's four", first == 4);
			testCheck("applying clears what the group does not name", !rowEnabled(rowAtSlot(5)));
			testCheck("the applied list is the group", mpTrackFiltersIsCurrent(at));

			// the moved-table check: swap a selected row with an unselected
			// one, whole, and the group must follow the tunes, not the rows
			{
				const s32 selrow = rowAtSlot(0);
				const s32 unselrow = rowAtSlot(6);
				struct mptrack tmp = g_MpTracks[selrow];

				g_MpTracks[selrow] = g_MpTracks[unselrow];
				g_MpTracks[unselrow] = tmp;

				mpTrackFiltersApply(at);
				testCheck("a moved tune is selected at its new row", rowEnabled(unselrow));
				testCheck("its old row, holding another tune, is not", !rowEnabled(selrow));

				{
					struct mptrack back = g_MpTracks[selrow];

					g_MpTracks[selrow] = g_MpTracks[unselrow];
					g_MpTracks[unselrow] = back;
				}
				mpTrackFiltersApply(at);
				testCheck("putting the rows back puts the selection back", mpTrackFiltersIsCurrent(at));
			}

			// the pool round trip: remember, scramble, read back
			mpTrackPoolSaveCurrent();
			disableAllRows();
			testCheck("the pool file reads back", loadPoolFile() == 1 && mpTrackFiltersIsCurrent(at));

			// the v2 round trip: a row switched off at save time stays off,
			// and a row the file does not name (a tune added since the save)
			// starts on
			{
				s32 offrow = rowAtSlot(3);
				s32 newrow = rowAtSlot(6);
				char oldkeys[MP_MAX_TRACKS][MPTRACKKEY_SIZE];
				u8 oldon[MP_MAX_TRACKS];
				s32 numold = 0;
				s32 r;

				// off stays off: saved off, re-enabled in the bits, read back
				setRowEnabled(offrow, 0);
				mpTrackPoolSaveCurrent();
				setRowEnabled(offrow, 1);
				loadPoolFile();
				testCheck("a tune switched off stays off", !rowEnabled(offrow));

				// unnamed starts on: a file written without newrow's key, as
				// one predating the tune would be, with newrow off in the bits
				setRowEnabled(newrow, 0);

				for (r = 0; r < mpGetNumTracks(); r++) {
					if (!mpIsTrackUnlocked(r) || r == newrow) {
						continue;
					}
					trackKey(r, oldkeys[numold], MPTRACKKEY_SIZE);
					oldon[numold] = mpIsMultiTrackSlotEnabled(mpGetTrackSlotIndex(r)) ? 1 : 0;
					numold++;
				}

				writePoolFile(oldkeys, oldon, numold);
				loadPoolFile();
				testCheck("a tune the file does not name starts on", rowEnabled(newrow));

				// leave the pool as the group's own four, for the checks after
				mpTrackFiltersApply(at);
			}

			// the wire round trip (netrules.c RULES): the pool as keys, then
			// back into the bits with no group named - a host's selection
			// arriving on a client whose rows are its own
			{
				char netkeys[MP_MAX_TRACKS][MPTRACKKEY_SIZE];
				s32 netnum = 0;
				s32 netset;

				mpTrackPoolKeys(netkeys, &netnum);
				disableAllRows();
				setRowEnabled(rowAtSlot(5), 1);
				netset = mpTrackApplyPoolKeys(netkeys, netnum, "the host's music selection");
				testCheck("the wire selection reads back as keys", netnum == 4);
				testCheck("applying wire keys reselects the pool and clears the rest",
						netset == 4 && mpTrackFiltersIsCurrent(at) && !rowEnabled(rowAtSlot(5)));
				testCheck("a key resolves to its tune's row here",
						mpTrackRowByKey(netkeys[0]) == rowAtSlot(0));
				testCheck("an unknown key has no row here",
						mpTrackRowByKey("F:no-such-tune.mp3") < 0);
			}

			// overwrite goes through Update
			disableAllRows();
			setRowEnabled(rowAtSlot(0), 1);
			setRowEnabled(rowAtSlot(1), 1);
			testCheck("the update path writes the group again", mpTrackFiltersUpdate(at));
			testCheck("the updated group has two tunes",
					mpTrackFiltersGet(at) != NULL && mpTrackFiltersGet(at)->numkeys == 2);
		}

		second = -1;
		{
			char keys[MP_MAX_TRACKS][MPTRACKKEY_SIZE];
			s32 num;

			disableAllRows();
			setRowEnabled(rowAtSlot(0), 1);
			setRowEnabled(rowAtSlot(1), 1);
			setRowEnabled(rowAtSlot(2), 1);
			second = mpTrackFiltersSave("Second");
			currentKeys(keys, &num);
			testCheck("a new name adds a group", second == 1 && num == 3);
		}

		testCheck("a delete keeps the rest in order",
				mpTrackFiltersDelete(0) && mpTrackFiltersNum() == 1
				&& mpTrackFiltersFind("Second") == 0);
		testCheck("the last group goes", mpTrackFiltersDelete(0) && mpTrackFiltersNum() == 0);
		testCheck("deleting what is not there says so", !mpTrackFiltersDelete(0));
	}

	// restore the player's pool bits, then remove the scratch files so a run
	// leaves nothing of itself behind (mpweaponfilters.c's rule)
	for (slot = 0; slot < unlocked; slot++) {
		mpSetMultiTrackSlotEnabled(slot, savedBits[slot]);
	}
	remove(fsFullPath(groupsPath()));
	remove(fsFullPath(poolPath()));

	sysLogPrintf(LOG_NOTE, "mptrackfilters test: %d of %d checks as expected%s",
			s_TestChecks - s_TestFailed, s_TestChecks, s_TestFailed ? ": FAILED" : "");
}
