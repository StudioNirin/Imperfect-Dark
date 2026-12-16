/**
 * Edited Perfect Dark logo lettering: see titleobj.h.
 *
 * The loader is deliberately small: two files, triangles, positions and a
 * colour borrowed from the nearest vertex of the dump each replaces. A
 * Blender export of the dump has axes (x, -z, y) against the game's, which
 * shows up as a mirrored mesh if missed - the first vertex of the export is
 * the dump's first vertex negated in x with y/z swapped, giving the map
 * below. Faces are triangulated by the exporter; a quad, if one slips
 * through, is fanned.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "types.h"
#include "fs.h"
#include "system.h"
#include "game/gfxmemory.h"
#include "game/zbuf.h"
#include "constants.h"
#include "gbiex.h"
#include "lib/model.h"
#include "titleobj.h"
#include "pngread.h"

struct objmesh {
	f32 *pos; // 3 per vertex, game axes, s16 range already applied at draw
	u8 *col; // 3 per vertex: the file's own colours when it carried them, else borrowed from the dump
	u8 *facecol; // 3 per face: the face's material diffuse (MTL Kd), or NULL
	f32 *facepm; // per face MTL metallic scalar (Pm), or NULL
	s32 hasOwnCols; // 1 when the export carried rgb on every vertex
	s32 paintedCols; // 1 when those colours differ from the dump's (actually repainted, e.g. a baked texture)
	s32 hasMats; // 1 when any face has an MTL material with a diffuse
	u32 *faces; // 3 per triangle
	s32 numverts;
	s32 numfaces;
};

static struct objmesh s_Meshes[2]; // PpdtwoZ, PpdthreeZ
static s32 s_Tried = 0;

static const char *const s_OverrideNames[2] = { "PpdtwoZ.obj", "PpdthreeZ.obj" };
static const char *const s_DumpNames[2] = { "PpdtwoZ.obj", "PpdthreeZ.obj" };

static const char *const s_DirPrefixes[] = {
	// The shipped location: assets/logo/ travels with the game and is
	// carried by the assets archive Check for Updates applies.
	"$E/assets/logo/",
	"./assets/logo/",
	// dev trees run the exe from build/ or run/, with the shipped
	// assets at the repository root
	"$E/../assets/logo/",
	"./../assets/logo/",
	// the pre-assets try-out location, kept so a manual copy beside
	// the exe or a dev tree still works; the shipped path wins above
	"$E/pd-logo-models/override/",
	"./pd-logo-models/override/",
	"$E/../pd-logo-models/override/",
	"./../pd-logo-models/override/",
};

// The ROM dumps the overrides were exported from. Dev-tree reference
// only: they are not shipped, and a miss is harmless (coloursRepainted
// reports 0 and colourFromDump leaves the mesh alone), which is fine
// for the painted exports in assets/logo/ whose MTL carries the paint.
static const char *const s_DumpPrefixes[] = {
	"$E/pd-logo-models/",
	"./pd-logo-models/",
	"$E/../pd-logo-models/",
	"./../pd-logo-models/",
};

/** The first spelling of dirprefixes+name that exists, or NULL. */
static char *findFile(const char *const *prefixes, s32 numprefixes, const char *name, char *out, u32 outsize)
{
	s32 i;

	for (i = 0; i < numprefixes; i++) {
		snprintf(out, outsize, "%s%s", prefixes[i], name);
		if (fsFileSize(out) > 0) {
			return out;
		}
	}
	return NULL;
}

/** One OBJ file's vertices (and faces, if wanted), as `v`, `f` lines read them. Colours are read too when the file carries them (six floats a vertex); colsOut/hasCols are NULL-able. */
struct objmat {
	char name[64];
	u8 rgb[3];
	char map[128]; // map_Kd filename, or "" when the material is flat
	f32 pm; // MTL PBR metallic scalar, 0 when absent
};

static s32 parseObj(const char *path, f32 **verts, s32 *numverts, u32 **faces, s32 *numfaces, s32 blenderAxes,
		u8 **colsOut, s32 *hasCols, struct objmat **matsOut, s32 **faceMatsOut, char *mtllibOut, u32 mtllibSize,
		f32 **vtsOut, s32 **faceTexOut)
{
	u32 len = 0;
	char *text = fsFileLoad(path, &len);
	char *line;
	s32 vcap = 0;
	s32 fcap = 0;
	u8 *cols = NULL;
	s32 numcols = 0;
	struct objmat *mats = NULL;
	s32 nummats = 0;
	s32 capmats = 0;
	s32 *facemats = NULL;
	s32 capfacemats = 0;
	s32 curmat = -1;
	char mtllib[128] = "";
	f32 *vts = NULL;
	s32 numvts = 0;
	s32 capvts = 0;
	s32 *facetex = NULL;
	s32 capfacetex = 0;

	if (!text) {
		return 0;
	}
	*verts = NULL;
	*numverts = 0;
	if (faces) {
		*faces = NULL;
		*numfaces = 0;
	}
	if (colsOut) {
		*colsOut = NULL;
	}
	if (hasCols) {
		*hasCols = 0;
	}

	line = text;
	while (*line) {
		char *eol = strchr(line, '\n');

		if (eol) {
			*eol = '\0';
		}

		if (strncmp(line, "mtllib ", 7) == 0) {
			snprintf(mtllib, sizeof(mtllib), "%s", line + 7);
			// trim trailing whitespace/CR
			{
				u32 L = (u32)strlen(mtllib);
				while (L > 0 && (mtllib[L - 1] == ' ' || mtllib[L - 1] == '\r' || mtllib[L - 1] == '\t')) {
					mtllib[--L] = '\0';
				}
			}
		} else if (strncmp(line, "usemtl ", 7) == 0) {
			char name[64];
			s32 i;

			snprintf(name, sizeof(name), "%s", line + 7);
			{
				u32 L = (u32)strlen(name);
				while (L > 0 && (name[L - 1] == ' ' || name[L - 1] == '\r' || name[L - 1] == '\t')) {
					name[--L] = '\0';
				}
			}
			curmat = -1;
			for (i = 0; i < nummats; i++) {
				if (strcmp(mats[i].name, name) == 0) {
					curmat = i;
				}
			}
			if (curmat < 0 && name[0] != '\0') {
				if (nummats >= capmats) {
					capmats = capmats ? capmats * 2 : 16;
					mats = realloc(mats, (size_t)capmats * sizeof(struct objmat));
				}
				curmat = nummats++;
				memset(&mats[curmat], 0, sizeof(mats[curmat]));
				snprintf(mats[curmat].name, sizeof(mats[curmat].name), "%s", name);
				mats[curmat].rgb[0] = mats[curmat].rgb[1] = mats[curmat].rgb[2] = 255;
			}
		}

		if (line[0] == 'v' && line[1] == 't' && line[2] == ' ') {
			f32 tu, tv;

			if (sscanf(line + 3, "%f %f", &tu, &tv) == 2) {
				if (numvts >= capvts) {
					capvts = capvts ? capvts * 2 : 1024;
					vts = realloc(vts, (size_t)capvts * 2 * sizeof(f32));
				}
				vts[numvts * 2 + 0] = tu;
				vts[numvts * 2 + 1] = tv;
				numvts++;
			}
		} else if (line[0] == 'v' && line[1] == ' ') {
			f32 x, y, z;
			f32 r = 0, g = 0, b = 0;
			const s32 got = (s32)sscanf(line + 2, "%f %f %f %f %f %f", &x, &y, &z, &r, &g, &b);

			if (got >= 3) {
				if (*numverts >= vcap) {
					vcap = vcap ? vcap * 2 : 1024;
					*verts = realloc(*verts, (size_t)vcap * 3 * sizeof(f32));
					if (colsOut) {
						cols = realloc(cols, (size_t)vcap * 3);
					}
				}
				if (colsOut) {
					if (got >= 6) {
						// rounded like dumpColourBytes, or the repainted
						// comparison below sees a systematic off-by-one
						cols[(*numverts) * 3 + 0] = (u8)(r * 255.0f + 0.5f);
						cols[(*numverts) * 3 + 1] = (u8)(g * 255.0f + 0.5f);
						cols[(*numverts) * 3 + 2] = (u8)(b * 255.0f + 0.5f);
						numcols++;
					} else {
						cols[(*numverts) * 3 + 0] = 0;
						cols[(*numverts) * 3 + 1] = 0;
						cols[(*numverts) * 3 + 2] = 0;
					}
				}
				if (blenderAxes) {
					// Blender export of the dump: (x, y, z) here is the
					// game's (-x, z, y) - see the file's head comment
					(*verts)[(*numverts) * 3 + 0] = -x;
					(*verts)[(*numverts) * 3 + 1] = z;
					(*verts)[(*numverts) * 3 + 2] = y;
				} else {
					(*verts)[(*numverts) * 3 + 0] = x;
					(*verts)[(*numverts) * 3 + 1] = y;
					(*verts)[(*numverts) * 3 + 2] = z;
				}
				(*numverts)++;
			}
		} else if (faces && line[0] == 'f' && line[1] == ' ') {
			char *p = line + 2;
			s32 idx[8];
			s32 n = 0;

			s32 texidx[8];

			while (*p && n < 8) {
				char *end;
				long v = strtol(p, &end, 10);
				long vt = -1;

				if (end == p) {
					break;
				}
				p = end;
				if (*p == '/') {
					char *end2;

					p++;
					if (*p != '/' && *p != ' ' && *p != '\0') {
						vt = strtol(p, &end2, 10);
						if (end2 != p) {
							p = end2;
						}
					}
				}
				// OBJ indices are 1-based (negative: relative to the
				// vertices so far); stored here 0-based, as every use
				// indexes the arrays directly - storing them raw joins
				// every face up to the wrong vertex, off by one
				if (v > 0) {
					v -= 1;
				} else {
					v = *numverts + v;
				}
				if (vt > 0) {
					vt -= 1;
				} else if (vt < 0) {
					vt = numvts + vt;
				}
				texidx[n] = (s32)vt;
				idx[n++] = (s32)v;
				while (*p && *p != ' ') {
					p++;
				}
				while (*p == ' ') {
					p++;
				}
			}
			(void)texidx;

			{
				s32 k;

				for (k = 1; k + 1 < n; k++) {
					if (*numfaces >= fcap) {
						fcap = fcap ? fcap * 2 : 1024;
						*faces = realloc(*faces, (size_t)fcap * 3 * sizeof(u32));
					}
					// no winding reversal for the Blender axes: negating
					// x and swapping y/z are two reflections, a rotation
					// overall, so front faces stay front
					(*faces)[(*numfaces) * 3 + 0] = (u32)idx[0];
					(*faces)[(*numfaces) * 3 + 1] = (u32)idx[k];
					(*faces)[(*numfaces) * 3 + 2] = (u32)idx[k + 1];
					if (faceTexOut) {
						s32 corners3[3];

						corners3[0] = texidx[0];
						corners3[1] = texidx[k];
						corners3[2] = texidx[k + 1];
						while (*numfaces * 3 + 3 > capfacetex) {
							capfacetex = capfacetex ? capfacetex * 2 : 3072;
							facetex = realloc(facetex, (size_t)capfacetex * sizeof(s32));
						}
						memcpy(&facetex[(*numfaces) * 3], corners3, sizeof(corners3));
					}
					if (faceMatsOut) {
						if (*numfaces >= capfacemats) {
							capfacemats = capfacemats ? capfacemats * 2 : 1024;
							facemats = realloc(facemats, (size_t)capfacemats * sizeof(s32));
						}
						facemats[*numfaces] = curmat;
					}
					(*numfaces)++;
				}
			}
		}

		if (!eol) {
			break;
		}
		line = eol + 1;
	}

	free(text);
	if (matsOut) {
		*matsOut = mats;
	} else {
		free(mats);
	}
	if (faceMatsOut) {
		*faceMatsOut = facemats;
	} else {
		free(facemats);
	}
	if (mtllibOut && mtllibSize > 0) {
		snprintf(mtllibOut, mtllibSize, "%s", mtllib);
	}
	if (vtsOut) {
		*vtsOut = vts;
	} else {
		free(vts);
	}
	if (faceTexOut) {
		*faceTexOut = facetex;
	} else {
		free(facetex);
	}
	if (colsOut) {
		*colsOut = cols;
	}
	if (hasCols) {
		*hasCols = numcols == *numverts && *numverts > 0;
	}
	return *numverts > 0;
}

/** Colours for a mesh from the dump it replaces: each vertex takes its nearest dump vertex's colour. */
static void colourFromDump(struct objmesh *mesh, const char *dumpname)
{
	char path[FS_MAXPATH + 1];
	f32 *src = NULL;
	s32 numsrc = 0;
	u32 len = 0;
	char *text;
	s32 i;

	mesh->col = malloc((size_t)mesh->numverts * 3);
	if (!mesh->col) {
		return;
	}
	for (i = 0; i < mesh->numverts; i++) {
		mesh->col[i * 3 + 0] = 110;
		mesh->col[i * 3 + 1] = 150;
		mesh->col[i * 3 + 2] = 230;
	}

	if (!findFile(s_DumpPrefixes, (s32)ARRAYCOUNT(s_DumpPrefixes), dumpname, path, sizeof(path))) {
		return;
	}

	// the dump's vertices carry rgb after xyz: read them with the same walker parseObj uses for positions is not enough (it drops the rest), so read the file once here for colours
	text = fsFileLoad(path, &len);
	if (!text) {
		return;
	}

	{
		// first pass: positions+colours into src (6 floats per vertex)
		char *line = text;
		s32 cap = 0;

		while (*line) {
			char *eol = strchr(line, '\n');

			if (eol) {
				*eol = '\0';
			}
		if (line[0] == 'v' && line[1] == ' ') {
				f32 vals[6];
				s32 got = (s32)sscanf(line + 2, "%f %f %f %f %f %f",
						&vals[0], &vals[1], &vals[2], &vals[3], &vals[4], &vals[5]);

				if (got >= 6) {
					if (numsrc >= cap) {
						cap = cap ? cap * 2 : 1024;
						src = realloc(src, (size_t)cap * 6 * sizeof(f32));
					}
					memcpy(src + numsrc * 6, vals, sizeof(vals));
					numsrc++;
				}
			}
			if (!eol) {
				break;
			}
			line = eol + 1;
		}
	}
	free(text);

	if (!src || numsrc == 0) {
		free(src);
		return;
	}

	for (i = 0; i < mesh->numverts; i++) {
		const f32 x = mesh->pos[i * 3 + 0];
		const f32 y = mesh->pos[i * 3 + 1];
		const f32 z = mesh->pos[i * 3 + 2];
		f32 best = 1e30f;
		s32 bestj = 0;
		s32 j;

		for (j = 0; j < numsrc; j++) {
			const f32 dx = src[j * 6 + 0] - x;
			const f32 dy = src[j * 6 + 1] - y;
			const f32 dz = src[j * 6 + 2] - z;
			const f32 d = dx * dx + dy * dy + dz * dz;

			if (d < best) {
				best = d;
				bestj = j;
			}
		}

		mesh->col[i * 3 + 0] = (u8)(src[bestj * 6 + 3] * 255.0f + 0.5f);
		mesh->col[i * 3 + 1] = (u8)(src[bestj * 6 + 4] * 255.0f + 0.5f);
		mesh->col[i * 3 + 2] = (u8)(src[bestj * 6 + 5] * 255.0f + 0.5f);
	}

	free(src);
}


/** The dump's colour bytes in dump vertex order, or NULL. */
static u8 *dumpColourBytes(struct objmesh *mesh, const char *dumpname, s32 *numOut)
{
	char path[FS_MAXPATH + 1];
	u32 len = 0;
	char *text;
	u8 *bytes = NULL;
	s32 num = 0;
	s32 cap = 0;

	*numOut = 0;
	if (!findFile(s_DumpPrefixes, (s32)ARRAYCOUNT(s_DumpPrefixes), dumpname, path, sizeof(path))) {
		return NULL;
	}
	text = fsFileLoad(path, &len);
	if (!text) {
		return NULL;
	}

	{
		char *line = text;

		while (*line) {
			char *eol = strchr(line, '\n');

			if (eol) {
				*eol = '\0';
			}
		if (line[0] == 'v' && line[1] == ' ') {
				f32 vals[6];

				if (sscanf(line + 2, "%f %f %f %f %f %f", &vals[0], &vals[1], &vals[2], &vals[3], &vals[4], &vals[5]) >= 6) {
					if (num >= cap) {
						cap = cap ? cap * 2 : 1024;
						bytes = realloc(bytes, (size_t)cap * 3);
					}
					bytes[num * 3 + 0] = (u8)(vals[3] * 255.0f + 0.5f);
					bytes[num * 3 + 1] = (u8)(vals[4] * 255.0f + 0.5f);
					bytes[num * 3 + 2] = (u8)(vals[5] * 255.0f + 0.5f);
					num++;
				}
			}
			if (!eol) {
				break;
			}
			line = eol + 1;
		}
	}
	free(text);
	*numOut = num;
	return bytes;
}

/**
 * 1 when the mesh's own colours differ from the dump's pass-through:
 * actually repainted (e.g. a baked texture). Compared as colour
 * multisets, not by index: a Blender export reorders the vertices, so
 * position-by-position comparison would call even a clean pass-through
 * repainted.
 */
static s32 coloursRepainted(struct objmesh *mesh, const char *dumpname)
{
	u8 *dump = NULL;
	s32 numdump = 0;
	u32 *mine = NULL;
	u32 *theirs = NULL;
	s32 common;
	s32 same = 0;
	s32 i, j;
	s32 centre;

	if (!mesh->col || mesh->numverts == 0) {
		return 0;
	}
	dump = dumpColourBytes(mesh, dumpname, &numdump);
	if (!dump) {
		return 0;
	}

	common = mesh->numverts < numdump ? mesh->numverts : numdump;
	mine = malloc((size_t)mesh->numverts * sizeof(u32));
	theirs = malloc((size_t)numdump * sizeof(u32));
	if (!mine || !theirs) {
		free(mine);
		free(theirs);
		free(dump);
		return 0;
	}
	for (i = 0; i < mesh->numverts; i++) {
		mine[i] = ((u32)mesh->col[i * 3 + 0] << 16) | ((u32)mesh->col[i * 3 + 1] << 8) | mesh->col[i * 3 + 2];
	}
	for (i = 0; i < numdump; i++) {
		theirs[i] = ((u32)dump[i * 3 + 0] << 16) | ((u32)dump[i * 3 + 1] << 8) | dump[i * 3 + 2];
	}
	free(dump);

	// sort both (insertion sort is fine at this size and keeps it simple)
	for (i = 1; i < mesh->numverts; i++) {
		const u32 v = mine[i];

		for (j = i - 1; j >= 0 && mine[j] > v; j--) {
			mine[j + 1] = mine[j];
		}
		mine[j + 1] = v;
	}
	for (i = 1; i < numdump; i++) {
		const u32 v = theirs[i];

		for (j = i - 1; j >= 0 && theirs[j] > v; j--) {
			theirs[j + 1] = theirs[j];
		}
		theirs[j + 1] = v;
	}

	// multiset intersection size
	i = 0;
	j = 0;
	while (i < mesh->numverts && j < numdump) {
		if (mine[i] == theirs[j]) {
			same++;
			i++;
			j++;
		} else if (mine[i] < theirs[j]) {
			i++;
		} else {
			j++;
		}
	}
	centre = common;
	free(mine);
	free(theirs);
	return centre > 0 && same * 10 < centre * 9;
}


/** Bilinear sample of a PNG-decoded RGBA buffer (top row first) at UV, wrapped repeat. */
static void sampleTex(const u8 *rgba, s32 w, s32 h, f32 u, f32 v, u8 *out)
{
	f32 x, y;

	if (!rgba || w <= 0 || h <= 0) {
		out[0] = out[1] = out[2] = 255;
		return;
	}
	u = u - floorf(u);
	v = v - floorf(v);
	if (u < 0) {
		u += 1.0f;
	}
	if (v < 0) {
		v += 1.0f;
	}
	// OBJ UV origin is bottom-left; pngRead returns top row first
	x = u * (f32)w - 0.5f;
	y = (1.0f - v) * (f32)h - 0.5f;
	{
		const s32 x0 = (s32)floorf(x);
		const s32 y0 = (s32)floorf(y);
		const f32 fx = x - (f32)x0;
		const f32 fy = y - (f32)y0;
		s32 xi[2], yi[2];
		f32 weights[2][2];
		s32 c;
		f32 acc[3] = { 0, 0, 0 };

		xi[0] = ((x0 % w) + w) % w;
		xi[1] = (xi[0] + 1) % w;
		yi[0] = ((y0 % h) + h) % h;
		yi[1] = (yi[0] + 1) % h;
		weights[0][0] = (1 - fx) * (1 - fy);
		weights[0][1] = fx * (1 - fy);
		weights[1][0] = (1 - fx) * fy;
		weights[1][1] = fx * fy;
		for (c = 0; c < 3; c++) {
			s32 a, b;

			for (a = 0; a < 2; a++) {
				for (b = 0; b < 2; b++) {
					const u8 *px = rgba + (yi[a] * w + xi[b]) * 4;

					acc[c] += px[c] * weights[a][b];
				}
			}
			out[c] = (u8)(acc[c] + 0.5f);
		}
	}
}

static void loadMeshes(void)
{
	s32 i;

	if (s_Tried) {
		return;
	}
	s_Tried = 1;

	for (i = 0; i < 2; i++) {
		char path[FS_MAXPATH + 1];
		struct objmesh *mesh = &s_Meshes[i];

		memset(mesh, 0, sizeof(*mesh));
		if (!findFile(s_DirPrefixes, (s32)ARRAYCOUNT(s_DirPrefixes), s_OverrideNames[i], path, sizeof(path))) {
			continue;
		}
		{
			u8 *owncols = NULL;
			s32 hascols = 0;
			struct objmat *mats = NULL;
			s32 *facemats = NULL;
			char mtllib[128] = "";

			f32 *vts = NULL;
			s32 *facetex = NULL;

			if (!parseObj(path, &mesh->pos, &mesh->numverts, &mesh->faces, &mesh->numfaces, 1, &owncols, &hascols, &mats, &facemats, mtllib, sizeof(mtllib), &vts, &facetex)) {
				sysLogPrintf(LOG_WARNING, "titleobj: %s has no vertices; the ROM lettering stands", path);
				continue;
			}
			if (hascols) {
				mesh->col = owncols;
				mesh->hasOwnCols = 1;
				mesh->paintedCols = coloursRepainted(mesh, s_DumpNames[i]);
			} else {
				free(owncols);
				colourFromDump(mesh, s_DumpNames[i]);
			}

			// painted faces: the MTL beside the OBJ, per-face diffuse
			if (mtllib[0] != '\0' && facemats) {
				char mtlpath[FS_MAXPATH + 1];
				const char *slash = strrchr(path, '/');
				u8 *mtl = NULL;
				u32 mtllen = 0;
				s32 cur = -1;
				s32 anykd = 0;
				s32 nummats = 0;
				s32 fm;

				if (slash) {
					snprintf(mtlpath, sizeof(mtlpath), "%.*s/%s", (s32)(slash - path), path, mtllib);
				} else {
					snprintf(mtlpath, sizeof(mtlpath), "%s", mtllib);
				}
				mtl = fsFileLoad(mtlpath, &mtllen);
				if (mtl) {
					char *line = (char *)mtl;

					for (fm = 0; fm < mesh->numfaces; fm++) {
						if (facemats[fm] >= nummats) {
							nummats = facemats[fm] + 1;
						}
					}
					while (*line) {
						char *eol = strchr(line, '\n');

						if (eol) {
							*eol = '\0';
						}
						if (strncmp(line, "newmtl ", 7) == 0) {
							char name[64];
							s32 j;

							snprintf(name, sizeof(name), "%s", line + 7);
							cur = -1;
							for (j = 0; j < nummats; j++) {
								if (strcmp(mats[j].name, name) == 0) {
									cur = j;
								}
							}
						} else if (cur >= 0 && strncmp(line, "map_Kd ", 7) == 0) {
							// the filename is the last token on the line
							// (options like -s/-o precede it in some exporters)
							char *last = line + 7;
							char *sp;

							while ((sp = strchr(last + 1, ' ')) != NULL) {
								last = sp + 1;
							}
							while (*last == ' ' || *last == '\t') {
								last++;
							}
							snprintf(mats[cur].map, sizeof(mats[cur].map), "%s", last);
							{
								u32 L = (u32)strlen(mats[cur].map);
								while (L > 0 && (mats[cur].map[L - 1] == ' ' || mats[cur].map[L - 1] == '\r' || mats[cur].map[L - 1] == '\t')) {
									mats[cur].map[--L] = '\0';
								}
							}
							anykd = 1;
						} else if (cur >= 0 && strncmp(line, "Pm ", 3) == 0) {
							f32 pm;

							if (sscanf(line + 3, "%f", &pm) == 1) {
								mats[cur].pm = pm;
							}
						} else if (cur >= 0 && strncmp(line, "Kd ", 3) == 0) {
							f32 r, g, b;

							if (sscanf(line + 3, "%f %f %f", &r, &g, &b) == 3) {
								mats[cur].rgb[0] = (u8)(r * 255.0f + 0.5f);
								mats[cur].rgb[1] = (u8)(g * 255.0f + 0.5f);
								mats[cur].rgb[2] = (u8)(b * 255.0f + 0.5f);
								anykd = 1;
							}
						}
						if (!eol) {
							break;
						}
						line = eol + 1;
					}
					free(mtl);

					if (anykd) {
						s32 fm2;

						mesh->facecol = malloc((size_t)mesh->numfaces * 3);
						mesh->facepm = calloc((size_t)mesh->numfaces, sizeof(f32));
						if (mesh->facecol) {
							// texture per material, loaded once each
							u8 **texrgba = calloc((size_t)(nummats > 0 ? nummats : 1), sizeof(u8 *));
							s32 *texw = calloc((size_t)(nummats > 0 ? nummats : 1), sizeof(s32));
							s32 *texh = calloc((size_t)(nummats > 0 ? nummats : 1), sizeof(s32));
							// Per-vertex texture colours, baked below: an
							// export's own vertex colours cannot be trusted
							// (a merged/repainted mesh carries whatever the
							// paint layer held), while its texture is the
							// paint the material names. Sampled at each
							// corner's UV and averaged per vertex, they take
							// the smooth painted path and interpolate across
							// faces however sparse the mesh is.
							f32 *vsum = calloc((size_t)mesh->numverts * 3, sizeof(f32));
							u32 *vcnt = calloc((size_t)mesh->numverts, sizeof(u32));

							for (fm2 = 0; fm2 < mesh->numfaces; fm2++) {
								const s32 mi = facemats[fm2];

								if (mi >= 0 && mi < nummats && mats[mi].map[0] != '\0') {
									if (!texrgba[mi]) {
										char texpath[FS_MAXPATH + 1];

										if (slash) {
											snprintf(texpath, sizeof(texpath), "%.*s/%s", (s32)(slash - path), path, mats[mi].map);
										} else {
											snprintf(texpath, sizeof(texpath), "%s", mats[mi].map);
										}
										texrgba[mi] = pngRead(texpath, &texw[mi], &texh[mi]);
									}
									if (texrgba[mi] && facetex && vts) {
										f32 cu = 0, cv = 0;
										u8 sampled[3];
										s32 k;
										s32 ok = 1;

										for (k = 0; k < 3; k++) {
											const s32 ti = facetex[fm2 * 3 + k];

											if (ti < 0) {
												ok = 0;
												break;
											}
											cu += vts[ti * 2 + 0];
											cv += vts[ti * 2 + 1];
										}
										if (ok) {
											sampleTex(texrgba[mi], texw[mi], texh[mi], cu / 3, cv / 3, sampled);
											// metallic scalar: fake the sheen by
											// pulling the sampled colour toward silver
											{
												const f32 pm = mats[mi].pm;

												if (pm > 0.01f) {
													const f32 m = pm * 0.35f > 0.35f ? 0.35f : pm * 0.35f;

													sampled[0] = (u8)(sampled[0] * (1 - m) + 205 * m);
													sampled[1] = (u8)(sampled[1] * (1 - m) + 212 * m);
													sampled[2] = (u8)(sampled[2] * (1 - m) + 225 * m);
												}
											}
											memcpy(&mesh->facecol[fm2 * 3], sampled, 3);
											if (mesh->facepm) {
												mesh->facepm[fm2] = mats[mi].pm;
											}
											if (vsum && vcnt) {
												s32 ck;

												for (ck = 0; ck < 3; ck++) {
													const s32 ti2 = facetex[fm2 * 3 + ck];
													const s32 gv = (s32)mesh->faces[fm2 * 3 + ck];
													u8 cs[3];

													if (ti2 < 0 || gv < 0 || gv >= mesh->numverts) {
														continue;
													}
													sampleTex(texrgba[mi], texw[mi], texh[mi],
															vts[ti2 * 2 + 0], vts[ti2 * 2 + 1], cs);
													{
														const f32 pm = mats[mi].pm;

														if (pm > 0.01f) {
															const f32 m = pm * 0.35f > 0.35f ? 0.35f : pm * 0.35f;

															cs[0] = (u8)(cs[0] * (1 - m) + 205 * m);
															cs[1] = (u8)(cs[1] * (1 - m) + 212 * m);
															cs[2] = (u8)(cs[2] * (1 - m) + 225 * m);
														}
													}
													vsum[gv * 3 + 0] += cs[0];
													vsum[gv * 3 + 1] += cs[1];
													vsum[gv * 3 + 2] += cs[2];
													vcnt[gv]++;
												}
											}
										} else {
											memcpy(&mesh->facecol[fm2 * 3], mats[mi].rgb, 3);
										}
									} else {
										memcpy(&mesh->facecol[fm2 * 3], mats[mi].rgb, 3);
									}
								} else if (mi >= 0 && mi < nummats) {
									memcpy(&mesh->facecol[fm2 * 3], mats[mi].rgb, 3);
									if (mesh->facepm) {
										mesh->facepm[fm2] = mats[mi].pm;
									}
								} else {
									mesh->facecol[fm2 * 3 + 0] = 255;
									mesh->facecol[fm2 * 3 + 1] = 255;
									mesh->facecol[fm2 * 3 + 2] = 255;
								}
							}
							if (vsum && vcnt) {
								u8 *newcol = malloc((size_t)mesh->numverts * 3);
								s32 vi;
								s32 anycol = 0;

								if (newcol) {
									for (vi = 0; vi < mesh->numverts; vi++) {
										if (vcnt[vi] > 0) {
											anycol = 1;
											newcol[vi * 3 + 0] = (u8)(vsum[vi * 3 + 0] / vcnt[vi] + 0.5f);
											newcol[vi * 3 + 1] = (u8)(vsum[vi * 3 + 1] / vcnt[vi] + 0.5f);
											newcol[vi * 3 + 2] = (u8)(vsum[vi * 3 + 2] / vcnt[vi] + 0.5f);
										} else if (mesh->col) {
											memcpy(&newcol[vi * 3], &mesh->col[vi * 3], 3);
										} else {
											newcol[vi * 3 + 0] = 255;
											newcol[vi * 3 + 1] = 255;
											newcol[vi * 3 + 2] = 255;
										}
									}
									// Only where the mesh's own vertex colours
									// were going to be used (paintedCols): a
									// dump pass-through mesh keeps its faceted
									// per-face shading untouched.
									if (anycol && mesh->paintedCols) {
										free(mesh->col);
										mesh->col = newcol;
										mesh->hasOwnCols = 1;
									} else {
										free(newcol);
									}
								}
								free(vsum);
								free(vcnt);
							}
							{
								s32 tm;

								for (tm = 0; tm < nummats; tm++) {
									free(texrgba[tm]);
								}
							}
							free(texrgba);
							free(texw);
							free(texh);
							mesh->hasMats = 1;
						}
					}
				}
			}
			free(mats);
			free(facemats);
			free(vts);
			free(facetex);
		}
		sysLogPrintf(LOG_NOTE, "titleobj: %s overrides the logo lettering (%d verts, %d tris%s)",
				path, mesh->numverts, mesh->numfaces, mesh->hasMats ? ", painted faces" : (mesh->hasOwnCols ? ", vertex colours" : ""));
	}

	// One painted file is enough: the lettering draws from whichever
	// model carries paint, for every step (the other then stands down
	// instead of showing unpainted next to painted in the same word).
	// Materials are the strong form: a file whose only colours are the
	// dump's pass-through vertex bytes does not count as painted beside
	// a material-painted sibling.
	{
		const s32 strong0 = s_Meshes[0].hasMats;
		const s32 strong1 = s_Meshes[1].hasMats;
		const s32 painted0 = strong0 || s_Meshes[0].paintedCols;
		const s32 painted1 = strong1 || s_Meshes[1].paintedCols;
		s32 dropidx = -1;

		if (strong0 != strong1) {
			dropidx = strong0 ? 1 : 0;
		} else if (painted0 != painted1) {
			dropidx = painted0 ? 1 : 0;
		}

		if (dropidx >= 0 && s_Meshes[dropidx].numverts > 0) {
			sysLogPrintf(LOG_NOTE, "titleobj: %s is unpainted beside a painted one; the painted model draws every step", s_OverrideNames[dropidx]);
			s_Meshes[dropidx].numverts = 0;
			s_Meshes[dropidx].numfaces = 0;
		}
	}
}

s32 titleObjPdTextLoaded(void)
{
	loadMeshes();
	return s_Meshes[0].numverts > 0 || s_Meshes[1].numverts > 0;
}


/* ---- in-memory rebuild of the ROM lettering models ---------------------------
 *
 * Replaces each lettering model's two parts (FRONTSIDE=2 and its morph
 * pair 0003=3 - the only dl parts these models have) with geometry built
 * from the override OBJs, so the stock morph renderer and its per-side
 * lights shade the edited lettering exactly as the ROM lettering. Called
 * from titleInitPdLogo after both models load and before the morph
 * buffers are sized from FRONTSIDE's counts. Any failure leaves the
 * stock parts untouched, and the rest-pose override draw remains the
 * fallback for whichever model did not rebuild.
 */

static s32 s_Rebuilt = 0;

s32 titleObjModelsRebuilt(void)
{
	return s_Rebuilt;
}

struct rebuildcorner {
	s16 x, y, z;
	u8 r, g, b;
};

static s32 cornerPosEq(const struct rebuildcorner *a, const struct rebuildcorner *b)
{
	return a->x == b->x && a->y == b->y && a->z == b->z;
}

static void sortCorners(struct rebuildcorner *c)
{
	s32 i, j;

	for (i = 0; i < 3; i++) {
		for (j = i + 1; j < 3; j++) {
			struct rebuildcorner t;

			if (c[j].x < c[i].x || (c[j].x == c[i].x && (c[j].y < c[i].y || (c[j].y == c[i].y && c[j].z < c[i].z)))) {
				t = c[i]; c[i] = c[j]; c[j] = t;
			}
		}
	}
}

static s32 faceKeyEq(const struct rebuildcorner *a, const struct rebuildcorner *b)
{
	struct rebuildcorner sa[3], sb[3];
	s32 i;

	memcpy(sa, a, sizeof(sa));
	memcpy(sb, b, sizeof(sb));
	sortCorners(sa);
	sortCorners(sb);
	for (i = 0; i < 3; i++) {
		if (!cornerPosEq(&sa[i], &sb[i])) {
			return 0;
		}
	}
	return 1;
}

/**
 * The master face set for one override mesh: faces deduped by sorted
 * position triple (the two coincident node copies collapse to one set),
 * corners in game axes with the file's own colour bytes. For the three
 * model (flatstate), faces that are only the flat copy of a solid face
 * are dropped: the flat state is rederived by clamping (see buildState),
 * so keeping them would double-draw it.
 */
static struct rebuildcorner *buildMasterFaces(struct objmesh *mesh, s32 flatmodel, s32 *numFacesOut)
{
	struct rebuildcorner *faces = NULL;
	s32 numfaces = 0;
	s32 cap = 0;
	s32 f;

	*numFacesOut = 0;
	for (f = 0; f < mesh->numfaces; f++) {
		struct rebuildcorner face[3];
		s32 k;
		s32 dup = 0;
		s32 i;

		for (k = 0; k < 3; k++) {
			const s32 gv = (s32)mesh->faces[f * 3 + k];

			if (gv < 0 || gv >= mesh->numverts) {
				dup = 1;
				break;
			}
			face[k].x = (s16)lrintf(mesh->pos[gv * 3 + 0]);
			face[k].y = (s16)lrintf(mesh->pos[gv * 3 + 1]);
			face[k].z = (s16)lrintf(mesh->pos[gv * 3 + 2]);
			face[k].r = mesh->col[gv * 3 + 0];
			face[k].g = mesh->col[gv * 3 + 1];
			face[k].b = mesh->col[gv * 3 + 2];
		}
		if (dup) {
			continue;
		}

		for (i = 0; i < numfaces; i++) {
			if (faceKeyEq(&faces[i * 3], face)) {
				dup = 1;
				break;
			}
		}
		if (dup) {
			continue;
		}

		if (numfaces >= cap) {
			cap = cap ? cap * 2 : 512;
			faces = realloc(faces, (size_t)cap * 3 * sizeof(struct rebuildcorner));
			if (!faces) {
				return NULL;
			}
		}
		memcpy(&faces[numfaces * 3], face, sizeof(face));
		numfaces++;
	}

	if (flatmodel) {
		// drop flat copies: an all-back-plane face whose clamped triple a
		// solid face also has is the flat copy of that face (the flat
		// state rederives it by clamping); back-only faces are kept
		s32 out = 0;
		s32 i, j;

		for (i = 0; i < numfaces; i++) {
			struct rebuildcorner *face = &faces[i * 3];
			s32 allback = 1;
			s32 drop = 0;
			s32 k;

			for (k = 0; k < 3; k++) {
				if (face[k].z != -270) {
					allback = 0;
				}
			}
			if (allback) {
				for (j = 0; j < numfaces && !drop; j++) {
					struct rebuildcorner flatface[3];
					s32 m;
					s32 solid = 0;

					for (m = 0; m < 3; m++) {
						flatface[m] = faces[j * 3 + m];
						if (flatface[m].z > -270) {
							flatface[m].z = -270;
							solid = 1;
						}
					}
					if (solid && faceKeyEq(flatface, face)) {
						drop = 1;
					}
				}
			}
			if (!drop) {
				if (out != i) {
					memcpy(&faces[out * 3], face, sizeof(struct rebuildcorner) * 3);
				}
				out++;
			}
		}
		numfaces = out;
	}

	*numFacesOut = numfaces;
	return faces;
}

/**
 * One morph state's arrays and display list from the master faces.
 * flat: clamp z to the back plane. Chunking (groups of <=32 unique
 * positions, faces in master order) is recomputed per state; the caller
 * pads the pair to equal counts (see applyStatePair).
 */
static s32 buildState(struct rebuildcorner *faces, s32 numfaces, s32 flat,
		Vtx **vertsOut, Col **colsOut, s32 *numVertsOut, Gfx **listOut, s32 *numCmdsOut)
{
	Vtx *verts = NULL;
	Col *cols = NULL;
	s32 numverts = 0;
	s32 capverts = 0;
	Gfx *list = NULL;
	Gfx *out;
	s32 listcap;
	s32 f;

	*vertsOut = NULL;
	*colsOut = NULL;
	*listOut = NULL;
	*numVertsOut = 0;
	*numCmdsOut = 0;

	listcap = numfaces * 3 + 1024;
	list = malloc((size_t)listcap * sizeof(Gfx));
	if (!list) {
		return 0;
	}
	out = list;

	gSPClearGeometryMode(out++, G_ZBUFFER | G_CULL_BOTH);
	gSPSetGeometryMode(out++, G_LIGHTING | G_SHADE | G_SHADING_SMOOTH);
	gDPPipeSync(out++);
	gDPSetCycleType(out++, G_CYC_1CYCLE);
	gDPSetRenderMode(out++, G_RM_AA_OPA_SURF, G_RM_AA_OPA_SURF2);
	gDPSetCombineMode(out++, G_CC_SHADE, G_CC_SHADE);
	// the morph code sets a black primitive before our list (alpha only in
	// the stock lists' combine); the lit palette is the diffuse here, so
	// the primitive must be white or the lettering draws black
	gDPSetPrimColor(out++, 0, 0, 0xff, 0xff, 0xff, 0xff);

	{
		struct rebuildcorner uniq[32];
		s32 numuniq = 0;
		s32 chunkstart = 0; // index into verts/cols of this chunk's first vert
		s32 pending[3 * 512];
		s32 numpending = 0;

		for (f = 0; f < numfaces; f++) {
			struct rebuildcorner need[3];
			s32 localidx[3];
			s32 k, n = 0;

			for (k = 0; k < 3; k++) {
				struct rebuildcorner c = faces[f * 3 + k];
				s32 seen = 0;
				s32 j;

				if (flat && c.z > -270) {
					c.z = -270;
				}
				need[k] = c;
				for (j = 0; j < numuniq; j++) {
					if (cornerPosEq(&uniq[j], &c)) {
						seen = 1;
						break;
					}
				}
				if (!seen) {
					s32 dup = 0;

					for (j = 0; j < k; j++) {
						if (cornerPosEq(&need[j], &c)) {
							dup = 1;
						}
					}
					if (!dup) {
						n++;
					}
				}
			}

			if (numuniq + n > 32 || numpending + 3 > (s32)(sizeof(pending) / sizeof(pending[0]))) {
				// flush chunk: append its verts, load colours+verts by
				// segment (offsets into the morph buffers), emit triangles
				s32 j;

				if (numverts + numuniq > capverts) {
					capverts = (capverts ? capverts * 2 : 1024);
					while (capverts < numverts + numuniq) {
						capverts *= 2;
					}
					verts = realloc(verts, (size_t)capverts * sizeof(Vtx));
					cols = realloc(cols, (size_t)capverts * sizeof(Col));
					if (!verts || !cols) {
						free(verts);
						free(cols);
						free(list);
						return 0;
					}
				}
				for (j = 0; j < numuniq; j++) {
					verts[numverts + j].x = uniq[j].x;
					verts[numverts + j].y = uniq[j].y;
					verts[numverts + j].z = uniq[j].z;
					verts[numverts + j].flags = 0;
					verts[numverts + j].colour = (u8)(j * 4);
					verts[numverts + j].s = 0;
					verts[numverts + j].t = 0;
					cols[numverts + j].r = uniq[j].r;
					cols[numverts + j].g = uniq[j].g;
					cols[numverts + j].b = uniq[j].b;
					cols[numverts + j].a = 0xff;
				}

				gSPColor(out++, (void *)(uintptr_t)((SPSEGMENT_MODEL_COL2 << 24) | ((chunkstart) * 4) | 1), numuniq);
				gSPVertex(out++, (void *)(uintptr_t)((SPSEGMENT_MODEL_VTX << 24) | ((chunkstart) * (s32)sizeof(Vtx)) | 1), numuniq, 0);
				for (j = 0; j < numpending / 3; j++) {
					gSP1Triangle(out++, pending[j * 3 + 0], pending[j * 3 + 1], pending[j * 3 + 2], 0);
				}

				numverts += numuniq;
				chunkstart = numverts;
				numuniq = 0;
				numpending = 0;
			}

			for (k = 0; k < 3; k++) {
				struct rebuildcorner c = need[k];
				s32 loc = -1;
				s32 j;

				for (j = 0; j < numuniq; j++) {
					if (cornerPosEq(&uniq[j], &c)) {
						loc = j;
						break;
					}
				}
				if (loc < 0) {
					loc = numuniq;
					uniq[numuniq++] = c;
				}
				localidx[k] = loc;
				pending[numpending++] = loc;
			}
		}

		// final chunk
		if (numuniq > 0) {
			s32 j;

			if (numverts + numuniq > capverts) {
				capverts = (capverts ? capverts * 2 : 1024);
				while (capverts < numverts + numuniq) {
					capverts *= 2;
				}
				verts = realloc(verts, (size_t)capverts * sizeof(Vtx));
				cols = realloc(cols, (size_t)capverts * sizeof(Col));
				if (!verts || !cols) {
					free(verts);
					free(cols);
					free(list);
					return 0;
				}
			}
			for (j = 0; j < numuniq; j++) {
				verts[numverts + j].x = uniq[j].x;
				verts[numverts + j].y = uniq[j].y;
				verts[numverts + j].z = uniq[j].z;
				verts[numverts + j].flags = 0;
				verts[numverts + j].colour = (u8)(j * 4);
				verts[numverts + j].s = 0;
				verts[numverts + j].t = 0;
				cols[numverts + j].r = uniq[j].r;
				cols[numverts + j].g = uniq[j].g;
				cols[numverts + j].b = uniq[j].b;
				cols[numverts + j].a = 0xff;
			}

			gSPColor(out++, (void *)(uintptr_t)((SPSEGMENT_MODEL_COL2 << 24) | ((chunkstart) * 4) | 1), numuniq);
			gSPVertex(out++, (void *)(uintptr_t)((SPSEGMENT_MODEL_VTX << 24) | ((chunkstart) * (s32)sizeof(Vtx)) | 1), numuniq, 0);
			for (j = 0; j < numpending / 3; j++) {
				gSP1Triangle(out++, pending[j * 3 + 0], pending[j * 3 + 1], pending[j * 3 + 2], 0);
			}

			numverts += numuniq;
		}
	}

	gSPEndDisplayList(out++);

	*vertsOut = verts;
	*colsOut = cols;
	*numVertsOut = numverts;
	*listOut = list;
	*numCmdsOut = (s32)(out - list);
	return numverts > 0;
}

static void padVerts(Vtx **verts, Col **cols, s32 *numVerts, s32 want)
{
	s32 i;

	if (*numVerts >= want) {
		return;
	}
	*verts = realloc(*verts, (size_t)want * sizeof(Vtx));
	*cols = realloc(*cols, (size_t)want * sizeof(Col));
	for (i = *numVerts; i < want; i++) {
		Vtx *src = &(*verts)[*numVerts - 1];

		(*verts)[i] = *src;
		(*verts)[i].colour = (u8)((i % 32) * 4);
		(*cols)[i] = (*cols)[i - 1];
	}
	*numVerts = want;
}

/**
 * Replace one lettering model's two dl parts (2 = first morph state,
 * 3 = the other) with rebuilt geometry. 1 when both parts rebuilt.
 */
static s32 applyStatePair(struct modeldef *modeldef, struct objmesh *mesh, s32 flatmodel)
{
	struct modelnode *nodes[2];
	struct modelrodata_dl *ros[2];
	struct rebuildcorner *master = NULL;
	s32 nummaster = 0;
	Vtx *verts[2] = { NULL, NULL };
	Col *cols[2] = { NULL, NULL };
	Gfx *lists[2] = { NULL, NULL };
	s32 counts[2] = { 0, 0 };
	s32 ncmds[2] = { 0, 0 };
	s32 part;
	s32 ok = 1;

	if (!modeldef || !mesh || mesh->numverts == 0) {
		return 0;
	}

	for (part = 0; part < 2; part++) {
		nodes[part] = modelGetPart(modeldef, part == 0 ? MODELPART_LOGO_FRONTSIDE : MODELPART_LOGO_0003);
		if (!nodes[part]) {
			return 0;
		}
		ros[part] = &nodes[part]->rodata->dl;
	}

	master = buildMasterFaces(mesh, flatmodel, &nummaster);
	if (!master) {
		return 0;
	}

	for (part = 0; part < 2; part++) {
		const s32 flat = flatmodel && part == 0;

		if (!buildState(master, nummaster, flat, &verts[part], &cols[part], &counts[part], &lists[part], &ncmds[part])) {
			ok = 0;
		}
	}
	free(master);
	if (!ok) {
		free(verts[0]); free(cols[0]); free(lists[0]);
		free(verts[1]); free(cols[1]); free(lists[1]);
		return 0;
	}

	// morph pairs lerp index-by-index: pad to a common count (the padded
	// verts are unreferenced by any face)
	{
		const s32 want = counts[0] > counts[1] ? counts[0] : counts[1];

		padVerts(&verts[0], &cols[0], &counts[0], want);
		padVerts(&verts[1], &cols[1], &counts[1], want);
	}

	for (part = 0; part < 2; part++) {
		ros[part]->vertices = verts[part];
		ros[part]->colours = cols[part];
		ros[part]->numvertices = (s16)counts[part];
		ros[part]->numcolours = (u16)counts[part];
		ros[part]->opagdl = lists[part];
		ros[part]->xlugdl = NULL;
	}

	sysLogPrintf(LOG_NOTE, "titleobj: rebuilt a logo model (%d verts a state, %d/%d list cmds)",
			counts[0], ncmds[0], ncmds[1]);
	return 1;
}

void titleObjApplyToModels(struct modeldef *pdTwo, struct modeldef *pdThree)
{
	loadMeshes();

	if (s_Meshes[0].numverts > 0 && applyStatePair(pdTwo, &s_Meshes[0], 0)) {
		s_Rebuilt = 1;
	}
	if (s_Meshes[1].numverts > 0 && applyStatePair(pdThree, &s_Meshes[1], 1)) {
		s_Rebuilt = 1;
	}
}

#define TITLEOBJ_SCALE 3.6f // stock-match is ~3.5x for PERFECT height; 3.6x here because the added I makes the word wider (owner: +20% from 3.0x, Dec 13)

/**
 * A cloudy variation from a jittered 3D grid: the distance to the nearest
 * cell point, hashed per cell. Deterministic from the face's centroid, so
 * neighbouring faces share patches instead of sparkling per frame.
 */
static f32 voronoiCloud(f32 x, f32 y, f32 z)
{
	const f32 cell = 650.0f;
	const s32 cx = (s32)floorf(x / cell);
	const s32 cy = (s32)floorf(y / cell);
	const s32 cz = (s32)floorf(z / cell);
	f32 best = 1e30f;
	s32 i, j, k;

	for (i = -1; i <= 1; i++) {
		for (j = -1; j <= 1; j++) {
			for (k = -1; k <= 1; k++) {
				const s32 gx = cx + i, gy = cy + j, gz = cz + k;
				u32 h1 = (u32)(gx * 374761393 + gy * 668265263 + gz * 1274126177);
				u32 h2 = (u32)(gy * 374761393 + gz * 668265263 + gx * 1274126177);
				u32 h3 = (u32)(gz * 374761393 + gx * 668265263 + gy * 1274126177);
				f32 px, py, pz, dx, dy, dz, d;

				h1 = (h1 ^ (h1 >> 13)) * 1274126177u;
				h2 = (h2 ^ (h2 >> 13)) * 1274126177u;
				h3 = (h3 ^ (h3 >> 13)) * 1274126177u;
				px = (gx + 0.15f + 0.7f * ((h1 >> 8) & 0xffffff) / 16777216.0f) * cell;
				py = (gy + 0.15f + 0.7f * ((h2 >> 8) & 0xffffff) / 16777216.0f) * cell;
				pz = (gz + 0.15f + 0.7f * ((h3 >> 8) & 0xffffff) / 16777216.0f) * cell;
				dx = px - x; dy = py - y; dz = pz - z;
				d = dx * dx + dy * dy + dz * dz;
				if (d < best) {
					best = d;
				}
			}
		}
	}

	best = sqrtf(best) / cell;
	return best > 1.0f ? 1.0f : best;
}

/**
 * Per-face colour from the geometric normal: a diffuse term from one
 * fixed front-top light, a specular highlight and fresnel rim in silver
 * (scaled by the face's metallic scalar), over either the given base
 * colour (a texture sample or material diffuse) or the computed navy
 * gradient the colourless fallback has always used. This is the scene
 * lighting the ROM lettering gets from its per-side lights, approximated
 * CPU-side: the override bypasses modelRender, so the game's lights and
 * envmap never reach it otherwise.
 */
static void faceShade(const struct objmesh *mesh, const s32 *idx, u8 *rgb, const u8 *base, f32 pm)
{
	f32 ax = mesh->pos[idx[0] * 3 + 0], ay = mesh->pos[idx[0] * 3 + 1], az = mesh->pos[idx[0] * 3 + 2];
	f32 bx = mesh->pos[idx[1] * 3 + 0], by = mesh->pos[idx[1] * 3 + 1], bz = mesh->pos[idx[1] * 3 + 2];
	f32 cx = mesh->pos[idx[2] * 3 + 0], cy = mesh->pos[idx[2] * 3 + 1], cz = mesh->pos[idx[2] * 3 + 2];
	f32 ux = bx - ax, uy = by - ay, uz = bz - az;
	f32 vx = cx - ax, vy = cy - ay, vz = cz - az;
	f32 nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
	const f32 len = sqrtf(nx * nx + ny * ny + nz * nz);
	f32 col[3];
	f32 diff, spec, fres, front;

	if (len < 1.0f) {
		if (base) {
			memcpy(rgb, base, 3);
		} else {
			rgb[0] = 14; rgb[1] = 22; rgb[2] = 44;
		}
		return;
	}
	nx /= len; ny /= len; nz /= len;

	diff = 0.27f * nx + 0.45f * ny + 0.85f * nz;
	if (diff < 0) {
		diff = 0;
	}
	front = nz < 0 ? -nz : nz;

	if (base) {
		const f32 gain = 0.30f + 0.75f * diff;

		col[0] = base[0] * gain;
		col[1] = base[1] * gain;
		col[2] = base[2] * gain;
	} else {
		f32 shade = diff * (1.0f - front * 0.62f);
		const f32 cloud = voronoiCloud((ax + bx + cx) / 3, (ay + by + cy) / 3, (az + bz + cz) / 3);

		if (shade > 1.0f) {
			shade = 1.0f;
		}
		shade *= 0.68f + 0.55f * cloud;
		if (shade > 1.0f) {
			shade = 1.0f;
		}
		col[0] = 14 + (165 - 14) * shade;
		col[1] = 22 + (180 - 22) * shade;
		col[2] = 44 + (210 - 44) * shade;
	}

	// specular highlight (half-vector against the same fixed light) and a
	// fresnel rim, both silver, scaled by metallic: what makes the stock
	// bevels read as metal rather than paint
	{
		f32 hx = 0.27f, hy = 0.45f, hz = 0.85f + 1.0f;
		const f32 hl = sqrtf(hx * hx + hy * hy + hz * hz);
		f32 ndh;
		f32 rim;

		hx /= hl; hy /= hl; hz /= hl;
		ndh = nx * hx + ny * hy + nz * hz;
		spec = ndh > 0 ? powf(ndh, 40.0f) : 0;
		spec *= 0.30f + 0.70f * pm;
		rim = 1.0f - front;
		rim = rim * rim * rim * (0.25f + 0.45f * pm);
		col[0] += 205.0f * spec + 205.0f * rim;
		col[1] += 212.0f * spec + 212.0f * rim;
		col[2] += 225.0f * spec + 225.0f * rim;
	}

	rgb[0] = (u8)(col[0] > 255 ? 255 : col[0]);
	rgb[1] = (u8)(col[1] > 255 ? 255 : col[1]);
	rgb[2] = (u8)(col[2] > 255 ? 255 : col[2]);
}

/**
 * Painter's order for the translucent pass: face indices sorted far to
 * near by view depth, so the decal pass (depth-tested, never written)
 * composites front over back at every alpha - a near face drawn first
 * would cull the far faces behind it under depth writes and edges
 * would pop in one by one as the fade crossed their thresholds.
 * Render-thread only, like the rest of this file's draw state.
 */
static const f32 *s_TitleObjSortDepths;

/** One channel of the colour fade: mix from the cube tone toward the face colour. */
static u8 titleObjFadeMix(u32 tone, u32 col, f32 f)
{
	return (u8)((f32)tone + ((f32)col - (f32)tone) * f + 0.5f);
}

static int titleObjFaceDepthCmp(const void *a, const void *b)
{
	const s32 ia = *(const s32 *)a;
	const s32 ib = *(const s32 *)b;
	const f32 da = s_TitleObjSortDepths[ia];
	const f32 db = s_TitleObjSortDepths[ib];

	if (da > db) {
		return -1; // far first
	}
	if (da < db) {
		return 1;
	}
	return ia - ib;
}

Gfx *titleObjRenderPdText(Gfx *gdl, s32 which, Mtxf *mtx, s32 alpha, f32 slideY)
{
	struct objmesh *mesh;
	Mtx *converted;
	s32 f;
	s32 k;
	s32 *order = NULL;
	f32 *depths = NULL;

	if (alpha < 0) {
		alpha = 0;
	}
	if (alpha > 255) {
		alpha = 255;
	}

	// Two-phase fade: the first tenth emerges from transparent in cube
	// tone (decal pass, sorted, alpha ramping 0-255 while colours sit at
	// the tone the cube behind them already is, so nothing pops in),
	// then the rest is the opaque colour ramp from that tone to full
	// colour. The phases meet at alpha 255/tone on both sides. The ramp
	// is square-rooted: saturation rises fast at first so the grey
	// stage does not linger.
	const s32 decal = alpha < 26;
	const s32 blendAlpha = decal ? alpha * 10 : 255;
	const f32 mixF = decal ? 0.0f : sqrtf((f32)(alpha - 26) / 229.0f);

	loadMeshes();
	mesh = &s_Meshes[which == 3 ? 1 : 0];
	if (mesh->numverts == 0) {
		mesh = &s_Meshes[which == 3 ? 0 : 1];
	}
	if (mesh->numverts == 0 || mesh->numfaces == 0) {
		return gdl;
	}

	converted = gfxAllocateMatrix();
	guMtxF2L(mtx->m, converted);

	if (decal) {
		order = malloc((size_t)mesh->numfaces * sizeof(s32));
		depths = malloc((size_t)mesh->numfaces * sizeof(f32));

		if (order && depths) {
			s32 fi;

			for (fi = 0; fi < mesh->numfaces; fi++) {
				f32 cx = 0.0f;
				f32 cy = 0.0f;
				f32 cz = 0.0f;
				s32 kk;

				for (kk = 0; kk < 3; kk++) {
					const s32 gv = (s32)mesh->faces[fi * 3 + kk];

					if (gv >= 0 && gv < mesh->numverts) {
						cx += mesh->pos[gv * 3 + 0];
						cy += mesh->pos[gv * 3 + 1];
						cz += mesh->pos[gv * 3 + 2];
					}
				}
				depths[fi] = (cx * mtx->m[0][2] + cy * mtx->m[1][2] + cz * mtx->m[2][2]) / 3.0f + mtx->m[3][2];
				order[fi] = fi;
			}
			s_TitleObjSortDepths = depths;
			qsort(order, mesh->numfaces, sizeof(s32), titleObjFaceDepthCmp);
		} else {
			free(order);
			free(depths);
			order = NULL;
			depths = NULL;
		}
	}

	if (mesh->paintedCols) {
		// The export's own vertex colours, interpolated across faces:
		// batches of at most 32 verts through the colour palette, as the
		// lens draws in geintro.c. Unlit - the colours are the diffuse.
		s32 locals[32];
		s32 pending[3 * 512];
		s32 numlocals = 0;
		s32 numpending = 0;

		gdl = zbufClear(gdl);
		gSPMatrix(gdl++, osVirtualToPhysical(converted), G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);
		gSPClearGeometryMode(gdl++, G_LIGHTING | G_CULL_BOTH);
		gSPSetGeometryMode(gdl++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
		gDPPipeSync(gdl++);
		gDPSetCycleType(gdl++, G_CYC_1CYCLE);
		gDPSetRenderMode(gdl++,
				decal ? G_RM_AA_ZB_XLU_DECAL : G_RM_AA_ZB_OPA_SURF,
				decal ? G_RM_AA_ZB_XLU_DECAL2 : G_RM_AA_ZB_OPA_SURF2);
		gDPSetCombineMode(gdl++, G_CC_SHADE, G_CC_SHADE);

		for (s32 oi = 0; oi < mesh->numfaces; oi++) {
			f = order ? order[oi] : oi;
			s32 need = 0;
			s32 k;

			for (k = 0; k < 3; k++) {
				const s32 gv = (s32)mesh->faces[f * 3 + k];
				s32 seen = 0;
				s32 j;

				if (gv < 0 || gv >= mesh->numverts) {
					need = -1;
					break;
				}
				for (j = 0; j < numlocals; j++) {
					if (locals[j] == gv) {
						seen = 1;
						break;
					}
				}
				if (!seen) {
					s32 dup = 0;
					s32 m;

					for (m = 0; m < k; m++) {
						if ((s32)mesh->faces[f * 3 + m] == gv) {
							dup = 1;
						}
					}
					if (!dup) {
						need++;
					}
				}
			}
			if (need < 0) {
				continue;
			}

			if (numlocals + need > 32 || numpending + 3 > (s32)(sizeof(pending) / sizeof(pending[0]))) {
				static Col batchcol[32];
				Vtx *batchvtx = gfxAllocateVertices((u32)numlocals);
				s32 j;

				for (j = 0; j < numlocals; j++) {
					const s32 gv = locals[j];

					batchvtx[j].x = (s16)lrintf(mesh->pos[gv * 3 + 0] * TITLEOBJ_SCALE);
					batchvtx[j].y = (s16)lrintf((mesh->pos[gv * 3 + 1] + slideY) * TITLEOBJ_SCALE);
					batchvtx[j].z = (s16)lrintf(mesh->pos[gv * 3 + 2] * TITLEOBJ_SCALE);
					batchvtx[j].flags = 0;
					batchvtx[j].colour = (u8)(j * 4);
					batchvtx[j].s = 0;
					batchvtx[j].t = 0;
					batchcol[j].r = titleObjFadeMix(38, mesh->col[gv * 3 + 0], mixF);
					batchcol[j].g = titleObjFadeMix(52, mesh->col[gv * 3 + 1], mixF);
					batchcol[j].b = titleObjFadeMix(84, mesh->col[gv * 3 + 2], mixF);
					batchcol[j].a = (u8)blendAlpha;
				}
				gSPColor(gdl++, osVirtualToPhysical(batchcol), numlocals);
				gSPVertex(gdl++, osVirtualToPhysical(batchvtx), numlocals, 0);
				for (j = 0; j < numpending / 3; j++) {
					gSP1Triangle(gdl++, pending[j * 3 + 0], pending[j * 3 + 1], pending[j * 3 + 2], 0);
				}
				numlocals = 0;
				numpending = 0;
			}

			for (k = 0; k < 3; k++) {
				const s32 gv = (s32)mesh->faces[f * 3 + k];
				s32 loc = -1;
				s32 j;

				for (j = 0; j < numlocals; j++) {
					if (locals[j] == gv) {
						loc = j;
						break;
					}
				}
				if (loc < 0) {
					loc = numlocals;
					locals[numlocals++] = gv;
				}
				pending[numpending++] = loc;
			}
		}

		if (numpending > 0) {
			static Col batchcol[32];
			Vtx *batchvtx = gfxAllocateVertices((u32)numlocals);
			s32 j;

			for (j = 0; j < numlocals; j++) {
				const s32 gv = locals[j];

				batchvtx[j].x = (s16)lrintf(mesh->pos[gv * 3 + 0] * TITLEOBJ_SCALE);
				batchvtx[j].y = (s16)lrintf((mesh->pos[gv * 3 + 1] + slideY) * TITLEOBJ_SCALE);
				batchvtx[j].z = (s16)lrintf(mesh->pos[gv * 3 + 2] * TITLEOBJ_SCALE);
				batchvtx[j].flags = 0;
				batchvtx[j].colour = (u8)(j * 4);
				batchvtx[j].s = 0;
				batchvtx[j].t = 0;
				batchcol[j].r = titleObjFadeMix(38, mesh->col[gv * 3 + 0], mixF);
				batchcol[j].g = titleObjFadeMix(52, mesh->col[gv * 3 + 1], mixF);
				batchcol[j].b = titleObjFadeMix(84, mesh->col[gv * 3 + 2], mixF);
				batchcol[j].a = (u8)blendAlpha;
			}
			gSPColor(gdl++, osVirtualToPhysical(batchcol), numlocals);
			gSPVertex(gdl++, osVirtualToPhysical(batchvtx), numlocals, 0);
			for (j = 0; j < numpending / 3; j++) {
				gSP1Triangle(gdl++, pending[j * 3 + 0], pending[j * 3 + 1], pending[j * 3 + 2], 0);
			}
		}

		gSPPopMatrix(gdl++, G_MTX_MODELVIEW);
		free(order);
		free(depths);
		return gdl;
	}

	gdl = zbufClear(gdl);
	gSPMatrix(gdl++, osVirtualToPhysical(converted), G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);
	gSPClearGeometryMode(gdl++, G_LIGHTING | G_CULL_BOTH);
	gSPSetGeometryMode(gdl++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
	gDPPipeSync(gdl++);
	gDPSetCycleType(gdl++, G_CYC_1CYCLE);
	gDPSetRenderMode(gdl++,
			decal ? G_RM_AA_ZB_XLU_DECAL : G_RM_AA_ZB_OPA_SURF,
			decal ? G_RM_AA_ZB_XLU_DECAL2 : G_RM_AA_ZB_OPA_SURF2);
	gDPSetCombineMode(gdl++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);

	for (s32 oi = 0; oi < mesh->numfaces; oi++) {
		f = order ? order[oi] : oi;
		Vtx *vtx = gfxAllocateVertices(3);
		s32 idx[3];
		u8 rgb[3];
		s32 bad = 0;

		for (k = 0; k < 3; k++) {
			const s32 gv = (s32)mesh->faces[f * 3 + k];

			if (gv < 0 || gv >= mesh->numverts) {
				bad = 1;
				break;
			}
			idx[k] = gv;
			vtx[k].x = (s16)lrintf(mesh->pos[gv * 3 + 0] * TITLEOBJ_SCALE);
			vtx[k].y = (s16)lrintf((mesh->pos[gv * 3 + 1] + slideY) * TITLEOBJ_SCALE);
			vtx[k].z = (s16)lrintf(mesh->pos[gv * 3 + 2] * TITLEOBJ_SCALE);
			vtx[k].flags = 0;
			vtx[k].colour = 0;
			vtx[k].s = 0;
			vtx[k].t = 0;
		}
		if (bad) {
			continue;
		}

		faceShade(mesh, idx, rgb,
				mesh->hasMats ? &mesh->facecol[f * 3] : NULL,
				mesh->hasMats && mesh->facepm ? mesh->facepm[f] : 0);
		rgb[0] = titleObjFadeMix(38, rgb[0], mixF);
		rgb[1] = titleObjFadeMix(52, rgb[1], mixF);
		rgb[2] = titleObjFadeMix(84, rgb[2], mixF);
		gDPSetPrimColor(gdl++, 0, 0, rgb[0], rgb[1], rgb[2], (u8)blendAlpha);
		gSPVertex(gdl++, osVirtualToPhysical(vtx), 3, 0);
		gSP1Triangle(gdl++, 0, 1, 2, 0);
	}

	gSPPopMatrix(gdl++, G_MTX_MODELVIEW);
	free(order);
	free(depths);
	return gdl;
}
