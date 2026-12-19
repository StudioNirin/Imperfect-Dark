#!/bin/bash
# aimmodefire.sh - PD Default's Fire Left bind aims; with a single weapon it
# must not fire the right hand's gun (the 057456acc regression). Source pins:
# the single-gun fire branch in bgunTickGameplay is gated to ADS Mode
# (aimmode), PD Default puts the manual-aim button on BUTTON_FIRELEFT, and
# fireleft and adsactive both read aimmode - so the bind aims in PD Default
# and raises the sights in ADS Mode, never firing the right gun to aim. A
# weapon with its own aim mode (bgunWeaponHasOwnAimMode: a lock-on's
# WEAPONFLAG_AIMTRACK or a scope's bgunScopeCoversView) keeps the manual aim
# in ADS Mode too, so the lock-on reticle and the scope zoom come up instead
# of the raise or a shot.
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

# --- the fix: the single-gun fire branch is ADS-only, and spares own-aim guns --
pin '} else if (lefttrigger && !player->adsactive && PLAYER_EXTCFG().aimmode' src/game/bondgun.c
pin '&& !bgunWeaponHasOwnAimMode(player->gunctrl.weaponnum)) {' src/game/bondgun.c

# --- the wiring it depends on --------------------------------------------------
# PD Default puts the manual-aim button on Fire Left; ADS Mode puts nothing
# there for an ordinary gun (the raise reads the bit through adsactive
# instead) - but a weapon with its own aim mode keeps the manual-aim button in
# ADS Mode too, so its reticle and zoom come up.
pin 'aimbuttons = (PLAYER_EXTCFG().aimmode && !bgunWeaponHasOwnAimMode(bgunGetWeaponNum(HAND_RIGHT))) ? 0 : BUTTON_FIRELEFT;' src/game/bondmove.c
# fireleft and adsactive both read aimmode: the bind fires the left gun
# dual-wielded and aims otherwise, in either mode (settings.md).
pin 'movedata.fireleft = (modIsAkimboTriggersOn() || PLAYER_EXTCFG().aimmode)' src/game/bondmove.c
pin 'g_Vars.currentplayer->adsactive = PLAYER_EXTCFG().aimmode' src/game/bondmove.c
pass 'PD Default aims on the Fire Left bind; only ADS Mode can fire the right gun from it'

# --- a weapon with its own aim mode keeps the stock aim in ADS Mode ------------
# The scope zoom / x-ray (FarSight, Sniper, Falcon 2 Scope, bgunScopeCoversView)
# rides on insightaimmode, which ADS Mode used to force off for every gun and
# made a scoped gun fire at the press. A lock-on (WEAPONFLAG_AIMTRACK) rides on
# it too, but only in its lock-on function - the CMP's and the launchers'
# secondary; their ordinary fire mode is a plain gun and takes the raise. The
# RL34 has no secondary, so its one (lock-on) function always aims with the
# reticle. bgunWeaponHasOwnAimMode is that test; the sight-raise, the
# manual-aim bind, the force-disable and the fire fallback all consult it.
pin 'bool bgunWeaponHasOwnAimMode(s32 weaponnum)' src/game/bondgun.c
pin 'if (weaponHasFlag(weaponnum, WEAPONFLAG_AIMTRACK)) {' src/game/bondgun.c
pin 'return bgunScopeCoversView(weaponnum);' src/game/bondgun.c
# the lock-on is function-dependent: reticle only in the secondary (or always,
# when there is no secondary)
pin 'weapon->functions[FUNC_SECONDARY] != NULL' src/game/bondgun.c
pin 'g_Vars.currentplayer->hands[HAND_RIGHT].gset.weaponfunc == FUNC_SECONDARY' src/game/bondgun.c
# the sight-raise spares it ...
pin '&& !bgunWeaponHasOwnAimMode(bgunGetWeaponNum(HAND_RIGHT));' src/game/bondmove.c
# ... and so does the force-disable that would clear the aim state, in both branches
[ "$(grep -cF '&& !bgunWeaponHasOwnAimMode(bgunGetWeaponNum(HAND_RIGHT)))) {' src/game/bondmove.c)" = 2 ] \
	&& pass 'both ADS force-disables spare a weapon with its own aim mode' \
	|| fail 'a force-disable does not spare a weapon with its own aim mode'
pass 'a lock-on or a scope keeps the stock aim on the Fire Left bind in ADS Mode'

# --- the FarSight's auto-track beats Aim Lock ----------------------------------
# The FarSight secondary turns the view toward its target with aimturnleftspeed
# and speedvertaup, which the look code reads only with the natural turn/pitch
# off. Aim Lock (on by default) forces them on and would discard the track, so
# while the track is actively turning it switches them off - the stock game lets
# the track win. Pinned on the horizontal half (movedata.cannaturalturn = false
# is the FarSight block's alone; the reset uses data->).
pin 'movedata.cannaturalturn = false;' src/game/bondmove.c
pass 'the FarSight auto-track overrides Aim Lock while it turns'

# --- the default: ADS Mode, for a player with no saved AimMode -----------------
pin '.aimmode = 1,' src/game/mplayer/mplayer.c
pass 'a fresh player defaults to ADS Mode (a saved AimMode in pd.ini still wins)'

# --- and the reset: Reset to PC Defaults puts the row back to that default -----
pin 'g_PlayerExtCfg[g_ExtMenuPlayer].aimmode = mpPlayerExtCfgDefaults()->aimmode;' port/src/optionsmenu.c
pass 'Reset to PC Defaults puts the Aim Mode row back to the default with the binds'

[ "$status" = 0 ] && echo "aimmodefire: as expected"
exit "$status"