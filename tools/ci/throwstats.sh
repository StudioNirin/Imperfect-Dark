#!/bin/bash
# throwstats.sh - explosive throws count as shots fired (prop.c's
# HANDATTACKTYPE_THROWPROJECTILE case). Source pins: the count sits in that
# case, its whitelist covers Perfect Dark's grenade, mines and Dragon, and
# GoldenEye's own four throwables go through gegunsThrowsAsGoldenEye() - they
# carry their own host numbers, so a whitelist of PD numbers alone missed
# every GE throw and a grenade-only player read accuracy above 100%. The
# mpstats gate (DONTCOUNTSHOTS, melee) stays in front of the count.
#
#   tools/ci/throwstats.sh
#
# Standalone: run it by hand after touching prop.c's attack switch, the
# mpstats counting, or gegunsThrowsAsGoldenEye().
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

status=0
fail() { echo "FAIL throwstats: $1"; status=1; }
pass() { echo "ok   throwstats: $1"; }
pin() { grep -qF "$1" "$ROOT/$2" || fail "missing '$1' in $2"; }

# --- the count lives in the throw case ----------------------------------------
pin 'case HANDATTACKTYPE_THROWPROJECTILE:' src/game/prop.c
pin 'mpstatsIncrementPlayerShotCount2(&gset, 0);' src/game/prop.c

# --- the whitelist: Perfect Dark's explosive throws ----------------------------
pin 'weaponHost(weaponnum) == WEAPON_GRENADE' src/game/prop.c
pin 'weaponHost(weaponnum) == WEAPON_ECMMINE' src/game/prop.c
pin 'weaponHost(weaponnum) == WEAPON_DRAGON' src/game/prop.c

# --- and GoldenEye's four, by their own host numbers ---------------------------
pin '|| gegunsThrowsAsGoldenEye(weaponnum)) {' src/game/prop.c
pin 'case WEAPON_GE_GRENADE:' port/src/geguns.c
pin 'case WEAPON_GE_TIMEDMINE:' port/src/geguns.c
pin 'case WEAPON_GE_PROXIMITYMINE:' port/src/geguns.c
pin 'case WEAPON_GE_REMOTEMINE:' port/src/geguns.c

# --- the mpstats gate stays in front -------------------------------------------
pin '!weaponHasFlag(gset->weaponnum, WEAPONFLAG_DONTCOUNTSHOTS)' src/game/mpstats.c
pass 'explosive throws count as shots, PD''s and GoldenEye''s both, behind the mpstats gate'

[ "$status" = 0 ] && echo "throwstats: as expected"
exit "$status"