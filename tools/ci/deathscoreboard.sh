#!/bin/bash
# deathscoreboard.sh - the multiplayer death screen shows the standings.
#
# When a player dies in a multiplayer match, the current scoreboard - the same
# rankings the pause menu and the end screen show - is drawn below the "Press
# START" prompt on the black death screen, and is gone the moment START brings
# them back. These pins hold that wiring and the design constraints behind it:
#
# - The standings are drawn, not pushed as a menu dialog. The respawn check
#   refuses START while a dialog is open (player.c's dostartnewlife gate), so a
#   dialog scoreboard would swallow the very press that should respawn the
#   player.
# - The prompt sits a healthy way down the view and the leaderboard hangs below
#   it, so a long board can never land on the prompt.
# - The board is capped at DEATHSCORE_MAXROWS rows and the rest is reached with
#   the left stick or the D-pad, clamped to what fits and reset when a new life
#   starts.
# - Nothing is drawn while this player's pause menu is already open (opened
#   during the death animation, before the prompt arrived): that menu shows
#   the same standings, and a second board behind it is only clutter. The
#   prompt itself stays, as it always did behind that menu.
#
# This is the static half. The runtime half - that a real death still reaches
# the death screen and nothing crashes on the way - is lmsrespawntest.sh, which
# forces deaths with --net-test-kill and fails on any crash.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
MP=$ROOT/src/game/mplayer/mplayer.c
PLAYER=$ROOT/src/game/player.c
MPLAYER_H=$ROOT/src/include/game/mplayer/mplayer.h

fail() { echo "FAIL deathscoreboard: $*"; exit 1; }

# The renderer and its line helper exist, and read the standings from the same
# source the menu and the end screen do: the team standings when the match has
# teams, the individual ones otherwise.
grep -qF 'static Gfx *mpRenderDeathScoreboard(Gfx *gdl, s32 top)' "$MP" \
	|| fail 'the death-screen scoreboard renderer is missing'
grep -qF 'static Gfx *mpRenderDeathScoreboardLine(Gfx *gdl' "$MP" \
	|| fail 'the scoreboard has no line renderer'
grep -qF 'mpGetTeamRankings(rankings) : mpGetPlayerRankings(rankings)' "$MP" \
	|| fail 'the scoreboard does not read the match standings'

# An already-open pause menu suppresses the board entirely: the renderer
# returns before the rankings are fetched or the stick scroll is read, on
# this player's own dialog only.
awk '/^static Gfx \*mpRenderDeathScoreboard\(/{found=1} found && /g_Menus\[g_Vars.currentplayerstats->mpindex\]\.curdialog/{ok=1} found && /mpGetTeamRankings/{exit} END{exit !ok}' "$MP" \
	|| fail 'the scoreboard does not stand down while the pause menu is open'

# The prompt is moved a healthy way down the view, and the leaderboard is drawn
# below it from inside mpRenderModalText, so the two can never land on each
# other and the board appears exactly when the death screen does.
grep -qF 'DEATHPROMPT_TOPDIV' "$MP" \
	|| fail 'the death prompt is not moved off the view centre'
grep -qF 'gdl = mpRenderDeathScoreboard(gdl, boardtop);' "$MP" \
	|| fail 'the scoreboard is not drawn from the death-screen block'
awk '/^Gfx \*mpRenderModalText\(Gfx \*gdl\)/{found=1} found && /gdl = mpRenderDeathScoreboard\(gdl, boardtop\);/{ok=1} END{exit !ok}' "$MP" \
	|| fail 'the scoreboard is not drawn from inside mpRenderModalText'

# The board is capped, and the capped count is what the row window and the
# scroll clamp are driven by.
grep -qF '#define DEATHSCORE_MAXROWS' "$MP" \
	|| fail 'the scoreboard has no row cap'
grep -qF 'DEATHSCORE_MAXROWS' "$MP" \
	|| fail 'the row cap is not applied'

# Scrollable with the left stick or the D-pad, local seat only, clamped to the
# rows that exist, and reset when a new life starts so the next death reads
# from the top.
grep -qF 's_DeathScoreScroll[MAX_PLAYERS]' "$MP" \
	|| fail 'the scoreboard has no per-player scroll state'
grep -qF 'joyGetStickY(contpad)' "$MP" \
	|| fail 'the scoreboard does not read the left stick'
grep -qF 'joyGetRStickY(contpad)' "$MP" \
	|| fail 'the scoreboard does not read the right stick'
grep -qF 'optionsGetContpadNum1(mpindex)' "$MP" \
	|| fail 'the scoreboard does not map the player to a controller'
grep -qF 'joyGetButtons(contpad, U_CBUTTONS | D_CBUTTONS | U_JPAD | D_JPAD)' "$MP" \
	|| fail 'the scoreboard does not read the D-pad'
grep -qF 'netIsLocalSlot(g_Vars.currentplayernum)' "$MP" \
	|| fail 'the scoreboard scroll is not gated to the local seat'
grep -qF 's_DeathScoreScroll[mpindex] > maxoffset' "$MP" \
	|| fail 'the scoreboard scroll is not clamped'
grep -qF 'void mpDeathScoreboardReset(void)' "$MP" \
	|| fail 'the scoreboard has no reset'
grep -qF 'void mpDeathScoreboardReset(void);' "$MPLAYER_H" \
	|| fail 'the scoreboard reset is not declared'
grep -qF 'mpDeathScoreboardReset();' "$PLAYER" \
	|| fail 'the scoreboard reset is not called on respawn'

# Each line is drawn as text in the death screen's own font, with the same black
# second colour the Press START text carries - not opened as a dialog.
grep -qF 'g_FontHandelGothicSm, colour, 0x000000ff' "$MP" \
	|| fail 'the scoreboard does not draw its lines as text'

# The rows are guarded: a crash on the death screen would strand the player on
# a screen they cannot leave, so the ranking reads cannot run unchecked.
grep -qF '} else if (ranking->mpchr) {' "$MP" \
	|| fail 'the scoreboard does not guard a null mpchr row'
grep -qF 'ranking->teamnum < ARRAYCOUNT(g_BossFile.teamnames)' "$MP" \
	|| fail 'the scoreboard does not guard the team-name index'

echo "ok   death-screen scoreboard wiring pinned"
