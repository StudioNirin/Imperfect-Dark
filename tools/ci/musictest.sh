#!/bin/bash
# musictest.sh - the file tunes and the music groups, run at startup under
# --test-filemusic and --test-musicgroups
#
#   filemusicSelfTest (port/src/filemusic.c) - the manifest's tune decoded a
#   frame at a time, mixed, faded to a pause, resumed, faded to a stop and
#   looped past a short file. It drives the player directly: under
#   --no-sound the music queue accepts nothing (musicQueueStartEvent), so
#   the queue-routing half of the test only runs with sound on, and the
#   in-engine routing (a menu play reaching the player) wants a stage tick
#   this startup test does not have. The player half is what a screen cannot
#   be blamed for.
#
#   mpTrackFiltersSelfTest (port/src/mptrackfilters.c) - the groups' store
#   and the remembered pool. The check that matters is the moved table: a
#   group keeps tunes by identity (sequence number, filename, displayed
#   name), so swapping two rows whole - what a mod's import does to
#   g_MpTracks - must move the selection with the tunes, not leave it on
#   the rows. Also the pool file round trip past the boss file's 48 bits.
#
# Both write scratch files ($S/mptrackfilters-test.bin,
# $S/mptrackpool-test.bin), so a run never touches the player's own groups
# or pool, and must leave neither behind - a pool save later in the boot
# goes to the real pool file once the scratch paths are handed back
# (mpTrackFiltersUseRealFiles).
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/music-out}
LOG=$OUT/musictest.log

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }
[ -f "$ROOT/assets/music/music.txt" ] || { echo "no $ROOT/assets/music/music.txt (the filemusic test needs a tune to play)"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 240 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-musicgroups --test-filemusic --exit-frame 120 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; tail -20 "$LOG"; exit 2; }

grep -E "filemusic test|mptrackfilters test" "$LOG" | sed 's/^.*test:/test:/'

FAILED=$(grep -c "test: FAIL" "$LOG")
if [ "$FAILED" -gt 0 ]; then
	echo "musictest: $FAILED check(s) failed"
	exit 1
fi

# Two halves, two verdicts: a run that reported one is missing the other,
# which is how a half that never ran would otherwise pass
grep -q "mptrackfilters test: .* checks as expected" "$LOG" || { echo "musictest: the groups test did not report"; exit 1; }
grep -q "filemusic test: .* checks as expected" "$LOG" || { echo "musictest: the filemusic test did not report"; exit 1; }
grep -qE "filemusic: [0-9]+ file tune\(s\) in the Combat Simulator's list" "$LOG" || {
	echo "musictest: assets/music/music.txt did not register its tunes"
	exit 1
}

# A stage's first track gets its full life: musicSetStageAndStartMusic
# resets the switching age, so the previous match's leftover age cannot
# cut the first track short (or restart it off a stale silence timer).
grep -A10 "void musicSetStageAndStartMusic" "$ROOT/src/game/music.c" | grep -q "g_MusicAge60 = 0" || {
	echo "musictest: a new stage does not reset the music switching age"
	exit 1
}
grep -A10 "void musicSetStageAndStartMusic" "$ROOT/src/game/music.c" | grep -q "g_MusicSilenceTimer60 = 0" || {
	echo "musictest: a new stage does not reset the music silence timer"
	exit 1
}

# Continuity (2026-12-17): a music resume (death, pause, NRG) must not
# reroll the pool tune - mpChooseTrack caches its pick while rotation is
# on, the rotation sites in musicTick invalidate it when a tune's life
# expires, and a fresh roll restarts the age. Without the cache a death
# changed the song however long it still had to play.
grep -q "s_ChosenTrack" "$ROOT/src/game/mplayer/mplayer.c" || {
	echo "musictest: mpChooseTrack has no continuity cache"
	exit 1
}
grep -q "mpInvalidateChosenTrack" "$ROOT/src/lib/music.c" || {
	echo "musictest: the rotation no longer invalidates the chosen track"
	exit 1
}
grep -A12 "static s32 mpChosenTrackFinish" "$ROOT/src/game/mplayer/mplayer.c" | grep -q "g_MusicAge60 = 0" || {
	echo "musictest: a rolled tune does not restart its age"
	exit 1
}

# Synced music (2026-12-19, owner): Random resolves to one tune at the RULES
# write and every machine's rolls walk the match-id-seeded sequence; the
# preview stops on select and on page close; all tracks are MP-unlocked.
grep -q "mpNetPickRandomTrack" "$ROOT/src/game/mplayer/mplayer.c" || {
	echo "musictest: the host's Random pick is not resolved"
	exit 1
}
grep -q "mpNetMusicBegin(matchid)" "$ROOT/port/src/net/netrules.c" || {
	echo "musictest: the RULES write does not seed the synced rolls"
	exit 1
}
grep -q "mpNetMusicEnd()" "$ROOT/port/src/net/netrules.c" || {
	echo "musictest: the synced rolls outlive the match"
	exit 1
}
grep -q "MP_TRACKS_ALL_UNLOCKED" "$ROOT/src/game/mplayer/mplayer.c" || {
	echo "musictest: tracks are gated again in MP"
	exit 1
}
awk '/MenuItemHandlerResult mpSelectTuneListHandler/,/^}/' "$ROOT/src/game/mplayer/setup.c" | grep -q "musicStartMenu()" || {
	echo "musictest: the tune preview outlives the click that selects"
	exit 1
}
awk '/MenuDialogHandlerResult menudialogMpSelectTune/,/^}/' "$ROOT/src/game/mplayer/setup.c" | grep -q "musicStartMenu()" || {
	echo "musictest: the tune preview outlives the page"
	exit 1
}

ls "$OUT/save" | sed 's/^/     file: /'
test ! -e "$OUT/save/mptrackfilters-test.bin" || {
	echo "musictest: the scratch groups file outlived the test"
	exit 1
}
test ! -e "$OUT/save/mptrackpool-test.bin" || {
	echo "musictest: the scratch pool file outlived the test"
	exit 1
}
echo "musictest: as expected"
