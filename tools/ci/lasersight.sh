#!/bin/bash
# lasersight.sh - the Falcon 2's red beam and dot in PC multiplayer.
#
# Stock N64 only updated and drew the sight in one 8MB view. On PC the drawn
# view is local to this machine: online remote passes are simulated but not
# drawn, and offline split-screen refreshes each local view before drawing it.
# The crosshair query also has to run for a laser-sight gun, because the dot is
# its by-product and netHudAimFrame restores the old dot state after its own
# temporary query.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
status=0
fail() { echo "FAIL lasersight: $1"; status=1; }
pass() { echo "ok   lasersight: $1"; }
pin() { grep -qF "$1" "$ROOT/$2" || fail "missing '$1' in $2"; }

pin 'bool bgunLasersightViewActive(void);' src/include/game/bondgun.h
pin 'bool bgunLasersightViewActive(void)' src/game/bondgun.c
pin 'return PLAYERCOUNT() == 1 && IS8MB();' src/game/bondgun.c
pin 'return IS8MB() && (g_NetMode == NETMODE_NONE || netIsLocalSlot(g_Vars.currentplayernum));' src/game/bondgun.c
pin 'if (bgunLasersightViewActive() && hand->visible' src/game/bondgun.c
pin 'if (bgunLasersightViewActive()) {' src/game/bondgun.c
pass 'N64 keeps its single 8MB view; PC uses only the local drawn view'

pin '|| (bgunLasersightViewActive()' src/game/lv.c
pin '&& weaponHasFlag3(bgunGetWeaponNum(HAND_RIGHT), WEAPONFLAG3_LASERSIGHT))' src/game/lv.c
pin '// temporary query restores the old dot state afterwards.' src/game/lv.c
pass 'the multiplayer dot query runs for laser-sight guns'

if grep -qF 'PLAYERCOUNT() == 1 && IS8MB() && hand->visible' "$ROOT/src/game/bondgun.c"; then
	fail 'the old single-player sight update gate is still present'
fi
if grep -qF 'if (VIEWCOUNT() == 1 && IS8MB())' "$ROOT/src/game/bondgun.c"; then
	fail 'the old single-view beam render gate is still present'
fi

[ "$status" = 0 ] && pass 'beam, dot and local-view policy are pinned'
exit "$status"
