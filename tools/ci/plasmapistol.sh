#!/bin/bash
# plasmapistol.sh - the plasma pistol: the shared plasma pool, the Falcon 2
# bolt, the hold-to-charge secondary, the orb that no beam detonates, and the
# tables a new weapon number has to appear in
#
# This fork's ninth own gun (WEAPON_PLASMAPISTOL, 0x91) wears the tranquiliser
# gun's body - the first fork gun that needs no model pack - and fires the
# Bowcaster's bolt for its primary. Its secondary is the new machine: a press
# spends the magazine a round at a time (port/src/plasmapistol.c), the shot
# waits in the Rail-Laser's gate turned inside out (bgunTickIncAttackingShoot),
# and the release spits a charge orb worth half a damage per round, carried in
# the gset byte the Mauler's charge rides on. The orb is WEAPON_PLASMAORB
# (0x92), a number the Shock Rifle's detonation test does not name.
#
# Alongside it the ammo merger: Bowcaster bolts, both Shock Rifle modes and
# this pistol all draw AMMOTYPE_BOWCASTER, capacity a hundred (shock.sh pins
# that gate's own side).
#
# --test-plasmapistol reads the rows, the pool, the gate in its five states,
# the charge byte's arithmetic, the arena and bot rows, and both widths of a
# saved setup. What a self-test cannot see - where the byte is written and
# read, which branches name the orb and which must not - is pinned here.
#
# --test-plasmapistol writes no files of its own: the run is on its own savedir.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

# An undefined fail() fails open, which is the one thing a gate must never do.
fail() { echo "plasmapistol: $*"; exit 1; }
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/plasmapistol-out}
LOG=$OUT/plasmapistol.log

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-plasmapistol --exit-frame 120 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; tail -20 "$LOG"; exit 2; }

grep -E "plasma pistol test" "$LOG" | sed 's/^.*plasma pistol test/plasma pistol test/'

FAILED=$(grep -c "plasma pistol test: FAIL" "$LOG")
if [ "$FAILED" -gt 0 ]; then
	echo "plasmapistol: $FAILED check(s) failed"
	exit 1
fi

grep -q "plasma pistol test: all .* checks as expected" "$LOG" || {
	echo "plasmapistol: the test never reported"
	exit 1
}

COUNT=$(grep -oE "plasma pistol test: all [0-9]+ checks" "$LOG" | sed -E 's/.*all ([0-9]+) checks/\1/')
if [ "${COUNT:-0}" -lt 35 ]; then
	echo "plasmapistol: $COUNT checks ran, expected at least 35"
	exit 1
fi

grep -E "^ERROR" "$LOG" && {
	echo "plasmapistol: an error line came out of a passing run"
	exit 1
}

# ---------------------------------------------------------------------------
# The numbers. Appended, so nothing existing moved; the orb is not cycleable
# and the pistol's curated-list bit starts at setup version 16.
# ---------------------------------------------------------------------------
grep -qE '/\*0x91\*/ WEAPON_PLASMAPISTOL,' "$ROOT/src/include/constants.h" \
	|| fail "WEAPON_PLASMAPISTOL is not the appended 0x91 it was built as"
grep -qE '/\*0x92\*/ WEAPON_PLASMAORB,' "$ROOT/src/include/constants.h" \
	|| fail "WEAPON_PLASMAORB is not the appended 0x92 it was built as"
grep -qF '#define MPWEAPON_PLASMAPISTOL     (MPWEAPON_HUNTINGRIFLE + 1)' "$ROOT/src/include/constants.h" \
	|| fail "the pistol's arena row is not the row after the hunting rifle's"
grep -qF '#define MPSETUP_VERSION_PLASMAPISTOL 16' "$ROOT/src/include/constants.h" \
	|| fail "the saved-setup version for the pistol's curated-list bit is not 16"
grep -qF '#define MPSETUP_VERSION_LATEST MPSETUP_VERSION_BATTLERIFLE' "$ROOT/src/include/constants.h" \
	|| fail "the newest setup format is not the one that stores the pistol's bit"
grep -qF '&& (weaponnum) != WEAPON_PLASMAORB))' "$ROOT/src/include/constants.h" \
	|| fail "the charge orb is cycleable: a landed shot could become a held gun"
grep -qF 'NUM_MPWEAPONS - MPWEAPON_RAILLASER == 10' "$ROOT/port/src/geguns.c" \
	|| fail "the fork-gun count the GE table asserts against did not follow the pistol's row"

# ---------------------------------------------------------------------------
# The rows: the tranquiliser body, the Falcon 2 bolt, the slower-than-bolt
# orb, and the one magazine both modes read.
# ---------------------------------------------------------------------------
ROW=$(awk '/^struct weapon invitem_plasmapistol = \{/,/^\};/' "$ROOT/src/game/invitems.c")
[ -n "$ROW" ] || fail "invitem_plasmapistol is missing from invitems.c"
echo "$ROW" | grep -qF 'FILE_GDRUGGUN' \
	|| fail "the pistol does not wear the tranquiliser's built-in body"
echo "$ROW" | grep -qF 'SFX_PICKUP_LASER, // pickup sound' \
	|| fail "the pistol's pickup is not the laser's, as the plasma family's is - with it unset the picker hears the keycard chirp"
echo "$ROW" | grep -qF '{ &invfunc_plasma_bolt, &invfunc_plasma_charge }' \
	|| fail "the pistol's two firing modes are not the bolt and the charge"
echo "$ROW" | grep -qF 'WEAPONFLAG3_NOSPARKS, // flags3' \
	|| fail "the pistol still ejects darts or throws sparks the tranquiliser's body cannot draw"

ROW=$(awk '/^struct weaponfunc_shootprojectile invfunc_plasma_bolt = \{/,/^\};/' "$ROOT/src/game/invitems.c")
[ -n "$ROW" ] || fail "invfunc_plasma_bolt is missing from invitems.c"
echo "$ROW" | sed 's://.*::' | grep -qF 'FUNCFLAG_ONEPRESS' \
	&& fail "the bolt carries the snipers' one-press rule: a held trigger would repeat nothing"
echo "$ROW" | grep -qF 'SFX_8043, // shootsound' \
	|| fail "the bolt does not fire with the Laser's pulse - it is back on the crossbow's release"
# The charge drains a shield twice as fast (chrDamage's shield block): the
# shield loses double, health keeps the shot's own damage. Runtime cannot
# stage a shielded victim here, so the wiring is pinned at the source.
grep -qF 'gset->weaponnum == WEAPON_PLASMAPISTOL' "$ROOT/src/game/chraction.c" \
	|| fail "chrDamage no longer names the plasma pistol's charge against shields"
grep -qF '? 2.0f : 1.0f;' "$ROOT/src/game/chraction.c" \
	|| fail "the charge orb no longer drains a shield at double rate"
echo "$ROW" | grep -qF '20, // traveldist' \
	|| fail "the bolt no longer flies the 20 it was cut on (the Bowcaster's old speed)"

ROW=$(awk '/^struct weaponfunc_shootprojectile invfunc_plasma_charge = \{/,/^\};/' "$ROOT/src/game/invitems.c")
[ -n "$ROW" ] || fail "invfunc_plasma_charge is missing from invitems.c"
echo "$ROW" | grep -qF '14, // traveldist' \
	|| fail "the charge orb no longer flies between the Shock's lob and the bolt's line"
echo "$ROW" | grep -qF 'SFX_8043, // shootsound' \
	|| fail "the charge orb no longer leaves with the bolt's voice - the taps need the light crack, not a lob's weight"
echo "$ROW" | grep -qF 'SFX_8043, // soundnum' \
	|| fail "the charge orb lost its flight voice"
echo "$ROW" | sed 's://.*::' | grep -q 'SFX_8073' \
	&& fail "the charge orb is back on the Devastator's launch: the row is meant to name the bolt's voice while the taps read"

ROW=$(awk '/^struct inventory_ammo invammo_plasma = \{/,/^\};/' "$ROOT/src/game/invitems.c")
[ -n "$ROW" ] || fail "invammo_plasma is missing from invitems.c"
echo "$ROW" | grep -qF 'AMMOTYPE_BOWCASTER' \
	|| fail "the pistol does not draw the shared plasma pool"
echo "$ROW" | grep -qF '10, // clip size' \
	|| fail "the magazine is no longer the ten rounds the full charge spends"

ROW=$(awk '/^struct weapon invitem_plasmaorb = \{/,/^\};/' "$ROOT/src/game/invitems.c")
[ -n "$ROW" ] || fail "invitem_plasmaorb is missing from invitems.c"
echo "$ROW" | grep -qF 'WEAPONFLAG2_NOPICKUPINFLIGHT' \
	|| fail "a spent charge orb can become a pickup again"

# ---------------------------------------------------------------------------
# The charge: where it is built, where the shot waits, and where the byte
# that carries it is written and read. The three figures - the spawn's and
# the gset's times ten, the damage read's twentieth - must agree, which is
# what the self-test's byte check pairs with these pins.
# ---------------------------------------------------------------------------
grep -qF 'plasmaPistolTick();' "$ROOT/src/game/bondgun.c" \
	|| fail "the charge's tick never runs: the magazine would never drain"
# The charge's voice: the Mauler's rising loop, through the helper both charge
# families share, pitched by the rounds and cut off by the release.
grep -qF 'void bgunHandChargeSound(struct hand *hand, f32 charge, bool charging)' "$ROOT/src/game/bondgun.c" \
	|| fail "the shared charge loop helper is gone, so the Mauler's and the Rail-Laser's own cue has moved out from under this gate"
grep -qF 'bgunHandChargeSound(hand, hand->matmot1, charging);' "$ROOT/src/game/bondgun.c" \
	|| fail "the Mauler's own charge no longer sounds through the shared helper"
grep -qF 'bgunHandChargeSound(hand, hand->matmot1 * 0.5f, charging);' "$ROOT/port/src/plasmapistol.c" \
	|| fail "the pistol's charge is silent: the loop is not wired to its tick"
grep -qF 'if (hand->inuse && plasmaPistolOwn(hand->gset.weaponnum)) {' "$ROOT/port/src/plasmapistol.c" \
	|| fail "the pistol's charge loop no longer guards on the hand's gun: it would cut the Mauler's own loop off mid-charge"
grep -qF 'plasmaPistolCharging(hand->gset.weaponnum' "$ROOT/src/game/bondgun.c" \
	|| fail "the shot gate never asks the charge: the release would fire the moment it pressed"
grep -qF '#define PLASMAPISTOL_DRAIN60 12' "$ROOT/port/src/plasmapistol.c" \
	|| fail "the charge no longer takes a round every twelfth tick"
grep -qF 'weapon->unk5e = (u8) (hand->matmot1 * 10.0f);' "$ROOT/src/game/bondgun.c" \
	|| fail "the released orb does not carry its rounds in the byte"
grep -qF 'gset->unk063a = g_Vars.currentplayer->hands[handnum].matmot1 * 10.0f;' "$ROOT/src/game/game_0b0fd0.c" \
	|| fail "the fired gset does not carry the charge for the net and the hit"
grep -qF 'damage = (f32) gset->unk063a * 0.05f;' "$ROOT/src/game/game_0b0fd0.c" \
	|| fail "the shot's byte is no longer read as half a damage per round"
grep -qF 'plasmaPistolOrbDamage(s32 rounds)' "$ROOT/port/src/plasmapistol.c" \
	|| fail "the half-a-damage figure lost its one definition"
# The release bill: the shot that the charge already paid for must bill zero,
# or a full charge could never leave an empty clip.
grep -qF 'if (weaponnum == WEAPON_PLASMAPISTOL && funcnum == FUNC_SECONDARY) {' "$ROOT/port/src/shock.c" \
	|| fail "the charge orb is billed again at the shot"

# The marker: set when the release's orb went, cleared on the next press.
grep -qF 'hand->gset.weaponnum == WEAPON_PLASMAPISTOL' "$ROOT/src/game/bondgun.c" \
	|| fail "the charge's press marker is gone from the hand's shot path"

# ---------------------------------------------------------------------------
# The orb's life: glow from spawn, tracked while it flies, spent on a chr,
# fizzled when it lands or expires - and never, anywhere, the Shock Rifle's
# beam's to detonate.
# ---------------------------------------------------------------------------
grep -qF '|| ((struct weaponobj *) obj)->weaponnum == WEAPON_PLASMAORB' "$ROOT/src/game/bondgun.c" \
	|| fail "a fired charge orb draws no glow: it is an invisible ball with a hit box"
grep -qF '} else if (weapon->weaponnum == WEAPON_PLASMAORB) {' "$ROOT/src/game/propobj.c" \
	|| fail "the charge orb has no tick branch: its glow would freeze and its timer never run"
grep -qF '|| ((struct weaponobj *) obj)->weaponnum == WEAPON_PLASMAORB))' "$ROOT/src/game/propobj.c" \
	|| fail "beams and hitscans cannot see the charge orb: shots would pass through the light"
grep -qF '|| weapon->weaponnum == WEAPON_PLASMAORB) {' "$ROOT/src/game/propobj.c" \
	|| fail "the charge orb has no chr-hit branch: it would pass through bodies with its charge unapplied"
# The detonation test must still name the Shock's own orb - and only that.
DET=$(awk '/only this gun.s beam, and a blast, may set it off/,/^			}$/' "$ROOT/src/game/propobj.c")
echo "$DET" | grep -qF 'weapon->weaponnum == WEAPON_SHOCKORB' \
	|| fail "the Shock Rifle's beam no longer detonates its own orbs"
echo "$DET" | grep -qF 'WEAPON_PLASMAORB' \
	&& fail "the Shock Rifle's beam detonates the pistol's charge orb: the design's one hard no"

# ---------------------------------------------------------------------------
# The tables a new weapon number has to appear in.
# ---------------------------------------------------------------------------
grep -qF '/*0x59*/ { WEAPON_PLASMAPISTOL,      AMMOTYPE_BOWCASTER,   50,' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "the Combat Simulator's row for the pistol is gone, or no longer stocks the shared pool"
grep -qF 'version >= MPSETUP_VERSION_PLASMAPISTOL ? NUM_MPWEAPONS' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "the saved setup does not read the newest width for the newest file"
grep -qF 'if (version < MPSETUP_VERSION_PLASMAPISTOL) {' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "an older setup does not default the pistol's curated-list bit to selected"
grep -qF 'plasmaPistolInitNames();' "$ROOT/src/game/mplayer/mplayer.c" \
	|| fail "the pistol's names are never installed"
grep -qF '[WEAPON_PLASMAPISTOL]        = { 132, 180, 0,   0,   1, 0,' "$ROOT/src/game/botinv.c" \
	|| fail "the simulant's row for the pistol is gone, or wants the charge it cannot build"
grep -qF '|| weaponHost(gset.weaponnum) == WEAPON_PLASMAPISTOL' "$ROOT/src/game/chraction.c" \
	|| fail "a simulant's pistol shot is never made an object: it would trace a beam instead"
grep -qF 'model = MODEL_CHRDRUGGUN;' "$ROOT/src/game/playermgr.c" \
	|| fail "a body holding the pistol holds nothing of the tranquiliser's shape"
grep -qF '|| weaponnum == WEAPON_PLASMAORB) {' "$ROOT/src/game/inv.c" \
	|| fail "the orb can be given as an inventory weapon"
grep -qF '&& weaponnum != WEAPON_PLASMAORB)' "$ROOT/src/game/activemenu.c" \
	|| fail "the active-menu weapon list still counts the orb as a gun"

# The muzzle glow rides the beam pass, which is where the camera matrices are
# the world's; the wrapper is the one place that reaches the static sprite.
grep -qF 'gdl = plasmaPistolChargeGlow(gdl);' "$ROOT/src/game/gunfx.c" \
	|| fail "the charge never draws its light at the muzzle"
grep -qF 'return orbGlowRender(gdl, pos, radius, colour);' "$ROOT/src/game/gunfx.c" \
	|| fail "the glow wrapper stopped using the engine's own glow sprite"

echo "plasmapistol: $COUNT runtime checks, the appended numbers, the tranquiliser body, the Falcon 2 bolt, the charge's byte and gate, the orb's life without detonation, the tables and both setup widths as expected"
