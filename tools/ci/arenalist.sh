#!/bin/bash
# arenalist.sh - the deselected arenas' store, and the page and filters that
# read it
#
# The store (port/src/arenalist.c) keeps the stage numbers of the arenas ticked
# off on the Arena List page (Imperfect Settings, optionsmenu.c), not the
# arena list's row indices, which move as mods load and unload (the reason
# gungameladders.c and mpweaponsets.c keep weapon ids for the same reason).
# The page writes, the file is the mirror, and three readers consult it:
# mpArenaListed() and mpChooseRandomStage() (setup.c), the tabs' row cache
# (arenatabs.c), and the GE Plus entries' first-arena picks (mainmenu.c).
#
# --test-arenalist (main.c, arenalistSelfTest) runs the store's checks at
# startup against $S/arenalist-test.bin, so a run never touches a player's own
# list. The game exits after a second of frames and the log is judged.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/arenalist-out}
LOG=$OUT/arenalist.log
SRC=$ROOT/src
PORT=$ROOT/port

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

fail() { echo "arenalist: $1"; exit 1; }

# --- the store and its readers ------------------------------------------------
[ -f "$PORT/src/arenalist.c" ] || fail 'the store is missing'
grep -q 'arenalistInit' "$PORT/src/main.c" || fail 'the store is not read at startup'
# A fresh install starts with the playtesting's selection off (2026-12-17);
# the self-test's first check is the default list being applied
grep -q 's_DefaultDisabled' "$PORT/src/arenalist.c" || fail 'the fresh install has no default list'
grep -q 'arenalistIsDisabled' "$SRC/game/mplayer/setup.c" || fail 'the arena list does not consult the store'
# the random pick consults the store in all four of its loops (GE Plus's and
# the stock list's, counting and picking), and the empty-list floor stands
# before the modulo (a list with every arena ticked off must not divide by zero)
awk '/s16 mpChooseRandomStage/,/^}/' "$SRC/game/mplayer/setup.c" | grep -c 'arenalistIsDisabled' | grep -q '^4$' \
	|| fail 'the random pick does not skip deselected arenas in all its loops'
awk '/s16 mpChooseRandomStage/,/^}/' "$SRC/game/mplayer/setup.c" | grep -q 'numchallengescomplete <= 0' \
	|| fail 'the random pick has no floor for an empty list'
grep -q 'arenalistIsDisabled' "$PORT/src/arenatabs.c" || fail 'the tabs do not consult the store'
grep -q 'arenalistIsDisabled' "$SRC/game/mainmenu.c" || fail 'the GE Plus entries do not consult the store'

# --- the page -----------------------------------------------------------------
grep -q '"Arena List...' "$PORT/src/optionsmenu.c" || fail 'the Imperfect Settings page has no Arena List row'
awk '/g_ArenaListMenuDialog = \{/,/\};/' "$PORT/src/optionsmenu.c" | grep -q 'MENUDIALOGFLAG_LITERAL_TEXT' \
	|| fail 'the Arena List dialog title is not literal text'
awk '/menuhandlerArenaListRow/,/^}/' "$PORT/src/optionsmenu.c" | grep -q 'arenalistSetDisabled' \
	|| fail 'the Arena List rows do not write the store'
awk '/arenaListIsTickable/,/^}/' "$PORT/src/optionsmenu.c" | grep -q 'STAGE_MP_RANDOM' \
	|| fail 'the Arena List lists the Random row as an arena'
# The group headers: the tabs' own grouping heads each run of rows, so a long
# list says what is in it. A LABEL's param3 is the engine's right-hand text,
# resolved as text whatever it holds - the size calc calls any value past
# 0x5a00 as a function - so the headers carry their name as literal text in
# param2 and nothing in param3 (the first cut stored a pointer in param3 and
# the size calc jumped to it, 2026-12-17).
grep -q 'arenaTabsRowGroup' "$PORT/src/optionsmenu.c" || fail 'the Arena List has no group headers'
grep -q 'arenaTabsRowGroup' "$PORT/src/arenatabs.c" || fail 'the group headers have no source'
awk '/arenaListBuildItems/,/^}/' "$PORT/src/optionsmenu.c" | grep -q 'MENUITEMFLAG_LITERAL_TEXT' \
	|| fail 'the group headers are not literal text'

# --- the self-test ------------------------------------------------------------
rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 240 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-arenalist --exit-frame 120 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; tail -20 "$LOG"; exit 2; }

grep -E "arenalist" "$LOG" | sed 's/^.*arenalist/arenalist/'

FAILED=$(grep -c "arenalist test: FAIL" "$LOG")
if [ "$FAILED" -gt 0 ]; then
	echo "arenalist: $FAILED check(s) failed"
	exit 1
fi

grep -q "arenalist test: 11 checks, 0 failed" "$LOG" || fail 'the self-test did not run in full'

echo "arenalist: all checks passed"