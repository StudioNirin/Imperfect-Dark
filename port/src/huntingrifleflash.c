/**
 * The hunting rifle's muzzle flash, drawn in code.
 *
 * The hunting rifle wears the sniper rifle's model, whose parts list carries none of
 * the muzzle-flash toggles and sprite positions the game's flash path
 * (bgun0f0a4e44, bgun0f0a5550) reads - so the model can neither fire a flash
 * nor have one added to it by the pack or the row. This draws one instead, in
 * the DMR's own render path, gated on the same hand->flashon the model flash
 * uses.
 *
 * The flame is a code-drawn starburst: a screen-parallel burst of spikes
 * radiating outward from a hot centre, just past the barrel tip, with each
 * vertex coloured on a hot-to-cool gradient. It is deliberately not the
 * model's own star gunfire sprite (the model carries none, and the game's own
 * flash sprite is a display list of opaque vertices baked into the model -
 * not a quad a port can draw from). It reads as a muzzle flash whatever pose
 * the gun is in: the burst is built in the screen plane the camera carries,
 * so it stays a disc from the eye whatever the pose.
 *
 * The frame is the pack mesh's own: a pack gun's mesh is drawn under the matrix
 * the GUNDL list loads itself (gebeanListLoadedMatrix(), xblaMeshRenderNode():
 * a PD gun's pack file loads its first list under its own matrix and nothing
 * else). This draws the flash under exactly that matrix, so the burst tracks
 * the recoil pose and is occluded correctly. The muzzle constants are the
 * edit's own barrel tip (see models-custom/huntingrifle/make-pack.py and
 * model-packs/huntingrifle/xbla/PdDmr392Z.obj), and the pack builder rest-shifts the
 * mesh's vertices by the muzzle part's rest offset before drawing, so the
 * burst is built in the same shifted space - otherwise the flame lands off
 * the tip.
 */

#include <ultra64.h>
#include <PR/ultratypes.h>
#include <math.h>

#include "platform.h"
#include "constants.h"
#include "types.h"
#include "bss.h"
#include "game/gfxmemory.h"
#include "game/tex.h"
#include "game/bondgun.h"
#include "lib/model.h"
#include "lib/rng.h"
#include "lib/dma.h"
#include "gebean.h"
#include "xblamesh.h"
#include "huntingrifleflash.h"

#ifndef PLATFORM_N64

// The edited mesh's own muzzle cap, in the OBJ's space (the verts past
// z = 563, mean x 55.425 y 63.035 z 564.025). The pack builder subtracts the
// muzzle group's part's rest offset from the vertices before drawing, so the
// burst is drawn at the same place: computed here from the same offset, at
// draw time, rather than hardcoded as a mesh-space constant that a re-export
// would silently invalidate.
#define HUNTINGRIFLE_FLASH_MUZZLE_X 0.0049f
#define HUNTINGRIFLE_FLASH_MUZZLE_Y 11.6448f
#define HUNTINGRIFLE_FLASH_MUZZLE_Z 3625.0006f

// A burst just past the tip: the tip's cap spans about a 31-unit cross-section,
// so the burst has to be centred on the tip itself, and placing it past the
// tip (not in its plane) keeps the cap from depth-fighting the burst.
#define HUNTINGRIFLE_FLASH_Z_OFFSET 4.0f
#define HUNTINGRIFLE_FLASH_RADIUS 9.0f

// The starburst's shape: a fan of spikes over a hot centre. 15 ring vertices
// alternating tip and valley (8 tips at 45 degrees apart), a centre vertex,
// 16 vertices and 15 triangles - inside the renderer's 4-bit-indexed budget.
#define HUNTINGRIFLE_FLASH_RING 15
#define HUNTINGRIFLE_FLASH_INNER 0.42f

static struct modelnode *huntingrifleFlashBody(struct modeldef *modeldef)
{
	struct modelnode *node = modeldef ? modeldef->rootnode : NULL;
	struct modelnode *body = NULL;

	while (node) {
		u32 type = node->type & 0xff;

		if (type == MODELNODETYPE_GUNDL || type == MODELNODETYPE_DL) {
			body = node;
			break;
		}

		if (node->child) {
			node = node->child;
			continue;
		}

		while (node) {
			if (node->next) {
				node = node->next;
				break;
			}

			node = node->parent;
		}
	}

	return body;
}

void huntingrifleFlashRender(struct hand *hand, struct modelrenderdata *renderdata)
{
	struct model *gunmodel = &hand->gunmodel;
	struct modeldef *modeldef = gunmodel->definition;
	struct modelnode *body;
	s32 index;
	Mtxf *mtx;
	Vtx *vertices;
	Col *colours;
	Gfx *gdl;
	f32 off[3];
	f32 muzzlex;
	f32 muzzley;
	f32 muzzlez;
	f32 wx;
	f32 wy;
	f32 wz;
	f32 spe0x;
	f32 spe0y;
	f32 spe0z;
	f32 distance;
	f32 scale;
	f32 rotation;
	f32 outer;
	f32 inner;
	f32 mzx;
	f32 mzy;
	f32 mzz;
	s32 spike;
	s32 j;

	if (hand->gset.weaponnum != WEAPON_HUNTINGRIFLE || !hand->flashon) {
		return;
	}

	if (!modeldef || !gunmodel->matrices) {
		return;
	}

	body = huntingrifleFlashBody(modeldef);

	if (!body) {
		return;
	}

	// The pack mesh is drawn under the matrix its GUNDL list loads itself;
	// this is the same matrix, so the burst rides with the mesh.
	index = gebeanListLoadedMatrix(body);

	if (index < 0 || index >= modeldef->nummatrices) {
		return;
	}

	mtx = &gunmodel->matrices[index];

	// The pack builder subtracts the muzzle group's part's rest offset from
	// the mesh's vertices before drawing, so the muzzle sits that much further
	// in the mesh than the OBJ's own numbers say. Same offset, same shift,
	// so the burst lands where the tip is.
	xblaMeshNodeRestOffset(body, off);
	muzzlex = HUNTINGRIFLE_FLASH_MUZZLE_X - off[0];
	muzzley = HUNTINGRIFLE_FLASH_MUZZLE_Y - off[1];
	muzzlez = HUNTINGRIFLE_FLASH_MUZZLE_Z - off[2] + HUNTINGRIFLE_FLASH_Z_OFFSET;

	mzx = muzzlex;
	mzy = muzzley;
	mzz = muzzlez;

	// The muzzle's position in the camera space the projection carries: the
	// gun's matrix, the same way the game's own flash does it.
	wx = mzx * mtx->m[0][0] + mzy * mtx->m[1][0] + mzz * mtx->m[2][0] + mtx->m[3][0];
	wy = mzx * mtx->m[0][1] + mzy * mtx->m[1][1] + mzz * mtx->m[2][1] + mtx->m[3][1];
	wz = mzx * mtx->m[0][2] + mzy * mtx->m[1][2] + mzz * mtx->m[2][2] + mtx->m[3][2];

	// The direction from the muzzle to the eye (the camera is at the origin of
	// the frame the projection carries).
	spe0x = -wx;
	spe0y = -wy;
	spe0z = -wz;

	distance = sqrtf(spe0x * spe0x + spe0y * spe0y + spe0z * spe0z);

	if (distance > 0.0f) {
		spe0x /= distance;
		spe0y /= distance;
		spe0z /= distance;
	} else {
		spe0x = 0.0f;
		spe0y = 0.0f;
		spe0z = 1.0f;
	}

	// The model's basis vectors in the camera frame: the rows of its 3x3 part,
	// the images of the model's local x, y and z axes. A camera-space vector is
	// expressed in the model frame by solving v = mx*x + my*y + mz*z.
	f32 xcam[3] = { mtx->m[0][0], mtx->m[0][1], mtx->m[0][2] };
	f32 ycam[3] = { mtx->m[1][0], mtx->m[1][1], mtx->m[1][2] };
	f32 zcam[3] = { mtx->m[2][0], mtx->m[2][1], mtx->m[2][2] };
	f32 det;

	det = xcam[0] * (ycam[1] * zcam[2] - ycam[2] * zcam[1])
		- ycam[0] * (xcam[1] * zcam[2] - xcam[2] * zcam[1])
		+ zcam[0] * (xcam[1] * ycam[2] - xcam[2] * ycam[1]);

	if (fabsf(det) < 1e-8f) {
		return;
	}

	// The screen's up in the camera frame is the camera's own up, (0,1,0).
	// The right is the normal cross up (the normal pointing at the eye).
	f32 ncam[3] = { spe0x, spe0y, spe0z };
	f32 upcam[3] = { 0.0f, 1.0f, 0.0f };

	// project the up onto the plane perpendicular to the normal
	f32 dot = upcam[0] * ncam[0] + upcam[1] * ncam[1] + upcam[2] * ncam[2];
	f32 rightcam[3] = {
		upcam[1] * ncam[2] - upcam[2] * ncam[1],
		upcam[2] * ncam[0] - upcam[0] * ncam[2],
		upcam[0] * ncam[1] - upcam[1] * ncam[0]
	};
	// normalize the right
	f32 rlen = sqrtf(rightcam[0] * rightcam[0] + rightcam[1] * rightcam[1] + rightcam[2] * rightcam[2]);

	if (rlen > 1e-8f) {
		rightcam[0] /= rlen;
		rightcam[1] /= rlen;
		rightcam[2] /= rlen;
	} else {
		rightcam[0] = 1.0f;
		rightcam[1] = 0.0f;
		rightcam[2] = 0.0f;
	}

	// re-orthonormalize up against the normal
	f32 up2cam[3] = {
		upcam[0] - dot * ncam[0],
		upcam[1] - dot * ncam[1],
		upcam[2] - dot * ncam[2]
	};
	f32 ulen = sqrtf(up2cam[0] * up2cam[0] + up2cam[1] * up2cam[1] + up2cam[2] * up2cam[2]);

	if (ulen > 1e-8f) {
		up2cam[0] /= ulen;
		up2cam[1] /= ulen;
		up2cam[2] /= ulen;
	} else {
		up2cam[0] = 0.0f;
		up2cam[1] = 1.0f;
		up2cam[2] = 0.0f;
	}

	// the screen axes, expressed in the model frame (Cramer rule)
	f32 rightl[3];
	f32 upl[3];

	rightl[0] = (rightcam[0] * (ycam[1] * zcam[2] - ycam[2] * zcam[1])
			- rightcam[1] * (ycam[0] * zcam[2] - ycam[2] * zcam[0])
			+ rightcam[2] * (ycam[0] * zcam[1] - ycam[1] * zcam[0])) / det;
	rightl[1] = (xcam[0] * (rightcam[1] * zcam[2] - rightcam[2] * zcam[1])
			- rightcam[0] * (xcam[1] * zcam[2] - xcam[2] * zcam[1])
			+ zcam[0] * (xcam[1] * rightcam[2] - xcam[2] * rightcam[1])) / det;
	rightl[2] = (xcam[0] * (ycam[1] * rightcam[2] - ycam[2] * rightcam[1])
			- ycam[0] * (xcam[1] * rightcam[2] - xcam[2] * rightcam[1])
			+ rightcam[0] * (xcam[1] * ycam[2] - xcam[2] * ycam[1])) / det;

	upl[0] = (up2cam[0] * (ycam[1] * zcam[2] - ycam[2] * zcam[1])
			- up2cam[1] * (ycam[0] * zcam[2] - ycam[2] * zcam[0])
			+ up2cam[2] * (ycam[0] * zcam[1] - ycam[1] * zcam[0])) / det;
	upl[1] = (xcam[0] * (up2cam[1] * zcam[2] - up2cam[2] * zcam[1])
			- up2cam[0] * (xcam[1] * zcam[2] - xcam[2] * zcam[1])
			+ zcam[0] * (xcam[1] * up2cam[2] - xcam[2] * up2cam[1])) / det;
	upl[2] = (xcam[0] * (ycam[1] * up2cam[2] - ycam[2] * up2cam[1])
			- ycam[0] * (xcam[1] * up2cam[2] - xcam[2] * up2cam[1])
			+ up2cam[0] * (xcam[1] * ycam[2] - xcam[2] * ycam[1])) / det;

	// One flicker per shot: a random rotation and a random spread, the same
	// thing the model's star gunfire does.
	scale = 0.75f + RANDOMFRAC() * 0.5f;
	rotation = RANDOMFRAC() * 6.2831853f;

	outer = HUNTINGRIFLE_FLASH_RADIUS * scale;
	inner = outer * HUNTINGRIFLE_FLASH_INNER;

	vertices = gfxAllocateVertices(1 + HUNTINGRIFLE_FLASH_RING);
	colours = gfxAllocateColours(3);

	// colour 0: the hot centre, white-yellow; 1: the valleys, amber;
	// 2: the tips, deep orange-red.
	colours[0].r = 0xff; colours[0].g = 0xf8; colours[0].b = 0x60; colours[0].a = 0xff;
	colours[1].r = 0xff; colours[1].g = 0xa0; colours[1].b = 0x40; colours[1].a = 0xff;
	colours[2].r = 0xff; colours[2].g = 0x60; colours[2].b = 0x10; colours[2].a = 0xff;

	// the centre
	vertices[0].flags = 0;
	vertices[0].colour = 0;
	vertices[0].x = (s16)(mzx);
	vertices[0].y = (s16)(mzy);
	vertices[0].z = (s16)(mzz);
	vertices[0].s = 0;
	vertices[0].t = 0;

	// the ring: 15 points alternating tip and valley, tips at 45 degrees apart
	for (spike = 0; spike < HUNTINGRIFLE_FLASH_RING; spike++) {
		f32 angle;
		f32 radius;

		// 15 points over a full circle, alternating tip and valley
		angle = rotation + (f32)spike * (6.2831853f / (f32)HUNTINGRIFLE_FLASH_RING);

		vertices[1 + spike].flags = 0;
		vertices[1 + spike].s = 0;
		vertices[1 + spike].t = 0;

		if (spike % 2 == 0) {
			// each tip blinks its own length, so the burst is not a regular star
			radius = outer * (0.8f + RANDOMFRAC() * 0.4f);
			vertices[1 + spike].colour = 2 << 2;
		} else {
			radius = inner;
			vertices[1 + spike].colour = 1 << 2;
		}

		f32 dirx = cosf(angle);
		f32 diry = sinf(angle);

		vertices[1 + spike].x = (s16)(mzx + rightl[0] * dirx * radius + upl[0] * diry * radius);
		vertices[1 + spike].y = (s16)(mzy + rightl[1] * dirx * radius + upl[1] * diry * radius);
		vertices[1 + spike].z = (s16)(mzz + rightl[2] * dirx * radius + upl[2] * diry * radius);
	}

	// the centre vertex's texture coords are unused too
	vertices[0].s = 0;
	vertices[0].t = 0;

	gdl = renderdata->gdl;

	// The starburst is lit by no light: the gun's own lighting must not
	// bleed in, or the vertex colours are re-lit and the flame comes out
	// black. The burst is a solid-colour sprite, drawn from the vertex
	// colours - the same solid-sprite path the model's own flash uses for
	// its untextured quads, which re-enters the base colour.
	texSelect(&gdl, NULL, 1, 1, 2, 1, NULL);

	gSPClearGeometryMode(gdl++, G_LIGHTING);
	gSPClearGeometryMode(gdl++, G_CULL_BACK | G_CULL_FRONT);
	gSPMatrix(gdl++, osVirtualToPhysical(mtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
	gSPColor(gdl++, osVirtualToPhysical(colours), 3);
	gSPVertex(gdl++, osVirtualToPhysical(vertices), 1 + HUNTINGRIFLE_FLASH_RING, 0);

	// the fan of spikes: a centre-to-edge triangle per ring sector,
	// four triangles per command
	for (spike = 0; spike < HUNTINGRIFLE_FLASH_RING; spike += 4) {
		s32 args[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
		s32 tri = 0;

		for (j = spike; j < spike + 4 && j < HUNTINGRIFLE_FLASH_RING; j++, tri++) {
			// ring point j is vertex j + 1; its successor wraps around
			s32 a = j + 1;
			s32 b = (j + 1) % HUNTINGRIFLE_FLASH_RING + 1;

			args[tri * 3 + 0] = 0;
			args[tri * 3 + 1] = a;
			args[tri * 3 + 2] = b;
		}

		gSPTri4(gdl++, args[0], args[1], args[2], args[3], args[4], args[5],
			args[6], args[7], args[8], args[9], args[10], args[11]);
	}

	renderdata->gdl = gdl;
}

#endif
