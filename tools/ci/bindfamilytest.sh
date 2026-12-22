#!/bin/bash
# bindfamilytest.sh - which of a command's bindings belongs to which device
#
# A command holds INPUT_MAX_BINDS bindings (port/src/input.c's
# binds[player][contkey][slots]) and pd.ini writes them one line comma-separated
# (CK_0100=LEFT_SHIFT, JOY1_LSTICK), so a command bound on both devices is one
# line with two names - which is what lets Sprint answer to Left Shift and to the
# left stick at once. Nothing records which slot is whose, so a page that shows
# one device has to ask, and ask right: taking the family's own slot is what makes
# rebinding a pad button replace it instead of adding a third binding, and taking
# an empty one is what lets a second device be bound without anybody choosing a
# slot number. Answering "slot 0" was the old bug's shape - a command held only on
# the pad read as unbound.
#
# The two functions under test take the four slots as an array, so the test builds
# its own and a player's real bindings are nowhere near it.
#
# --test-bindfamilies (main.c, inputBindsSelfTest) prints one line per check.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/bindfamilies-out}
LOG=$OUT/bindfamilytest.log

[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-bindfamilies --exit-frame 60 \
	> "$LOG" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $LOG"; tail -20 "$LOG"; exit 2; }

grep -E "bindfamilies" "$LOG" | sed 's/^.*bindfamilies/bindfamilies/'

FAILED=$(grep -c "bindfamilies test: FAIL" "$LOG")
if [ "$FAILED" -gt 0 ]; then
	echo "bindfamilies: $FAILED check(s) failed"
	exit 1
fi

grep -q "bindfamilies test: all .* checks as expected" "$LOG" || {
	echo "bindfamilies: the test never reported"
	exit 1
}

# ---------------------------------------------------------------------------
# The Imperfect Settings page and the left-trigger ADS (2026-12-08).
# COD Style Aiming, Aim Lock, the Aim Mode bind, Falcon Punch and Weapon
# Melee moved off Dab's Mods pages to Imperfect Settings; COD aiming and
# Aim Lock default on; and the COD raise follows the left trigger while
# single-wielding (player->adsactive), leaving the aim button's manual
# mode stock. A menu move is invisible to the runtime checks above.
# ---------------------------------------------------------------------------
fail() { echo "bindfamilies: $*"; exit 1; }
awk '/^struct menuitem g_ImperfectSettingsMenuItems/,/^\};/' "$ROOT/port/src/optionsmenu.c" | grep -qF '"ADS Aiming"' \
	&& fail "ADS Aiming is still on the Imperfect Settings page (the Aim Mode row replaced it)"
awk '/^struct menuitem g_ImperfectSettingsMenuItems/,/^\};/' "$ROOT/port/src/optionsmenu.c" | grep -qF '"Aim Lock"' \
	|| fail "Aim Lock is not on the Imperfect Settings page"
awk '/^struct menuitem g_ImperfectSettingsMenuItems/,/^\};/' "$ROOT/port/src/optionsmenu.c" | grep -qF '"Weapon Melee"' \
	|| fail "Weapon Melee is not on the Imperfect Settings page (renamed from Melee Button)"
awk '/^struct menuitem g_ExtendedDabsModCameraMenuItems/,/^\};/' "$ROOT/port/src/optionsmenu.c" | grep -qF '"ADS Aiming"' \
	&& fail "ADS Aiming is still on Dab's Camera page as well"
awk '/^struct menuitem g_ExtendedDabsModPlayerMenuItems/,/^\};/' "$ROOT/port/src/optionsmenu.c" | grep -qF '"Melee Button"' \
	&& fail "the old Melee Button row (old name) is still on Dab's Player page"
grep -qE '^[[:space:]]*true,[[:space:]]+// codaiming' "$ROOT/src/game/modoptions.c" \
	|| fail "ADS Aiming no longer defaults on for a fresh install"
grep -qF 'g_Vars.currentplayer->adsactive = PLAYER_EXTCFG().aimmode' "$ROOT/src/game/bondmove.c" \
	|| fail "nothing derives the ADS state from the Aim Mode in bondmove"
grep -qF '&& player->adsactive' "$ROOT/src/game/bondgun.c" \
	|| fail "the sight raise no longer follows the Fire Left bind in ADS Mode"
grep -qF 'spread *= 1.0f - 0.5f * player->codaimfrac;' "$ROOT/src/game/bondgun.c" \
	|| fail "ADS no longer tightens spread as the gun comes up"

# ---------------------------------------------------------------------------
# Akimbo binds live on the Key Bindings pages now, and nothing rewrites binds
# at startup. The akimbo rows used to sit under the Akimbo Triggers checkbox
# on Imperfect Settings, editing the same contkeys as the main lists through
# a 4-slot dropdown with no player picked. They are gone from there and from
# modMenuBinds, the contkeys keep their main-list rows (Fire Left / Aim for
# the left trigger's two jobs - fire left, or the Aim Mode's aim), and main.c
# no longer applies the Akimbo Triggers or melee templates over a player's
# binds at startup - both are baked into the PC defaults instead.
# ---------------------------------------------------------------------------
for ck in CK_0040 CK_ZTRIG CK_0080 CK_DPAD_R CK_DPAD_U CK_DPAD_D; do
	awk '/^struct menuitem g_ImperfectSettingsMenuItems/,/^\};/' "$ROOT/port/src/optionsmenu.c" | grep -qF "$ck" \
		&& fail "the akimbo bind row for $ck is still on the Imperfect Settings page"
done
awk '/^static const struct menubind modMenuBinds/,/^\};/' "$ROOT/port/src/optionsmenu.c" | grep -qE 'CK_0040|CK_0080|CK_ZTRIG|CK_DPAD_R|CK_DPAD_U|CK_DPAD_D' \
	&& fail "an akimbo bind is still in modMenuBinds"
grep -qF '"PD-Aim\n"' "$ROOT/port/src/optionsmenu.c" \
	&& fail "the PD-Aim row is back - the aim buttons merged into Aim Mode"
grep -qF '"Fire Left / Aim\n"' "$ROOT/port/src/optionsmenu.c" \
	|| fail "the Fire Left row does not carry its Aim label"
grep -qF '"COD Style Aiming"' "$ROOT/port/src/optionsmenu.c" \
	&& fail "COD Style Aiming is still the menu name (ADS Aiming now)"
grep -qF 'inputApplyAkimboTriggers(1)' "$ROOT/port/src/main.c" \
	&& fail "Akimbo Triggers is still applied at startup"
grep -qF 'inputApplyMeleeButton(1)' "$ROOT/port/src/main.c" \
	&& fail "the melee button layout is still applied at startup"
grep -qF 'inputApplyAkimboTriggersCtrl(cidx, 1)' "$ROOT/port/src/input.c" \
	|| fail "the akimbo layout is not baked into the PC defaults"
grep -qF 'inputApplyMeleeButtonCtrl(cidx, 1)' "$ROOT/port/src/input.c" \
	|| fail "the melee layout is not baked into the PC defaults"
grep -qF '{ CK_0200,' "$ROOT/port/src/optionsmenu.c" \
	|| fail "the Melee bind has no row on the Key Bindings pages"
awk '/^static const struct menubind menuBinds/,/^\};/' "$ROOT/port/src/optionsmenu.c" | grep -q 'CK_DPAD_R' \
	&& fail "the menu-only D-Pad Right row is back (menus read the pad's D-pad directly)"
grep -qF 'inputDpadButtons(latchidx' "$ROOT/src/game/menu.c" \
	|| fail "menus do not read the pad's physical D-pad"
grep -qF 'inputPadFaceButtons(latchidx' "$ROOT/src/game/menu.c" \
	|| fail "menus do not read the pad's physical A/B as accept/cancel"
grep -q 'n64name' "$ROOT/port/src/optionsmenu.c" \
	&& fail "the N64 naming scheme is back in the bind rows"
grep -qF 'menuhandlerStickToggle' "$ROOT/port/src/optionsmenu.c" \
	|| fail "the stick toggle rows are gone from the bind pages"
awk '/^static const struct menubind menuBinds/,/CK_C_U/' "$ROOT/port/src/optionsmenu.c" | grep -q 'CK_C_U' \
	|| fail "Forward is not the first bind row any more"
grep -qF 'item - base - 2' "$ROOT/port/src/optionsmenu.c" \
	|| fail "bindDeviceRow lost its stick-row offset"
awk '/^static MenuItemHandlerResult menuhandlerBindDevice/,/^}/' "$ROOT/port/src/optionsmenu.c" | grep -q 'CK_C_U' \
	|| fail "the C-button rows are not hidden on the Controller page"

# ---------------------------------------------------------------------------
# The 2026-12-16 pad defaults and Jump's removal. The PC pad table is what a
# fresh install and Reset to PC Defaults both write: B is the melee button,
# the right stick click is crouch, RB is fire mode. The Akimbo template puts
# Fire Mode Left on the left bumper beside PD-Aim, and Jump is disabled at
# modIsJumpEnabled with its menu row greyed out.
# ---------------------------------------------------------------------------
grep -qF '{ CK_0200,   SDL_CONTROLLER_BUTTON_B' "$ROOT/port/src/input.c" \
	|| fail "the melee button is not on B in the PC pad defaults"
grep -qF '{ CK_8000,   SDL_CONTROLLER_BUTTON_RIGHTSTICK' "$ROOT/port/src/input.c" \
	|| fail "crouch is not on the right stick click in the PC pad defaults"
grep -qF 'inputEnsureBind(ctrl, CK_0080, lb)' "$ROOT/port/src/input.c" \
	|| fail "Fire Mode Left is not on the left bumper in the akimbo template"
grep -qF 'Jump is removed for now' "$ROOT/src/game/modoptions.c" \
	|| fail "modIsJumpEnabled does not hold jump off"
awk '/^static MenuItemHandlerResult menuhandlerModJump\(/,/^}/' "$ROOT/port/src/optionsmenu.c" | grep -q 'MENUOP_CHECKDISABLED' \
	|| fail "the Jump row is not greyed out"
grep -qF 'inputEnsureBindHold(ctrl, CK_DPAD_U, rb)' "$ROOT/port/src/input.c" \
	|| fail "the right hand menu is not a hold bind on RB in the akimbo template"
grep -qF '"/HOLD"' "$ROOT/port/src/input.c" \
	|| fail "hold binds are not written to pd.ini with the /HOLD suffix"
grep -qF 'inputBindPressedPad' "$ROOT/port/src/input.c" \
	|| fail "the pad translation lost its hold deferral"
grep -q 'INPUT_BIND_HOLD_MS' "$ROOT/port/src/input.c" \
	|| fail "the hold threshold is counted in frames again, not in ms"
grep -q 'INPUT_BIND_HOLD_TICKS' "$ROOT/port/src/input.c" \
	&& fail "the frame-counted hold threshold is back"
grep -qF 'inputConsumeHoldPulses(idx)' "$ROOT/port/src/input.c" \
	|| fail "tap pulses are not latched until a pad read consumes them (a net tick can eat one)"
grep -qF 'bgunAltSwitchOnPress' "$ROOT/src/game/bondmove.c" \
	|| fail "the alt button is back to switching only on release"
grep -qF 'Set hold' "$ROOT/port/src/optionsmenu.c" \
	|| fail "the hold dropdown option is a flip again, not a Set/Clear pair"
grep -qF 'g_PlayersWithControl[g_Vars.currentplayernum]' "$ROOT/src/game/prop.c" \
	|| fail "the melee button reads the pad again under a seat's own menu"
grep -qF 's_MenuSettle' "$ROOT/port/src/net/netplayers.c" \
	|| fail "a menu's close keys are back in the commands before the pad lets go"
grep -qF 'menutextAimMode' "$ROOT/port/src/optionsmenu.c" \
	|| fail "the Aim Mode row is gone from the device pages"
grep -qF 'LANG_N("PD-Aim' "$ROOT/port/src/optionsmenu.c" \
	&& fail "the PD-Aim bind row is back - the two aim buttons merged into Aim Mode"
grep -qF 'aimbuttons = (PLAYER_EXTCFG().aimmode && !bgunWeaponHasOwnAimMode(bgunGetWeaponNum(HAND_RIGHT))) ? 0 : BUTTON_FIRELEFT' "$ROOT/src/game/bondmove.c" \
	|| fail "the PC aim button is not the Aim Mode's Fire Left bind again"
grep -qF 'PLAYER_EXTCFG().aimmode' "$ROOT/src/game/bondmove.c" \
	|| fail "adsactive no longer follows the per-player Aim Mode"
grep -qF 'inputFrameSeq()' "$ROOT/src/game/menu.c" \
	|| fail "the menu's once-per-frame edge latch is gone - one press fires the menu per net tick again"
grep -qF 'menu->sellatch' "$ROOT/src/game/menu.c" \
	|| fail "the menu's once-per-press release latch is gone - a press announced on two frames fires twice (End Game popup)"
grep -qF '(g_NetMode != NETMODE_NONE) ? 0 : contpadnums[i]' "$ROOT/src/game/menu.c" \
	|| fail "the menu's physical D-pad latch is indexed by seat again - online clients' hardcode is dead"
grep -qF 'inputs->leftright * page' "$ROOT/src/game/menuitem.c" \
	|| fail "lists no longer page with left/right - the weapons list is back to one row at a time"
grep -qF 'NET_PROTOCOL_VERSION 59' "$ROOT/port/include/net/netproto.h" \
	|| fail "SLOTCFG's aimmode field was not carried on protocol 55"
grep -qF 'PF(leftaltdowntime)' "$ROOT/port/src/net/netpredict.c" \
	|| fail "the left alt timer is not a prediction field"
grep -qF 'L_CBUTTONS | L_JPAD | BUTTON_FIREMODELEFT' "$ROOT/src/game/menu.c" \
	|| fail "menus do not read D-pad left (the fire mode button moved to the bumper)"
grep -qF 'bgunProcessInputAltButtonLeft' "$ROOT/src/game/bondmove.c" \
	|| fail "the left hand has no alt-button processor"

echo "bindfamilies: as expected"
