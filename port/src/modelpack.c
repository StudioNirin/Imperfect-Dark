/**
 * Model packs: the folder, the list, and what a pack has for a model.
 * See modelpack.h.
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <ultra64.h>
#include <PR/ultratypes.h>
#include "constants.h"
#include "types.h"
#include "files.h"
#include "config.h"
#include "system.h"
#include "fs.h"
#include "romdata.h"
#include "texpack.h"
#include "pngread.h"
#include "xblatex.h"
#include "game/tex.h"
#include "game/texdecompress.h"
#include "modelpack.h"
#include "modelpackembed.h"

#ifndef PLATFORM_N64

#define MODELPACK_DIR "model-packs"
// A pack's two folders. The asset dump writes model-dumps/pd-n64 and pd-xbla
// (GoldenEye's layout, ge-n64 beside them), so a dump copied in keeps its
// name; n64 and xbla are what packs were made with before, and still read.
#define MODELPACK_N64_SUB "n64"
#define MODELPACK_XBLA_SUB "xbla"
#define MODELPACK_N64_DUMP_SUB "pd-n64"
#define MODELPACK_XBLA_DUMP_SUB "pd-xbla"
#define MODELPACK_MAXPACKS 64
#define MODELPACK_NAMELEN 64

// Enough for the largest texture in the ROM plus the tex that describes it,
// as texpack's dump uses.
#define MODELPACK_TEXPOOL (128 * 1024)

static s32 loadModels = 0;
static s32 preferXbla = MODELPACK_PREFER_N64;
static char packName[MODELPACK_NAMELEN] = "";

static char packNames[MODELPACK_MAXPACKS][MODELPACK_NAMELEN];
static s32 numPacks;
static s32 selectedPack = -1;
static s32 listed;

// The selected pack's files by file id, expanded paths, or NULL.
static char **n64Paths;
static char **xblaPaths;
static s32 indexedFor = -2; // which pack the two tables describe; -2 = none yet
static u32 indexedGen;      // and at which generation, so a re-list is noticed
static u32 generation = 1;

PD_CONSTRUCTOR static void modelpackConfigInit(void)
{
	configRegisterInt("Mod.LoadModels", &loadModels, 0, 1);
	configRegisterString("Mod.ModelPack", packName, sizeof(packName));
	configRegisterInt("Mod.ModelPackPrefer", &preferXbla, MODELPACK_PREFER_N64, MODELPACK_PREFER_XBLA);
}

// Meshes compiled into the game (the DB-Shotgun's two fits and their
// pictures), mounted in memory so the ordinary OBJ and PNG readers can find
// them without a folder, a config key or an updater asset.
static s32 builtinDir = -1;

void modelpackInitBuiltin(void)
{
	if (builtinDir >= 0 || g_EmbeddedModelNumFiles <= 0) {
		return;
	}

	builtinDir = fsMemDirCreate("builtin-models");

	if (builtinDir < 0) {
		sysLogPrintf(LOG_WARNING, "modelpack: no memory directory for the built-in meshes");
		return;
	}

	for (s32 i = 0; i < g_EmbeddedModelNumFiles; i++) {
		const struct embeddedmodelfile *f = &g_EmbeddedModelFiles[i];

		if (!f->name || !f->data) {
			break;
		}

		if (fsMemDirAddFile(builtinDir, f->name, f->data, f->len) != 0) {
			sysLogPrintf(LOG_WARNING, "modelpack: could not mount %s", f->name);
		}
	}

	fsMemDirSeal(builtinDir);
	sysLogPrintf(LOG_NOTE, "modelpack: %d meshes and pictures built in", fsMemDirCount(builtinDir));
}

/** The built-in file that serves a fileid, as a $N/ path the readers understand. */
static const char *modelpackBuiltinPath(s32 fileid, const char *ext, const char *subdir, s32 legacy)
{
	static char path[FS_MAXPATH + 1];
	const char *base = builtinDir >= 0 ? fsMemDirPath(builtinDir) : NULL;
	const size_t extlen = strlen(ext);

	if (!base || fileid <= 0) {
		return NULL;
	}

	// A pack with separate look directories prefixes those files. Prefer the
	// requested look. Only the N64 lookup accepts the old unprefixed layout:
	// those built-ins were local N64 packs, not release-layout XBLA meshes.
	for (s32 pass = 0; pass < (legacy ? 2 : 1); pass++) {
		for (s32 i = 0; i < g_EmbeddedModelNumFiles; i++) {
			const struct embeddedmodelfile *f = &g_EmbeddedModelFiles[i];
			const char *slash;
			const char *basename;
			size_t len;
			char stem[128];

			if (!f->name || !f->data) {
				break;
			}

			slash = strchr(f->name, '/');
			basename = slash ? slash + 1 : f->name;

			if (pass == 0) {
				if (!subdir || !slash || strlen(subdir) != (size_t)(slash - f->name)
						|| strncmp(f->name, subdir, slash - f->name) != 0) {
					continue;
				}
			} else if (slash) {
				continue;
			}

			len = strlen(basename);
			if (len <= extlen || strcmp(basename + len - extlen, ext)) {
				continue;
			}

			snprintf(stem, sizeof(stem), "%.*s", (int)(len - extlen), basename);

			if (romdataFileGetNumForName(stem) == fileid) {
				snprintf(path, sizeof(path), "%s/%s", base, f->name);
				return path;
			}
		}
	}

	return NULL;
}

s32 modelpackLoadEnabled(void)
{
	return loadModels;
}

void modelpackSetLoadEnabled(s32 enabled)
{
	enabled = enabled ? 1 : 0;

	if (enabled != loadModels) {
		loadModels = enabled;
		generation++;
		sysLogPrintf(LOG_NOTE, "modelpack: packs %s", loadModels ? "on" : "off");
	}
}

s32 modelpackGetPrefer(void)
{
	return preferXbla ? MODELPACK_PREFER_XBLA : MODELPACK_PREFER_N64;
}

/**
 * The preference is read at the draw rather than where a mesh is built, so
 * nothing has to be built again for it - but the generation is bumped all the
 * same, since a model that has been drawing its pack file has never had its
 * mesh built and wants it now.
 */
void modelpackSetPrefer(s32 prefer)
{
	prefer = prefer ? MODELPACK_PREFER_XBLA : MODELPACK_PREFER_N64;

	if (prefer != preferXbla) {
		preferXbla = prefer;
		generation++;
		sysLogPrintf(LOG_NOTE, "modelpack: a model with both draws %s",
				preferXbla ? "the XBLA mesh" : "the pack's own model");
	}
}

static s32 modelpackIsDir(const char *path)
{
	struct stat st;

	return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/**
 * model-packs/ beside the executable where that can be written and in the
 * save directory where it cannot - fsChooseOutputDir(), the same choice the
 * texture packs make - created so there is somewhere obvious to put one.
 */
const char *modelpackGetPacksDirPath(void)
{
	static char dir[FS_MAXPATH + 1];
	char rel[FS_MAXPATH + 1];

	if (dir[0]) {
		return dir;
	}

	if (fsChooseOutputDir(MODELPACK_DIR, rel, sizeof(rel)) != 0) {
		return NULL;
	}

	snprintf(dir, sizeof(dir), "%s", fsFullPath(rel));

	return dir;
}

static void modelpackListAdd(const char *name, void *arg)
{
	char path[FS_MAXPATH + 1];

	if (numPacks >= MODELPACK_MAXPACKS || name[0] == '.') {
		return;
	}

	snprintf(path, sizeof(path), "%s/%s", (const char *)arg, name);

	if (!modelpackIsDir(path)) {
		return;
	}

	strncpy(packNames[numPacks], name, MODELPACK_NAMELEN - 1);
	packNames[numPacks][MODELPACK_NAMELEN - 1] = '\0';
	numPacks++;
}

void modelpackRefreshPacks(void)
{
	const char *dir = modelpackGetPacksDirPath();
	const s32 had = selectedPack >= 0;

	numPacks = 0;
	listed = 1;

	// A pack's place in the list can move when one is added or taken away,
	// so the selection is kept by name.
	selectedPack = -1;

	if (dir) {
		fsScanDir(dir, modelpackListAdd, (void *)dir);

		for (s32 i = 0; i < numPacks; i++) {
			if (packName[0] && !strcmp(packNames[i], packName)) {
				selectedPack = i;
			}
		}
	}

	// The chosen pack was taken off the disk under us: what is drawn from it
	// has to go, the same as if it had been switched off.
	if (had && selectedPack < 0) {
		generation++;
		sysLogPrintf(LOG_NOTE, "modelpack: %s is not there any more", packName);
	}
}

/**
 * Whether there is anything in model-packs/ at all.
 *
 * What this gates is the filing of every model's list nodes as it loads, which
 * is what makes a pack live (xblamesh.c): a player who has never put a pack
 * there files nothing and pays nothing for the feature, and one who has pays a
 * tree walk per model load whether or not a pack is switched on - so that
 * switching one on is a thing that happens on the next frame.
 *
 * The list behind it is taken once and kept (modelpackGetNumPacks()), so this
 * is a compare after the first model of a session asks.
 */
s32 modelpackHavePacks(void)
{
	return modelpackGetNumPacks() > 0;
}

void modelpackReload(void)
{
	// Both lists again: which packs are there, and what the chosen one holds.
	// The generation is what says the rest of it - a mesh built from a file
	// that has just been edited - is stale.
	listed = 0;
	indexedFor = -2;
	generation++;

	sysLogPrintf(LOG_NOTE, "modelpack: reloaded %s",
			packName[0] ? packName : "models (no pack selected)");
}

s32 modelpackGetNumPacks(void)
{
	if (!listed) {
		modelpackRefreshPacks();
	}

	return numPacks;
}

const char *modelpackGetPackName(s32 index)
{
	if (index < 0 || index >= modelpackGetNumPacks()) {
		return "";
	}

	return packNames[index];
}

s32 modelpackGetSelectedPack(void)
{
	modelpackGetNumPacks();

	return selectedPack;
}

void modelpackSetSelectedPack(s32 index)
{
	modelpackGetNumPacks();

	if (index < 0 || index >= numPacks) {
		index = -1;
	}

	if (index == selectedPack) {
		return;
	}

	selectedPack = index;
	packName[0] = '\0';

	if (index >= 0) {
		strncpy(packName, packNames[index], sizeof(packName) - 1);
		packName[sizeof(packName) - 1] = '\0';
	}

	generation++;
	sysLogPrintf(LOG_NOTE, "modelpack: selected %s", index >= 0 ? packName : "none");
}

/* -------------------------------------------------------------------------
 * The index: what the pack has for each file id
 * ------------------------------------------------------------------------- */

struct modelpackscan {
	char **table;
	const char *dir;
	s32 found;
};

static void modelpackIndexAdd(const char *name, void *arg)
{
	struct modelpackscan *scan = arg;
	char stem[FS_MAXPATH + 1];
	size_t len = strlen(name);
	s32 fileid;

	if (len <= 4 || strcmp(name + len - 4, ".obj")) {
		return;
	}

	snprintf(stem, sizeof(stem), "%.*s", (int)(len - 4), name);

	// The ROM's own name for the model, or a bare file id.
	fileid = romdataFileGetNumForName(stem);

	if (fileid < 0) {
		char *end;
		long n = strtol(stem, &end, 0);

		if (end != stem && *end == '\0' && n > 0 && n < NUM_FILE_SLOTS) {
			fileid = (s32)n;
		}
	}

	if (fileid <= 0 || fileid >= NUM_FILE_SLOTS) {
		sysLogPrintf(LOG_WARNING, "modelpack: %s/%s names no model of the game's", scan->dir, name);
		return;
	}

	// a model in both of a pack's names (n64 and pd-n64) is counted once
	if (scan->table[fileid]) {
		free(scan->table[fileid]);
		scan->found--;
	}

	scan->table[fileid] = malloc(strlen(scan->dir) + 1 + len + 1);

	if (scan->table[fileid]) {
		sprintf(scan->table[fileid], "%s/%s", scan->dir, name);
		scan->found++;
	}
}

static void modelpackClearTable(char **table)
{
	if (!table) {
		return;
	}

	for (s32 i = 0; i < NUM_FILE_SLOTS; i++) {
		free(table[i]);
		table[i] = NULL;
	}
}

static void modelpackIndex(void)
{
	const char *packs;
	char dir[FS_MAXPATH + 1];
	struct modelpackscan scan;
	s32 n64 = 0;
	s32 xbla = 0;

	modelpackGetNumPacks();

	if (indexedFor == selectedPack && indexedGen == generation) {
		return;
	}

	indexedFor = selectedPack;
	indexedGen = generation;

	if (!n64Paths) {
		n64Paths = calloc(NUM_FILE_SLOTS, sizeof(char *));
		xblaPaths = calloc(NUM_FILE_SLOTS, sizeof(char *));
	}

	modelpackClearTable(n64Paths);
	modelpackClearTable(xblaPaths);

	if (selectedPack < 0 || !n64Paths || !xblaPaths) {
		return;
	}

	packs = modelpackGetPacksDirPath();

	if (!packs) {
		return;
	}

	{
		// The old name first, so where a pack has both the dump's name wins
		static const char *const subs[2][2] = {
			{ MODELPACK_N64_SUB, MODELPACK_N64_DUMP_SUB },
			{ MODELPACK_XBLA_SUB, MODELPACK_XBLA_DUMP_SUB },
		};

		for (s32 k = 0; k < 2; k++) {
			scan.table = k == 0 ? n64Paths : xblaPaths;
			scan.dir = dir;
			scan.found = 0;

			for (s32 j = 0; j < 2; j++) {
				snprintf(dir, sizeof(dir), "%s/%s/%s", packs, packNames[selectedPack], subs[k][j]);
				fsScanDir(dir, modelpackIndexAdd, &scan);
			}

			if (k == 0) {
				n64 = scan.found;
			} else {
				xbla = scan.found;
			}
		}
	}

	sysLogPrintf(LOG_NOTE, "modelpack: %s has %d N64 model%s and %d XBLA mesh%s",
			packNames[selectedPack], n64, n64 == 1 ? "" : "s", xbla, xbla == 1 ? "" : "es");
}

const char *modelpackFindN64(s32 fileid)
{
	// A player's own pack still wins: the meshes built into the executable are
	// the default the weapon stands on, not a lock on what it can be drawn as.
	const char *builtin = modelpackBuiltinPath(fileid, ".obj", "n64", 1);

	if (loadModels && fileid > 0 && fileid < NUM_FILE_SLOTS) {
		modelpackIndex();

		if (n64Paths && n64Paths[fileid]) {
			return n64Paths[fileid];
		}
	}

	return builtin;
}

const char *modelpackFindXbla(s32 fileid)
{
	// Built-in meshes are part of the game, just like the N64 ones. A
	// player-selected pack still wins when model loading is enabled.
	const char *builtin = modelpackBuiltinPath(fileid, ".obj", "xbla", 0);

	if (loadModels && fileid > 0 && fileid < NUM_FILE_SLOTS) {
		modelpackIndex();

		if (xblaPaths && xblaPaths[fileid]) {
			return xblaPaths[fileid];
		}
	}

	return builtin;
}

u32 modelpackGetGeneration(void)
{
	return generation;
}

/* -------------------------------------------------------------------------
 * Pictures
 * ------------------------------------------------------------------------- */

/** Top row first to first-uploaded row first, in place. */
static void modelpackFlipRows(u8 *rgba, s32 width, s32 height)
{
	const size_t row = (size_t)width * 4;
	u8 *tmp = malloc(row);

	if (!tmp) {
		return;
	}

	for (s32 y = 0; y < height / 2; y++) {
		u8 *a = rgba + row * y;
		u8 *b = rgba + row * (height - 1 - y);

		memcpy(tmp, a, row);
		memcpy(a, b, row);
		memcpy(b, tmp, row);
	}

	free(tmp);
}

/**
 * One of the ROM's own textures as RGBA in the game's row order, decoded
 * through a pool of this file's own so nothing of the stage's is touched.
 *
 * The ROM's and not the texture pack's on purpose: what is bound is the
 * fallback, and the pack's picture for the same number is asked for at the
 * point the renderer wants the tile (xblaTexBindTexture()), which is what
 * makes a texture pack repaint a model pack's mesh live instead of baking in
 * whichever pack was selected when the mesh was built.
 */
u8 *modelpackDecodeN64Texture(s32 texturenum, s32 *outWidth, s32 *outHeight)
{
	struct texpool pool;
	struct tex *tex;
	u8 *buffer;
	u8 *rgba;

	if (texturenum < 0 || texturenum >= NUM_TEXTURES) {
		return NULL;
	}

	buffer = malloc(MODELPACK_TEXPOOL);

	if (!buffer) {
		return NULL;
	}

	texInitPool(&pool, buffer, MODELPACK_TEXPOOL);
	texLoadFromTextureNum((u32)texturenum, &pool);

	tex = texFindInPool(texturenum, &pool);
	rgba = (tex && tex->data) ? texpackTexToRgba(tex, outWidth, outHeight) : NULL;

	// The texels came out bottom row first, for a PNG; the renderer wants
	// them the way the game uploads them.
	if (rgba) {
		modelpackFlipRows(rgba, *outWidth, *outHeight);
	}

	texpackForgetRange(buffer, buffer + MODELPACK_TEXPOOL);
	free(buffer);

	return rgba;
}

const void *modelpackBindMaterial(const struct objmaterial *mat, s32 *outAlpha, s32 *outSoft)
{
	const void *tile = NULL;
	char key[FS_MAXPATH + 16];
	s32 width = 0;
	s32 height = 0;
	u8 *rgba = NULL;

	*outAlpha = 0;
	*outSoft = 0;

	if (mat->kind == OBJMAT_N64) {
		rgba = modelpackDecodeN64Texture((s32)mat->id, &width, &height);

		// A format the decoder does not know: the pack's picture for the
		// number is better than nothing, and the tile is still bound as that
		// number so a later pack still repaints it.
		if (!rgba) {
			rgba = texpackDecodeReplacementNow((s32)mat->id, &width, &height);
		}

		if (!rgba) {
			sysLogPrintf(LOG_WARNING, "modelpack: texture %04x would not decode", mat->id);
			return NULL;
		}

		// Whether the material carries alpha is read off the ROM's picture
		// here rather than off whatever pack is on, so that which span of the
		// mesh a material is built into does not change under a texture pack.
		tile = xblaTexBindTexture((s32)mat->id, rgba, width, height);

		if (tile) {
			xblaTexImageInfo(tile, outAlpha, outSoft);
		}

		return tile;
	}

	if (mat->kind == OBJMAT_IMAGE) {
		snprintf(key, sizeof(key), "file:%s", mat->image);
		rgba = pngRead(mat->image, &width, &height);

		if (rgba) {
			modelpackFlipRows(rgba, width, height);
		}
	} else {
		return NULL;
	}

	if (!rgba) {
		return NULL;
	}

	tile = xblaTexBindImage(key, rgba, width, height);

	if (tile) {
		xblaTexImageInfo(tile, outAlpha, outSoft);
	}

	return tile;
}

#endif
