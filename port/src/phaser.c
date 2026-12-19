/**
 * The Phaser: heat-driven kill damage, the stun's shield, and beam reflection
 * (phaser.h, invitems.c, chr.c, prop.c, chraction.c).
 *
 * The killing beam's damage climbs with the weapon's heat: cold it deals its
 * base, two-thirds of the bar doubles it and it stays there (phaserHeatMult).
 * The stun deals its base without scaling and gives back what it deals, to the
 * shooter, as shield - the coop respawn code moves shield between players the
 * same way (player.c), so the primitives are the game's own.
 *
 * Both beams reflect: a beam that strikes a wall or prop bounces off it (up to
 * three times), each reflection dealing three-quarters of the last and hitting
 * whatever it finds around the corner. A chr absorbs the beam - it is damaged,
 * not reflected off. The bounce pass re-casts its own rays with the game's hit
 * tests, records its segments for propsRenderBeams to draw, and draws no
 * random number, so a replay plays the same game.
 */
#include <ultra64.h>
#include <string.h>
#include "platform.h"
#include "constants.h"
#include "types.h"
#include "bss.h"
#include "data.h"
#include "game/chraction.h"
#include "game/player.h"
#include "game/chr.h"
#include "game/propobj.h"
#include "game/prop.h"
#include "game/bg.h"
#include "game/gunfx.h"
#include "game/game_0b0fd0.h"
#include "heat.h"
#include "phaser.h"

f32 phaserHeatMult(void)
{
	// The Phaser's heat lives in whichever hand holds it; the other hand's bar
	// is kept at zero, so the higher of the two is the Phaser's.
	f32 heat = heatGet(HAND_LEFT);
	f32 other = heatGet(HAND_RIGHT);

	if (other > heat) {
		heat = other;
	}

	// Cold deals the base, and the bar's two-thirds point doubles it
	f32 frac = heat * 1.5f;

	if (frac > 1.0f) {
		frac = 1.0f;
	}

	return 1.0f + frac;
}

void phaserStunShield(f32 damage)
{
	f32 frac = playerGetShieldFrac() + damage * 0.5f / 8.0f; // half the damage dealt, and a full shield is 8 chr units

	if (frac > 1.0f) {
		frac = 1.0f;
	}

	playerSetShieldFrac(frac);
}

// --- reflection ----------------------------------------------------------------

#define PHASER_MAX_BOUNCES 3
#define PHASER_BOUNCE_REACH 4096.0f   // how far one reflected leg runs before it simply ends
#define PHASER_BOUNCE_EPS 4.0f        // a hit closer than this is the surface we just left

struct phaserBounceSeg {
	struct coord from;
	struct coord to;
	u8 colourmode;
};

static struct phaserBounceSeg s_Segs[PHASER_MAX_BOUNCES];
static s32 s_NumSegs;

// What a bounce ray struck. The hit's fields are copied out (the shotdata the
// tests wrote them into is local to the cast), so nothing dangles.
struct phaserRayHit {
	bool found;
	f32 distance;
	struct coord pos;
	struct coord normal;
	struct chrdata *chr;        // the chr struck, or NULL for a wall or prop
	s32 hitpart;
	struct prop *hitprop;
	struct modelnode *node;
	struct model *model;
	s32 side;
};

void phaserReflectClear(void)
{
	s_NumSegs = 0;
}

Gfx *phaserReflectRender(Gfx *gdl)
{
	for (s32 i = 0; i < s_NumSegs; i++) {
		// 0xAABBGGRR, which PD_BE32 inside beamRenderGeneric lays down as the
		// RDP's RGBA: the same red and blue the main beam tints to by mode.
		u32 colour = s_Segs[i].colourmode == BEAM_COLOUR_STUN ? 0xffff783c : 0xff2828ff;

		gdl = beamRenderGeneric(gdl, g_TexLaserConfigs, 2, &s_Segs[i].from, colour, 4, &s_Segs[i].to, colour);
	}

	return gdl;
}

static void phaserSegAdd(struct coord *from, struct coord *to, u8 colourmode)
{
	if (s_NumSegs >= PHASER_MAX_BOUNCES) {
		return;
	}

	s_Segs[s_NumSegs].from = *from;
	s_Segs[s_NumSegs].to = *to;
	s_Segs[s_NumSegs].colourmode = colourmode;
	s_NumSegs++;
}

// Cast one ray and report the nearest thing it strikes: a chr, a prop, or a
// wall. The same hit tests the shot function uses, over the same on-screen
// rooms, so a bounce lands where the beam itself would.
static void phaserBounceRaycast(struct coord *from, struct coord *dir, struct phaserRayHit *out)
{
	struct coord to;

	out->found = false;
	out->distance = PHASER_BOUNCE_REACH;
	out->chr = NULL;
	out->hitpart = 0;
	out->hitprop = NULL;
	out->node = NULL;
	out->model = NULL;
	out->side = 0;
	out->normal.f[0] = 0;
	out->normal.f[1] = 1;
	out->normal.f[2] = 0;

	to.f[0] = from->f[0] + dir->f[0] * PHASER_BOUNCE_REACH;
	to.f[1] = from->f[1] + dir->f[1] * PHASER_BOUNCE_REACH;
	to.f[2] = from->f[2] + dir->f[2] * PHASER_BOUNCE_REACH;

	// Walls, over every room the segment passes through. The camera's portal
	// walk and its on-screen rooms do not cover a reflected ray that heads off
	// at an angle - sideways, back down a corridor, away from the view - so it
	// found the next wall on one frame and missed it the next. The bounce
	// resolves the rooms itself: shotGeRooms over an empty seed collects every
	// room whose box the line enters, deterministically, wherever it points.
	{
		RoomNum rooms[512];
		RoomNum *testrooms;

#ifndef PLATFORM_N64
		RoomNum empty[1] = { -1 };

		shotGeRooms(from, &to, empty, rooms, ARRAYCOUNT(rooms));
		testrooms = rooms;
#else
		bgGetForceOnscreenRooms(rooms, ARRAYCOUNT(rooms));
		testrooms = rooms;
#endif

		for (s32 i = 0; testrooms[i] != -1; i++) {
			struct hitthing ht;

			if (bgTestHitInRoom(from, &to, testrooms[i], &ht)) {
				f32 dx = ht.pos.f[0] - from->f[0];
				f32 dy = ht.pos.f[1] - from->f[1];
				f32 dz = ht.pos.f[2] - from->f[2];
				f32 d = sqrtf(dx * dx + dy * dy + dz * dz);

				if (d > PHASER_BOUNCE_EPS && d < out->distance) {
					out->distance = d;
					out->pos = ht.pos;
					out->normal = ht.unk0c;
					out->found = true;
					out->chr = NULL;
				}
			}
		}
	}

	// Chrs and props, with the game's own hit tests into a scratch shotdata.
	{
		struct shotdata sd;

		memset(&sd, 0, sizeof(sd));
		sd.gunpos3d = *from;
		sd.gundir3d = *dir;
		sd.penetration = 1;

		for (struct prop **p = g_Vars.endonscreenprops - 1; p >= g_Vars.onscreenprops; p--) {
			struct prop *prop = *p;

			if (!prop) {
				continue;
			}

			if (prop->type == PROPTYPE_CHR || (prop->type == PROPTYPE_PLAYER && prop->chr)) {
				chrTestHit(prop, &sd, true, true);
			} else if (prop->type == PROPTYPE_OBJ || prop->type == PROPTYPE_WEAPON || prop->type == PROPTYPE_DOOR) {
				objTestHit(prop, &sd);
			}
		}

		for (s32 i = 0; i < ARRAYCOUNT(sd.hits); i++) {
			if (!sd.hits[i].prop || sd.hits[i].distance <= PHASER_BOUNCE_EPS
					|| sd.hits[i].distance >= out->distance) {
				continue;
			}

			struct prop *root = sd.hits[i].prop;

			while (root->parent) {
				root = root->parent;
			}

			out->distance = sd.hits[i].distance;
			out->pos = sd.hits[i].pos;
			out->normal = sd.hits[i].hitthing.unk0c;
			out->found = true;
			out->hitpart = sd.hits[i].hitpart;
			out->hitprop = sd.hits[i].prop;
			out->node = sd.hits[i].bboxnode;
			out->model = sd.hits[i].model;
			out->side = sd.hits[i].hitthing.unk28 / 2;
			out->chr = (root->type == PROPTYPE_CHR || root->type == PROPTYPE_PLAYER) ? root->chr : NULL;
		}
	}
}

// Reflect unit `dir` about the surface normal into `out`. The hit's normal is
// the triangle's raw face normal - an unnormalized cross product (bg.c's
// func0002f560, its length twice the triangle's area) - so scale it to unit
// first: reflecting off a long normal over-subtracts the normal component and
// sends the beam off along the normal instead of at the incidence angle.
static void phaserReflectDir(struct coord *dir, struct coord *normal, struct coord *out)
{
	f32 nlen = sqrtf(normal->f[0] * normal->f[0] + normal->f[1] * normal->f[1] + normal->f[2] * normal->f[2]);
	f32 nx;
	f32 ny;
	f32 nz;
	f32 dot;
	f32 len;

	if (nlen > 0.00001f) {
		nx = normal->f[0] / nlen;
		ny = normal->f[1] / nlen;
		nz = normal->f[2] / nlen;
	} else {
		nx = 0.0f;
		ny = 1.0f;
		nz = 0.0f;
	}

	dot = dir->f[0] * nx + dir->f[1] * ny + dir->f[2] * nz;

	out->f[0] = dir->f[0] - 2.0f * dot * nx;
	out->f[1] = dir->f[1] - 2.0f * dot * ny;
	out->f[2] = dir->f[2] - 2.0f * dot * nz;

	len = sqrtf(out->f[0] * out->f[0] + out->f[1] * out->f[1] + out->f[2] * out->f[2]);

	if (len > 0.00001f) {
		out->f[0] /= len;
		out->f[1] /= len;
		out->f[2] /= len;
	}
}

void phaserReflectBeam(struct coord *origin, struct coord *dir, struct gset *gset,
		struct prop *aprop, u8 colourmode)
{
	struct phaserRayHit hit;
	struct coord curDir = *dir;
	struct coord curPos;
	struct coord normal;
	f32 damage;
	f32 len;
	bool isStun = colourmode == BEAM_COLOUR_STUN;

	len = sqrtf(curDir.f[0] * curDir.f[0] + curDir.f[1] * curDir.f[1] + curDir.f[2] * curDir.f[2]);

	if (len > 0.00001f) {
		curDir.f[0] /= len;
		curDir.f[1] /= len;
		curDir.f[2] /= len;
	}

	phaserBounceRaycast(origin, &curDir, &hit);

	// The beam's own first leg is the shot function's: a chr there has already
	// been damaged and absorbs the beam, and a miss has nothing to bounce off.
	if (!hit.found || hit.chr) {
		return;
	}

	curPos = hit.pos;
	normal = hit.normal;
	damage = gsetGetDamage(gset);

	if (!isStun) {
		damage *= phaserHeatMult();
	}

	for (s32 bounce = 0; bounce < PHASER_MAX_BOUNCES; bounce++) {
		struct coord newDir;
		struct phaserRayHit bhit;
		struct coord end;

		phaserReflectDir(&curDir, &normal, &newDir);
		phaserBounceRaycast(&curPos, &newDir, &bhit);

		end.f[0] = curPos.f[0] + newDir.f[0] * PHASER_BOUNCE_REACH;
		end.f[1] = curPos.f[1] + newDir.f[1] * PHASER_BOUNCE_REACH;
		end.f[2] = curPos.f[2] + newDir.f[2] * PHASER_BOUNCE_REACH;

		phaserSegAdd(&curPos, bhit.found ? &bhit.pos : &end, colourmode);

		damage *= 0.75f;

		if (!bhit.found) {
			break;
		}

		if (bhit.chr) {
			func0f0341dc(bhit.chr, damage, &newDir, gset, aprop, bhit.hitpart,
					bhit.hitprop, bhit.node, bhit.model, bhit.side, NULL);

			if (isStun) {
				phaserStunShield(damage);
			}

			break; // the chr absorbed it
		}

		curPos = bhit.pos;
		normal = bhit.normal;
		curDir = newDir;
	}
}