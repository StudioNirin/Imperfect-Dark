#!/bin/bash
# openslotscoreboard.sh - open seats take no row on the scoreboard.
#
# A join-in-progress or lobby-room match reserves every seat as a player slot
# (netHostMatchStarting widens the mask to all seats), and the empty ones are
# named "(open)". They are not players - they are out of play and nobody plays
# them - but every seat is "on", so the rankings listed them: the pause and
# end scoreboards and the death screen's board showed a "(open)" row with a
# cleared score for each seat nobody had filled yet.
#
# The fix is in the rankings themselves (mpGetPlayerRankings and
# mpCalculateTeamScore in mplayer.c), so every board fed by them drops the
# open seats at once, and placements, the lock's winner/loser and the awards
# stop counting people who are not there. "Open" is the seat's state, not its
# name: netSeatIsOpen() (netsession.c) reads NETSEAT_OPEN on the host's own
# seats and on a client's last ROSTER. A held seat (a dropped player who may
# come back on a lobby ticket) is not open and keeps its row. Offline it never
# answers 1. These pins hold that wiring.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
MP=$ROOT/src/game/mplayer/mplayer.c
NS=$ROOT/port/src/net/netsession.c
NETH=$ROOT/port/include/net/net.h

fail() { echo "FAIL openslotscoreboard: $*"; exit 1; }

# The predicate is the game's to call: declared with netplay's face to the
# game, answered for host and client alike from each side's own seat state.
grep -qF 's32 netSeatIsOpen(s32 slot);' "$NETH" \
	|| fail 'netSeatIsOpen is not declared to the game'
grep -qF 's32 netSeatIsOpen(s32 slot)' "$NS" \
	|| fail 'netSeatIsOpen is not defined'
grep -qF 'return s_ClSeat[slot] == NETSEAT_OPEN;' "$NS" \
	|| fail 'a client does not read open seats from its last ROSTER'
grep -qF 'return netSessionSeatOutOfPlay(slot);' "$NS" \
	|| fail 'the host does not read open seats from its own seats'

# The player rankings skip open seats: no row, and no placement, winner or
# loser taken from a seat nobody plays.
awk '/^s32 mpGetPlayerRankings\(/{found=1} found && /netSeatIsOpen\(i\)/{ok=1} END{exit !ok}' "$MP" \
	|| fail 'mpGetPlayerRankings does not skip open seats'

# A team of only open seats does not exist either: an open seat neither scores
# for its team nor makes it appear on the team scoreboard.
awk '/^s32 mpCalculateTeamScore\(/{found=1} found && /netSeatIsOpen\(i\)/{ok=1} END{exit !ok}' "$MP" \
	|| fail 'mpCalculateTeamScore does not skip open seats'

echo "ok   open-seat scoreboard rows are gone"
