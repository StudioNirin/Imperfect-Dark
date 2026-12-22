#!/bin/bash
# assists.sh - the assist stat (2026-12-18): team-mode credit for softening a
# victim up before someone else's kill. The award rule runs as a self-test
# (--test-assists: the memory the hits leave and the award's gates, driven
# through the public pair on a clock the test sets). The rest is pinned at the
# source: the per-pair memory in mpstats.c, its hook in playerUpdateDamageStats,
# the per-match reset in lv.c, the end screen's row, the feed line under the
# kill ("Z [assist] Y"), the DEATH event's assist list (protocol 57) and
# MATCH_END's table field. No loopback leg: staging assists online needs real
# damage before the kill, which --net-test-givekills cannot do; netstats.sh's
# table diff covers the online leg's shape.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

fail() { echo "assists: $*"; exit 1; }
pass() { echo "assists: ok - $*"; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/assists-out}
SRC=$ROOT/src
PORT=$ROOT/port

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

# --- the rule's constants and the memory -------------------------------------
grep -qF '#define MPSTATS_ASSIST_WINDOW 600' "$SRC/include/game/mpstats.h" || fail 'the assist window is not 600 ticks (ten seconds)'
grep -qF '#define MPSTATS_ASSIST_DAMAGE 3.0f' "$SRC/include/game/mpstats.h" || fail 'the assist threshold is not 3 weapon-damage units'
grep -qF '#define MPSTATS_MAX_FEED_ASSISTS 3' "$SRC/include/game/mpstats.h" || fail 'the feed assist cap is not three'
grep -qF 's_AssistLastHit[MAX_MPCHRS][MAX_MPCHRS]' "$SRC/game/mpstats.c" || fail 'the per-pair hit memory is missing (or not mpchr-sized: a sim past MAX_PLAYERS would overflow)'
grep -qF 's_AssistStreak[MAX_MPCHRS][MAX_MPCHRS]' "$SRC/game/mpstats.c" || fail 'the streak memory is missing'
grep -qF 'mpPlayerGetIndex(attacker->chr)' "$SRC/game/chraction.c" || fail 'the damage hook does not record by mpchr slot (a sim victim has no player slot and would never be remembered)'
grep -qF 'playerUpdateDamageStats(aprop, vprop, absorbed * 0.125f)' "$SRC/game/chraction.c" || fail 'shield damage is not counted: the absorbed part must feed damage dealt and assists'
grep -qF 'g_Vars.playerstats[i].assists = 0;' "$SRC/game/lv.c" || fail 'assists are not reset per match'
grep -qF 'mpstatsResetAssists();' "$SRC/game/lv.c" || fail 'the assist memory is not reset per match'
grep -qF 's32 assists;' "$SRC/include/types.h" || fail 'playerstats has no assists field'
pass 'the rule and its memory'

# --- the award's gates ---------------------------------------------------------
grep -qF '!(g_MpSetup.options & MPOPTION_TEAMSENABLED)' "$SRC/game/mpstats.c" || fail 'the award is not gated to team modes'
grep -qF 'MPSTATS_ASSIST_DAMAGE * 2.0f' "$SRC/game/mpstats.c" || fail 'the award does not double the bar with Spartan Shield on'
grep -qF 'i == aplayernum' "$SRC/game/mpstats.c" || fail 'the killer is not excluded from the assists'
grep -qF 'i == vplayernum' "$SRC/game/mpstats.c" || fail 'the victim is not excluded from the assists'
grep -qF 'killfeedRecordAssist' "$SRC/game/mpstats.c" || fail 'the feed lines are not pushed after the kill'
pass 'the award gates'

# --- the end screen's row ------------------------------------------------------
grep -qF '"Assists\n"' "$SRC/game/mplayer/ingame.c" || fail 'the panel has no assists name'
grep -qF 'EXTSTAT_ROW(18)' "$SRC/game/mplayer/ingame.c" || fail 'the panel has no assists row'
grep -qF 'case 18:' "$SRC/game/mplayer/ingame.c" || fail 'the panel has no assists value'
grep -qF 'stats->assists' "$SRC/game/mplayer/ingame.c" || fail 'the row does not read the counter'
pass 'the end screen row'

# --- the feed line --------------------------------------------------------------
grep -qF 'void killfeedRecordAssist' "$PORT/src/killfeed.c" || fail 'the assist feed line is missing'
grep -qF '"assist"' "$PORT/src/killfeed.c" || fail 'the assist line does not wear the word'
grep -qF 'killfeedRecordAssist' "$PORT/include/killfeed.h" || fail 'the assist line is not declared'
pass 'the feed line'

# --- the wire (protocol 57) -----------------------------------------------------
grep -qF '#define NET_PROTOCOL_VERSION 59' "$PORT/include/net/netproto.h" || fail 'the protocol was not bumped for the assist bytes'
grep -qF 'mpstatsDeathAssistCount' "$PORT/src/net/netevents.c" || fail 'DEATH does not carry the assist count'
grep -qF 'killfeedRecordAssist' "$PORT/src/net/netevents.c" || fail 'the client replay does not push the assist lines'
grep -qF 'netBufWriteS32(&b, ps->assists)' "$PORT/src/net/netsession.c" || fail 'MATCH_END does not write assists'
grep -qF 's_End.assists[j] = netBufReadS32(b)' "$PORT/src/net/netsession.c" || fail 'MATCH_END does not read assists'
grep -qF 'ps->assists = s_End.assists[i]' "$PORT/src/net/netsession.c" || fail 'MATCH_END does not apply assists'
pass 'the wire'

# --- the self-test ---------------------------------------------------------------
grep -qF -- '--test-assists' "$PORT/src/main.c" || fail '--test-assists flag not registered'
grep -qF 'mpstatsAssistsSelfTest()' "$PORT/src/main.c" || fail 'self-test not called at boot'

# Fresh, not merely present: everything below greps OUT.
rm -rf "$OUT"; mkdir -p "$OUT"
( cd "$BUILD" && SDL_VIDEODRIVER=offscreen timeout -k 5 120 "$BIN" \
	--savedir "$OUT/test" --skip-intro --no-sound --test-assists --exit-frame 120 \
	> "$OUT/test-log" 2>&1 )
grep -q "assists test: all 12 checks as expected" "$OUT/test-log" || fail "self-test did not pass"
pass 'self-test'

echo "assists: all checks passed"