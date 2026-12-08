#!/bin/bash
# lobbyakimbotest.sh - a new online room defaults both Akimbo settings off.
#
# Mod.Akimbo (who spawns with a pair) defaults to Everyone and
# Mod.StartArmedAkimbo ("Akimbo Start?") to on for a fresh install
# (modoptions.c), and both are synced room rules (netrules.c NETKEY_SYNC),
# so a room made in the online lobby used to carry both on into every
# match it launched. Creating an online room now seeds both off in
# handlerCreateGo (netlobbymenu.c), before netLobbyCreate snapshots the
# room settings; the host can still turn either back on for that room in
# its Mods rows before launch. LAN rooms and the offline/fresh-install
# defaults are untouched, and Akimbo Triggers (the per-player pad layout,
# NETKEY_PLAYER) is not a room rule and keeps its own default.
#
# Static half only: the seeding is four lines on the one create path, and
# the synced values themselves are the netrules snapshot every other room
# rule already rides (netloadouttest.sh's online cases cover that path).
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
NLM=$ROOT/port/src/netlobbymenu.c
MOD=$ROOT/src/game/modoptions.c

fail() { echo "FAIL lobbyakimbo: $*"; exit 1; }

# The seeding itself: both settings, online only, before the create call.
awk '/handlerCreateGo\(/{found=1} found && /MODAKIMBO_OFF/{a=1} found && /spawnakimbo = 0/{b=1} found && /netLobbyCreate\(&s_Create\)/{c=1; exit} END{exit !(a && b && c)}' "$NLM" \
	|| fail 'creating a room does not seed both Akimbo settings off before netLobbyCreate'
grep -qF 'if (!netLobbyLocal()) {' "$NLM" \
	|| fail 'the seeding is not scoped to online rooms'

# The fresh-install defaults the seeding overrides are unchanged: the
# change is scoped to new online rooms, not to offline play.
grep -qF 'MODAKIMBO_EVERYONE,       // akimbo:' "$MOD" \
	|| fail 'the fresh-install Akimbo default moved (out of scope for this change)'
grep -qF '1,                        // spawnakimbo:' "$MOD" \
	|| fail 'the fresh-install Akimbo Start? default moved (out of scope for this change)'

echo "ok   new online rooms seed both Akimbo settings off"
echo "lobbyakimbo: as expected"
