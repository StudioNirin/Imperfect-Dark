#!/bin/bash
# sentries.sh - the three deployable Laptop Gun variants.
# Source pins for the weapon rows, deployment rules, setup migration and netpath.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
status=0
fail() { echo "FAIL sentries: $1"; status=1; }
pin() { grep -qF "$1" "$ROOT/$2" || fail "missing '$1' in $2"; }

pin '/*0x95*/ WEAPON_SENTRYGUN,' src/include/constants.h
pin '/*0x96*/ WEAPON_SENTRYSHOTGUN,' src/include/constants.h
pin '/*0x97*/ WEAPON_SENTRYSNIPER,' src/include/constants.h
pin '#define MPSETUP_VERSION_SENTRYGUN 22' src/include/constants.h
pin '#define MPSETUP_VERSION_SENTRYSHOTGUN 23' src/include/constants.h
pin '#define MPSETUP_VERSION_SENTRYSNIPER 24' src/include/constants.h
pin '#define MPSETUP_VERSION_LATEST MPSETUP_VERSION_ENERGYSWORD' src/include/constants.h
pin '#define NET_PROTOCOL_VERSION 59' port/include/net/netproto.h

pin '[WEAPON_SENTRYGUN        ] = &invitem_sentrygun,' src/game/invitems.c
pin '[WEAPON_SENTRYSHOTGUN    ] = &invitem_sentryshotgun,' src/game/invitems.c
pin '[WEAPON_SENTRYSNIPER     ] = &invitem_sentrysniper,' src/game/invitems.c
pin 'invanim_laptopgun_shoot' src/game/invitems.c
pin 'invanim_sentryvariant_shoot' src/game/invitems.c
pin 'invanim_laptopgun_reload' src/game/invitems.c
pin 'SFX_PICKUP_GUN, // pickup sound' src/game/invitems.c

pin '{ WEAPON_LAPTOPGUN,     WEAPON_RCP45,       200, 1, 0,  0,   0, 0, 1, SFX_8044 },' src/game/propobj.c
pin '{ WEAPON_SENTRYGUN,     WEAPON_RCP45,       100, 1, 5, 60,  0, 1, 1, SFX_8044 },' src/game/propobj.c
pin '{ WEAPON_SENTRYSHOTGUN, WEAPON_SENTRYSHOTGUN, 20, 6, 0,  0, 48, 1, 0, SFX_FIRE_SHOTGUN },' src/game/propobj.c
pin '{ WEAPON_SENTRYSNIPER,  WEAPON_SENTRYSNIPER, 10, 1, 0,  0, 120, 1, 0, SFX_8066 },' src/game/propobj.c
pin 'sentryTraceShot' src/game/propobj.c
pin 'hitCreate(&result->shotdata' src/game/propobj.c
pin 'sentryDetailedHit' src/game/propobj.c
pin 'sentryCaptureHit(prop, &sp7c, arg7, arg8, hitpart, spcc, sp78, sp74, model)' src/game/propobj.c
pin 'sentryCaptureHit(prop, &thing1, arg7, arg8, hitpart, spe4, mtxindex1, node1, model)' src/game/propobj.c
pin 'sentryApplyChrPartEffects' src/game/propobj.c
pin 'objHitIsGlass' src/game/propobj.c
pin 'objHandleWindowedGlassHit(obj, hit)' src/game/propobj.c
pin 'struct coord end = rayend;' src/game/propobj.c
pin 'netEvAutogunShot' src/game/propobj.c
pin 'sentryNetClientShot' src/game/propobj.c
pin 'sentryDeploymentSetWeapon' src/game/propobj.c
pin 'sentryCalculateSpread' src/game/propobj.c
pin 'sentryDeploymentReset(laptop, gset->weaponnum)' src/game/propobj.c
pin 'g_SentryDeployments' src/game/setup.c

pin 'NETAUTOGUN_VARIANT_BURST' port/include/net/netsnap.h
pin 'NETAUTOGUN_VARIANT_SHOTGUN' port/include/net/netsnap.h
pin 'NETAUTOGUN_VARIANT_SNIPER' port/include/net/netsnap.h
pin 'NETAUTOGUN_DEACTIVATED' port/include/net/netsnap.h
pin 'sentryDeploymentForAutogun' port/src/net/netents.c
pin 'sentryDeploymentSetWeapon' port/src/net/netpuppets.c

pin 'Gfx *sentryLaserRender' src/game/gunfx.c
pin 'if ((autogunprop->flags & PROPFLAG_ONTHISSCREENTHISTICK) == 0) {' src/game/propobj.c
pin 'model->matrices = gfxAllocate(model->definition->nummatrices * sizeof(Mtxf));' src/game/propobj.c
pin 'objInitMatrices(autogunprop);' src/game/propobj.c
pin '} else if (model->matrices == NULL) {' src/game/propobj.c
pin 'result->anydamage = true' src/game/propobj.c
pin 'result->missed = blocking && blockingbg' src/game/propobj.c
pin 'result->missed && !result->anydamage && !result->friendly' src/game/propobj.c
pin 'dir.x = (hitpos.x - gunpos.x) / distance;' src/game/propobj.c
pin 'dir.y = (hitpos.y - gunpos.y) / distance;' src/game/propobj.c
pin 'dir.z = (hitpos.z - gunpos.z) / distance;' src/game/propobj.c
pin 'laser->dir = dir;' src/game/propobj.c
pin 'laser->from = gunpos;' src/game/propobj.c
pin 'laser->maxdist = distance;' src/game/propobj.c
pin 'if (distance > 10000.0f) {' src/game/propobj.c
pin 'sentryVariantsInitPickupNames' src/game/propobj.c

# The sentry sight is one stored beam: the renderer derives a single far
# endpoint from from/dir/maxdist, draws an untextured solid-red beam of
# fixed width from the muzzle to that endpoint, and centres its dot on
# the same endpoint. Scope these to sentryLaserRender() so the Falcon 2
# held-gun sight and the shared beam helpers keep their own behaviour.
SENTRY_RENDER=$(awk '/^Gfx \*sentryLaserRender\(/,/^}/' "$ROOT/src/game/gunfx.c")
[ -n "$SENTRY_RENDER" ] || fail 'sentryLaserRender() not found in src/game/gunfx.c'
printf '%s\n' "$SENTRY_RENDER" | grep -qE 'far\.x = beam->from\.x \+ (dir|beam->dir)\.x \* beam->maxdist|far\.x \+= (dir|beam->dir)\.x \* beam->maxdist' \
	|| fail 'sentry beam endpoint is not computed from the stored beam'
printf '%s\n' "$SENTRY_RENDER" | grep -qE 'far\.y = beam->from\.y \+ (dir|beam->dir)\.y \* beam->maxdist|far\.y \+= (dir|beam->dir)\.y \* beam->maxdist' \
	|| fail 'sentry beam endpoint is not computed from the stored beam'
printf '%s\n' "$SENTRY_RENDER" | grep -qE 'far\.z = beam->from\.z \+ (dir|beam->dir)\.z \* beam->maxdist|far\.z \+= (dir|beam->dir)\.z \* beam->maxdist' \
	|| fail 'sentry beam endpoint is not computed from the stored beam'
# beam->maxdist appears only in the three far components, plus at most
# one maxdist guard: the beam halfwidth and the dot radius are fixed
# constants, not scaled by the distance to the endpoint.
maxdist_count=$(printf '%s\n' "$SENTRY_RENDER" | grep -c 'beam->maxdist')
{ [ "$maxdist_count" -eq 3 ] || [ "$maxdist_count" -eq 4 ]; } \
	|| fail 'sentry beam width or dot size scales with beam->maxdist'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'const f32 halfwidth = 3.0f;' \
	|| fail 'sentry beam does not use the Falcon-equivalent fixed halfwidth'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'const f32 dotextent = 3.0f;' \
	|| fail 'sentry dot does not use the fixed endpoint extent'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'camIsPosInScreenBox(&sample, halfwidth, &slot)' \
	|| fail 'sentry beam is not segment-tested against the screen box'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'if (!beamvisible) {' \
	|| fail 'sentry beam does not hide only when no sample is in view'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'if (farvisible) {' \
	|| fail 'sentry dot is not gated on the endpoint being in view'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'gDPSetRenderMode(gdl++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);' \
	|| fail 'sentry beam and dot are not depth-tested'
if printf '%s\n' "$SENTRY_RENDER" | grep -qF 'G_RM_AA_XLU_SURF'; then
	fail 'sentry renderer still uses the non-depth-tested surface mode'
fi
if printf '%s\n' "$SENTRY_RENDER" | grep -qE 'far\.[xyz] [+-]=|far\.[xyz] = far\.'; then
	fail 'sentry dot endpoint is adjusted after the beam endpoint is computed'
fi
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'gfxAllocateColours(3)' \
	|| fail 'sentry beam does not use a three-entry alpha palette'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'colours[0].word = PD_BE32(0xff000033);' \
	|| fail 'sentry beam edge alpha is not 20%'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'colours[1].word = PD_BE32(0xff0000cc);' \
	|| fail 'sentry beam centre alpha is not 80%'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'colours[2].word = PD_BE32(0xff000033);' \
	|| fail 'sentry beam second edge alpha is not 20%'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'gSPColor(gdl++, osVirtualToPhysical(colours), 3);' \
	|| fail 'sentry beam does not upload three palette colours'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'gfxAllocateVertices(6)' \
	|| fail 'sentry beam does not use six vertices for its centre-shared quads'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'vertices[4].x = 0.0f;' \
	|| fail 'sentry beam has no near-centre vertex'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'vertices[5].x = far.x - beam->from.x;' \
	|| fail 'sentry beam has no far-centre vertex'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'vertices[4].colour = 4;' \
	|| fail 'sentry beam near-centre vertex does not use the centre palette entry'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'vertices[5].colour = 4;' \
	|| fail 'sentry beam far-centre vertex does not use the centre palette entry'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'gSPVertex(gdl++, osVirtualToPhysical(vertices), 6, 0);' \
	|| fail 'sentry beam does not emit six vertices'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'gDPSetCombineMode(gdl++, G_CC_SHADE, G_CC_SHADE);' \
	|| fail 'sentry beam is not drawn untextured with vertex colours'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'gSPVertex' \
	|| fail 'sentry beam is not drawn with direct vertices'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'gSPTri2' \
	|| fail 'sentry beam is not drawn with direct triangles'
printf '%s\n' "$SENTRY_RENDER" | grep -qE 'mtx4LoadTranslation\(&beam->from|beam->from\.[xyz] [-+] perp\.[xyz] \* halfwidth' \
	|| fail 'sentry beam does not start at the muzzle (beam->from)'
printf '%s\n' "$SENTRY_RENDER" | grep -qE '\(far\.x - beam->from\.x\)|far\.x [-+] perp\.x \* halfwidth' \
	|| fail 'sentry beam does not end at the shared far endpoint'
printf '%s\n' "$SENTRY_RENDER" | grep -qE '\(far\.y - beam->from\.y\)|far\.y [-+] perp\.y \* halfwidth' \
	|| fail 'sentry beam does not end at the shared far endpoint'
printf '%s\n' "$SENTRY_RENDER" | grep -qE '\(far\.z - beam->from\.z\)|far\.z [-+] perp\.z \* halfwidth' \
	|| fail 'sentry beam does not end at the shared far endpoint'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'dotpos.x = far.x + tocam.x * dotoffset;' \
	|| fail 'sentry dot render position is not offset from the shared far endpoint'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'dotpos.y = far.y + tocam.y * dotoffset;' \
	|| fail 'sentry dot render position is not offset from the shared far endpoint'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'dotpos.z = far.z + tocam.z * dotoffset;' \
	|| fail 'sentry dot render position is not offset from the shared far endpoint'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'mtx4LoadTranslation(&dotpos, &sp84);' \
	|| fail 'sentry dot is not drawn at its depth-offset render position'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'vertices[0].x = right.x * dotextent + up.x * dotextent;' \
	|| fail 'sentry dot does not span the fixed extent around far'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'vertices[2].x = -right.x * dotextent - up.x * dotextent;' \
	|| fail 'sentry dot does not span the fixed extent around far'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'vertices[i].s = 0;' \
	|| fail 'sentry beam vertices do not use fixed UVs'
printf '%s\n' "$SENTRY_RENDER" | grep -qF 'vertices[i].t = 0;' \
	|| fail 'sentry beam vertices do not use fixed UVs'
if printf '%s\n' "$SENTRY_RENDER" | grep -qF 'g_TexGeneralConfigs[3]'; then
	fail 'sentry beam still uses the textured laser beam texture'
fi
if printf '%s\n' "$SENTRY_RENDER" | grep -qF '0xff00001e'; then
	fail 'sentry beam still fades to the textured beam tail alpha'
fi

# sentryTickLaser() stores the muzzle and the traced, range-capped ray, and
# its visual collision query must restore exactly the perimeter-disabled
# state it found, not unconditionally re-enable the perimeter.
SENTRY_TICK=$(awk '/^static void sentryTickLaser\(/,/^}/' "$ROOT/src/game/propobj.c")
[ -n "$SENTRY_TICK" ] || fail 'sentryTickLaser() not found in src/game/propobj.c'
printf '%s\n' "$SENTRY_TICK" | grep -qF 'laser->from = gunpos;' \
	|| fail 'sentry laser does not start at the muzzle (gunpos)'
if printf '%s\n' "$SENTRY_TICK" | grep -qF '(autogunprop->flags & PROPFLAG_ONTHISSCREENTHISTICK) == 0 || model->matrices == NULL'; then
	fail 'sentry laser still invalidates solely because the turret is offscreen'
fi
# A blocked turret-to-muzzle line must not substitute the autogun origin
# for the muzzle. The cdTestLos10() branch hides the laser instead, so a
# stored beam always starts at the traced muzzle.
MUZZLE_GUARD=$(printf '%s\n' "$SENTRY_TICK" | awk '/cdTestLos10\(/{capture=1} capture {print; if (/^\t}$/) exit}')
[ -n "$MUZZLE_GUARD" ] || fail 'sentryTickLaser() has no cdTestLos10() muzzle guard'
printf '%s\n' "$MUZZLE_GUARD" | grep -qF 'laser->age = -1;' \
	|| fail 'blocked muzzle line does not invalidate the sentry laser'
printf '%s\n' "$MUZZLE_GUARD" | grep -qF 'return;' \
	|| fail 'blocked muzzle line does not hide the sentry laser before tracing'
if printf '%s\n' "$MUZZLE_GUARD" | grep -qF 'gunpos = autogunprop->pos;'; then
	fail 'sentryTickLaser() substitutes the autogun origin for the muzzle'
fi
if printf '%s\n' "$MUZZLE_GUARD" | grep -qF 'roomsCopy(autogunprop->rooms, gunrooms);'; then
	fail 'sentryTickLaser() resets gunrooms for the autogun-origin fallback'
fi
unset MUZZLE_GUARD
printf '%s\n' "$SENTRY_TICK" | grep -qF 'if (distance > 10000.0f) {' \
	|| fail 'sentry laser does not apply the range cap to the traced ray'
printf '%s\n' "$SENTRY_TICK" | grep -qF 'perimdisabled = (autogun->base.hidden & OBJHFLAG_PERIMDISABLED) != 0;' \
	|| fail 'sentryTickLaser() does not save the prior OBJHFLAG_PERIMDISABLED state'
printf '%s\n' "$SENTRY_TICK" | grep -qF 'propSetPerimEnabled(autogunprop, !perimdisabled);' \
	|| fail 'sentryTickLaser() does not restore the prior perimeter state'
if printf '%s\n' "$SENTRY_TICK" | grep -qF 'propSetPerimEnabled(autogunprop, true);'; then
	fail 'sentryTickLaser() unconditionally re-enables the perimeter'
fi
sentry_line() { printf '%s\n' "$SENTRY_TICK" | grep -n -m1 -F "$1" | cut -d: -f1; }
save_pos=$(sentry_line 'perimdisabled = (autogun->base.hidden & OBJHFLAG_PERIMDISABLED) != 0;')
disable_pos=$(sentry_line 'propSetPerimEnabled(autogunprop, false);')
query_pos=$(sentry_line 'cdExamLos08(&gunpos, gunrooms, &hitpos, CDTYPE_ALL, GEOFLAG_BLOCK_SHOOT)')
restore_pos=$(sentry_line 'propSetPerimEnabled(autogunprop, !perimdisabled);')
if [ -z "$save_pos" ] || [ -z "$disable_pos" ] || [ -z "$query_pos" ] || [ -z "$restore_pos" ] \
		|| [ "$save_pos" -ge "$disable_pos" ] || [ "$disable_pos" -ge "$query_pos" ] \
		|| [ "$query_pos" -ge "$restore_pos" ]; then
	fail 'sentryTickLaser() does not save and restore the perimeter state around the collision query'
fi
# No exit between disabling and restoring: every path out of the query
# must go through the restore, so the segment holds no return at all.
if [ -n "$disable_pos" ] && [ -n "$restore_pos" ] \
		&& printf '%s\n' "$SENTRY_TICK" | sed -n "${disable_pos},${restore_pos}p" | grep -q 'return'; then
	fail 'sentryTickLaser() can exit between disabling and restoring the perimeter'
fi
printf '%s\n' "$SENTRY_TICK" | grep -qF 'if ((autogun->base.flags & OBJFLAG_DEACTIVATED) || model == NULL || model->definition == NULL) {' \
	|| fail 'sentryTickLaser() lost its deactivation/null-model guard'
printf '%s\n' "$SENTRY_TICK" | grep -qF 'if (node == NULL) {' \
	|| fail 'sentryTickLaser() lost its missing-node guard'
printf '%s\n' "$SENTRY_TICK" | grep -qF 'if (nodeMtx == NULL) {' \
	|| fail 'sentryTickLaser() lost its missing-matrix guard'
# The stored direction is the traced hitpos - gunpos ray, normalised
# after the query (cdGetPos may move hitpos off the aim line) and
# before the 10000 cap, and the stores come after the cap.
norm_pos=$(sentry_line 'dir.x = (hitpos.x - gunpos.x) / distance;')
cap_pos=$(sentry_line 'if (distance > 10000.0f) {')
store_pos=$(sentry_line 'laser->maxdist = distance;')
dir_store_pos=$(sentry_line 'laser->dir = dir;')
if [ -z "$norm_pos" ] || [ -z "$cap_pos" ] || [ -z "$store_pos" ] || [ -z "$dir_store_pos" ] \
		|| [ "$query_pos" -ge "$norm_pos" ] || [ "$norm_pos" -ge "$cap_pos" ] \
		|| [ "$cap_pos" -ge "$store_pos" ] || [ "$cap_pos" -ge "$dir_store_pos" ]; then
	fail 'sentry laser is not stored as the normalised, range-capped traced ray'
fi
unset -f sentry_line

# objTickPlayer() must handle a laser sentry with no model before the first
# model dereference, invalidating the laser and clearing the onscreen flag
# instead of dereferencing a null model.
OBJ_TICK=$(awk '/^s32 objTickPlayer\(struct prop \*prop\)/,/^}/' "$ROOT/src/game/propobj.c")
[ -n "$OBJ_TICK" ] || fail 'objTickPlayer() not found in src/game/propobj.c'
NULL_MODEL_GUARD=$(printf '%s\n' "$OBJ_TICK" | awk '/if \(model == NULL && obj->type == OBJTYPE_AUTOGUN\)/ {capture=1; depth=0} capture {print; opens=gsub(/\{/, "{"); depth+=opens; closes=gsub(/\}/, "}"); depth-=closes; if (depth==0) exit}')
[ -n "$NULL_MODEL_GUARD" ] || fail 'objTickPlayer() has no sentry-only null-model guard'
printf '%s\n' "$NULL_MODEL_GUARD" | grep -qF 'sentryDeploymentForAutogun((struct autogunobj *)obj)' \
	|| fail 'null-model guard does not look up the sentry deployment'
printf '%s\n' "$NULL_MODEL_GUARD" | grep -qF 'variant != NULL && variant->laser' \
	|| fail 'null-model guard is not limited to laser sentry variants'
printf '%s\n' "$NULL_MODEL_GUARD" | grep -qF 'deployment->laser.age = -1;' \
	|| fail 'null-model guard does not invalidate the laser'
printf '%s\n' "$NULL_MODEL_GUARD" | grep -qF 'prop->flags &= ~PROPFLAG_ONTHISSCREENTHISTICK;' \
	|| fail 'null-model guard does not clear the onscreen flag'
printf '%s\n' "$NULL_MODEL_GUARD" | grep -qF 'return TICKOP_NONE;' \
	|| fail 'null-model guard does not return TICKOP_NONE'
guard_pos=$(printf '%s\n' "$OBJ_TICK" | grep -vE '^[[:space:]]*//' | grep -n -m1 -F 'if (model == NULL && obj->type == OBJTYPE_AUTOGUN)' | cut -d: -f1)
# First model-> dereference of any kind, not just the anim branch: the
# guard must run before model->definition, model->matrices and friends too.
model_pos=$(printf '%s\n' "$OBJ_TICK" | grep -vE '^[[:space:]]*//' | grep -n -m1 -F 'model->' | cut -d: -f1)
if [ -z "$guard_pos" ] || [ -z "$model_pos" ] || [ "$guard_pos" -ge "$model_pos" ]; then
	fail 'null-model guard is not before the first model dereference in objTickPlayer()'
fi

# Both saved-setup readers must use the same versioned widths.
[ "$(grep -c 'version >= MPSETUP_VERSION_SENTRYSNIPER ? NUM_MPWEAPONS' "$ROOT/src/game/mplayer/mplayer.c")" -eq 2 ] \
	|| fail 'the sentry setup width is missing from one of the read/write chains'
[ "$(grep -c 'version >= MPSETUP_VERSION_ENERGYSWORD ? NUM_MPWEAPONS' "$ROOT/src/game/mplayer/mplayer.c")" -eq 2 ] \
	|| fail 'the Energy Sword setup width is missing from one of the read/write chains'
[ "$(grep -c 'g_MpWeaponSetRandomFilters\[MPWEAPON_SENTRYSNIPER\] = 1' "$ROOT/src/game/mplayer/mplayer.c")" -eq 1 ] \
	|| fail 'the old-file Sentry Sniper default is missing'

pass() { echo "ok   sentries: $1"; }
if [ "$status" -eq 0 ]; then
	pass 'weapon rows, donor statistics, deployment caps, setup versions, net variant bits and laser renderer'
	echo "sentries: as expected"
else
	echo "sentries: failed"
fi
exit "$status"
