#!/bin/bash
# netloadouttest.sh - Loadout mode online: does the host's two chosen guns
# reach the client before stage load, and do both machines hand out the same
# kit to their local player? A loopback host pair plays a short match with
# Start Armed = Loadout, and the spawn log lines from both machines are
# compared. No ptrace: the match ends on a frame schedule and every assertion
# is off the logs.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/netloadout-out}
PORT=${PORT:-27760}

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

status=0
fail() { echo "FAIL $*"; status=1; }
pass() { echo "ok   $*"; }

rm -rf "$OUT"
mkdir -p "$OUT"
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0

# Both machines use the same Loadout config. The host's SYNC keys carry the
# chosen rows to the client, so even if the client's ini differed the match
# should use the host's.
# Loadout guns come from the first two weapon slots (the "1:" and "2:"
# dropdowns), which --mp-weapons sets on the host and RULES carries to the
# client. Rows 7 (DY357 Magnum) and 4 (Magsec 4) are the chosen pair.
INI='[Mod]\nLoadModels=0\nXblaMeshes=0\nStartArmed=3\n'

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

# A Combat match with one client and no sims, so the only spawn line on each
# machine is its own player. Both players must get the two configured guns.
game host 200 --host "$PORT" --net-test-host 1 --net-test-end-frame 720 --rng-seed 7 --mp-weapons 7,4,9,9,9,9 &
host=$!
waitfor "$H" "net: hosting on UDP port" 90 || { fail "host did not start"; kill -TERM "$host"; wait "$host" 2>/dev/null; exit 2; }
game client 190 --connect "127.0.0.1:$PORT" --net-test-join &
client=$!
waitfor "$C" "net: match 1: GO" 150 || fail "client never got GO"
waitfor "$H" "net: match 1 ended; scores and awards sent" 120 || fail "host never ended the match"
sleep 2

# Stop both before reading the logs.
for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)" 2>/dev/null); do
	tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-" && kill -TERM "$p" 2>/dev/null
done
wait "$host" 2>/dev/null
wait "$client" 2>/dev/null

grep -q 'net: hosting on UDP port' "$H" && pass 'host started'
grep -q 'net: match 1: GO' "$C" && pass 'client joined and got GO'

# The protocol must match for the match to run at all.
! grep -q 'protocol.*differs\|NETREFUSE_PROTOCOL' "$H" "$C" || fail 'a peer was refused on protocol - Loadout keys did not travel'

# Check both machines see the Loadout spawn with the configured rows. Rows
# 18 (Shotgun) and 1 (Falcon 2) in the stock table; both machines must agree.
hostline=$(grep 'net: loadout spawn seat' "$H" | head -1)
clientline=$(grep 'net: loadout spawn seat' "$C" | head -1)
[ -n "$hostline" ] || fail "host's player did not spawn with the Loadout pair"
[ -n "$clientline" ] || fail "client's player did not spawn with the Loadout pair"
hpair=$(echo "$hostline" | sed -n 's/.* guns \([0-9]* [0-9]*\).*/\1/p')
cpair=$(echo "$clientline" | sed -n 's/.* guns \([0-9]* [0-9]*\).*/\1/p')
# The log prints weapon numbers, not rows: row 7 names WEAPON_DY357MAGNUM (8)
# and row 4 names WEAPON_MAGSEC4 (5).
[ "$hpair" = "8 5" ] || fail "host's pair is $hpair, want 8 5 (Magnum, Magsec)"
[ "$cpair" = "8 5" ] || fail "client's pair is $cpair, want 8 5 (Magnum, Magsec)"
pass 'both machines hand out the same two Loadout guns (Magnum, Magsec)'

# Neither kit gun lies on the arena floor either: every marker whose slot
# names one drops its pickup, and the crate stacked beside that spot loses
# its load with it (setup.c's mpKitHandsOutGun, printed per record as the
# stage is built). The arena wraps its sixteen locations over six slots, so
# the pair claims three spots each, pickup and crate: twelve culled records.
# The host and the client build their props from the same rules, so their
# culled lists must match line for line.
for m in host client; do
	for gun in 8 5; do
		grep -qF "setup: kit gun $gun floor pickup at spot" "$OUT/$m.log" || fail "the $m still places a floor pickup for kit gun $gun"
		grep -qF "setup: kit gun $gun crate at spot" "$OUT/$m.log" || fail "the $m still places the crate beside kit gun $gun's spot"
	done
done
culled=$(grep -oE 'setup: kit gun .*' "$H" | sort -u)
[ "$(printf '%s\n' "$culled" | wc -l)" -ge 12 ] || fail "the host culled only $(printf '%s\n' "$culled" | wc -l) kit records across the arena, want the pair's twelve"
diff <(printf '%s\n' "$culled") <(grep -oE 'setup: kit gun .*' "$C" | sort -u) > /dev/null \
	|| fail "the client culled a different set of kit records from the host"
pass 'the kit guns and their crates are culled from the map on both machines, alike'

# --- A two-pool gun as the Loadout kit ---
# The bug this catches is the one a selftest could not see: a Shock Rifle given
# at spawn came with its beam cells and no orbs, because the spawn hand-out read
# only the gun's first ammo pool. The arena's own row has named the orb pool for
# as long as the gun existed; nothing at spawn looked at it. Row 83 is
# MPWEAPON_SHOCKRIFLE (mplayer.c's /*0x53*/ row), and the spawn line reports the
# two reserves, so the assertion is on the numbers the player actually holds.
SH=$OUT/shock-host.log; SC=$OUT/shock-client.log
game shock-host 200 --host "$((PORT + 2))" --net-test-host 1 --net-test-end-frame 720 --rng-seed 7 \
	--mp-weapons 83,9,9,9,9,9 &
shockhost=$!
waitfor "$SH" "net: hosting on UDP port" 90 || { fail "Shock Rifle host did not start"; kill -TERM "$shockhost"; wait "$shockhost" 2>/dev/null; exit 2; }
game shock-client 190 --connect "127.0.0.1:$((PORT + 2))" --net-test-join &
shockclient=$!
waitfor "$SH" "net: loadout spawn seat" 150 || fail "no Shock Rifle loadout spawn on the host"
waitfor "$SC" "net: loadout spawn seat" 150 || fail "no Shock Rifle loadout spawn on the client"
waitfor "$SH" "net: match 1 ended; scores and awards sent" 120 || fail "Shock Rifle match never ended"
sleep 2

for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)" 2>/dev/null); do
	tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-" && kill -TERM "$p" 2>/dev/null
done
wait "$shockhost" 2>/dev/null
wait "$shockclient" 2>/dev/null

grep -qF '/*0x53*/ { WEAPON_SHOCKRIFLE' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "row 0x53 is no longer the Shock Rifle's, so this gate's --mp-weapons 83 names another gun"

for log in "$SH" "$SC"; do
	line=$(grep 'net: loadout spawn seat' "$log" | head -1)
	ammo=$(echo "$line" | sed -n 's/.* ammo \([0-9]* [0-9]*\).*/\1/p')
	# 100 cells, 20 orbs: both pools at their carrying capacity, which is what
	# a Loadout kit means (invitems.c's invammo_shockrifle and invammo_shockorb).
	[ "$ammo" = "100 20" ] || fail "a Shock Rifle loadout spawn holds ammo '${ammo:-none}', want 100 cells and 20 orbs in $(basename "$log"): $line"
done
pass 'a Shock Rifle given at spawn arrives with orbs as well as cells, on both machines'

# --- Close Encounters online: survivors get the configured pair, infected get fists ---
# The role is rolled by the host; both machines must hand a survivor the same
# two guns, and an infected seat must never get the loadout (fists only).
ZH=$OUT/zh-host.log; ZC=$OUT/zh-client.log
game zh-host 200 --host "$((PORT + 1))" --net-test-host 1 --net-test-end-frame 720 --rng-seed 7 \
	--net-test-scenario 9 --net-test-sims 4 --mp-weapons 9,9,9,9,9,9 &
zh=$!
waitfor "$ZH" "net: hosting on UDP port" 90 || { fail "close encounters host did not start"; kill -TERM "$zh"; wait "$zh" 2>/dev/null; exit 2; }
game zh-client 190 --connect "127.0.0.1:$((PORT + 1))" --net-test-join &
zc=$!
waitfor "$ZC" "net: match 1: GO" 150 || fail "close encounters client never got GO"
waitfor "$ZH" "net: match 1 ended; scores and awards sent" 120 || fail "close encounters host never ended the match"
sleep 2

for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)" 2>/dev/null); do
	tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-" && kill -TERM "$p" 2>/dev/null
done
wait "$zh" 2>/dev/null
wait "$zc" 2>/dev/null

# At least one survivor on each machine gets the configured pair.
# Close Encounters seeds its first two weapon slots with the stock survivor pair:
# DB Shotgun (140) and Falcon 2 Scope (4), the order the Weapons page shows them.
grep -q 'net: closeencounters survivor loadout seat .* guns 140 4' "$ZH" || fail "no close encounters survivor on the host got the default pair: $(grep -i 'survivor loadout' "$ZH" | head -2)"
grep -q 'net: closeencounters survivor loadout seat .* guns 140 4' "$ZC" || fail "no close encounters survivor on the client got the default pair: $(grep -i 'survivor loadout' "$ZC" | head -2)"
pass 'close encounters survivors get the configured pair on both machines'

# And the kit stays in the survivors' hands: the seeded pair's floor pickups
# and the crates beside their spots are culled at load on both machines, the
# same rule Loadout runs (setup.c). Slots 3-6 hold nothing in this mode, so
# every crate the arena stacks lands beside the pair's spots.
for m in zh-host zh-client; do
	for gun in 140 4; do
		grep -qF "setup: kit gun $gun floor pickup at spot" "$OUT/$m.log" || fail "the close encounters $m still places survivor gun $gun on the floor"
		grep -qF "setup: kit gun $gun crate at spot" "$OUT/$m.log" || fail "the close encounters $m still places survivor gun $gun's ammunition"
	done
done
pass 'the survivors' guns and their ammunition are culled from the map on both machines'

# The infected must not be handed a gun: player.c's infected branch returns
# with fists before the survivor log line, so an infected seat has no loadout
# spawn line. Source pin the guard so a regression cannot hand them weapons.
grep -qF 'if (closeEncountersSeatIsInfected(g_Vars.currentplayernum)) {' "$ROOT/src/game/player.c" \
	|| fail 'infected players are not given fists'
grep -qF 'if (!closeEncountersIsInfected(chr)) {' "$ROOT/src/game/bot.c" \
	|| fail 'infected simulants are not given fists'
grep -qF 'closeEncountersSeatIsInfected(g_Vars.currentplayernum)' "$ROOT/src/game/propobj.c" \
	|| fail 'infected players are not blocked from weapon pickups'
pass 'infected players and sims get fists and no pickups'

# --- Dodge This online: the DMR reaches both machines with one bullet, and
# kills granted on the host bank bullets on the client ---
DH=$OUT/dh-host.log; DC=$OUT/dh-client.log
game dh-host 200 --host "$((PORT + 3))" --net-test-host 1 --net-test-end-frame 1500 --rng-seed 7 \
	--net-test-scenario 11 --net-test-sims 2 --net-test-givekills 1,600,2 &
dh=$!
waitfor "$DH" "net: hosting on UDP port" 90 || { fail "dodge this host did not start"; kill -TERM "$dh"; wait "$dh" 2>/dev/null; exit 2; }
game dh-client 190 --connect "127.0.0.1:$((PORT + 3))" --net-test-join &
dc=$!
waitfor "$DC" "net: match 1: GO" 150 || fail "dodge this client never got GO"
waitfor "$DH" "net: match 1 ended; scores and awards sent" 120 || fail "dodge this host never ended the match"
sleep 2

for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)" 2>/dev/null); do
	tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-" && kill -TERM "$p" 2>/dev/null
done
wait "$dh" 2>/dev/null
wait "$dc" 2>/dev/null

# Both machines hand their own player the seeded DMR-392 (141) with one
# bullet; the host's test kills bank two more bullets for slot 1, and the
# client's NETSCEN mirror applies the new total.
for log in "$DH" "$DC"; do
	grep -q 'dodgethis: spawn seat .* weapon 141 bullets 1' "$log" \
		|| fail "no dodge this spawn on $(basename "$log"): $(grep -i dodgethis "$log" | head -2)"
done
grep -qE 'dodgethis: grant chr [0-9]+ bullets [0-9]+' "$DH" \
	|| fail "the host granted no bullets for test kills"
grep -qE 'dodgethis: net seat [0-9]+ bullets [0-9]+' "$DC" \
	|| fail "the client's bullet mirror never applied the host's grants"
pass 'dodge this spawns the DMR with one bullet on both machines, and banked bullets cross'


exit $status
