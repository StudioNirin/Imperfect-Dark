#!/bin/bash
# battlerifle.sh - the battle rifle: the burst gate's three rounds to a press,
# the 30-tick window, 1.5 damage a round, the M16 file it wears as the AR53's,
# and the AR34 still itself
#
# This fork's tenth own gun is Perfect Dark's own M16 - the model the stock
# AR53 carries (FILE_GM16) - on a burst rifle's numbers: a three-round burst
# (FUNCFLAG_BURST3) to one press of the trigger (FUNCFLAG_ONEPRESS), 1.5 damage
# a round, a 30-tick window (0.5 s) before the next press, the AR53's own
# report and the AR53's own fire rate, a thirty-six-round magazine of its own pool (AMMOTYPE_BATTLERIFLE, a
# hundred and twenty in reserve), and the hunting rifle's slight 1.5x ADS on
# the secondary. Because it names the AR53's own file it needs no mesh pack and
# no alias: the XBLA look's HD swap keys on the file number, so this gun is
# drawn in the high-resolution look wherever the AR53 is, and on the classic
# one wherever the AR53 is drawn there. --test-battlerifle asks the engine's
# own two gates: the burst gate, whose answers 1-0-1-2 are what make the burst
# a burst (and -1 what makes a short magazine fire what is left), and the ready
# gate, in the trigger states that make a held trigger buy nothing; the AR34 -
# whose BURST3 flag sits on an automatic row the burst gate returns before - is
# the control. It reads the file the rows name, the model a body holds it in,
# the simulant's scorer and both widths of a saved setup.
#
# What a self-test cannot see is the wiring. These source checks pin the two
# gates in the engine, the secondary-function zoom in bondmove.c, the tracer
# cases that key the AR34 and must name this gun too, the native file the rows
# name and the model state a body holds it in, the tables a new weapon number
# has to appear in, and the two widths of a saved setup.
#
# --test-battlerifle writes no files of its own: the run is on its own savedir.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

# An undefined fail() fails open, which is the one thing a gate must never do.
fail() { echo "battlerifle: $*"; exit 1; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/battlerifle-out}
LOG=$OUT/battlerifle.log

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-battlerifle --exit-frame 120 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; tail -20 "$LOG"; exit 2; }

grep -E "battlerifle test" "$LOG" | sed 's/^.*battlerifle test/battlerifle test/'

FAILED=$(grep -c "battlerifle test: FAIL" "$LOG")
if [ "$FAILED" -gt 0 ]; then
	echo "battlerifle: $FAILED check(s) failed"
	exit 1
fi

grep -q "battlerifle test: all .* checks as expected" "$LOG" || {
	echo "battlerifle: the test never reported"
	exit 1
}

COUNT=$(grep -oE "battlerifle test: all [0-9]+ checks" "$LOG" | sed -E 's/.*all ([0-9]+) checks/\1/')
if [ "${COUNT:-0}" -lt 38 ]; then
	echo "battlerifle: $COUNT checks ran, expected at least 38"
	exit 1
fi

grep -E "^ERROR" "$LOG" && {
	echo "battlerifle: an error line came out of a passing run"
	exit 1
}

# ---------------------------------------------------------------------------
# The two gates: the burst rule and the one-press window, and the rows that
# carry their flags.
# ---------------------------------------------------------------------------
grep -qE '#define FUNCFLAG_BURST3 +0x00000002' "$ROOT/src/include/constants.h" \
	|| fail "FUNCFLAG_BURST3 is missing or has taken a bit another flag already uses"
grep -qE '#define FUNCFLAG_ONEPRESS +0x01000000' "$ROOT/src/include/constants.h" \
	|| fail "FUNCFLAG_ONEPRESS is missing or has taken a bit another flag already uses"
grep -qF 'if ((func->flags & FUNCFLAG_BURST3) && hand->burstbullets < 3) {' "$ROOT/src/game/bondgun.c" \
	|| fail "the burst gate no longer counts to three: a press would spend the clip"
grep -qF 'if ((func->flags & FUNCFLAG_BURST3) && hand->burstbullets == 2) {' "$ROOT/src/game/bondgun.c" \
	|| fail "the third round no longer ends the burst: a held trigger would take a fourth"
grep -qF 'if ((func->type & 0xff00) == 0x100) {' "$ROOT/src/game/bondgun.c" \
	|| fail "the burst gate no longer returns early for automatics - which is why the AR34 row works as it does"
grep -qF 's32 delay = 3;' "$ROOT/src/game/bondgun.c" \
	|| fail "the gate's own three-tick gap is gone: the AR34 would fire on the wrong rhythm"
grep -qF 'weaponHost(hand->gset.weaponnum) == WEAPON_BATTLERIFLE' "$ROOT/src/game/bondgun.c" \
	|| fail "the battle rifle's rounds no longer fall at the AR53's pace"
grep -qF '3600.0f / ar53->maxrpm' "$ROOT/src/game/bondgun.c" \
	|| fail "the battle rifle's cadence is not derived from the AR53's own rpm"
grep -qF '} else if (func->base.flags & FUNCFLAG_ONEPRESS) {' "$ROOT/src/game/bondgun.c" \
	|| fail "the one-press release branch is gone: the hand would be stuck in ATTACK after every burst"
grep -qF 'func->flags & FUNCFLAG_ONEPRESS) && hand->lastshootframe60 > 0' "$ROOT/src/game/bondgun.c" \
	|| fail "the one-press gun's shot is never held out of the first minor state: a tapped trigger would fire two bursts"
grep -qF 'u24 + u25 + r60' "$ROOT/src/game/bondgun.c" \
	|| fail "the one-press rate limit is not the round's recovery window"

# Both rows: the single-shot type (the burst gate is a no-op on the automatic),
# both flags, the AR53's report, and 1.5 damage inside the 30-tick window.
for fn in invfunc_battlerifle_burst invfunc_battlerifle_ads; do
	ROW=$(awk "/^struct weaponfunc_shootsingle $fn = \{/,/^\};/" "$ROOT/src/game/invitems.c")
	[ -n "$ROW" ] || fail "$fn is missing from invitems.c"
	echo "$ROW" | sed 's://.*::' | grep -qF 'INVENTORYFUNCTYPE_SHOOT_SINGLE' \
		|| fail "$fn is not the single-shot function: the burst gate only counts on that type"
	echo "$ROW" | sed 's://.*::' | grep -qE 'FUNCFLAG_BURST3 \| FUNCFLAG_ONEPRESS' \
		|| fail "$fn lost the burst-and-one-press pair"
	echo "$ROW" | grep -qF 'SFX_806F' \
		|| fail "$fn does not carry the AR53's own report"
	echo "$ROW" | sed 's://.*::' | grep -qE '^	1.5f, *$' \
		|| fail "$fn's round is no longer 1.5 damage"
	echo "$ROW" | sed 's://.*::' | grep -qE '^	14, *$' \
		|| fail "$fn's recovery is no longer 14 ticks (6 + 10 + 14 = 30)"
done

# The pickup determiner is the default "A", not the AR53's "An" it was copied
# with: the row must not carry DETERMINER_AN (it read "An battle rifle").
ROW=$(awk '/^struct weapon invitem_battlerifle = \{/,/^\};/' "$ROOT/src/game/invitems.c")
[ -n "$ROW" ] || fail "invitem_battlerifle is missing from invitems.c"
echo "$ROW" | grep -q 'DETERMINER_S_AN' \
	&& fail "the battle rifle still picks up as 'An battle rifle'"
echo "$ROW" | grep -q 'DETERMINER_F_AN' \
	&& fail "the battle rifle still picks up as 'An battle rifle'"

# A simulant's burst must space its shots past the fireslot duration: the
# sound gate is lvframe60 > endlvframe (shot + duration), so spacing at
# exactly the duration silences every second shot - a three-round burst
# that sounds like two to everyone else.
grep -qF 'shootfunc->duration60 + 1' "$ROOT/src/game/bot.c" \
	|| fail "a simulant's burst spacing no longer clears the fireslot duration: its middle shot goes silent"

# The magazine: thirty-six rounds of its own pool, nothing else.
grep -qF '36, // clip size: thirty-six rounds' "$ROOT/src/game/invitems.c" \
	|| fail "the battle rifle's magazine is no longer thirty-six rounds"

# ---------------------------------------------------------------------------
# The ADS: the hunting rifle's machine on this number too, named in bondmove.c.
# ---------------------------------------------------------------------------
grep -qF '== WEAPON_BATTLERIFLE' "$ROOT/src/game/bondmove.c" \
	|| fail "bondmove.c never winds the view in for the battle rifle's secondary: the ADS is dead"
ROW=$(awk '/^struct invaimsettings invaimsettings_battlerifle = \{/,/^\};/' "$ROOT/src/game/invitems.c")
[ -n "$ROW" ] || fail "invaimsettings_battlerifle is missing from invitems.c"
echo "$ROW" | sed 's://.*::' | grep -qF 'INVAIMFLAG_MANUALZOOM' \
	&& fail "the battle rifle carries the sniper's manual zoom instead of the fixed ADS"
echo "$ROW" | sed 's://.*::' | grep -qE '^	40, *$' \
	|| fail "the ADS is no longer a slight 1.5x (zoomfov 40)"
grep -qF 'name = langAddPortText("ADS");' "$ROOT/src/game/invitems.c" \
	|| fail "no secondary is named ADS any more"

# The tracer cases that key the AR34 must name this gun: weaponHost() is the
# identity for a fork gun, so hosting on the AR34's numbers is not automatic.
grep -qF 'case WEAPON_BATTLERIFLE:' "$ROOT/src/game/bondgun.c" \
	|| fail "the local player sees no tracer: bgunCreateFx() never names the battle rifle"
grep -qF 'case WEAPON_BATTLERIFLE:' "$ROOT/src/game/chraction.c" \
	|| fail "a remote player's burst draws no beam: chraction.c's makebeam never names it"
grep -qF 'WEAPONFLAG3_CHRSHOTBEAM, // flags3' "$ROOT/src/game/invitems.c" \
	|| fail "the row lost the permission flag that lets a chr's shot draw a beam"

# ---------------------------------------------------------------------------
# The tables a new weapon number has to appear in.
# ---------------------------------------------------------------------------
grep -qF '/*0x93*/ WEAPON_BATTLERIFLE,' "$ROOT/src/include/constants.h" \
	|| fail "WEAPON_BATTLERIFLE is not the number appended past the plasma orb's"
grep -qF '[WEAPON_BATTLERIFLE      ] = &invitem_battlerifle' "$ROOT/src/game/invitems.c" \
	|| fail "the weapon table has no battle rifle row"
awk '/^struct weapon invitem_battlerifle = \{/,/^\};/' "$ROOT/src/game/invitems.c" | grep -qF 'SFX_PICKUP_GUN, // pickup sound' \
	|| fail "the battlerifle row's pickup sound is not SFX_PICKUP_GUN: with it unset the picker hears the keycard chirp (weaponPlayPickupSound's past-Psychosis fallback)"
awk '/case WEAPON_BATTLERIFLE:/,/break;/' "$ROOT/src/game/playermgr.c" | grep -qF 'MODEL_CHRM16' \
	|| fail "a body holds the battle rifle in the wrong model: it should hold the M16's"
grep -qF '[WEAPON_BATTLERIFLE]' "$ROOT/src/game/botinv.c" \
	|| fail "a simulant has no preference row for the battle rifle"
grep -qF 'extern void battlerifleInitNames(void);' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "mpInit() never installs the battle rifle's name"
grep -qF 'g_Weapons[WEAPON_BATTLERIFLE]->description = name;' "$ROOT/src/game/invitems.c" \
	|| fail "battlerifleInitNames() installs no description of its own"

# The clip is thirty-six rounds of its own pool, a hundred and twenty in
# reserve; the Combat Simulator row hands the doubled sixty, which is the cap.
grep -qF '#define AMMOTYPE_BATTLERIFLE  0x29' "$ROOT/src/include/constants.h" \
	|| fail "the battle rifle has no ammunition pool of its own"
grep -qE '#define NUM_AMMOTYPES +\(AMMOTYPE_[A-Z0-9]+ \+ 1\)' "$ROOT/src/include/constants.h" \
	|| fail "NUM_AMMOTYPES is not derived from the newest ammunition type"
grep -qF '{ 120,          0, 0  }, // AMMOTYPE_BATTLERIFLE' "$ROOT/src/game/bondgun.c" \
	|| fail "the battle rifle's pool does not hold a hundred and twenty rounds"
grep -qF '{ WEAPON_BATTLERIFLE,       AMMOTYPE_BATTLERIFLE, 60,' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "the Combat Simulator's row does not carry the sixty-round doubled hand-out"
# The hand-out at a pickup, which is a different thing again: propobj.c's three
# quantity tables each start at one round and name only the types they know, so
# a type added after the ROM's gives a single round per crate until named in
# all three.
between=$(grep -Ec "case AMMOTYPE_BATTLERIFLE: +qty = 36" "$ROOT/src/game/propobj.c")
if [ "$between" -lt 3 ]; then
	fail "the battle rifle's ammunition hand-out is missing from $((3 - between)) of its 3 quantity tables"
fi
grep -qF 'ammopickupRead(AMMOTYPE_BATTLERIFLE, WEAPON_BATTLERIFLE,' "$ROOT/port/src/gemodels.c" \
	|| fail "nothing asks what a battle-rifle pickup actually hands over, so a table row can go missing in silence"
grep -qF 'ammotypeBattlerifleText' "$ROOT/src/game/propobj.c" \
	|| fail "the pickup message would read \"Picked up .\": the type has no words of its own"
grep -qF 'NUM_MPWEAPONS - MPWEAPON_RAILLASER == 10' "$ROOT/port/src/geguns.c" \
	|| fail "the assert on how many fork rows follow GoldenEye's did not follow the tenth"

# ---------------------------------------------------------------------------
# The saved setup and the wire.
# ---------------------------------------------------------------------------
between=$(grep -cF 'version >= MPSETUP_VERSION_BATTLERIFLE ? NUM_MPWEAPONS' "$ROOT/src/game/mplayer/mplayer.c")
if [ "$between" -lt 2 ]; then
	fail "only $between of the 2 curated-list widths weigh the battle rifle's version, so a saved set is read shifted"
fi
grep -qF 'g_MpWeaponSetRandomFilters[MPWEAPON_BATTLERIFLE] = 1;' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "a setup file that predates the battle rifle does not read its row back selected"
grep -qF '#define MPSETUP_VERSION_BATTLERIFLE 17' "$ROOT/src/include/constants.h" \
	|| fail "there is no saved-setup version for the battle rifle's bit"
grep -qE '#define MPSETUP_VERSION_LATEST MPSETUP_VERSION_[A-Z0-9]+' "$ROOT/src/include/constants.h" \
	|| fail "a saved setup is not written at the newest width"
grep -qE '#define NUM_MPWEAPONS +\(MPWEAPON_[A-Z0-9]+ \+ 1\)' "$ROOT/src/include/constants.h" \
	|| fail "NUM_MPWEAPONS is not derived from the newest Combat Simulator row"
grep -qF '#define NET_PROTOCOL_VERSION 52' "$ROOT/port/include/net/netproto.h" \
	|| fail "the net protocol was not bumped for the new row and ammunition pool"
grep -qE '^#define NETLP_NUMAMMO +42' "$ROOT/port/include/net/netsnap.h" \
	|| fail "the local-player block does not carry every ammo type there is"

# ---------------------------------------------------------------------------
# The model: the M16 file the AR53 itself wears, named straight - no alias, no
# pack, nothing that could point a mod swap at a stale file.
# ---------------------------------------------------------------------------
grep -qF 'FILE_GM16, // hi model: the PD M16 file, as the AR53 wears it' "$ROOT/src/game/invitems.c" \
	|| fail "the first-person row does not name the M16 file: the XBLA look can no longer find the HD mesh by file id"
grep -qF 'FILE_GM16, // lo model: the same file - the AR53 has no separate distant one' "$ROOT/src/game/invitems.c" \
	|| fail "the distant row does not name the M16 file"
grep -qF 'model = MODEL_CHRM16;' "$ROOT/src/game/playermgr.c" \
	|| fail "the battle rifle's held-model answer is no longer the M16's"
grep -qF '{ WEAPON_BATTLERIFLE,       AMMOTYPE_BATTLERIFLE, 60,  0, 0, 1, 0,                   MODEL_CHRM16,' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "the Combat Simulator's row does not hold the battle rifle in the M16's model"
grep -qF 'gemodelsRefresh();' "$ROOT/port/src/main.c" \
	|| fail "startup never registers the built-in GoldenEye meshes"
grep -qF 'gemodelsRefresh();' "$ROOT/port/src/mod.c" \
	|| fail "after a mod swap the guns draw whatever file their old alias pointed at"
grep -qF 'sysArgCheck("--test-battlerifle")' "$ROOT/port/src/main.c" \
	|| fail "there is no --test-battlerifle to ask the engine's gates about"

echo "battlerifle: $COUNT runtime checks, the burst and one-press gates, the ADS, the tracer cases, the tables, both setup widths, the M16 file it wears and the untouched AR34 as expected"
