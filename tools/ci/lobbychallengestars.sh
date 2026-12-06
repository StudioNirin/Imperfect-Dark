#!/bin/bash
# lobbychallengestars.sh - the online lobby shows your own Challenge stars.
#
# In the Game Lobby's Room window, under the settings block (whose rows end with
# "Mode: <challenge>"), each player sees their own Challenge / Challenge+ stars
# for the room's selected challenge: one icon per player-count tier, earned
# tiers coloured by their medal and the rest dim.
#
# The stars are this machine's save, looked up in the dataset the room plays
# from, so nothing crosses the wire. The challenge index and its dataset are
# published by the host as room rules - the lobby's Game dropdown is the host's,
# and a joining client's g_ChallengeMode is still 0 until the match's RULES
# step - and read back with ruleValueOf(). These pins hold that wiring: the
# host's emission, the client's lookup of both rules, the explicit-list medal
# and completion reads (so a Plus room reads the Plus records), the dialog alpha
# applied to earned stars, and the star quad itself (the offline list's star
# texture and UV).
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
NL=$ROOT/port/src/net/netlobby.c
NLM=$ROOT/port/src/netlobbymenu.c

fail() { echo "FAIL lobbychallengestars: $*"; exit 1; }

# The host publishes the dataset alongside the challenge index, so a client can
# read the index from the right record set.
grep -qF '\"challenge_mode\":%d' "$NL" \
	|| fail 'the host does not publish the challenge dataset as a room rule'

# The client reads both rules back, and looks the stars up in the dataset the
# room plays from - not the local g_ChallengeMode, which is still 0 in a lobby.
grep -qF 'ruleValueOf(room, "challenge")' "$NLM" \
	|| fail 'the lobby does not read the selected challenge from the room rules'
grep -qF 'ruleValueOf(room, "challenge_mode")' "$NLM" \
	|| fail 'the lobby does not read the challenge dataset from the room rules'
grep -qF 'plus ? g_MpChallengesPlus : g_MpChallenges' "$NLM" \
	|| fail 'the lobby does not choose the record set by the room dataset'
grep -qF 'challengeGetMedalIn(list, index, tier)' "$NLM" \
	|| fail 'the lobby does not read the medal for the star colour'
grep -qF 'challengeIsCompletedByAnyPlayerIn(list, index, tier)' "$NLM" \
	|| fail 'the lobby does not read whether a tier is earned'

# Earned stars must take the dialog alpha. Their RGB table ends in a zero alpha
# placeholder, and the environment alpha is what blends the quads, so passing a
# table entry through unchanged makes a completed star invisible.
grep -qF 'const u32 col = lobbyAlpha(basecolour, alpha);' "$NLM" \
	|| fail 'earned lobby stars do not use the dialog alpha'
if grep -qF 'const u32 col = done' "$NLM"; then
	fail 'earned lobby stars bypass the dialog alpha'
fi

# The star quads: the offline challenge list's star texture and UV, so the
# lobby's icons look like the ones the picker shows.
grep -qF 'g_TexGeneralConfigs[35]' "$NLM" \
	|| fail 'the lobby does not draw the star texture'
grep -qF '0x0160' "$NLM" \
	|| fail 'the lobby does not use the star UV'

# The line is drawn in the Game Lobby's Room window, under the settings block.
grep -qF 'lobbyChallengeStars(gdl, dialog, tx, &y, inner, alpha)' "$NLM" \
	|| fail 'the star line is not drawn from the Room window'
awk '/^static Gfx \*lobbyRoomWindow\(/{found=1} found && /lobbyChallengeStars\(gdl, dialog, tx, &y, inner, alpha\)/{ok=1} END{exit !ok}' "$NLM" \
	|| fail 'the star line is not drawn from inside lobbyRoomWindow'

echo "ok   lobby challenge-star wiring pinned"
