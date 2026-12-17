#!/bin/bash
# mpcontent.sh - the fork's always-on multiplayer content unlock (2026-12-17,
# user): every MP-gated list - guns, maps, characters, bot profiles, game
# modes, the options behind their features - reads challengeIsFeatureUnlocked(),
# and with MP_CONTENT_ALL_UNLOCKED on it says yes to everything in range.
#
# What must NOT move: MPFEATURE_NEVER (the Disabled row and the roll
# exclusions) stays off, and challenge completion/availability keep reading
# the raw table - the stars are still earned, this only opens the lobbies.
#
# Pins the override's shape, then boots a fresh-save match (no challenges
# completed, stock scenario) to prove the unlocked tables still run one.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

fail() { echo "mpcontent: $*"; exit 1; }
pass() { echo "mpcontent: ok - $*"; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/mpcontent-out}
CHAL=$ROOT/src/game/challenge.c

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

mkdir -p "$OUT"

# --- the override -----------------------------------------------------------
grep -qF '#define MP_CONTENT_ALL_UNLOCKED 1' "$CHAL" || fail 'no all-content switch'

awk '/^bool challengeIsFeatureUnlocked/,/^}/' "$CHAL" > "$OUT/fn"
grep -q 'MP_CONTENT_ALL_UNLOCKED' "$OUT/fn" || fail 'the switch is not wired into challengeIsFeatureUnlocked()'

# The range check must come first: MPFEATURE_NEVER (0x7f) is past the
# 80-entry table, and the override must not catch it.
RANGE=$(grep -n 'ARRAYCOUNT(g_MpFeaturesUnlocked)' "$OUT/fn" | head -1 | cut -d: -f1)
SWITCH=$(grep -n 'MP_CONTENT_ALL_UNLOCKED' "$OUT/fn" | head -1 | cut -d: -f1)
[ -n "$RANGE" ] && [ -n "$SWITCH" ] && [ "$RANGE" -lt "$SWITCH" ] \
	|| fail 'the range check does not precede the override - MPFEATURE_NEVER could slip through'

# The override itself spares MPFEATURE_NEVER explicitly (the N64 path has no
# range check), and the raw-table lookup survives below it for the
# switch-off path and N64.
grep -q 'featurenum != MPFEATURE_NEVER' "$OUT/fn" || fail 'the override does not spare MPFEATURE_NEVER'
grep -qF 'g_MpFeaturesUnlocked[featurenum] & 1' "$OUT/fn" || fail 'the challenge-gated lookup is gone'
pass 'override shape: after the range check, NEVER spared, table lookup kept'

# --- the stars stay earned ----------------------------------------------------
# challengeDetermineUnlockedFeatures() (the completions -> table writer) and
# the stock unlock-everything cheat are both untouched by the override.
grep -q 'void challengeDetermineUnlockedFeatures(void)' "$CHAL" \
	|| fail 'the completions writer moved - availability may not read the raw table'
grep -q 'gamefileUnlockEverything' "$ROOT/src/game/cheats.c" \
	|| fail 'the stock unlock-everything cheat is gone (it is not what this replaces)'
pass 'challenge completion path untouched'

# --- fresh-save boot ------------------------------------------------------------
rm -rf "$OUT/fresh"; mkdir -p "$OUT/fresh"
( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 300 "$BIN" \
	--savedir "$OUT/fresh" --skip-intro --no-sound --boot-stage 0x32 \
	--mpsims 4 --mp-scenario 0 --rng-seed 11 \
	--exit-frame 1200 ) > "$OUT/fresh/log" 2>&1 \
	|| fail "the fresh-save match crashed"
grep -q "exit-frame 1200 reached" "$OUT/fresh/log" || fail "the fresh-save match did not finish"
pass 'fresh-save match runs with every content unlocked'

echo "mpcontent: all checks passed"