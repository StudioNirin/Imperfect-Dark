#!/bin/bash
# aimmodefire.sh - PD Default's Fire Left bind aims; with a single weapon it
# must not fire the right hand's gun (the 057456acc regression). Source pins:
# the single-gun fire branch in bgunTickGameplay is gated to ADS Mode
# (aimmode), PD Default puts the manual-aim button on BUTTON_FIRELEFT, and
# fireleft and adsactive both read aimmode - so the bind aims in PD Default
# and raises the sights in ADS Mode, never firing the right gun to aim.
#
#   tools/ci/aimmodefire.sh
#
# Standalone: run it by hand after touching bgunTickGameplay's fire branch,
# the Aim Mode wiring in bmoveProcessInput, or PLAYER_EXTCFG().aimmode.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

status=0
fail() { echo "FAIL aimmodefire: $1"; status=1; }
pass() { echo "ok   aimmodefire: $1"; }
pin() { grep -qF "$1" "$ROOT/$2" || fail "missing '$1' in $2"; }

# --- the fix: the single-gun fire branch is ADS-only --------------------------
pin '} else if (lefttrigger && !player->adsactive && PLAYER_EXTCFG().aimmode) {' src/game/bondgun.c

# --- the wiring it depends on --------------------------------------------------
# PD Default puts the manual-aim button on Fire Left; ADS Mode puts nothing
# there (the raise reads the bit through adsactive instead).
pin 'aimbuttons = PLAYER_EXTCFG().aimmode ? 0 : BUTTON_FIRELEFT;' src/game/bondmove.c
# fireleft and adsactive both read aimmode: the bind fires the left gun
# dual-wielded and aims otherwise, in either mode (settings.md).
pin 'movedata.fireleft = (modIsAkimboTriggersOn() || PLAYER_EXTCFG().aimmode)' src/game/bondmove.c
pin 'g_Vars.currentplayer->adsactive = PLAYER_EXTCFG().aimmode' src/game/bondmove.c
pass 'PD Default aims on the Fire Left bind; only ADS Mode can fire the right gun from it'

# --- the default: ADS Mode, for a player with no saved AimMode -----------------
pin '.aimmode = 1,' src/game/mplayer/mplayer.c
pass 'a fresh player defaults to ADS Mode (a saved AimMode in pd.ini still wins)'

# --- and the reset: Reset to PC Defaults puts the row back to that default -----
pin 'g_PlayerExtCfg[g_ExtMenuPlayer].aimmode = mpPlayerExtCfgDefaults()->aimmode;' port/src/optionsmenu.c
pass 'Reset to PC Defaults puts the Aim Mode row back to the default with the binds'

[ "$status" = 0 ] && echo "aimmodefire: as expected"
exit "$status"