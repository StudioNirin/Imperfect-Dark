/**
 * File tunes for the Combat Simulator's track list: a .mp3 or .wav from
 * assets/music/, registered by its manifest as one more row of g_MpTracks.
 *
 * The manifest is the contract, because registration has to know a tune's
 * title and how long the pool plays it before switching (the row's duration)
 * without decoding the file, and because following a manifest - not a
 * directory scan - is what keeps a song removed from a later release from
 * reappearing out of a stale file an old install still holds:
 *
 *     # filename <TAB> seconds <TAB> title
 *     dark-combat-remix.mp3	187	Dark Combat (Remix)
 *
 * Filenames may carry spaces: the tabs delimit, so only the ends are trimmed.
 * A blank title falls back to the filename with - and _ turned to spaces.
 * A missing or zero length is estimated for a WAV from its header, and
 * otherwise left at a nominal two minutes with a log line: the length only
 * times track switching, so an estimate costs nothing but a mistimed switch.
 *
 * Where the manifest is looked for is where the shipped assets are: beside
 * the exe first ($E/assets/music), then the repository root, for a dev tree
 * run out of build/ or run/ (fsBuiltinModDir's candidates, fs.c).
 *
 * A tune's row is under a pseudo sequence number, FILEMUSIC_BASE + n, which
 * src/lib/music.c's queue handlers route to this file instead of a sequence
 * player. The slot keeps the compressed bytes, decodes a frame at a time
 * into a source queue at the file's own rate, and resamples that queue to
 * the game's 22020 Hz on the way into an output queue. Both queues are
 * compacted as playback passes them, so a long tune costs its compressed
 * size plus a few hundred KB, and looping is the decoder restarting.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"
#include "fs.h"
#include "system.h"
#include "filemusic.h"
#include "external/minimp3.h"
#include "game/lang.h"
#include "game/mplayer/mplayer.h"
#include "game/music.h"
#include "lib/music.h"

extern struct mptrack g_MpTracks[]; // the Combat Simulator's track list (mplayer.c)

#define FILEMUSIC_RATE 22020 // the game's output rate (audio.c, sndfile.c)

#define FILEMUSIC_MAXNAME 64

struct filemusictune {
	char *path; // the file as the manifest's dir + filename spell it; kept
	char filename[FILEMUSIC_MAXNAME];
	char title[FILEMUSIC_MAXNAME]; // kept for langAddPortText: it holds the pointer
	s32 seconds;
};

static struct filemusictune s_Tunes[FILEMUSIC_MAX];
static s32 s_NumTunes = 0;
static s32 s_Registered = 0;

static const char *const s_Manifests[] = {
	"$E/assets/music/music.txt",
	"./assets/music/music.txt",
	// dev trees run the exe from build/ or run/, with the shipped assets at
	// the repository root (fsBuiltinModDir, fs.c)
	"$E/../assets/music/music.txt",
	"./../assets/music/music.txt",
};

static s16 clamp16(s32 v)
{
	if (v > 32767) {
		return 32767;
	}

	if (v < -32767) {
		return -32767;
	}

	return (s16)v;
}

static u32 rd32le(const u8 *p)
{
	return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static u16 rd16le(const u8 *p)
{
	return (u16)(p[0] | (p[1] << 8));
}

/**
 * A WAV's seconds, from its header alone: the data chunk's size over its
 * byte rate, which needs no decode. 0 where the header is not a WAV's.
 */
static s32 wavSeconds(const u8 *data, u32 len)
{
	u32 at = 12;

	if (len < 44 || memcmp(data, "RIFF", 4) != 0 || memcmp(data + 8, "WAVE", 4) != 0) {
		return 0;
	}

	while (at + 8 <= len) {
		const u32 size = rd32le(data + at + 4);

		if (memcmp(data + at, "fmt ", 4) == 0 && at + 20 <= len) {
			const u32 rate = rd32le(data + at + 12);
			const u16 channels = rd16le(data + at + 10);
			const u32 byterate = rd32le(data + at + 16);

			(void)channels;

			if (byterate != 0) {
				// the data chunk follows fmt in every file we are handed;
				// walk on to it below rather than guessing its place here
				at += 8 + size + (size & 1);

				while (at + 8 <= len && memcmp(data + at, "data", 4) != 0) {
					at += 8 + rd32le(data + at + 4) + (rd32le(data + at + 4) & 1);
				}

				if (at + 8 <= len && rate != 0) {
					return (s32)(rd32le(data + at + 4) / byterate);
				}
			}
			return 0;
		}

		at += 8 + size + (size & 1);
	}

	return 0;
}

static void trimField(char *s)
{
	u32 len = (u32)strlen(s);

	while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r' || s[len - 1] == ' ' || s[len - 1] == '\t')) {
		s[--len] = '\0';
	}
}

void filemusicInit(void)
{
	const char *manifest = NULL;
	char *text;
	u32 len = 0;
	s32 i;

	if (s_Registered) {
		return;
	}
	s_Registered = 1;

	for (i = 0; i < (s32)ARRAYCOUNT(s_Manifests); i++) {
		if (fsFileSize(s_Manifests[i]) > 0) {
			manifest = s_Manifests[i];
			break;
		}
	}

	if (!manifest || !(text = (char *)fsFileLoad(manifest, &len))) {
		return;
	}
	// fsFileLoad allocates one zeroed byte past the file (fs.c), which is
	// the terminator the line walker stops on

	// The manifest's directory, as spelled: everything up to its last '/'
	{
		char dir[FS_MAXPATH + 1];
		const char *slash = strrchr(manifest, '/');
		char *line = text;

		snprintf(dir, sizeof(dir), "%.*s/",
				slash ? (s32)(slash - manifest) + 1 : 0, manifest);

		while (*line && s_NumTunes < FILEMUSIC_MAX) {
			char *eol = strchr(line, '\n');
			char *tab1;
			char *tab2;
			struct filemusictune *tune = &s_Tunes[s_NumTunes];

			if (eol) {
				*eol = '\0';
			}

			if (line[0] != '\0' && line[0] != '#' && (tab1 = strchr(line, '\t')) != NULL) {
				char path[FS_MAXPATH + 1];
				u8 *probe = NULL;
				u32 probelen = 0;

				*tab1 = '\0';
				tab2 = strchr(tab1 + 1, '\t');
				if (tab2) {
					*tab2 = '\0';
				}

				trimField(line);
				trimField(tab1 + 1);
				if (tab2) {
					trimField(tab2 + 1);
				}

				snprintf(tune->filename, sizeof(tune->filename), "%s", line);
				snprintf(path, sizeof(path), "%s%s", dir, line);

				probe = fsFileLoad(path, &probelen);
				if (!probe) {
					sysLogPrintf(LOG_WARNING, "filemusic: %s is in the manifest but not at %s; skipped", line, path);
					goto next;
				}

				tune->seconds = atoi(tab1 + 1);
				if (tune->seconds <= 0) {
					// a WAV says its own length in its header; an MP3's is
					// the manifest's to state (see the file's head comment)
					tune->seconds = wavSeconds(probe, probelen);
					if (tune->seconds <= 0) {
						tune->seconds = 120;
						sysLogPrintf(LOG_NOTE, "filemusic: %s has no usable length; switching after %d s", line, tune->seconds);
					}
				}
				sysMemFree(probe);

				if (tab2 && tab2[1] != '\0') {
					snprintf(tune->title, sizeof(tune->title), "%s", tab2 + 1);
				} else {
					char *dst = tune->title;
					const char *src = line;

					while (*src && (u32)(dst - tune->title) < sizeof(tune->title) - 2) {
						*dst++ = (*src == '-' || *src == '_') ? ' ' : *src;
						src++;
					}
					*dst = '\0';
				}
				// langAddPortText keeps the pointer and wants the newline
				// every lang string ends in (lang.c)
				{
					u32 tlen = (u32)strlen(tune->title);

					if (tlen + 2 < sizeof(tune->title)) {
						tune->title[tlen++] = '\n';
						tune->title[tlen] = '\0';
					}
				}

				tune->path = path;
				// the path buffer is this line's own: copy it somewhere kept
				{
					char *keep = malloc(strlen(path) + 1);

					if (!keep) {
						goto next;
					}
					strcpy(keep, path);
					tune->path = keep;
				}

				{
					extern struct mptrack g_MpTracks[];

					if (mpGetNumTracks() < MP_MAX_TRACKS) {
						const s32 at = mpGetNumTracks();

						g_MpTracks[at].musicnum = (u16)(FILEMUSIC_BASE + s_NumTunes);
						g_MpTracks[at].duration = (u16)tune->seconds;
						g_MpTracks[at].name = (s16)langAddPortText(tune->title);
						g_MpTracks[at].unlockstage = -1;
						mpSetNumTracks(at + 1);
						s_NumTunes++;
					} else {
						sysLogPrintf(LOG_WARNING, "filemusic: the track list is full (%d); %s is skipped",
								MP_MAX_TRACKS, line);
						free(tune->path);
						tune->path = NULL;
						goto next;
					}
				}
			}

		next:
			if (!eol) {
				break;
			}
			line = eol + 1;
		}
	}

	free(text);

	if (s_NumTunes > 0) {
		sysLogPrintf(LOG_NOTE, "filemusic: %d file tune(s) in the Combat Simulator's list", s_NumTunes);
	}
}

s32 filemusicIsFileTrack(s32 tracknum)
{
	return tracknum >= FILEMUSIC_BASE && tracknum < FILEMUSIC_BASE + s_NumTunes;
}

s32 filemusicNumTunes(void)
{
	return s_NumTunes;
}

s32 filemusicTrackByTitle(const char *title)
{
	s32 i;

	for (i = 0; i < s_NumTunes; i++) {
		const char *stored = s_Tunes[i].title;
		size_t len = strlen(stored);
		s32 at;

		while (len > 0 && stored[len - 1] == '\n') {
			len--;
		}

		if (len == strlen(title) && memcmp(stored, title, len) == 0) {
			for (at = 0; at < mpGetNumTracks(); at++) {
				if (g_MpTracks[at].musicnum == FILEMUSIC_BASE + i) {
					return at;
				}
			}

			return -1;
		}
	}

	return -1;
}

void filemusicFilename(s32 tracknum, char *out, u32 outsize)
{
	if (outsize == 0) {
		return;
	}
	out[0] = '\0';

	if (filemusicIsFileTrack(tracknum)) {
		snprintf(out, outsize, "%s", s_Tunes[tracknum - FILEMUSIC_BASE].filename);
	}
}

/* ---- one slot: a tune loaded on a track type ------------------------------ */

#define SLOT_STOPPED 0
#define SLOT_PLAYING 1
#define SLOT_PAUSED  2 // faded to silence, place kept

struct filemusicslot {
	s32 state;
	s32 tune; // index into s_Tunes, -1 when stopped
	u8 *data;
	u32 len;
	u32 pos; // decode cursor in data (MP3 bytes, or WAV PCM bytes)
	mp3dec_t dec;
	s16 srcpcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
	// WAV layout, from its header; all zero for an MP3
	s32 wavdata; // offset of the data chunk, 0 for an MP3
	u32 wavlen;
	u16 wavformat;
	u16 wavchannels;
	u32 wavrate;
	u16 wavbits;
	// decoded source queue, stereo at the file's own rate
	s16 *queue;
	u32 qlen; // frames held, from qbase
	u32 qcap; // frames the queue buffer holds
	u64 qbase; // source frame index of queue[0]
	u32 qabs; // next source frame to decode (absolute)
	s32 srcrate;
	// resampled output queue, stereo at FILEMUSIC_RATE
	s16 *out;
	u32 outlen;
	u32 outcap; // frames the output buffer holds
	u64 outbase; // output frame index of out[0]
	u64 nextout; // next output frame to generate (absolute)
	u64 readabs; // next output frame to mix (absolute)
	// gain ramp, a function of the absolute output frame so both mixes of a
	// buffer (speakers, recorder) read the same gain (audio.c)
	f32 gainfrom;
	f32 gaintarget;
	u64 rampstart;
	u64 rampframes;
	s32 fading; // ramping to silence
	s32 afterfade; // SLOT_PAUSED (kept) or SLOT_STOPPED (freed) at ramp end
	f32 volume; // the target gain, kept for a resume
	s32 ended; // source exhausted without looping (the intro file)
	s32 noloop; // 1: stop at the end instead of looping (the intro file)
	u64 totalout; // WAV only: total output frames at FILEMUSIC_RATE, 0 else
};

static struct filemusicslot s_Slots[7]; // by track type; only PRIMARY/MENU play

static s32 slotFor(s32 tracktype)
{
	return tracktype >= 0 && tracktype < (s32)ARRAYCOUNT(s_Slots) ? tracktype : -1;
}

static void slotFree(struct filemusicslot *slot)
{
	free(slot->data);
	free(slot->queue);
	free(slot->out);
	memset(slot, 0, sizeof(*slot));
	slot->tune = -1;
	slot->state = SLOT_STOPPED;
}

static f32 gainAt(const struct filemusicslot *slot, u64 frame)
{
	f32 t;

	if (slot->rampframes == 0 || frame >= slot->rampstart + slot->rampframes) {
		return slot->gaintarget;
	}
	if (frame <= slot->rampstart) {
		return slot->gainfrom;
	}

	t = (f32)(frame - slot->rampstart) / (f32)slot->rampframes;
	return slot->gainfrom + (slot->gaintarget - slot->gainfrom) * t;
}

static void rampTo(struct filemusicslot *slot, f32 target, f32 seconds)
{
	slot->gainfrom = gainAt(slot, slot->readabs);
	slot->gaintarget = target;
	slot->rampstart = slot->readabs;
	slot->rampframes = seconds > 0.01f ? (u64)(seconds * FILEMUSIC_RATE) : 0;
	if (slot->rampframes == 0) {
		slot->gainfrom = target;
	}
}

/** One decoded source frame's worth appended to the queue; 0 at a loop restart's seam is fine, -1 when nothing decoded. */
static s32 fillSourceOnce(struct filemusicslot *slot)
{
	s32 samples = 0;
	s32 i;

	if (slot->wavdata > 0) {
		// WAV: convert up to 2048 frames of PCM at the cursor
		const u32 bytes = slot->wavformat == 3 ? 4 : slot->wavbits / 8;
		u32 avail;

		if (bytes == 0 || slot->wavchannels == 0) {
			return -1;
		}
		if (slot->pos >= slot->wavdata + slot->wavlen) {
			if (slot->noloop) {
				slot->ended = 1;
				return -1;
			}
			slot->pos = (u32)slot->wavdata; // loop
		}
		avail = (slot->wavdata + slot->wavlen - slot->pos) / (bytes * slot->wavchannels);
		if (avail > 2048) {
			avail = 2048;
		}
		if (avail == 0) {
			return -1;
		}

		// grow the queue by avail stereo frames, geometrically: a realloc
		// a decode frame at a time would copy the queue for every frame
		while (slot->qcap < slot->qlen + avail) {
			s16 *grown;

			slot->qcap = slot->qcap ? slot->qcap * 2 : 8192;
			grown = realloc(slot->queue, slot->qcap * 2 * sizeof(s16));
			if (!grown) {
				return -1;
			}
			slot->queue = grown;
		}

		for (i = 0; i < (s32)avail; i++) {
			const u8 *p = slot->data + slot->pos;
			s32 l = 0;
			s32 r = 0;
			u32 c;

			slot->pos += bytes * slot->wavchannels;
			for (c = 0; c < slot->wavchannels; c++) {
				s32 v;

				switch (slot->wavformat) {
				case 3: // IEEE float
					{
						f32 f;
						memcpy(&f, p + c * 4, 4);
						v = (s32)(f * 32767.0f);
					}
					break;
				case 1:
					if (bytes == 1) {
						v = ((s32)p[c] - 128) << 8;
					} else if (bytes == 2) {
						s16 s;
						memcpy(&s, p + c * 2, 2);
						v = s;
					} else if (bytes == 4) {
						s32 s;
						memcpy(&s, p + c * 4, 4);
						v = s >> 16;
					} else {
						v = 0;
					}
					break;
				default:
					v = 0;
					break;
				}
				if (c == 0) {
					l = v;
				} else if (c == 1) {
					r = v;
				}
			}
			if (slot->wavchannels == 1) {
				r = l;
			}
			slot->queue[(slot->qlen + i) * 2] = clamp16(l);
			slot->queue[(slot->qlen + i) * 2 + 1] = clamp16(r);
		}

		slot->qabs += avail;
		slot->qlen += avail;
		if (slot->srcrate == 0) {
			slot->srcrate = (s32)slot->wavrate;
		}
		return (s32)avail;
	}

	// MP3: one frame from minimp3
	if (slot->pos >= slot->len) {
		if (slot->noloop) {
			slot->ended = 1;
			return -1;
		}
		slot->pos = 0; // loop: the decoder finds its sync again from the top
		mp3dec_init(&slot->dec);
		if (slot->len == 0) {
			return -1;
		}
	}

	{
		mp3dec_frame_info_t info;

		samples = mp3dec_decode_frame(&slot->dec, slot->data + slot->pos,
				(int)(slot->len - slot->pos), slot->srcpcm, &info);

		if (info.frame_bytes <= 0) {
			slot->pos = slot->len; // force the loop/restart above next time
			return -1;
		}
		slot->pos += (u32)info.frame_bytes;

		if (samples <= 0 || info.channels <= 0 || info.hz <= 0) {
			return 0; // a frame the decoder stepped over (an ID3 header, say)
		}

		if (slot->srcrate == 0) {
			slot->srcrate = info.hz;
		}

		while (slot->qcap < slot->qlen + (u32)samples) {
			s16 *grown;

			slot->qcap = slot->qcap ? slot->qcap * 2 : 8192;
			grown = realloc(slot->queue, slot->qcap * 2 * sizeof(s16));
			if (!grown) {
				return -1;
			}
			slot->queue = grown;
		}

		for (i = 0; i < samples; i++) {
			s32 l;
			s32 r;

			if (info.channels == 1) {
				l = r = slot->srcpcm[i];
			} else {
				l = slot->srcpcm[i * info.channels];
				r = slot->srcpcm[i * info.channels + 1];
			}
			slot->queue[(slot->qlen + i) * 2] = clamp16(l);
			slot->queue[(slot->qlen + i) * 2 + 1] = clamp16(r);
		}

		slot->qabs += (u32)samples;
		slot->qlen += (u32)samples;
		return samples;
	}
}

/** Make sure source frame absframe (and the one after, for interpolation) is decoded. */
static void fillUntil(struct filemusicslot *slot, u64 absframe)
{
	s32 guard = 0;

	if (slot->srcrate == 0) {
		// first decode establishes the rate
		if (fillSourceOnce(slot) <= 0) {
			return;
		}
	}

	while ((u64)slot->qabs <= absframe + 1 && guard++ < 128) {
		if (fillSourceOnce(slot) < 0) {
			break;
		}
	}

	// drop source the resampler has passed, in slabs
	{
		const u64 current = (u64)((f64)slot->nextout * (f64)slot->srcrate / (f64)FILEMUSIC_RATE);

		if (current > slot->qbase + 16384) {
			const u32 drop = (u32)(current - slot->qbase - 4096);

			memmove(slot->queue, slot->queue + drop * 2, (slot->qlen - drop) * 2 * sizeof(s16));
			slot->qlen -= drop;
			slot->qbase += drop;
		}
	}
}

static void ensureOutput(struct filemusicslot *slot, u64 upto)
{
	while (slot->nextout < upto) {
		const f64 srcpos = (f64)slot->nextout * (f64)slot->srcrate / (f64)FILEMUSIC_RATE;
		const u64 base = (u64)srcpos;
		u32 at;
		f64 frac;
		s32 l0, r0, l1, r1;
		s16 *grown;

		fillUntil(slot, base);

		if (slot->srcrate == 0 || base + 1 >= slot->qbase + slot->qlen) {
			// nothing decoded (a corrupt file): silence rather than spin
			l0 = r0 = l1 = r1 = 0;
			frac = 0;
			at = 0;
			if (slot->qlen > 0 && base >= slot->qbase && base < slot->qbase + slot->qlen) {
				at = (u32)(base - slot->qbase);
				l0 = slot->queue[at * 2];
				r0 = slot->queue[at * 2 + 1];
				l1 = l0;
				r1 = r0;
			}
		} else {
			at = (u32)(base - slot->qbase);
			frac = srcpos - (f64)base;
			l0 = slot->queue[at * 2];
			r0 = slot->queue[at * 2 + 1];
			l1 = slot->queue[(at + 1) * 2];
			r1 = slot->queue[(at + 1) * 2 + 1];
		}

		while (slot->outcap <= slot->outlen) {
			slot->outcap = slot->outcap ? slot->outcap * 2 : 8192;
			grown = realloc(slot->out, slot->outcap * 2 * sizeof(s16));
			if (!grown) {
				return;
			}
			slot->out = grown;
		}
		slot->out[(slot->outlen) * 2] = clamp16((s32)(l0 + (l1 - l0) * frac));
		slot->out[(slot->outlen) * 2 + 1] = clamp16((s32)(r0 + (r1 - r0) * frac));
		slot->outlen++;
		slot->nextout++;
	}
}

static s32 loadFromPath(struct filemusicslot *slot, const char *path, s32 tuneidx, s32 noloop)
{
	u32 len = 0;
	u8 *data = fsFileLoad(path, &len);

	if (!data || len == 0) {
		sysLogPrintf(LOG_WARNING, "filemusic: %s could not be read; silence instead", path);
		free(data);
		return 0;
	}

	memset(slot, 0, sizeof(*slot));
	slot->state = SLOT_PLAYING;
	slot->tune = tuneidx;
	slot->noloop = noloop;
	slot->data = data;
	slot->len = len;
	slot->pos = 0;
	mp3dec_init(&slot->dec);

	// a WAV's layout, if it is one: walk the chunks to fmt and data
	if (len >= 44 && memcmp(data, "RIFF", 4) == 0 && memcmp(data + 8, "WAVE", 4) == 0) {
		u32 at = 12;

		while (at + 8 <= len) {
			const u32 size = rd32le(data + at + 4);

			if (memcmp(data + at, "fmt ", 4) == 0 && at + 24 <= len) {
				slot->wavformat = rd16le(data + at + 8);
				slot->wavchannels = rd16le(data + at + 10);
				slot->wavrate = rd32le(data + at + 12);
				slot->wavbits = rd16le(data + at + 22);
			} else if (memcmp(data + at, "data", 4) == 0) {
				slot->wavdata = (s32)(at + 8);
				slot->wavlen = size;
				if (slot->wavdata + (s32)slot->wavlen > (s32)len) {
					slot->wavlen = len - (u32)slot->wavdata;
				}
				break;
			}
			at += 8 + size + (size & 1);
		}

		if (slot->wavdata == 0 || slot->wavrate == 0) {
			sysLogPrintf(LOG_WARNING, "filemusic: %s is a WAV with no readable data; silence instead", path);
			slotFree(slot);
			return 0;
		}
		slot->pos = (u32)slot->wavdata;
		{
			const u32 bytes = (u32)(slot->wavformat == 3 ? 4 : slot->wavbits / 8) * slot->wavchannels;

			if (bytes > 0) {
				slot->totalout = (u64)(slot->wavlen / bytes) * FILEMUSIC_RATE / slot->wavrate;
			}
		}
	}

	return 1;
}

static s32 loadTune(struct filemusicslot *slot, s32 tuneidx)
{
	return loadFromPath(slot, s_Tunes[tuneidx].path, tuneidx, 0);
}

static f32 volumeGain(u32 volume)
{
	// 0x5000 is full music volume (musicGetVolume); 3/4 headroom over the
	// game's own mix, as the title cue takes (sndfile.c).
	f32 gain = (f32)volume / (f32)0x5000 * 0.75f;

	if (gain < 0) {
		gain = 0;
	}
	if (gain > 1.0f) {
		gain = 1.0f;
	}
	return gain;
}

s32 filemusicPlay(s32 tracktype, s32 tracknum, u32 volume, f32 fadein)
{
	const s32 si = slotFor(tracktype);
	struct filemusicslot *slot;
	const s32 tuneidx = tracknum - FILEMUSIC_BASE;
	const f32 target = volumeGain(volume);

	if (si < 0 || tuneidx < 0 || tuneidx >= s_NumTunes) {
		return 0;
	}
	slot = &s_Slots[si];

	if (slot->state != SLOT_STOPPED && slot->tune == tuneidx) {
		// the same tune coming back from under a pause (menu, MP death):
		// resume where it paused, ramped up over the caller's fade
		slot->volume = target;
		slot->fading = 0;
		slot->state = SLOT_PLAYING;
		rampTo(slot, target, fadein);
		return 1;
	}

	if (slot->state != SLOT_STOPPED) {
		slotFree(slot);
	}

	if (!loadTune(slot, tuneidx)) {
		return 0;
	}

	slot->volume = target;
	// a play with a fade starts silent and comes up; without one, full
	rampTo(slot, target, fadein);
	slot->gainfrom = fadein > 0.01f ? 0 : target;
	slot->rampstart = slot->readabs;
	return 1;
}

/** Play one file on a track type (tune index -2 in the slot): noloop for the intro track and snap, looping for the main menu track. */
static s32 filemusicPlayPath(s32 tracktype, const char *path, u32 volume, f32 fadein, s32 noloop)
{
	const s32 si = slotFor(tracktype);
	struct filemusicslot *slot;
	const f32 target = volumeGain(volume);

	if (si < 0) {
		return 0;
	}
	slot = &s_Slots[si];

	if (slot->state != SLOT_STOPPED) {
		slotFree(slot);
	}

	if (!loadFromPath(slot, path, -2, noloop)) {
		return 0;
	}

	slot->volume = target;
	rampTo(slot, target, fadein);
	slot->gainfrom = fadein > 0.01f ? 0 : target;
	slot->rampstart = slot->readabs;
	return 1;
}

static const char *const s_IntroPaths[] = {
	"$E/assets/logo/Halo-intro.wav",
	"./assets/logo/Halo-intro.wav",
	// dev trees run the exe from build/ or run/ (fsBuiltinModDir, fs.c)
	"$E/../assets/logo/Halo-intro.wav",
	"./../assets/logo/Halo-intro.wav",
};

s32 filemusicPlayIntro(void)
{
	s32 i;

	for (i = 0; i < (s32)ARRAYCOUNT(s_IntroPaths); i++) {
		if (fsFileSize(s_IntroPaths[i]) > 0) {
			if (filemusicPlayPath(TRACKTYPE_PRIMARY, s_IntroPaths[i], musicGetVolume(), 0.25f, 1)) {
				sysLogPrintf(LOG_NOTE, "filemusic: intro track %s", s_IntroPaths[i]);
				return 1;
			}
			return 0;
		}
	}

	return 0;
}

static const char *const s_IntroSnapPaths[] = {
	"$E/assets/logo/PD-introSnap.wav",
	"./assets/logo/PD-introSnap.wav",
	"$E/../assets/logo/PD-introSnap.wav",
	"./../assets/logo/PD-introSnap.wav",
};

s32 filemusicPlayIntroSnap(void)
{
	s32 i;

	for (i = 0; i < (s32)ARRAYCOUNT(s_IntroSnapPaths); i++) {
		if (fsFileSize(s_IntroSnapPaths[i]) > 0) {
			if (filemusicPlayPath(TRACKTYPE_PRIMARY, s_IntroSnapPaths[i], musicGetVolume(), 0.0f, 1)) {
				sysLogPrintf(LOG_NOTE, "filemusic: intro snap %s", s_IntroSnapPaths[i]);
				return 1;
			}
			return 0;
		}
	}

	return 0;
}

static const char *const s_IntroMainPaths[] = {
	"$E/assets/logo/Halo-main.wav",
	"./assets/logo/Halo-main.wav",
	"$E/../assets/logo/Halo-main.wav",
	"./../assets/logo/Halo-main.wav",
};

s32 filemusicPlayIntroMain(void)
{
	s32 i;

	for (i = 0; i < (s32)ARRAYCOUNT(s_IntroMainPaths); i++) {
		if (fsFileSize(s_IntroMainPaths[i]) > 0) {
			if (filemusicPlayPath(TRACKTYPE_MENU, s_IntroMainPaths[i], musicGetVolume(), 0.5f, 0)) {
				sysLogPrintf(LOG_NOTE, "filemusic: intro main menu track %s", s_IntroMainPaths[i]);
				return 1;
			}
			return 0;
		}
	}

	return 0;
}

s32 filemusicIntroMainActive(void)
{
	const s32 si = slotFor(TRACKTYPE_MENU);

	return si >= 0 && s_Slots[si].state == SLOT_PLAYING && s_Slots[si].tune == -2;
}

void filemusicSetVolumeIntro(u32 volume)
{
	s32 i;

	for (i = 0; i < (s32)ARRAYCOUNT(s_Slots); i++) {
		struct filemusicslot *slot = &s_Slots[i];

		if (slot->state != SLOT_STOPPED && slot->tune == -2) {
			slot->volume = volumeGain(volume);
			if (!slot->fading) {
				rampTo(slot, slot->volume, 0.05f);
			}
		}
	}
}

void filemusicStopIntroSlots(void)
{
	s32 i;

	for (i = 0; i < (s32)ARRAYCOUNT(s_Slots); i++) {
		if (s_Slots[i].state != SLOT_STOPPED && s_Slots[i].tune == -2) {
			slotFree(&s_Slots[i]);
		}
	}
}

s32 filemusicIntroEnded(s32 tracktype)
{
	const s32 si = slotFor(tracktype);
	struct filemusicslot *slot;

	if (si < 0) {
		return 0;
	}
	slot = &s_Slots[si];

	if (slot->state == SLOT_STOPPED) {
		return 0;
	}
	if (slot->totalout > 0) {
		return slot->readabs >= slot->totalout;
	}
	return slot->ended;
}

void filemusicFade(s32 tracktype, f32 seconds, s32 keepafterfade)
{
	const s32 si = slotFor(tracktype);
	struct filemusicslot *slot;

	if (si < 0) {
		return;
	}
	slot = &s_Slots[si];
	if (slot->state == SLOT_STOPPED) {
		return;
	}

	slot->fading = 1;
	slot->afterfade = keepafterfade ? SLOT_PAUSED : SLOT_STOPPED;
	rampTo(slot, 0, seconds);
}

void filemusicStop(s32 tracktype)
{
	const s32 si = slotFor(tracktype);

	// Path-played intro slots (tune -2) ignore queue stops: the snap
	// and the main menu track stop by their own ends, the explicit
	// intro hooks, or a menu fade-stop - not by a stop event queued
	// for a sequenced tune that never replaced them.
	if (si >= 0 && s_Slots[si].state != SLOT_STOPPED && s_Slots[si].tune != -2) {
		slotFree(&s_Slots[si]);
	}
}

void filemusicStopAll(void)
{
	s32 i;

	for (i = 0; i < (s32)ARRAYCOUNT(s_Slots); i++) {
		// Path-played intro slots (snap, main menu track: tune -2)
		// survive: the stage change into the menu must not cut the
		// snap's tail or the menu track it just started. They stop by
		// their own ends, the level-entry hook, or the menu closing.
		if (s_Slots[i].state != SLOT_STOPPED && s_Slots[i].tune != -2) {
			slotFree(&s_Slots[i]);
		}
	}
}

s32 filemusicSlotLoaded(s32 tracktype)
{
	const s32 si = slotFor(tracktype);

	return si >= 0 && s_Slots[si].state != SLOT_STOPPED;
}

s32 filemusicIsPlaying(s32 tracktype)
{
	const s32 si = slotFor(tracktype);

	return si >= 0 && s_Slots[si].state == SLOT_PLAYING;
}

s32 filemusicAnyPlaying(void)
{
	s32 i;

	for (i = 0; i < (s32)ARRAYCOUNT(s_Slots); i++) {
		if (s_Slots[i].state == SLOT_PLAYING) {
			return 1;
		}
	}
	return 0;
}

void filemusicSetVolume(s32 tracktype, u32 volume)
{
	const s32 si = slotFor(tracktype);
	struct filemusicslot *slot;

	if (si < 0) {
		return;
	}
	slot = &s_Slots[si];
	if (slot->state != SLOT_STOPPED) {
		slot->volume = volumeGain(volume);
		if (!slot->fading) {
			rampTo(slot, slot->volume, 0.05f);
		}
	}
}

void filemusicMix(s16 *buf, u32 frames, s32 channels)
{
	s32 si;

	if (channels < 2) {
		return;
	}

	for (si = 0; si < (s32)ARRAYCOUNT(s_Slots); si++) {
		struct filemusicslot *slot = &s_Slots[si];
		u32 f;

		if (slot->state != SLOT_PLAYING) {
			continue;
		}

		ensureOutput(slot, slot->readabs + frames);

		for (f = 0; f < frames; f++) {
			const u64 at = slot->readabs + f;
			const f32 gain = gainAt(slot, at);
			s32 l = 0;
			s32 r = 0;

			if (gain > 0.0001f && slot->outlen > 0 && at >= slot->outbase
					&& at < slot->outbase + slot->outlen) {
				const s16 *src = slot->out + (at - slot->outbase) * 2;

				l = (s32)(src[0] * gain);
				r = (s32)(src[1] * gain);
			}

			buf[f * channels] = clamp16((s32)buf[f * channels] + l);
			buf[f * channels + 1] = clamp16((s32)buf[f * channels + 1] + r);
		}
	}
}

void filemusicAdvance(u32 frames)
{
	s32 si;

	for (si = 0; si < (s32)ARRAYCOUNT(s_Slots); si++) {
		struct filemusicslot *slot = &s_Slots[si];

		if (slot->state != SLOT_PLAYING) {
			continue;
		}

		slot->readabs += frames;

		// a non-looping slot frees itself at its file's end (the intro
		// track and snap); callers also see it go via slotLoaded
		if (slot->noloop && slot->totalout > 0 && slot->readabs >= slot->totalout) {
			slotFree(slot);
			continue;
		}

		if (slot->fading && slot->readabs >= slot->rampstart + slot->rampframes) {
			slot->fading = 0;
			if (slot->afterfade == SLOT_PAUSED) {
				slot->state = SLOT_PAUSED;
				slot->gainfrom = 0;
				slot->gaintarget = 0;
				slot->rampframes = 0;
			} else {
				slotFree(slot);
				continue;
			}
		}

		// drop output the mix has passed, in slabs
		if (slot->readabs > slot->outbase + 65536) {
			const u32 drop = (u32)(slot->readabs - slot->outbase - 32768);

			memmove(slot->out, slot->out + drop * 2, (slot->outlen - drop) * 2 * sizeof(s16));
			slot->outlen -= drop;
			slot->outbase += drop;
		}
	}
}

/* ---- --test-filemusic ----------------------------------------------------- */

static s32 s_TestChecks;
static s32 s_TestFailed;

static void testCheck(const char *what, s32 ok)
{
	s_TestChecks++;
	if (!ok) {
		s_TestFailed++;
	}
	sysLogPrintf(LOG_NOTE, "filemusic test: %s %s", ok ? "ok  " : "FAIL", what);
}

void filemusicSelfTest(void)
{
	static s16 buf[22020 * 2];
	u32 f;
	s32 heard = 0;
	s32 silent = 1;

	s_TestChecks = 0;
	s_TestFailed = 0;

	testCheck("the manifest registered a tune to test with", s_NumTunes > 0);

	if (s_NumTunes > 0) {
		memset(buf, 0, sizeof(buf));
		testCheck("a play starts the tune", filemusicPlay(TRACKTYPE_PRIMARY, FILEMUSIC_BASE, 0x5000, 0));
		testCheck("the slot reports playing", filemusicIsPlaying(TRACKTYPE_PRIMARY));

		filemusicMix(buf, 22020, 2);
		for (f = 0; f < 22020; f++) {
			if (buf[f * 2] != 0 || buf[f * 2 + 1] != 0) {
				silent = 0;
				break;
			}
		}
		testCheck("a second of mix is not silence", !silent);
		heard = !silent;

		filemusicAdvance(22020);

		// a second mix at the new place (the recorder's copy reads the same
		// frames the speakers' did) still has signal after a loop seam at
		// the file's length for a short test tone
		memset(buf, 0, sizeof(buf));
		filemusicMix(buf, 22020, 2);
		silent = 1;
		for (f = 0; f < 22020; f++) {
			if (buf[f * 2] != 0 || buf[f * 2 + 1] != 0) {
				silent = 0;
				break;
			}
		}
		testCheck("the tune is still there a second in (looped past a short file)", !silent);
		filemusicAdvance(22020);

		// fade to pause, then resume the same tune
		filemusicFade(TRACKTYPE_PRIMARY, 0.05f, 1);
		filemusicAdvance(22020);
		testCheck("a fade to pause leaves the slot loaded but not playing",
				filemusicSlotLoaded(TRACKTYPE_PRIMARY) && !filemusicIsPlaying(TRACKTYPE_PRIMARY));

		testCheck("the same tune resumes", filemusicPlay(TRACKTYPE_PRIMARY, FILEMUSIC_BASE, 0x5000, 0.05f)
				&& filemusicIsPlaying(TRACKTYPE_PRIMARY));

		filemusicFade(TRACKTYPE_PRIMARY, 0.05f, 0);
		filemusicAdvance(22020);
		testCheck("a fade to stop frees the slot", !filemusicSlotLoaded(TRACKTYPE_PRIMARY));

		filemusicStopAll();

		// The queue routing (src/lib/music.c): a menu play of the file tune
		// reaches the player, and ending the menu fades it out and frees it.
		// Only with sound enabled - the queue accepts nothing without it
		// (musicQueueStartEvent), which is the gate's --no-sound mode - and
		// only once the sequence players exist: sndInit is deferred to the
		// first stage load, and musicTickEvents dereferences their seqp
		// pointers unconditionally, as it always has.
		extern bool g_SndDisabled;
		extern struct seqinstance g_SeqInstances[3];
		s32 playersready = 1;
		s32 pi;

		for (pi = 0; pi < 3; pi++) {
			if (!g_SeqInstances[pi].seqp) {
				playersready = 0;
			}
		}

		if (!g_SndDisabled && playersready) {
			s32 k;

			musicStartTrackAsMenu(FILEMUSIC_BASE);
			for (k = 0; k < 16; k++) {
				musicTickEvents();
			}
			testCheck("a menu play of the tune reaches the player through the queue",
					filemusicIsPlaying(TRACKTYPE_MENU));

			musicEndMenu();
			for (k = 0; k < 16; k++) {
				musicTickEvents();
			}
			filemusicAdvance(22020 * 2);
			for (k = 0; k < 16; k++) {
				musicTickEvents();
			}
			testCheck("ending the menu frees the tune's slot", !filemusicSlotLoaded(TRACKTYPE_MENU));
			filemusicStopAll();
		}
	}

	sysLogPrintf(LOG_NOTE, "filemusic test: %d of %d checks as expected%s", s_TestChecks - s_TestFailed, s_TestChecks,
			s_TestFailed ? "" : " (all pass)");
	(void)heard;
}
