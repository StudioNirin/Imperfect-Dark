#ifndef _IN_FILEMUSIC_H
#define _IN_FILEMUSIC_H

#include <PR/ultratypes.h>

/*
 * Music from loose audio files, for the Combat Simulator's track list.
 *
 * The game's own tunes are sequences in the ROM's bank (seqctl/seqtbl/
 * sequences), played by the sequence players in src/lib/music.c. A file tune
 * is a plain .mp3 or .wav in assets/music/, listed in assets/music/music.txt
 * (filename, seconds, title - see filemusic.c), and joins that list as one
 * more row of g_MpTracks, under a pseudo sequence number (FILEMUSIC_BASE + n)
 * that the music queue routes here instead of to a sequence player.
 *
 * Playback is streamed: the compressed file is held in memory and decoded a
 * frame at a time into each slot's queue, resampled to the game's 22020 Hz
 * output rate and kept stereo. The title screen's one-shot cue (sndfile.c)
 * decodes its whole file to mono; a three-minute tune is not a cue, so this
 * keeps its own small decode-ahead instead.
 *
 * One slot per music track type that can carry a file tune (PRIMARY and
 * MENU). A slot loops at end of file, the way a sequence loops: the pool's
 * switch timer (g_MusicLife60, from the row's duration) is what moves on.
 */

#define FILEMUSIC_BASE 0x1000 // first pseudo sequence number for a file tune
#define FILEMUSIC_MAX  64     // most tunes the manifest may register

// Register assets/music/music.txt's tunes as g_MpTracks rows. Called once at
// startup, before a borrowed mod's tracks are appended (modborrow.c), so the
// rows this adds win their places under MP_MAX_TRACKS. No manifest, no tunes.
void filemusicInit(void);

// Whether tracknum is a registered file tune's pseudo number.
s32 filemusicIsFileTrack(s32 tracknum);
s32 filemusicNumTunes(void);
// The tune's manifest filename (what a saved music group keys it by), or ""
// for a number that is not a file tune's.
void filemusicFilename(s32 tracknum, char *out, u32 outsize);
// The g_MpTracks index of the tune with this manifest title, or -1. Stored
// titles may carry the trailing newline lang strings end in.
s32 filemusicTrackByTitle(const char *title);

// Start (or resume, when paused by a fade) the tune on a track type.
// fadein is seconds of ramp from silence. 1 started, 0 could not be loaded.
s32 filemusicPlay(s32 tracktype, s32 tracknum, u32 volume, f32 fadein);

// Play the title intro's one-shot file (assets/logo/Halo-intro.wav beside
// the game, or at the repository root in a dev tree) on the primary track
// type, without looping: at the end of the file the slot goes quiet and
// filemusicIntroEnded() says so. Not a manifest tune - it never joins the
// Combat Simulator list. 1 started, 0 when the file is not there.
s32 filemusicPlayIntro(void);
s32 filemusicIntroEnded(s32 tracktype);

// The snap that follows the intro track: assets/logo/PD-introSnap.wav,
// played the same way (primary type, no loop) when the intro track ends
// or is interrupted, before the menu music starts.
s32 filemusicPlayIntroSnap(void);

// The main menu's music: assets/logo/Halo-main.wav, started on the menu
// track type at the same moment as the snap (they overlap - the snap's
// tail is quiet) and looped there. It is a path slot (tune index -2):
// stop-all exempts it so it survives the stage change into the menu,
// musicStartMenu leaves it be while it plays, and a level's stage entry
// or the menu closing stops it through the normal queue hooks.
s32 filemusicPlayIntroMain(void);
s32 filemusicIntroMainActive(void);

// Stop any path-played intro slots (snap and main menu track).
void filemusicStopIntroSlots(void);

// Music volume for the path-played intro slots (they have no queue
// channel mark for musicSetVolume to find): the same gain ramp a
// queued file tune gets.
void filemusicSetVolumeIntro(u32 volume);
// Fade a track type out over seconds. keepafterfade keeps the place (paused,
// resumed by the next Play); otherwise the slot is freed when the fade ends.
void filemusicFade(s32 tracktype, f32 seconds, s32 keepafterfade);
void filemusicStop(s32 tracktype);
void filemusicStopAll(void);
// Whether a tune is loaded on the type (playing, paused or fading): what the
// music queue asks to tell a file channel from a sequence channel.
s32 filemusicSlotLoaded(s32 tracktype);
// Whether a loaded slot has nothing left to play: its fade to a stop has
// finished and the slot freed itself. The music queue releases the channel.
s32 filemusicIsPlaying(s32 tracktype);
s32 filemusicAnyPlaying(void); // any slot playing: what audio.c mixes by
void filemusicSetVolume(s32 tracktype, u32 volume);

// audio.c: mix the playing slots into an interleaved s16 buffer (front pair),
// then advance every slot by the frames mixed, once. Peek/advance split like
// sndfile.c's, because the speakers' copy and the recorder's copy read the
// same frames.
void filemusicMix(s16 *buf, u32 frames, s32 channels);
void filemusicAdvance(u32 frames);

// --test-filemusic: decode, mix, fade and loop against a scratch manifest
// tune, printing what it heard. See filemusic.c.
void filemusicSelfTest(void);

#endif
