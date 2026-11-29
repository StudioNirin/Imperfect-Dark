#!/bin/bash
# createroomtest.sh - Create Room is just the room's identity, and Create
# opens Room Setup over the Game Lobby.
#
# The old Create page carried the whole game setup (Game, Scenario, Arena,
# Weapons, Simulants, ...) and dropped the player into the Game Lobby after
# creation. Those rows now live only on Room Setup, which opens as soon as
# the room does. This gate drives the page's own Create button, so it tests
# the handoff in dialogCreate's tick rather than calling netLobbyCreate
# directly:
#
#   lobby: create opened Room Setup
#   lobby test: shot 10: a page up     (trimmed Create page)
#   lobby test: shot 12: a page up     (Room Setup over the Game Lobby)
#   lobby test: the mode pages are done
#
# No lobby server: the mode-pages driver makes its room in Direct Connect.
#
#   createroomtest.sh [BIN]   BIN a file name in build/ (pd.x86_64) or a path
#
# Env: OUT (build/createroom-out), MODDIR (mod_allinone).
# Screenshots: build/net-shots/create-room.png, create-room-setup.png.
# Exit status: 0 all good, 1 a check failed, 2 a run failed to start.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
OUT=${OUT:-$BUILD/createroom-out}
MODDIR=${MODDIR:-mod_allinone}
SHOTDIR=$BUILD/net-shots
BIN=${1:-pd.x86_64}
case $BIN in /*) ;; */*) BIN=$(realpath "$BIN") ;; *) BIN=$BUILD/$BIN ;; esac

status=0
fail() { echo "FAIL $*"; status=1; }
pass() { echo "ok   $*"; }

rm -rf "$OUT"; mkdir -p "$OUT/save" "$SHOTDIR" "$BUILD/screenshots"
printf '[Mod]\nGhostUser=Nirin\nGhostPin=1234\n' > "$OUT/save/pd.ini"
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} \
	SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0

( cd "$BUILD" && exec timeout -k 5 120 stdbuf -oL -eL "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --moddir "$MODDIR" \
	--net-test-mode-pages --log ) > "$OUT/log" 2>&1
grep -q 'lobby test: the mode pages are done' "$OUT/log" \
	|| fail "the mode-pages driver did not finish: $(tail -2 "$OUT/log" | tr '\n' ' ')"
grep -q 'FATAL\|Segmentation\|Aborted' "$OUT/log" && fail 'the game crashed'

# The handoff is the point of the gate: Create's own button made the room,
# and the tick pushed Room Setup (with the Game Lobby under it).
grep -q 'lobby: create opened Room Setup' "$OUT/log" \
	|| fail 'Create did not open Room Setup'

shot() {
	local pattern=$1 dest=$2 f
	f=$(sed -n "/$pattern/,\$p" "$OUT/log" | sed -n 's/.*screenshot: \(.*\.png\)/\1/p' | head -1)
	if [ -n "$f" ] && [ -f "$f" ]; then
		cp "$f" "$dest" && pass "screenshot $dest"
	else
		fail "no screenshot after '$pattern'"
	fi
}
shot 'lobby test: shot 10' "$SHOTDIR/create-room.png"
shot 'lobby test: shot 12' "$SHOTDIR/create-room-setup.png"

# Source pins: the settings block moved, it did not disappear - Room Setup
# still carries all of it - and the create page has no preview of it.
S=$ROOT/port/src/netlobbymenu.c
awk '/^static struct menuitem s_CreateItems/,/^};/' "$S" | grep -q 'NETLOBBY_SETUP_ITEMS' \
	&& fail 'the game settings are back on Create Room'
awk '/^static struct menuitem s_RoomSettingsItems/,/^};/' "$S" | grep -q 'NETLOBBY_SETUP_ITEMS' \
	|| fail 'Room Setup lost the game settings'
awk '/^static MenuItemHandlerResult handlerCreateGo/,/^}/' "$S" | grep -q 'MENUOP_CHECKPREFOCUSED' \
	|| fail 'Create Room no longer opens on Create'
awk '/^static MenuDialogHandlerResult dialogCreate/,/^}/' "$S" | grep -q 'menuPushDialog(&g_NetRoomSettingsMenuDialog)' \
	|| fail 'Create no longer opens Room Setup'
grep -q '{ &g_NetCreateMenuDialog, G_ASPECT_LEFT_EXT, lobbyCreatePlace, lobbyCreatePanels,' "$S" \
	|| fail 'Create Room is back to previewing the game settings'
pass 'create rows, focus and handoff pinned'

exit $status
