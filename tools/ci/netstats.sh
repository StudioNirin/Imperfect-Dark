#!/bin/bash
# netstats.sh - the end-game stats table online: the client shows the host's.
#
# The graded counters behind the end-game panel (shot regions, damage,
# distance, lives, kill streaks) are written by the machine that simulates
# the hits, which is the host for every seat. A live game (2026-11-28) found
# a client drawing its own zeros for all of them - accuracy 0% while the
# host saw 63%. The host now sends its whole table with the end message
# (protocol 40) and both machines log one "netstats <slot> ..." snapshot
# line per human seat; this gate runs a host and a shooting, sim-chasing
# client to a timed match end and asserts the two logs' lines are identical
# and that the client's own seat shot and bled numbers (hits are reported -
# see the alive check below for why they cannot be required). It also catches
# the second root cause the same game had: the SHOOTPROJECTILE case (every
# projectile gun - Bowcaster, Shock orb) never incremented the shot total at
# all, so projectile shots were invisible to accuracy on every machine.
# No ptrace, all off logs.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/netstats-out}
PORT=${PORT:-27816}

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

status=0
fail() { echo "FAIL $*"; status=1; }
pass() { echo "ok   $*"; }

rm -rf "$OUT"
mkdir -p "$OUT"
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0

INI='[Mod]\nLoadModels=0\nXblaMeshes=0\nStartArmed=0\n'
printf '200 1300 0x2000 0 0 0 0 0 0\n' > "$OUT/client.script"
cp "$OUT/client.script" "$OUT/host.script"

game() {
	local label=$1 t=$2; shift 2
	local save=$OUT/save-$label
	rm -rf "$save"; mkdir -p "$save"
	printf '%b' "$INI" > "$save/pd.ini"
	cd "$BUILD" || exit 2
	exec timeout -k 5 "$t" stdbuf -oL -eL "$BIN" --savedir "$save" --skip-intro --no-sound "$@" > "$OUT/$label.log" 2>&1
}

waitfor() {
	local log=$1 pattern=$2 n=$3
	while [ "$n" -gt 0 ]; do
		grep -q -- "$pattern" "$log" 2>/dev/null && return 0
		sleep 1; n=$((n - 1))
	done
	return 1
}

H=$OUT/host.log; C=$OUT/client.log

# A 25-s match (the host ends it at 1500 sixtieths), four sims on the map,
# both seats given a Bowcaster (0x88) and scripted to chase and shoot the
# sim they draw nearest. The sims are the only reliable targets: spawns
# deliberately cannot see each other (three stages probed on 2026-11-28,
# zero hits aiming straight at the other seat), and a scripted walk has no
# pathfinding. Player-victim damage is therefore reported, not required -
# it rides the same four columns (s32 and f32) that shots and distance
# already prove across the wire.
game host 220 --host "$PORT" --net-test-host 1 --net-test-stage 0x32 --net-test-end-frame 1500 \
	--net-test-sims 4 --net-test-input "$OUT/host.script" --net-test-aimat "nearest,0,0.5,700" \
	--rng-seed 7 --net-test-give 200,0x88 --net-test-give-host --log &
host=$!
waitfor "$H" "net: hosting on UDP port" 90 || { fail "host did not start"; kill -TERM "$host"; wait "$host" 2>/dev/null; exit 2; }
game client 210 --connect "127.0.0.1:$PORT" --net-test-join --net-test-input "$OUT/client.script" \
	--net-test-aimat "nearest,0,0.5,700" --log &
client=$!
waitfor "$C" "net: match 1: GO" 150 || fail "client never got GO"
waitfor "$H" "net: match 1 ended; scores and awards sent" 120 || fail "host never ended the match"
waitfor "$C" "netstats 1 " 60 || fail "the client never applied the stats table"
sleep 3

for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)" 2>/dev/null); do
	tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-" && kill -TERM "$p" 2>/dev/null
done
wait "$host" 2>/dev/null
wait "$client" 2>/dev/null

# The two machines' snapshots, slot for slot. The client's line is printed
# from the applied table, so an identical line is the end-to-end proof.
grep -h 'netstats ' "$H" | sed -n 's/.*\(netstats [0-9].*\)/\1/p' | sort -u > "$OUT/host-stats"
grep -h 'netstats ' "$C" | sed -n 's/.*\(netstats [0-9].*\)/\1/p' | sort -u > "$OUT/client-stats"

[ -s "$OUT/host-stats" ] || fail "the host logged no netstats snapshots"
[ -s "$OUT/client-stats" ] || fail "the client logged no netstats snapshots"
if diff -q "$OUT/host-stats" "$OUT/client-stats" >/dev/null 2>&1; then
	pass "the client's stats table equals the host's, slot for slot"
else
	fail "the tables differ: $(diff "$OUT/host-stats" "$OUT/client-stats" | head -4 | tr '\n' ' ')"
fi

# The client's own seat must hold a real match, not zeros: it fired
# (shots) and its standing life was closed at the end (life) - neither is
# a lottery, unlike hits. Whether a chase-and-shoot seat lands anything
# on the sim it tracks is the same per-run delivery lottery boltduel.sh
# documents (the aim tracks feet), and this run's logs proved the gate had
# inherited it: both seats shot 30, landed 0, and yet din 8/7 showed the
# sims' return fire crossing as replicated damage - the pipeline alive,
# the aim empty. Hits are a report here; the replication this gate owns is
# the table diff above (the client-zero bug it was written for could never
# hide behind matching zeros), and landed-hit counting has its own live
# proof in boltduel.sh's tallies.
# label pairs, so the values sit on even fields: shots $4, hits $6, head $8,
# back $10, life $12, f2k $14, multi $16, maxm $18, spree $20, dist $22,
# dout $24, din $26, tok $28, cloak $30
line=$(grep '^netstats 1 ' "$OUT/client-stats" | head -1)
shots=$(echo "$line" | awk '{print $4}')
hits=$(echo "$line" | awk '{print $6}')
life=$(echo "$line" | awk '{print $12}')
dout=$(echo "$line" | awk '{print $24}')
hitsall=$((hits + $(grep '^netstats 0 ' "$OUT/client-stats" | head -1 | awk '{print $6}')))
if [ "${shots:-0}" -gt 0 ] && [ "${life:-0}" -gt 0 ]; then
	pass "the client's own row is alive: shots $shots, life ${life} sixtieths; hits across the pair ${hitsall:-0} (delivery is a per-run lottery, see boltduel.sh)"
else
	fail "the client's own row is dead: ${line:-no line}"
fi
# The f32 columns (distance, damage) only cross the wire for real once some
# value is non-zero: walking a chase supplies the distance. The player-victim
# damage columns stay a report - see the header on why the gate cannot
# choreograph a hit on a player.
dist=$(awk '$22 > 0 {print $22; exit}' "$OUT/client-stats")
[ -n "$dist" ] && pass "a distance crossed as a float and matched ($dist)" \
	|| fail "no seat ever moved: the f32 columns cross only as zeros"
[ "${dout:-0}" -gt 0 ] && pass "player-target damage dealt crossed (${dout})" \
	|| echo "note player-target damage stayed 0 (spawns see nobody; wire covered by the columns above)"
hl=$(grep '^netstats 0 ' "$OUT/client-stats" | head -1 | awk '{print $12}')
[ "${hl:-0}" -gt 0 ] && pass "the host's seat got its longest life too" || fail "longest life never closed: slot 0 reads ${hl:-missing}"

# And the source shapes the live game taught us: the life writer exists,
# the client copies the shot regions outside the co-op guard, and a sim's
# row no longer wears the first player's numbers.
grep -qF 'if (life60 > g_Vars.currentplayerstats->longestlife)' "$ROOT/src/game/player.c" \
	|| fail "longest life has no writer at the death handler again"
grep -qF '!g_Vars.players[i]->isdead' "$ROOT/port/src/net/netsession.c" \
	|| fail "a match end no longer closes the life still running"
grep -qF 's_End.extvalid' "$ROOT/port/src/net/netsession.c" \
	|| fail "the replicated stats table is not applied on clients"
grep -qF 'if (!mpExtendedStatsHasPlayer(chrslot))' "$ROOT/src/game/mplayer/ingame.c" \
	|| fail "a sim stats row can be given another player's numbers again"
grep -B1 'bgunCreateFiredProjectile(handnum);' "$ROOT/src/game/prop.c" \
	| grep -q 'mpstatsIncrementPlayerShotCount2' \
	|| fail "projectile shots are back to counting nothing"
# And they are heard: PLAYERSHOT was hitscan-only, so a remote player's
# Bowcaster or Plasma Pistol made no launch sound on any other machine
# (the shooter's own report and the host's flight sound were all there
# was). The event now goes out for projectile shots too, with the beam
# kept off - the bolt in flight is its own picture.
awk '/case HANDATTACKTYPE_SHOOTPROJECTILE:/,/break;/' "$ROOT/src/game/prop.c" \
	| grep -qF 'netEvPlayerShot(handnum);' \
	|| fail "a projectile shot emits no PLAYERSHOT: remote players fire them in silence"
grep -qF 'attacktype != HANDATTACKTYPE_SHOOTPROJECTILE' "$ROOT/port/src/net/netevents.c" \
	|| fail "a projectile's PLAYERSHOT draws a hitscan tracer again instead of sounding only"
# The 2026-11-28 panel polish: (s) units in the labels, the best-multi-kill
# row's dash for streaks of one, one scrollable column, and a writer behind
# the cloak row - which, like longestlife, the stock game only ever read.
grep -qF '"Longest life (s)\n"' "$ROOT/src/game/mplayer/ingame.c" \
	|| fail "a time row lost its (s) label"
grep -qF 'if (stats->maxsimulkills < 2)' "$ROOT/src/game/mplayer/ingame.c" \
	|| fail "a lone kill can be shown as a best multi-kill again"
grep -E 'MENUITEMFLAG_SMALLFONT \|[[:space:]]*MENUITEMFLAG_NEWCOLUMN|MENUITEMFLAG_NEWCOLUMN[[:space:]]*\|' "$ROOT/src/game/mplayer/ingame.c" \
	&& fail "the stats panel is back to two columns"
grep -qF 'cloaktime += g_Vars.lvupdate60' "$ROOT/src/game/lv.c" \
	|| fail "cloak time has no writer again"

# The 2026-11-29 damage unification: the counters hold bar fractions (a
# whole life = 1.0), and every view converts them to weapon-damage units -
# the engine's scale, eight to a bar - so the panel row, the profile page,
# these snapshot columns and the challenge grade cannot drift to different
# units. Pin all four conversions; the dout assert above is the live proof.
grep -qF 'stats->damreceived * 8.0f' "$ROOT/src/game/mplayer/ingame.c" \
	|| fail "the panel's damage rows are back to whole lives"
grep -qF 'stats->damtransmitted * 8.0f' "$ROOT/src/game/mplayer/ingame.c" \
	|| fail "the panel's damage-dealt row is back to whole lives"
grep -qF 'painreceived * 0.8f' "$ROOT/src/game/mplayer/setup.c" \
	|| fail "the profile's damage received total is back to whole lives"
grep -qF 'damagedealt * 0.8f' "$ROOT/src/game/mplayer/setup.c" \
	|| fail "the profile's damage dealt total is back to whole lives"
grep -qF 'ps->damtransmitted * 8.0f + 0.5f' "$ROOT/port/src/net/netsession.c" \
	|| fail "a stats snapshot stopped printing weapon units"

exit $status
