#!/bin/bash
# deathmenutest.sh - the pause menu opens before the death prompt, and is
# respawned nowhere at the prompt.
#
# In multiplayer a death used to lock START for the whole sequence: the
# death animation and then the black "Press START" screen. Both now read one
# phase boundary - playerDeathRespawnPromptOn() - so everything before the
# prompt is the pause menu's, and START is the respawn again exactly when the
# prompt is on. The dialog that opens is the same pause dialog, local.
#
# --test-deathmenu (main.c, deathMenuSelfTest in player.c) checks the
# boundary's own truth table, on an isolated savedir.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/deathmenu-out}
LOG=$OUT/deathmenutest.log
SRC=$ROOT/src/game/player.c
BOND=$ROOT/src/game/bondmove.c

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

grep -qF 'bool playerDeathRespawnPromptOn(struct player *pl)' "$SRC" \
	|| { echo "deathmenu: the phase boundary is missing"; exit 1; }
grep -qF '!playerDeathRespawnPromptOn(g_Vars.currentplayer) && g_Vars.currentplayer->pausemode == PAUSEMODE_UNPAUSED' "$BOND" \
	|| { echo "deathmenu: ESC is still gated on the player being alive"; exit 1; }
grep -qF 'if (!playerDeathRespawnPromptOn(g_Vars.currentplayer)) {' "$BOND" \
	|| { echo "deathmenu: START is still gated on the player being alive"; exit 1; }
grep -qF '!g_Menus[g_Vars.currentplayerstats->mpindex].curdialog' "$SRC" \
	|| { echo "deathmenu: a menu held over the prompt can still respawn you"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-deathmenu --exit-frame 120 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; tail -20 "$LOG"; exit 2; }

grep -E "deathmenu test" "$LOG" | sed 's/^.*deathmenu test/deathmenu test/'

FAILED=$(grep -c "deathmenu test: FAIL" "$LOG")
if [ "$FAILED" -gt 0 ]; then
	echo "deathmenu: $FAILED check(s) failed"
	exit 1
fi

grep -q "deathmenu test: [0-9]* of [0-9]* checks as expected" "$LOG" || {
	echo "deathmenu: the test never reported"
	exit 1
}

COUNT=$(grep -oE "deathmenu test: [0-9]+ of [0-9]+ checks" "$LOG" | grep -oE "of [0-9]+" | grep -oE "[0-9]+")
if [ "${COUNT:-0}" -lt 3 ]; then
	echo "deathmenu: $COUNT checks ran, expected at least 3"
	exit 1
fi

echo "deathmenu: as expected"
