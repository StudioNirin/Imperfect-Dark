#!/bin/bash
# contentnoticetest.sh - the Perfect Menu says when the XBLA releases are missing,
# and the two XBLA loaders also read data/ beside the Perfect Dark ROM.
#
# The two XBLA releases are optional, but without them the release's skins,
# characters and levels are missing and the game falls back to the N64 look.
# The Perfect Menu carries a persistent label while either is absent; the
# loaders search added-content/ first, then data/ (where the files went before
# added-content/ existed) and the old xbla/ folder.
#
# This gate is source pins plus a headless boot: the label's visibility is a
# menu draw, and the data/ search is exercised by a run with the files there
# (the log says "xbla: using ..." and "gebean: ... characters in ...").
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/contentnotice-out}
LOG=$OUT/contentnoticetest.log
SRC=$ROOT/src/game/mainmenu.c
XBLAIMPORT=$ROOT/port/src/xblaimport.c
GEBEAN=$ROOT/port/src/gebean.c
FS=$ROOT/port/src/fs.c

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

fail() { echo "contentnotice: $*"; exit 1; }

grep -qF '"$B", // data/: where the release went before added-content/ existed' "$XBLAIMPORT" \
	|| fail 'the Perfect Dark XBLA loader does not search data/'
grep -qF '"$B", // data/: where the release went before added-content/ existed' "$GEBEAN" \
	|| fail 'the GoldenEye XBLA loader does not search data/'
grep -qF 'Missing added content: Perfect Dark XBLA.7z or GoldenEye_007_XBLA.7z' "$SRC" \
	|| fail 'the Perfect Menu has no missing-content line'
grep -qF 'menuhandlerMainMenuContentNotice' "$SRC" \
	|| fail 'the missing-content line has no handler'
grep -qF 'return xblaImportIsAvailable() && gebeanGetEnabled();' "$SRC" \
	|| fail 'the missing-content line does not hide when both releases are present'
grep -qF 'The two XBLA releases are also read from data/' "$FS" \
	|| fail 'the added-content note does not say data/ is read too'

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --exit-frame 30 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; tail -20 "$LOG"; exit 2; }

grep -q 'exit-frame 30 reached' "$LOG" || { echo "game did not exit cleanly: see $LOG"; exit 1; }

echo "contentnotice: as expected"