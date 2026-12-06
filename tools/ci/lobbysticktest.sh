#!/bin/bash
# lobbysticktest.sh - both stick fields walk every menu, lobby pages too.
#
# menu.c's input merge took whichever stick was pushed furthest, for the
# left stick field always and for the right stick field only while it was
# "free" - and the Briefing Room and Game Lobby held it back
# (rstickfree), because their chat scroll reads the right stick field.
# With SwapSticks=1 the right field is the pad's physical left stick
# (input.c axisMap), so a swapped pad there could traverse the lobby's
# main screen with its physical right stick only, where every other menu
# takes either. The exclusion is gone: both fields merge everywhere, the
# chat still scrolls from the right stick field in lobbyChatScrollTick
# (now alongside walking those pages, as the wheel and PgUp/PgDn always
# could scroll it alone), and the helper that only existed to name the
# reserved pages is deleted.
#
# Static half only: a physical pad's traversal cannot be staged headless,
# and the merge is two lines in the one place every menu's input passes.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
MENU=$ROOT/src/game/menu.c
NLM=$ROOT/port/src/netlobbymenu.c

fail() { echo "FAIL lobbystick: $*"; exit 1; }

# No reservation remains anywhere: the flag, its assignment and the helper
# that fed it are all gone, so nothing can quietly re-exclude a field.
grep -q 'rstickfree' "$MENU" \
	&& fail 'menu.c still holds a stick field back from some menus'
grep -rq 'netLobbyMenuChatScrolls' "$ROOT/src" "$ROOT/port" \
	&& fail 'netLobbyMenuChatScrolls (the reservation helper) still exists'

# Both fields merge into the walk on magnitude alone, X and Y alike.
grep -qF 'if ((sticky < 0 ? -sticky : sticky) < (thisrsticky < 0 ? -thisrsticky : thisrsticky))' "$MENU" \
	|| fail 'the right stick Y no longer merges into sticky'
grep -qF 'if ((stickx < 0 ? -stickx : stickx) < (thisrstickx < 0 ? -thisrstickx : thisrstickx))' "$MENU" \
	|| fail 'the right stick X no longer merges into stickx'
grep -qF 'if ((sticky < 0 ? -sticky : sticky) < (thissticky < 0 ? -thissticky : thissticky))' "$MENU" \
	|| fail 'the left stick Y no longer merges into sticky'

# The chat's own scrolls survive the change: the stick field tick and the
# wheel path menu.c still calls.
grep -qF 'y = joyGetRStickY(pad1);' "$NLM" \
	|| fail 'lobbyChatScrollTick no longer reads the right stick field'
grep -qF 'netLobbyMenuChatWheel(dialog, inputs.mousex, inputs.mousey, inputs.mousescroll)' "$MENU" \
	|| fail 'menu.c no longer offers the wheel to the lobby chat'

echo "ok   both stick fields walk every menu, lobby included"
echo "lobbystick: as expected"
