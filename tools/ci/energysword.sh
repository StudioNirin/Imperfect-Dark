#!/bin/bash
# energysword.sh - the Energy Sword (0x98): the combat knife's slash on the
# knife's own edited XBLA mesh, melee only, with a Combat Simulator row.
#
# Source pins: the appended number and its MP row, the slash-only clone with
# the knife untouched, the three alias hosts, the setup version and the net
# protocol that carry the row, and the simulant preference row. The runs
# below ask the game itself: --test-energysword for the aliases, the row
# and the stock knife, and --test-randomgroups for the versioned filter
# width that carries the new row.
#
#   tools/ci/energysword.sh
#
# Standalone: run it by hand after touching the Energy Sword, the combat
# knife or the MP weapon table's tail.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
BIN=${BIN:-$BUILD/pd.x86_64}
OUT=${OUT:-$BUILD/energysword-out}

status=0
fail() { echo "FAIL energysword: $1"; status=1; }
pass() { echo "ok   energysword: $1"; }
pin() { grep -qF -- "$1" "$ROOT/$2" || fail "missing '$1' in $2"; }

# --- the number, the row and the versions that carry it ----------------------
pin '/*0x98*/ WEAPON_ENERGYSWORD,' src/include/constants.h
pin '#define MPWEAPON_ENERGYSWORD      (MPWEAPON_SENTRYSNIPER + 1)' src/include/constants.h
pin '#define NUM_MPWEAPONS             (MPWEAPON_ENERGYSWORD + 1)' src/include/constants.h
pin '#define MPSETUP_VERSION_ENERGYSWORD 25' src/include/constants.h
pin '#define MPSETUP_VERSION_LATEST MPSETUP_VERSION_ENERGYSWORD' src/include/constants.h
pin '#define NET_PROTOCOL_VERSION 59' port/include/net/netproto.h
pin 'NUM_MPWEAPONS - MPWEAPON_RAILLASER == 15' port/src/geguns.c
pin '[WEAPON_ENERGYSWORD      ] = &invitem_energysword,' src/game/invitems.c
pin '{ WEAPON_ENERGYSWORD,       0,                    0,   0, 0, 1, 0,                   MODEL_PD_ENERGYSWORD,    256 },' \
	src/game/mplayer/mplayer.c
pin 'version >= MPSETUP_VERSION_ENERGYSWORD ? NUM_MPWEAPONS' src/game/mplayer/mplayer.c
[ "$(grep -c 'version >= MPSETUP_VERSION_ENERGYSWORD ? NUM_MPWEAPONS' "$ROOT/src/game/mplayer/mplayer.c")" -eq 2 ] \
	|| fail 'the Energy Sword setup width is missing from one of the read/write chains'
pin 'g_MpWeaponSetRandomFilters[MPWEAPON_ENERGYSWORD] = 1' src/game/mplayer/mplayer.c
pin 'energyswordInitNames();' src/game/mplayer/mplayer.c
pass 'appended at 0x98 with its own Combat Simulator row, setup version 25 and protocol 59'

# --- the clone ----------------------------------------------------------------
# The knife's slash animation, equip animation, hand placement and gunviscmds,
# on a melee function with no ammunition and no secondary. The combat knife's
# own row is not touched by any of this.
pin 'invanim_combatknife_slash, // fire animation: the knife'"'"'s slash' src/game/invitems.c
pin 'invanim_combatknife_equip, // equip animation: the knife'"'"'s' src/game/invitems.c
pin '{ &invfunc_energysword_slash, NULL }, // functions: slash only' src/game/invitems.c
pin '-1, // ammoindex: no ammunition' src/game/invitems.c
pin 'gunviscmds_knife, // gunviscmds: the knife'"'"'s, hides the left hand' src/game/invitems.c
pin 'FILE_GKNIFE, // hi model: the knife'"'"'s, until energyswordModelsRefresh() gives it the alias' src/game/invitems.c
pass 'cloned from the combat knife, slash only, no throw, no poison, no ammunition'

# --- the aliases and the body --------------------------------------------------
pin 'romdataRegisterAliasFile(s_PdEnergySwordProp, FILE_GKNIFE)' port/src/energysword.c
pin 'romdataRegisterAliasFile(s_PdEnergySwordChrProp, FILE_PCHRKNIFE)' port/src/energysword.c
pin 'romdataRegisterAliasFile(s_PdEnergySwordLodProp, FILE_GKNIFELOD)' port/src/energysword.c
pin 'case WEAPON_ENERGYSWORD:' src/game/playermgr.c
pin 'model = MODEL_PD_ENERGYSWORD;' src/game/playermgr.c
pin 'energyswordModelsRefresh();' port/src/main.c
pin 'energyswordModelsRefresh();' port/src/mod.c
pin '"${CMAKE_SOURCE_DIR}/model-packs/energy-sword/n64/*"' CMakeLists.txt
pin '"${CMAKE_SOURCE_DIR}/model-packs/energy-sword/xbla/*"' CMakeLists.txt
pin 'def fit_transform' models-custom/energy-sword/fit-to-n64.py
pin 'def write_held_pack' models-custom/energy-sword/fit-to-n64.py
pin 'def write_xbla_pack' models-custom/energy-sword/fit-to-n64.py
pin 'g node1' model-packs/energy-sword/n64/PdEnergySwordChr.obj
pin 's32 alternate;' port/src/xblamesh.c
pin 'm->alternate =' port/src/xblamesh.c
pin 'part = 1;' port/src/xblamesh.c
pin 'k >= packparts' port/src/xblamesh.c
pin 'static struct xblaMeshAliasBuilt *aliasBuilt;' port/src/xblamesh.c
pin 'xblaMeshEntryUsesAliasCache' port/src/xblamesh.c
pin '!romdataFileGetAliasHost(xblaMeshFileId)' port/src/xblamesh.c
pass 'three aliases over the knife files, a body that wears its own model state, refreshed on a mod swap'
pass 'N64 fallback and separate XBLA packs keep the stock knife and sword meshes distinct'
if python3 "$ROOT/tools/ci/energy-sword-model.py" "$ROOT"; then
	pass 'the separate packs turn both held poses blade-up and keep both blue blades'
else
	fail 'the held pack does not turn blade-up or keep its blue blade'
fi

# --- the simulant wants it -----------------------------------------------------
pin '[WEAPON_ENERGYSWORD]         = { 42, 40, 42,   40,   1, 0,' src/game/botinv.c
pass 'the preference table has an Energy Sword row, above the unarmed disarm score of 26 even at -15, single and dual'

# --- the shared melee path -----------------------------------------------------
# The sword uses the Falcon lock-on only on the right hand, follows the same
# Mods toggle, and marks the actual lunge strike for its knockback. The timer
# and strike delays use the game's 60 Hz clock and the selected gunscript.
pin 'bool meleeFalconIsLungeWeapon(const struct gset *gset);' src/include/game/prop.h
pin 'bool meleeFalconIsLungeHit(void);' src/include/game/prop.h
pin 'return (gset->weaponnum == WEAPON_UNARMED || gset->weaponnum == WEAPON_ENERGYSWORD)' src/game/prop.c
pin 'handnum == HAND_RIGHT && meleeFalconIsLungeWeapon(&gset)' src/game/prop.c
pin 'handnum == HAND_RIGHT && meleeFalconIsLungeWeapon(&hand->gset)' src/game/bondgun.c
pin 'player->meleelungetime60 -= g_Vars.lvupdate60;' src/game/prop.c
pin 'forwardlen > 0.0001f' src/game/prop.c
pin 'ZOM_ENERGYSWORD_ANIMLEAD 24' src/game/prop.c
pin 'ZOM_FALCON_WHIP_ANIMLEAD 23' src/game/prop.c
pin 's_MeleeLungeHit = true;' src/game/prop.c
pin 'gset->weaponnum == WEAPON_ENERGYSWORD && meleeFalconIsLungeHit()' src/game/chraction.c
pin 'chrIsDead(target->chr)' src/game/prop.c
pin 'attack = current;' src/game/prop.c
pin 'handInflictMeleeDamage(handnum, &attack, false);' src/game/prop.c
pin 'weaponPlayWhooshSound(gset->weaponnum, player->prop);' src/game/prop.c
pin 'meleelockon' src/include/types.h
pin 'sightDrawAimer(gdl, (s32) crossx / g_ScaleX, crossy, 8, 5, 0x0000ff60);' src/game/sight.c
pin 'dumps/GknifelodZ-n64.obj' models-custom/energy-sword/fit-to-n64.py
pin 'source_face_signatures' models-custom/energy-sword/fit-to-n64.py
pass 'shared right-hand lunge, 60 Hz timing, explicit hit context and blue lock reticle'

# --- the runs ------------------------------------------------------------------
[ -x "$BIN" ] || { echo "no $BIN"; exit 1; }
[ -f "$BUILD/data/pd.ntsc-final.z64" ] || { echo "no $BUILD/data/pd.ntsc-final.z64"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/save"

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-energysword --exit-frame 120 \
	> "$OUT/energysword.log" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "run failed ($rc): see $OUT/energysword.log"; tail -20 "$OUT/energysword.log"; exit 2; }
grep -E "energysword test" "$OUT/energysword.log" | sed 's/^.*energysword test/energysword test/'
FAILED=$(grep -c "energysword test: FAIL" "$OUT/energysword.log")
[ "$FAILED" -gt 0 ] && { echo "energysword: $FAILED check(s) failed"; exit 1; }
grep -q "energysword test: 0 of .* checks failed" "$OUT/energysword.log" \
	|| { echo "energysword: the self-test never reported"; exit 1; }

( cd "$BUILD" && SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} timeout -k 5 120 "$BIN" \
	--savedir "$OUT/save" --skip-intro --no-sound --test-randomgroups --exit-frame 120 \
	> "$OUT/randomgroups.log" 2>&1 )
rc=$?
[ $rc -eq 0 ] || { echo "randomgroups run failed ($rc): see $OUT/randomgroups.log"; tail -20 "$OUT/randomgroups.log"; exit 2; }
FAILED=$(grep -c "randomgroups test: FAIL" "$OUT/randomgroups.log")
[ "$FAILED" -gt 0 ] && { echo "randomgroups: $FAILED check(s) failed"; exit 1; }
grep -q "version 25 keeps sentry and Energy Sword defaults" "$OUT/randomgroups.log" \
	|| { echo "randomgroups: the version 25 check never reported"; exit 1; }
pass 'the self-test and the versioned setup read-back agree'

if [ "$status" = 0 ]; then
	echo "energysword: as expected"
else
	echo "energysword: failed"
fi
exit "$status"
