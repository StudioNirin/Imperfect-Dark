#ifndef _IN_MPTRACKFILTERS_H
#define _IN_MPTRACKFILTERS_H

#include "types.h"
#include "game/mplayer/mplayer.h"

/*
 * Named music groups: saved selections of the Combat Simulator's track list
 * that the Multiple Tunes pool draws from, kept the way the random weapon
 * groups are kept (mpweaponfilters.h) and named the same way on screen
 * ("MX: <name>").
 *
 * A pool selection is normally the boss file's bits (multipletracknums) plus,
 * past its 48, a RAM-only array the game forgets at every restart
 * (mplayer.h, mplayer.c). A group's selection is written down as the tunes
 * themselves, by an identity that survives the list being rebuilt under it:
 * a stock tune by its sequence number, a file tune by its manifest filename,
 * an appended sequence (a borrowed mod's) by its displayed name. A row
 * number is not an identity - a mod's data segment rewrites g_MpTracks from
 * the top (moddata.c), so "row 20" is another tune with that mod mounted.
 *
 * Applying a group writes the pool's bits for this run and remembers them as
 * the current selection (the pool file below), so rows past 48 keep their
 * ticks across restarts too. The boss file's own bits remain the stock
 * tracks' record, as the game has always kept it; identities the pool file
 * holds override it at startup for the rows it can name, and a row the pool
 * file does not name (a tune added since the last save) starts on.
 *
 * The groups themselves are a local preference, like the password-free boss
 * file: no saved setup names one. The pool selection they apply is another
 * matter online: a host's music choice goes to its clients in RULES by these
 * same identities (the netplay section below), because the rows mean
 * different tunes on different machines but an identity is the tune itself.
 */

#define MPTRACKFILTER_VERSION   1
#define MPTRACKPOOL_VERSION     2 // records every unlocked row's on/off, not just the on rows
#define MPTRACKFILTER_MAXSAVED  16
#define MPTRACKKEY_SIZE         48 // one tune's identity, as written to disk

struct mptrackfilterentry {
	char name[MPSETUP_MAXNAME + 1];
	s32 numkeys;
	char keys[MP_MAX_TRACKS][MPTRACKKEY_SIZE];
};

void mpTrackFiltersInit(void);
void mpTrackFiltersLoad(void);
s32 mpTrackFiltersNum(void);
const struct mptrackfilterentry *mpTrackFiltersGet(s32 index);

// Save the pool as it stands under a name; a taken name is refused (the page
// overwrites through Update, as the weapon groups do)
s32 mpTrackFiltersSave(const char *name);
bool mpTrackFiltersUpdate(s32 index);
bool mpTrackFiltersDelete(s32 index);
s32 mpTrackFiltersFind(const char *name);

// "MX: <name>": the label carries the mark so a music group is never read as
// the weapon group's RX (mpweaponfilters.c)
const char *mpTrackFiltersShown(s32 index);
// The group's selection into the pool, clearing every other unlocked row.
// Says once what it could not find here. Returns rows set.
s32 mpTrackFiltersApply(s32 index);
bool mpTrackFiltersIsCurrent(s32 index);
s32 mpTrackFiltersMatching(void);

// Remember the pool as it stands, by tune identity, for the next start
void mpTrackPoolSaveCurrent(void);

/*
 * The selection as the wire carries it (netrules.c's RULES, protocol 53):
 * a host's pool, or its one current tune, written as tune keys - the
 * identities above, which resolve against the receiving machine's own
 * table. Applying keys sets the pool's bits for this run only: unlike a
 * group's Apply it never writes the remembered pool file, so a client
 * plays the host's selection for the match and keeps its own after it.
 */
void mpTrackKeyOfRow(s32 row, char *out, u32 outsize);
void mpTrackPoolKeys(char keys[][MPTRACKKEY_SIZE], s32 *numkeys);
// The row holding a key's tune in this machine's table, locked or not, or
// -1 when this list has no such tune
s32 mpTrackRowByKey(const char *key);
// The given keys into the pool, clearing every other unlocked row. `what`
// names the selection in the log when a key has no tune here ("the host's
// music selection"). Returns rows set
s32 mpTrackApplyPoolKeys(const char keys[][MPTRACKKEY_SIZE], s32 numkeys, const char *what);

// --test-musicgroups: scratch files of our own (mpweaponfilters.c's pattern)
void mpTrackFiltersTestFile(void);
// Back to the player's own files, and the scratch ones gone: called after the
// self test, because a pool save during the rest of that boot would otherwise
// write the scratch pool back into being (mptrackfilters.c)
void mpTrackFiltersUseRealFiles(void);
void mpTrackFiltersSelfTest(void);

#endif
