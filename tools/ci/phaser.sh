#!/bin/bash
# phaser.sh - the Phaser (0x94): the Laser cloned whole with two modes of its
# own. Source pins: the appended number and its Combat Simulator row, the clone
# (models, flags, no ammo) with the Laser untouched, the ramp and the stun's
# shield where they hook in, the stream's reach lifted for it alone, the beam
# that draws and is tinted red/blue by mode with a body that holds the gun, and
# the setup version that carries its row.
#
#   tools/ci/phaser.sh
#
# Standalone: run it by hand after touching the Phaser, the Laser or the MP
# weapon table's tail.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)

status=0
fail() { echo "FAIL phaser: $1"; status=1; }
pass() { echo "ok   phaser: $1"; }
pin() { grep -qF "$1" "$ROOT/$2" || fail "missing '$1' in $2"; }

# --- the number and the row --------------------------------------------------
pin '/*0x94*/ WEAPON_PHASER,' src/include/constants.h
pin '#define MPWEAPON_PHASER           (MPWEAPON_BATTLERIFLE + 1)' src/include/constants.h
pin '#define MPSETUP_VERSION_PHASER 21' src/include/constants.h
pin '#define MPSETUP_VERSION_LATEST MPSETUP_VERSION_PHASER' src/include/constants.h
pin '[WEAPON_PHASER           ] = &invitem_phaser,' src/game/invitems.c
pin '{ WEAPON_PHASER,            0,                    0,   0, 0, 1, 0,                   MODEL_CHRLASER,         512 },' \
	src/game/mplayer/mplayer.c
# The fork-gun count the GE table asserts against, and the Combat Simulator
# row being last: the Phaser's, one past the battle rifle's.
pin 'NUM_MPWEAPONS - MPWEAPON_RAILLASER == 11' port/src/geguns.c
pin 'MPWEAPON_BATTLERIFLE == NUM_MPWEAPONS - 2' port/src/gemodels.c
pass 'appended at 0x94, its own Combat Simulator row, the setup version carrying it'

# --- the clone ----------------------------------------------------------------
# The Laser's models, hand position, flags and pickup, and no ammunition; the
# Laser's own row (0x1d) is not touched by any of this.
pin 'FILE_GLASER, // hi model:' src/game/invitems.c
pin '{ &invfunc_phaser_kill, &invfunc_phaser_stun }, // functions' src/game/invitems.c
pin 'invanim_laser_equip, // equip animation:' src/game/invitems.c
pin 'SFX_PICKUP_LASER, // pickup sound:' src/game/invitems.c
# The Laser's own beam flags, on the Phaser's row as well as its own
pin 'WEAPONFLAG2_LASERBEAM | WEAPONFLAG2_CROSSBEAM | WEAPONFLAG2_LASERFLIGHT' src/game/invitems.c
# Both modes are streams: the beam and the hum. The stun staggers as well.
pin 'FUNCFLAG_LASERSTREAM, // the beam and the hum' src/game/invitems.c
pin 'FUNCFLAG_LASERSTREAM | FUNCFLAG_MAKEDIZZY, // the beam, the hum, and the stagger' src/game/invitems.c
pass 'cloned from the Laser, models and flags and all, the Laser itself untouched'

# --- the heat damage and the stun ----------------------------------------------
# The killing beam's damage climbs with the weapon's heat; the stun holds its
# base. Damage is heat-driven now, not time-on-target (the old ramp is gone).
pin 'f32 phaserHeatMult(void)' port/src/phaser.c
pin 'weaponnum == WEAPON_PHASER && shotdata->gset.weaponfunc == FUNC_PRIMARY' src/game/chr.c
pin 'phaserdamage *= phaserHeatMult();' src/game/chr.c
pin 'the cold base; heat doubles it' src/game/invitems.c
pin 'phaserStunShield(phaserdamage);' src/game/chr.c
pin 'f32 frac = playerGetShieldFrac() + damage * 0.5f / 8.0f;' port/src/phaser.c
pass 'the killing beam damage climbs with heat, the stun holds its base, and the stun gives back half as shield'

# --- the push -----------------------------------------------------------------
# Every shot that lands shoves its target by a fixed impulse (chrDamage); the
# Phaser's beam shoves a quarter of that, for the player and the sim alike, and
# every other gun keeps the stock impulse.
pin 'boostscale *= 0.25f;' src/game/chraction.c
pass 'the Phaser hit-push is a quarter of the stock impulse, in both directions'

# --- the reflection -------------------------------------------------------------
# Both beams bounce off walls and props (a chr absorbs it): phaserReflectBeam
# re-casts from the hit, reflects off the surface normal, up to three times at
# three-quarters damage each. Hooked into the player's shot and the sim's beam,
# and drawn by propsRenderBeams.
pin 'void phaserReflectBeam(' port/src/phaser.c
pin 'damage *= 0.75f;' port/src/phaser.c
pin '#define PHASER_MAX_BOUNCES 3' port/src/phaser.c
# The bounce rays resolve rooms the way the shot function does - a portal walk
# from cam_room, the forced on-screen rooms, and shotGeRooms on a converted
# level - not bgGetForceOnscreenRooms alone, which found no wall on some stages.
pin 'portal00018148(from, &to, spc8, spb8, rooms, 30);' port/src/phaser.c
pin 'shotGeRooms(from, &to, rooms, gerooms' port/src/phaser.c
pin 'phaserReflectBeam(&shotdata.gunpos3d' src/game/prop.c
pin 'phaserReflectBeam(&gunpos, &reflectdir' src/game/chraction.c
pin 'gdl = phaserReflectRender(gdl);' src/game/propobj.c
pass 'both beams reflect off walls and props, three bounces at three-quarters damage, drawn for everyone'

# --- the reach ----------------------------------------------------------------
# The Laser's stream stops at 300 units; the Phaser's does not, and the Laser's
# 300 is left exactly where it was.
pin 'laserstream && shotdata.gset.weaponnum == WEAPON_PHASER ? 65536.0f : 300.0f' src/game/prop.c
pin 'shotdata.hits[i].distance > streamreach' src/game/prop.c
pass 'the Phaser''s stream reaches as far as its pulse; the Laser keeps its 300'

# --- the heat -----------------------------------------------------------------
# Climbs while firing, falls while not; at full it overloads - the bar holds at
# full and unfireable for five seconds, then drains quickly - and the gate stops
# the firing path while locked, with the bar showing it over the clip.
pin '#define HEAT_FULL_TICKS  150' port/src/heat.c
pin '#define HEAT_DRAIN_TICKS 120' port/src/heat.c
pin '#define HEAT_OVERLOAD_HOLD_TICKS  300' port/src/heat.c
pin '#define HEAT_OVERLOAD_DRAIN_TICKS 60' port/src/heat.c
pin 'if (heatLocked(handnum)) {' src/game/bondgun.c
pin 'heatTick(handnum, bgunGetWeaponNum(handnum)' src/game/prop.c
pin 'Gfx *bgunDrawHudHeat(Gfx *gdl' src/game/bondgun.c
pass 'heat climbs, overloads to a five-second lockout then a fast drain, gates the firing path and shows a bar'

# --- the visuals: a beam that draws, tinted, and a body that holds it ----------
# The Phaser was appended past the stock roster, and number-keyed whitelists did
# not know it: the local player's beam-creation switch (bondgun.c) and the
# character/sim beam switch (chraction.c) each drew nothing in the air, and the
# third-person body-model switch (playermgr.c) answered -1, so the body stood
# empty-handed with its arms at its sides. All three now name it, and the beam
# is tinted by mode - red for the killing beam, blue for the stunning one.
pin '#define BEAM_COLOUR_KILL 1' src/include/types.h
pin '#define BEAM_COLOUR_STUN 2' src/include/types.h
pin 'u8 colourmode;' src/include/types.h
# The beam is created for the Phaser at all - for the local player (bondgun.c)
# and for a simulant or another player (chraction.c) - and tinted from its
# function.
pin 'case WEAPON_PHASER:' src/game/bondgun.c
pin 'case WEAPON_PHASER:' src/game/chraction.c
pin 'colourmode = hand->gset.weaponfunc == FUNC_SECONDARY' src/game/gunfx.c
pin 'beam->colourmode = colourmode;' src/game/gunfx.c
pin 'if (beam->colourmode == BEAM_COLOUR_KILL)' src/game/gunfx.c
pin 'fireslot->beam.colourmode = weapon->gset.weaponfunc == FUNC_SECONDARY' src/game/chraction.c
# The first-person stream is a little thicker for the Phaser; only the Phaser
# tints its stream, so the colourmode is what marks it.
pin 'if (beam->colourmode != BEAM_COLOUR_NONE)' src/game/gunfx.c
# Every other beam stays untinted: beamCreate defaults it, and the autogun's two
# direct writes set it, so a stale byte never tints a stock tracer.
pin 'beam->colourmode = BEAM_COLOUR_NONE;' src/game/gunfx.c
pin 'beam->colourmode = BEAM_COLOUR_NONE;' src/game/propobj.c
# The body holds the Laser's held model, as the MP floor row names it.
pin 'case WEAPON_PHASER:' src/game/playermgr.c
pass 'the beam draws for the player and for sims, tinted red/blue by mode and thicker in first person; the body holds the Laser model'

# --- the simulant wants it -----------------------------------------------------
# The bot preference table's zero-row rule (botinv.c's own comment): no row, no
# simulant picks up, holds or fires the gun however it was dealt. The Phaser's
# row is the Laser's, cloned whole as it is.
pin '[WEAPON_PHASER]              = { 112, 112,' src/game/botinv.c
pass 'the preference table has a Phaser row, the Laser'"'"'s shape'

[ "$status" = 0 ] && echo "phaser: as expected"
exit "$status"