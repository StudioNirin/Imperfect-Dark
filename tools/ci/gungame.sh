#!/bin/bash
# gungame.sh - the Gun Game mode: its ladder, its progression hook, its win
# rule, its team mode and its netstate.
#
# The built-in ladder is a table in scenarios.c (the one place the weapon
# order lives); this gate pins its shape, the mode's registration, the kill
# hook and the match-over rule, and runs headless matches with simulants -
# one free-for-all, one with two teams - to prove the hand-out, the per-seat
# advance, and the shared team ladder.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

fail() { echo "gungame: $*"; exit 1; }
pass() { echo "gungame: ok - $*"; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/gungame-out}
SRC=$ROOT/src
PORT=$ROOT/port

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

# --- scenario plumbing -------------------------------------------------------
grep -q '#define MPSCENARIO_GUNGAME *10' "$SRC/include/constants.h" || fail 'missing scenario id 10'
grep -q '#define NUM_MPSCENARIOS *16' "$SRC/include/constants.h" || fail 'NUM_MPSCENARIOS not widened'
grep -q 'scenarios/gungame.inc' "$SRC/game/mplayer/scenarios.c" || fail 'gungame.inc not included'
grep -q 'gungameInitNames' "$SRC/game/mplayer/scenarios.c" || fail 'scenario name not patched'
grep -q 'MPSCENARIO_GUNGAME,' "$SRC/game/mplayer/scenarios.c" || fail 'missing from menu order'
[ -f "$SRC/game/mplayer/scenarios/gungame.inc" ] || fail 'gungame.inc missing'
grep -q 'struct scenariodata_gungame' "$SRC/include/types.h" || fail 'scenario state not added to the union'
pass 'scenario plumbing'

# --- the ladder --------------------------------------------------------------
INC=$SRC/game/mplayer/scenarios/gungame.inc
grep -qF '#define GUNGAME_MAX_RUNGS           33' "$SRC/include/constants.h" || fail 'GUNGAME_MAX_RUNGS not 33'
grep -qF 'MPSETUP_VERSION_GUNGAMELADDER 19' "$SRC/include/constants.h" || fail 'the setup format did not grow for the ladder tail'
grep -qF 'MPSETUP_VERSION_LADDER33 20' "$SRC/include/constants.h" || fail 'the setup format did not grow for the 33-rung tail'
grep -qF 'MPSETUP_VERSION_LADDER33' "$PORT/src/mpsetups.c" || fail 'the setup file does not read the tail at its version.s width'
grep -qF 'GUNGAMELADDER_VERSION   2' "$PORT/include/gungameladders.h" || fail 'the ladder store did not grow for the 33-rung rung'
grep -q 'GUNGAME_DEFAULT_RUNGS' "$SRC/game/mplayer/scenarios.c" || fail 'the built-in ladder is not in scenarios.c'
# The built-in ladder must END on the unarmed punch, start on the scoped
# Falcon 2, hold GUNGAME_MAX_RUNGS unique rows, carry the KL01313 at 32, and
# the live copy must be initialised from the same list so the two cannot
# drift. The editor must offer one row a rung.
python3 - "$SRC/game/mplayer/scenarios.c" "$INC" <<'PY'
import re, sys
src = open(sys.argv[1]).read()
inc = open(sys.argv[2]).read()
start = src.index("#define GUNGAME_DEFAULT_RUNGS")
end = src.index("static const u8 s_GunGameDefaultLadder")
rows = re.findall(r"X\((WEAPON_[A-Z0-9_]+)\)", src[start:end])
assert len(rows) == 33, f"the built-in ladder has {len(rows)} rungs, not 33"
assert rows[-1] == "WEAPON_UNARMED", f"last rung is {rows[-1]}, not the unarmed punch"
assert rows[0] == "WEAPON_FALCON2_SCOPE", f"first rung is {rows[0]}, not the scoped Falcon 2"
assert rows[31] == "WEAPON_KL01313", f"rung 32 is {rows[31]}, not the KL01313"
assert len(set(rows)) == 33, "the built-in ladder repeats a weapon"
assert "u8 g_GunGameLadder[GUNGAME_MAX_RUNGS] = {" in src, "the live ladder is not declaration-initialised"
assert src.count("GUNGAME_DEFAULT_RUNGS") >= 3, "the live copy does not come from the same list"
mstart = inc.index("struct menuitem g_GunGameLadderMenuItems[]")
mend = inc.index("};", mstart)
rungrows = inc[mstart:mend].count("menuhandlerMpGunGameRung,")
assert rungrows == 33, f"the editor has {rungrows} rung rows, not 33"
pstart = src.index("#define GUNGAME_PISTOL_RUNGS")
pend = src.index("static const u8 s_GunGamePistolLadder")
prows = re.findall(r"X\((WEAPON_[A-Z0-9_]+)\)", src[pstart:pend])
assert len(prows) == 11, f"the Pistol Game preset has {len(prows)} rungs, not 11"
assert prows[-1] == "WEAPON_UNARMED", f"the Pistol Game preset ends on {prows[-1]}"
assert prows[4] == "WEAPON_DY357LX", f"the Pistol Game preset's mid-point is {prows[4]}, not the DY357-LX"
assert prows[5] == "WEAPON_PHASER", f"the Pistol Game preset's rung 6 is {prows[5]}, not the Phaser"
assert len(set(prows)) == 11, "the Pistol Game preset repeats a weapon"
PY
grep -q 'static const u8 s_GunGameDefaultLadder' "$SRC/game/mplayer/scenarios.c" || fail 'the built-in ladder must be file-local'
grep -q 'void gungameLadderNormalize' "$SRC/game/mplayer/scenarios.c" || fail 'the ladder has no bounds keeper'
# The "Pistol Game" preset: its own table in scenarios.c, seeded by the store
# under that name, eleven rungs, the punch last, the DY357-LX at index 4 and
# the Phaser right after it.
grep -q 'GUNGAME_PISTOL_RUNGS' "$SRC/game/mplayer/scenarios.c" || fail 'the Pistol Game preset is not in scenarios.c'
grep -qF '"Pistol Game"' "$PORT/src/gungameladders.c" || fail 'the store does not seed the Pistol Game preset'
# The editor: the options page's row, the dialog, and the setup tail's two halves
grep -q 'menuhandlerMpGunGameLadderEdit' "$INC" || fail 'the options page does not open the ladder editor'
grep -q 'g_GunGameLadderMenuDialog' "$INC" || fail 'the ladder editor dialog is missing'
grep -q 'mpMenuTextGunGameRungLabel' "$INC" || fail 'the rung rows have no labels'
grep -q 'MPSETUP_VERSION_GUNGAMELADDER && g_MpSetup.scenario == MPSCENARIO_GUNGAME' "$SRC/game/mplayer/mplayer.c" \
	|| fail 'the setup block does not carry the ladder tail'
pass 'ladder'

# --- hand-out and progression -----------------------------------------------
grep -qF 'scenario == MPSCENARIO_GUNGAME' "$SRC/game/mplayer/scenarios.c" || fail 'gun game not in the fixed-loadout predicate'
grep -q 'mpScenarioHasFixedLoadout' "$SRC/game/mplayer/setup.c" || fail 'fixed loadout not wired to the Weapons tab'
grep -q 'mpScenarioHasFixedLoadout' "$SRC/game/setup.c" || fail 'fixed loadout not wired to floor pickups'
grep -q 'MPSCENARIO_GUNGAME' "$SRC/game/lv.c" || fail 'score limits not suppressed'
grep -q 'gungameMatchOver()' "$SRC/game/lv.c" || fail 'match end not polled'
grep -q 'gungameHandleKill' "$SRC/game/mpstats.c" || fail 'death hook not wired'
grep -q 'gungameHandleKill' "$INC" || fail 'death hook not implemented'
grep -q 'the death is' "$INC" || fail 'the kill rule is not stated in the mode'
! grep -q 'killfeedDeathWeapon' "$INC" || fail 'the kill rule still checks a weapon name (excludes gadget kills)'
grep -q 'gungameHandleSuicide' "$SRC/game/mpstats.c" || fail 'suicide hook not wired'
# The rung swap must lift the sim's unlimited-ammo flag for its ammo give:
# the give is a no-op under the flag, and a reload is refused while the new
# rung's pool stands at zero even under it - the sim would hold the gun and
# never fire it for the rest of its life (playtest, 2026-12-17). The spawn
# kit gets around the same quirk by giving before it sets the flag; a
# mid-life swap cannot, so the flag comes off for the give and back after.
awk '/void gungameEquipBot/,/^}/' "$INC" | grep -q 'flags &= ~BOTFLAG_UNLIMITEDAMMO' \
	|| fail 'the rung swap does not lift the unlimited-ammo flag for its give'
awk '/void gungameEquipBot/,/^}/' "$INC" | grep -q 'aibot->flags = flagsbefore' \
	|| fail 'the rung swap does not restore the unlimited-ammo flag'
grep -qF 'ggchr == gungameWinner()' "$SRC/game/mplayer/mplayer.c" || fail 'the winner is not ranked first'
grep -q 'MPSCENARIO_GUNGAME' "$SRC/game/player.c" || fail 'player spawn not armed by the ladder'
grep -q 'MPSCENARIO_GUNGAME' "$SRC/game/bot.c" || fail 'bot spawn not armed by the ladder'
grep -q 'BOTFLAG_UNLIMITEDAMMO' "$SRC/game/bot.c" || fail 'bots not given unlimited ammo'
grep -qF 'g_MpSetup.scenario == MPSCENARIO_GUNGAME' "$SRC/game/propobj.c" || fail 'players can pick up dropped guns in gun game'
grep -qF 'MPSCENARIO_GUNGAME || g_MpSetup.scenario == MPSCENARIO_PLASMATAG' "$SRC/game/bot.c" || fail 'simulants can pick up dropped guns in gun game'
grep -q 'MPSCENARIO_GUNGAME' "$SRC/game/bondgun.c" || fail 'no ammo top-up tick'
grep -q 'MPSCENARIO_GUNGAME' "$SRC/game/mplayer/mplayer.c" || fail 'ranking tie-break not wired'
# The score and the ranking read the ladder by chr index, through the
# conversion the rankings' config slot needs (func0f18d0e8): read straight, a
# simulant's score asks a config slot no kill ever touched and stays zero
# whatever the match did (the bug this pins, F3 playtest 2026-12-17).
awk '/void gungameCalculatePlayerScore/,/^}/' "$INC" | grep -q 'func0f18d0e8' \
	|| fail 'the score callback does not convert the config slot to a chr index'
awk '/Gun Game: the ladder level decides/,/0x80000000u/' "$SRC/game/mplayer/mplayer.c" | grep -q 'func0f18d0e8' \
	|| fail 'the ranking does not convert the config slot to a chr index'
pass 'hand-out and progression'

# --- team mode -----------------------------------------------------------------
# Teams are the mode's equal-opposite, not its contradiction: the team is one
# ladder whose rung costs the average team size rounded up, only enemy kills
# score, and a suicide or team kill costs one point (which costs a rung only
# across a breakpoint). The forced teams-off is gone.
! grep -qF '&= ~MPOPTION_TEAMSENABLED' "$INC" || fail 'Gun Game still forces teams off'
grep -q 'gungameTeamsOn(void)' "$INC" || fail 'the mode does not read the team option'
grep -q 'gungameKillsFor(s32 members, s32 teams)' "$INC" || fail 'the rung cost is not the rounded-up average'
grep -q 'gungameTeamCostPoint' "$INC" || fail 'the point penalty is not implemented'
grep -q 'gungameEquipTeam(team, newlevel)' "$INC" || fail 'the team does not move guns together'
# The team board counts the team's points once (summing the callback over
# members would multiply them), and the winner's team ranks first.
grep -q 'gungameTeamPoints(teamnum)' "$SRC/game/mplayer/mplayer.c" \
	|| fail 'the team board does not count the team points once'
grep -q 'MPSCENARIO_GUNGAME && (g_MpSetup.options & MPOPTION_TEAMSENABLED)' "$SRC/game/mplayer/mplayer.c" \
	|| fail 'the team-score special case does not check the team option'
grep -q 's32 gungameTeamPoints(s32 teamnum);' "$SRC/include/game/mplayer/scenarios.h" \
	|| fail 'gungameTeamPoints is not declared'
# The boot's debug aid the headless team run below drives.
grep -qF -- '--mp-teams' "$PORT/src/pdmain.c" || fail '--mp-teams is not registered'
pass 'team mode'

# --- netplay -----------------------------------------------------------------
NS=$PORT/src/net/netscen.c
grep -q '#define GG_LEVEL' "$NS" || fail 'NETSCEN overlay not defined'
grep -q 'GG_WINNER + 1 <= NETSCEN_SIZE' "$NS" || fail 'NETSCEN fit assert not extended'
# With teams on the rung crosses in the per-seat level bytes (all members read
# the same number) and the scoreboard's points cross beside the winner.
grep -q '#define GG_TPOINTS' "$NS" || fail 'the team points do not cross in NETSCEN'
grep -q 'GG_TPOINTS + MAX_TEAMS \* 2 <= NETSCEN_SIZE' "$NS" || fail 'the team points are not pinned by the fit assert'
grep -q 'g_GunGameNetPoints\[i\] = (s16)get16(b + GG_TPOINTS' "$NS" || fail 'the client never reads the team points'
[ "$(grep -c 'MPSCENARIO_GUNGAME' "$NS")" -ge 2 ] || fail 'NETSCEN host/client cases missing'
grep -q 'Gun Game: u8 level\[92\]' "$PORT/include/net/netproto.h" || fail 'netproto.h does not document the overlay'
grep -q 's16 teampoints\[8\]' "$PORT/include/net/netproto.h" || fail 'netproto.h does not document the team points'
# The ladder crosses in RULES (protocol 54), by weapon id: written by the host,
# read and validated by the client, applied and normalised at the scenario
grep -qF '#define NET_PROTOCOL_VERSION 59' "$PORT/include/net/netproto.h" || fail 'the protocol was not bumped for the ladder'
NR=$PORT/src/net/netrules.c
grep -qF 'g_GunGameLadder[i]' "$NR" || fail 'RULES does not carry the ladder'
grep -qF 's_NetRules.hasladder' "$NR" || fail 'RULES does not read the ladder'
grep -q 'the host.s Gun Game ladder' "$NR" || fail 'the applied ladder is not logged'
# The saved ladders' store, read at startup and self-tested under its flag
[ -f "$PORT/src/gungameladders.c" ] || fail 'the ladders store is missing'
grep -qF 'mpGunGameLaddersInit()' "$PORT/src/main.c" || fail 'the ladders store is not read at startup'
pass 'netplay'

# --- the self-test ------------------------------------------------------------
[ -f "$SRC/game/mplayer/scenarios/gungame.inc" ] || fail 'gungame.inc missing'
grep -q 'gungameSelfTest' "$SRC/game/mplayer/scenarios/gungame.inc" || fail 'self-test not implemented'
grep -qF -- '--test-gungame' "$PORT/src/main.c" || fail '--test-gungame flag not registered'
grep -qF 'gungameSelfTest()' "$PORT/src/main.c" || fail 'self-test not called at boot'

# --- headless -----------------------------------------------------------------
rm -rf "$OUT"; mkdir -p "$OUT"

run_mode() {
	mkdir -p "$OUT/s$1"
	( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 300 "$BIN" \
		--savedir "$OUT/s$1" --skip-intro --no-sound --boot-stage 0x32 \
		--mpsims 4 --mp-scenario "$1" --rng-seed 11 --bot-weapon-trace \
		--exit-frame 1800 ) > "$OUT/s$1/log" 2>&1 \
		|| fail "scenario $1 crashed"
	grep -q "exit-frame 1800 reached" "$OUT/s$1/log" || fail "scenario $1 did not finish"
}

# the test's verdict: at least 70 checks ran (the 32-rung built-in ladder
# alone accounts for 66, the editor checks for 7)
( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/test" --skip-intro --no-sound --test-gungame --exit-frame 120 \
	> "$OUT/test-log" 2>&1 )
grep -q "gungame test: all" "$OUT/test-log" || fail "self-test never reported"
COUNT=$(grep -oE "gungame test: all [0-9]+ checks" "$OUT/test-log" | grep -oE "[0-9]+")
if [ "${COUNT:-0}" -lt 70 ]; then
	echo "gungame: $COUNT checks ran, expected at least 70"
	exit 1
fi
pass 'self-test'

# headless: 4 sims, all start on the first rung (WEAPON_FALCON2_SCOPE = 4)
run_mode 10
grep -q "bot: kit scenario 10 chrnum 0 weapon 4 flags 1" "$OUT/s10/log" \
	|| fail "a simulant did not start on the scoped Falcon 2 with the unlimited-ammo flag"
# a kill advances exactly one rung: the ladder is now at 1 (weapon 5)
grep -qE "gungame: advance chr [0-9]+ 0 -> 1 \(weapon 145\)" "$OUT/s10/log" \
	|| fail "a kill did not advance the seat one rung to the Plasma Pistol"
grep -qE "gungame: bot equip chrnum [0-9]+ -> 1 weapon 145" "$OUT/s10/log" \
	|| fail "a sim did not swap to the next gun in hand mid-match"
pass 'headless: 4 sims, hand-out and advance'

# headless teams: 6 sims and the boot's player make 7 seats dealt over two
# teams, so a rung costs ceil(7/2) = 4 team kills. --fixed-step: the sim AI's
# frame pacing is the clock's otherwise, and the kills land at different
# frames run to run without it (juggernaut.sh's lesson). The 5400 frames are
# deterministic, but how fast the box renders them is not: 300 s ended one
# clean run mid-match (SIGTERM's shutdown, no fault) on a loaded machine, so
# the room is 600.
mkdir -p "$OUT/team"
( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 600 "$BIN" \
	--savedir "$OUT/team" --skip-intro --no-sound --boot-stage 0x32 \
	--mpsims 6 --mp-teams 2 --mp-scenario 10 --rng-seed 11 --fixed-step \
	--exit-frame 5400 ) > "$OUT/team-log" 2>&1 \
	|| fail 'the team match crashed'
grep -q "exit-frame 5400 reached" "$OUT/team-log" || fail 'the team match did not finish'
grep -q -- "--mp-teams 2: team play on" "$OUT/team-log" || fail 'the team boot did not deal the teams'
grep -qE 'gungame: team [0-9]+ \+1 \([0-9]+ pts, level [0-9]+\) chr [0-9]+' "$OUT/team-log" \
	|| fail 'no enemy kill scored a point for its team'
grep -qE 'gungame: team [0-9]+ level 0 -> 1 \(weapon 145\)' "$OUT/team-log" \
	|| fail 'no team climbed to the second rung on four team kills'
grep -qE 'gungame: bot equip chrnum [0-9]+ -> 1 weapon 145' "$OUT/team-log" \
	|| fail 'a team member did not swap gun with its team'
# The per-seat ladder stays home when teams are on.
! grep -qE 'gungame: advance chr' "$OUT/team-log" \
	|| fail 'the free-for-all ladder advanced a seat during a team match'
# ceil(7/2) = 4, both ways: the climb happened on the fourth kill exactly.
grep -qE 'gungame: team [0-9]+ \+1 \(4 pts, level 1\)' "$OUT/team-log" \
	|| fail 'a rung cost more than the average team size rounded up'
! grep -qE 'gungame: team [0-9]+ \+1 \(3 pts, level 1\)' "$OUT/team-log" \
	|| fail 'a rung cost fewer than the average team size rounded up'
pass 'headless: teams share one ladder and score by kill'

# --- netplay: the ladder crosses in RULES --------------------------------------
# Protocol 54 carries the host's ladder by weapon id; the client applies it and
# says so. A loopback host and client on scenario 10, the client's log the
# judge - the same shape vip.sh's loopback is.
status=0
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0
INI='[Mod]\nLoadModels=0\nXblaMeshes=0\nStartArmed=1\n'
NPORT=${NPORT:-27981}

gg_game() {
	local label=$1 t=$2; shift 2
	local save=$OUT/save-$label
	rm -rf "$save"; mkdir -p "$save"
	printf '%b' "$INI" > "$save/pd.ini"
	cd "$BUILD" || exit 2
	exec timeout -k 5 "$t" stdbuf -oL -eL "$BIN" --savedir "$save" --skip-intro --no-sound "$@" > "$OUT/$label.log" 2>&1
}

gg_waitfor() {
	local log=$1 pattern=$2 n=$3
	while [ "$n" -gt 0 ]; do
		grep -q -- "$pattern" "$log" 2>/dev/null && return 0
		sleep 1; n=$((n - 1))
	done
	return 1
}

GH=$OUT/host.log; GC=$OUT/client.log
gg_game host 200 --host "$NPORT" --net-test-host 1 --net-test-end-frame 720 --rng-seed 7 \
	--net-test-scenario 10 --net-test-sims 4 &
host=$!
gg_waitfor "$GH" "net: hosting on UDP port" 90 || { fail "host did not start"; kill -TERM "$host"; wait "$host" 2>/dev/null; exit 2; }
gg_game client 190 --connect "127.0.0.1:$NPORT" --net-test-join &
client=$!
gg_waitfor "$GC" "net: match 1: GO" 150 || fail "client never got GO"
gg_waitfor "$GH" "net: match 1 ended; scores and awards sent" 120 || fail "host never ended the match"
sleep 2
for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)" 2>/dev/null); do
	tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-" && kill -TERM "$p" 2>/dev/null
done
wait "$host" 2>/dev/null
wait "$client" 2>/dev/null

grep -q 'the host.s Gun Game ladder, 33 rungs' "$GC" \
	|| fail "the client never took the host's ladder from RULES"
pass 'netplay: the ladder crosses in RULES'

# --- netplay: the team match boots and the block crosses -----------------------
# A loopback pair dealt over two teams. The client's own scoreboard number is
# the mirrored team points (GG_TPOINTS), and its gun changes ride the shared
# level bytes; what this run can prove on its clock is that a team Gun Game
# match boots, ends and reports no fatal on either side, ladder included.
TNPORT=$((NPORT + 1))
gg_game thost 200 --host "$TNPORT" --net-test-host 1 --net-test-end-frame 720 --rng-seed 7 \
	--net-test-scenario 10 --net-test-teams 2 --net-test-sims 4 &
thost=$!
gg_waitfor "$OUT/thost.log" "net: hosting on UDP port" 90 || { fail "the team host did not start"; kill -TERM "$thost"; wait "$thost" 2>/dev/null; exit 2; }
gg_game tclient 190 --connect "127.0.0.1:$TNPORT" --net-test-join &
tclient=$!
gg_waitfor "$OUT/tclient.log" "net: match 1: GO" 150 || fail "the team client never got GO"
gg_waitfor "$OUT/thost.log" "net: match 1 ended; scores and awards sent" 120 || fail "the team host never ended the match"
sleep 2
for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)" 2>/dev/null); do
	tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-" && kill -TERM "$p" 2>/dev/null
done
wait "$thost" 2>/dev/null
wait "$tclient" 2>/dev/null

grep -q -- 'scenario 10, teams on' "$OUT/thost.log" || fail 'the team host did not boot with teams on'
grep -q 'the host.s Gun Game ladder, 33 rungs' "$OUT/tclient.log" \
	|| fail 'the team client never took the host ladder from RULES'
! grep -q FATAL "$OUT/tclient.log" || fail 'the team client hit a fatal error'
! grep -q FATAL "$OUT/thost.log" || fail 'the team host hit a fatal error'
pass 'netplay: a team match boots and crosses'

echo "gungame: all checks passed"
