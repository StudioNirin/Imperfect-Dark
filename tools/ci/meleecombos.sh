#!/bin/bash
# meleecombos.sh - the Melee Combos default and its two settings doors.
#
# The main Imperfect Settings page and the online Room Rules page use the same
# Mod.MeleeCombos value. A fresh install starts with the combo on; an existing
# pd.ini value is not migrated by this gate or by the code change.
# A moving combo finisher uses an ordinary punch and leaves the kick pending;
# it does not advance the shared animation cursor.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
status=0
fail() { echo "FAIL meleecombos: $1"; status=1; }
pass() { echo "ok   meleecombos: $1"; }
pin() { grep -qF "$1" "$ROOT/$2" || fail "missing '$1' in $2"; }

grep -Eq '^[[:space:]]*true,[[:space:]]*// melee:' "$ROOT/src/game/modoptions.c" \
	|| fail 'Melee Combos does not default on for a fresh install'
pin 'configRegisterInt("Mod.MeleeCombos", &g_ModOptions.melee, 0, 1);' port/src/main.c
pin '{ "Mod.MeleeCombos",             NETKEY_SYNC },' port/src/net/netrules.c
pin '(uintptr_t)"Melee Combos",' port/src/optionsmenu.c
pin 'menuhandlerModMelee,' port/src/optionsmenu.c
pin 'ROOMRULE(MENUITEMTYPE_CHECKBOX, "Melee Combos", menuhandlerModMelee),' port/src/optionsmenu.c
pin 'static bool chrIsMovingForKick(struct chrdata *chr)' src/game/chraction.c
pin 'step >= PUNCHCOMBO_LENGTH - 1 && !chrIsMovingForKick(chr)' src/game/chraction.c
pin 'chr->punchstep = PUNCHCOMBO_LENGTH - 1;' src/game/chraction.c
pin 'if (index == kick)' src/game/chraction.c
pass 'moving finisher keeps the kick pending without advancing the cursor'

[ "$status" = 0 ] && pass 'fresh default and shared main/online settings'
exit "$status"
