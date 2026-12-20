#!/bin/bash
# falconmelee.sh - the Falcon Punch's melee fixes. Source pins:
#  - one tap is one hit: the fire-button path's stock crosshair test is gated
#    on !locked, so a lock-on punch lands only through the lunge (the
#    melee-button path already did); without it a target under the reticle and
#    in the cone took two hits from one swing.
#  - a converted level's Falcon Punch carries Perfect Dark's punch damage: the
#    player melee sites substitute it (meleeHitDamage) and chrDamage skips
#    geslappersDamageScale and applies BLUNTIMPACT for it, so it is PD's punch
#    end to end instead of GoldenEye's slap model (base 2 cut to an eighth from
#    the front, into the shield). AI slaps keep the GE model.
#  - Spartan Shield doubles the punch (meleeHitDamage, spartanshieldIsOn), so
#    the regenerating shield layer keeps it a two-hit kill; behind is already
#    the one-hit KO in chrDamage.
#  - a released trigger cannot arm another lunge or take the stock hit during
#    recovery. The first strike remains allowed for a quick plain punch, and
#    an already armed lunge can finish after release.
#
#   tools/ci/falconmelee.sh
#
# Standalone: run it by hand after touching the Falcon punch, handInflictMelee-
# Damage, meleeFalconLungeTick, geslappers, or chrDamage's unarmed damage path.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

status=0
fail() { echo "FAIL falconmelee: $1"; status=1; }
pass() { echo "ok   falconmelee: $1"; }
pin() { grep -qF "$1" "$ROOT/$2" || fail "missing '$1' in $2"; }

# --- bug 2: one tap, one hit --------------------------------------------------
# The fire path's stock test sits directly under its `if (!locked)`.
awk '/if \(!locked\) \{/{l=NR}
     /handInflictMeleeDamage\(handnum, &gset, false\);/{if (NR==l+1) found=1}
     END{exit !found}' "$ROOT/src/game/prop.c" \
	|| fail 'the fire-path stock test is not gated on !locked'

# --- bug 4: released trigger recovery -----------------------------------------
pin '!g_Vars.currentplayer->hands[handnum].triggeron' src/game/prop.c
pin '&& g_Vars.currentplayer->hands[handnum].statecycles > 1' src/game/prop.c
pass 'released trigger cannot re-arm during recovery'

# --- bug 1: PD punch damage on a converted level ------------------------------
pin 'static f32 meleeHitDamage(struct gset *gset)' src/game/prop.c
pin 'damage = geslappersPdPunchDamage();' src/game/prop.c
pin 'func0f0341dc(chr, meleeHitDamage(gset)' src/game/prop.c
pin 'func0f0341dc(target->chr, meleeHitDamage(gset)' src/game/prop.c
pin 'geslapfalcon = geslappersActive() && modIsFalconPunchEnabled()' src/game/chraction.c
pin 'if (!geslapfalcon && gset->weaponnum == WEAPON_UNARMED && geslappersActive())' src/game/chraction.c
pin 'FUNCFLAG_BLUNTIMPACT) || geslapfalcon' src/game/chraction.c
pass 'one tap is one hit; a converted level'\''s Falcon Punch is PD punch damage'

# --- Spartan Shield: the punch hits twice as hard, so the shield layer keeps it
# --- the two-hit kill (behind is already the one-hit KO in chrDamage) ---------
pin 'if (spartanshieldIsOn()) {' src/game/prop.c
pin 'damage *= 2.0f;' src/game/prop.c
pass 'Spartan Shield doubles the Falcon Punch damage'

[ "$status" = 0 ] && echo "falconmelee: as expected"
exit "$status"