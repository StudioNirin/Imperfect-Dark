# Audio

## Digest

- **The title screen's cue is a file** — `titleRenderLegal()` plays
  `sfx/title-screen.wav`/`.mp3` if there is one, else the build's own
  (`port/audio/title-screen.mp3`, embedded because an update replaces only the
  executable), else the bank's "target sighted". See "The title screen's sound
  after an update".
- **Surround, and the two bits the port's mixer dropped** — Sound Mode
  Surround was in the game all along and did nothing on PC: the N64 encodes a
  sound behind the listener as Dolby Surround with two phase bits the RSP
  microcode reads, and `port/src/mixer.c` threw them away. Now honoured, plus
  real 5.1 on a six-channel device (`Audio.SurroundOutput`), and Headphone
  Surround (that 5.1 mix heard through a modelled head) for stereo headsets.
  See "Surround" and "Headphone Surround".

## Surround

**What the N64 did.** `psCalculatePan3()` (propsnd.c), in Surround mode only,
returns a pan of 128-255 for a sound behind the listener. `sndAdjust()` and
`snd00010718()` turn that bit into fxmix + 128, `n_env.c` puts fxmix's bit 7
into the low bit of `em_dryamt` (and toggles the dry or wet low bit when it
changes later, `AL_FILTER_SET_FXAMT`); MP3 speech puts its own into the wet
amount (`mp3.c`, `var8009c3a6`). Nothing else ever sets those bits, so every
other Sound Mode is untouched by them.

The microcode is in the decomp as source: `pd-decomp/src/rsp/asp.s`,
`cmd_ENVMIXER`. It makes two masks, `0 - (dry & 1)` and `0 - (wet & 1)`, and
**xors** the input sample with the dry mask for everything the voice writes on
the left (dry and reverb send) and with the wet mask for everything on the
right. One bit set = antiphase = Dolby Surround's matrix; a Pro Logic receiver
steers it to the rear. Both set cancel out. The xor matters only in the last
bit (`~x` is `-x - 1`), and the port reproduces it.

`aSetVolume` lands at the microcode's 0x40-0x50: `A_LEFT|A_VOL` stores
cvolL/dry/wet at 0x50/0x4c/0x4e, `A_RIGHT|A_VOL` rtgt/rate at 0x46-0x4a,
`A_RATE` ltgt/rate at 0x40-0x44, and `A_INIT` takes cvolR from the command
word. The port's `rspa` fields are those.

**Why it did nothing on the port.** `aEnvMixerImpl()` multiplied by the dry and
wet amounts, low bits and all, and never looked at the bits as flags. Surround
came out as plain stereo with the rear sounds panned like the front ones.

**What the port does now** (`port/src/mixer.c`, `port/src/audio.c`):

- Two channels (Stereo device, or `Audio.SurroundOutput=2`): the bits are
  honoured exactly as the RSP does, so Surround is the N64's Dolby Surround
  again. Measured: a rear tone comes out with L/R correlation -0.995, a front
  one +0.994.
- Six channels (`Audio.SurroundOutput=1`, or Auto on a device SDL reports as six
  or more): the bit routes the voice instead. Rear voices' dry share goes to
  RL/RR at the game's own pan; front voices go to FL/C/FR, the centre being
  what the equal-power pair shared (`min(gl, gr)`), renormalised to the pair's
  power. A voice that changes side fades over 40 ms, its progress kept in the
  spare bytes of its `ENVMIX_STATE` (80 bytes, the port used 24); `n_env.c`
  zeroes the state when a voice starts a sound so a fade never carries over to
  the next sound. The reverb send stays in phase; MAIN is left holding only
  what the reverb returns, which goes 0.8 front / 0.6 rear (equal power). LFE
  is a 120 Hz Butterworth low pass of all five at `Audio.SurroundLFE`% of 0.5.

**The game only ever sees stereo.** Its output buffers stay two channels (the
front pair). A chunk's other four channels, plus a Stereo-equivalent mix for
the recorder, are filed by `aSaveBufferImpl()` under the address the chunk's
stereo was saved to, and `audioEndFrame()` takes them back by address when it
queues that buffer. By address because `amgrFrame()` hands the device the
buffer it mixed **the frame before**, from a ring of three; a FIFO would have
been off by a frame.

`osAiGetLength()`/`audioGetBytesBuffered()` still count stereo bytes (the
audio manager's 1100-frame throttle and netplay's `audioGetFramesQueued()`
assume four bytes a frame), so the six-channel queue is converted.
`--audio-dump` writes what the device got: two or six channels. The recorder
always gets stereo.

Auto relies on `SDL_GetDefaultAudioInfo()` (SDL 2.24+): PulseAudio and WASAPI
report the default device's channels; the disk and dummy drivers do not (the
menu says "Speakers: not reported"), and Auto is then Dolby Surround. On
PulseAudio SDL finds the default device **by its description**, so two sinks
with the same description (every bare `module-null-sink` is "Null Output")
all answer as the first one: give test sinks
`sink_properties=device.description=...`. Measured that way: a stereo
headset DAC gets Dolby Surround, a headset whose driver presents 7.1 (virtual
surround) gets 5.1 - Pulse then spreads the rear pair into its sides too.
Nothing here picks a device: it is always SDL's default output, before and
after the reopen, and always PCM (never a Dolby Digital/DTS bitstream), so an
analogue or USB DAC is as good as any.

**Testing it headless.** `SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=...` writes the
device stream, six channels once the device is reopened (a reopen truncates the
file: copy it from gdb with `shell cp` before switching). Drive it from gdb on
`amgrFrame` with `ignore`: `call optionsSetMusicVolume(0)`, `call
sndSetSoundMode(3)`, then `call snd00010718($h, 0, 0x7fff, 0xC0, 163, (float)1,
0, -1, 1)` for SFX_ALARM_DEFAULT behind (0x40 front, 0x00 front left, 0xFF rear
right) and `call audioStop(*$h)`. For Auto against a real backend, start a
private PulseAudio with a six-channel null sink (no D-Bus, or it refuses to
start beside the session's):

```sh
DBUS_SESSION_BUS_ADDRESS=unix:path=$S/nobus XDG_RUNTIME_DIR=$S/rt HOME=$S \
  pulseaudio -n --daemonize=yes --exit-idle-time=-1 \
  --load="module-native-protocol-unix socket=$S/rt/pulse.sock auth-anonymous=1" \
  --load="module-null-sink sink_name=surr51 channels=6 channel_map=front-left,front-right,front-center,lfe,rear-left,rear-right sink_properties=device.description=HDMI_5.1"
export PULSE_SERVER=unix:$S/rt/pulse.sock
parecord --device=surr51.monitor --channels=6 --format=s16le --rate=22020 --raw out.raw &
```

and run the game with `SDL_AUDIODRIVER=pulseaudio`. `pulseaudio -k` with the
same environment stops it.

## Headphone Surround

`Audio.SurroundOutput=3`: the mixer runs the 5.1 routing above and renders
the five speakers (ITU angles: front pair at 30 degrees, rear at 110) and the
subwoofer to two ears (`hpRender()` in mixer.c), on a two-channel device.
Nothing can tell headphones from speakers on a stereo device, so Auto never
picks it.

The model is Brown and Duda's structural one (1998), from its equations: a
head shadow per speaker per ear (one pole, one zero, bilinear prewarped at
c/a; treble gain alpha 2 facing the ear, 0.1 at 150 degrees) and the sphere's
delay (0.27 ms across the head for the front pair, 0.59 ms for the rear,
measured). No measured HRTF is shipped, so there is no data licence to
carry. A sphere cannot tell front from back, and the pinna cues that do sit
above what 22 kHz sampling holds, so the rear pair gets a -5 dB shelf at
2.5 kHz and +2 dB at 1 kHz (behind measures 6 dB duller than ahead). Six
fixed reflection taps a side (3-21 ms, low passed at 4 kHz) take the sound out
of the head; their level is the Headphone Room slider (`Audio.HeadphoneRoom`,
percent of a gain of 1.4, default 50 = 0.7): measured on an impulse from the
front left, none at 0%, -15.2 dB against the direct sound at 50%, -9.2 dB at
100%. The calibration below was made at 50%.

Calibration (pink noise, the harness in the commit message): the sphere puts
the rear speakers 20 degrees off the ear's axis, where its near-ear treble
lift made a voice behind 3 dB louder than one ahead; `HP_REAR` 0.72 trims
that, and `HP_GAIN` 0.78 puts a voice ahead, hard left and behind within
0.3 dB of Stereo. White noise reads 3 dB quieter ahead, because the model
dulls the treble of a source in front: that is the model, not the level.
The Subwoofer slider is a bass lift here. Cost: about 0.45% of a core over
Stereo with 24 voices.

Measured in the game (disk driver, the gdb tones above): ahead L/R
correlation +0.99, front left 6.8 dB louder left, rear right 6.9 dB louder
right, and the treble share of a tone behind 0.5% against 4.8% ahead.

## Shots, their hits on the level, and the cap of twelve (2026-10-11)

psCreate() refuses a new prop sound (a guard's or simulant's shot among them)
while more than twelve sounds play (`g_SndNumPlaying`, every sndp state).
The sounds of shots hitting the level - ricochets SFX_0013-002A and the
surface's own - come from `g_BgunAudioHandles`, a pool the decomp sized
MAX_PLAYERS: four on the cartridge, twelve since the online rooms
(b2aeae7c6). Twelve ricochets fill the cap on their own, and every automatic
around went quiet while they rang (F3 20261010-235314, 20261011-020937; the
refusals logged with the sounds playing were nearly all 0x13-0x2a). The pool
is `NUM_BGUN_HIT_SOUNDS` (4) again, and a shot the cap would still refuse
stops one of those hit sounds for its place (`bgunStopOneHitSound()`). A
`MAX_PLAYERS` array that is not about players is worth a look whenever
something "got worse since the online rooms". The player's own shot is
`sndStart()` direct (two handles a hand), not capped by psCreate().

A second copy of one shot's report - the DB-Shotgun's double, one blast of twelve
whose two barrels have to be layered by hand (weapons.md) - lives under these same
rules, with two things to know about it. `psCreate()`'s `vol` argument is no use
for a sound with a position: psCreate ticks the channel once itself, and that tick
reworks the volume from the channel's own full-level figure, so the number passed
in is never heard. And the `PSFLAG_0400` a shot starts with turns into
`PSFLAG2_0010`, "never work the volume out again", so a level given afterwards
needs that flag off. `psSetChannelVolume()` does both for the one channel
psCreate's return number named; `psSetVolume()`, the game's own, is by *prop* and
would quiet the shot's own crack along with its body. Two shot channels from one
shot are safe to start: `psStopOneShootChannel()` cuts one only once two are
playing, so a crack and its body stand together and the next shot retires the
older of the pair.

## A sequence's reads stay inside it (2026-10-11)

The compact-MIDI reader (`n_csq.c`) follows whatever the data says: a loop's
32-bit jump back, a backup copy's offset, the header's track offsets. On the
N64 a bad one reads other RAM; here it read 0xffffffffffffffff (crash
20261010-224719, GoldenEye's MP death tune, sequence 513 = the second
appended one). `seqPlay()` starts a sequence with `n_alCSeqNewBounded()`: a
header past the inflated length is refused, and a read outside it (16 bytes of
slack: the stock reader takes one delta past the last track's end - every PD
sequence does it) ends the sequence with a log line. All 119 PD and 63
GoldenEye sequences play 2M events inside their bounds; the crash's cause in
the data was not found (GoldenEye's sequence 58 is clean) and did not
reproduce.

## A mod's sound bank is walked before it is converted (2026-10-11)

`preprocessALBankFileCheck()` walks an ALBankFile as `convertAudioBankFile()`
takes it, reading nothing past its size, and adds up the converted size;
`preprocessALBankFile()` returns NULL for one that fails. romdata checks a
`segs/sfxctl` / `segs/seqctl` from a mod first and falls back to the ROM's bank
and the ROM's sample table with it, logging the file (crash 20261010-210721,
mod DamOverture: an offset past the end of its sfxctl). Every bank we have
passes with output unchanged.


## Mute When Unfocused (2026-10-12)

`Audio.MuteWhenUnfocused` (Extended Options > Audio, off by default): while
the game's window lacks the input focus (`SDL_GetWindowFlags()`, checked each
buffer in `audioEndFrame()`), the buffer queued for the speakers is silence,
faded across one buffer each way (`audioApplyGain()`) so it does not click.
Only the speakers: the game mixes on as before, the queue level and timing do
not change, and the recorder still gets the sound (`recordPushAudio()` takes
the unfaded buffer). `--audio-dump` writes what the device got, so a test can
see it: under `SDL_VIDEODRIVER=offscreen` the window has no focus for its first
~3 s, and a dump with the option on is silent until then (F3 20261011-072446).


## File tunes in the Combat Simulator's list (2026-12-12)

`assets/music/music.txt` lists loose audio files - `filename<TAB>seconds<TAB>title`,
one per line, `#` comments - and `port/src/filemusic.c` registers each as one
more row of `g_MpTracks` at startup (before GE-X's borrowed tracks are appended,
so the 96-row cap cannot take a shipped tune's place), under
`FILEMUSIC_BASE + n` pseudo sequence numbers. The manifest, not a directory
scan, is the list: a song removed from a later release cannot reappear out of
a stale file, which matters because assets extraction is additive
(updater.md). A blank title falls back to the filename prettified; a missing
length is read out of a WAV header, else a nominal two minutes.

Playback is streamed, not sndfile.c's whole-file mono decode: the compressed
bytes stay in memory, minimp3 (or the WAV cursor) decodes a frame at a time
into a source queue at the file's own rate, and a resampler renders the
22020 Hz output queue the mix reads. Slots are per track type (PRIMARY and
MENU), loop at EOF like a sequence, and fade over the seconds the music queue
asked for, pause keeping the place. Routing lives in `src/lib/music.c`'s event
handlers: a file number allocates a channel entry marked by the seqinstance's
tracknum (allocation below it skips file entries, whose players sit stopped),
fades/stops for the type go to the player, a sequence tune taking a held type
stops the file tune first, and StopAll frees every slot. Music volume changes
reach a playing file tune (`musicSetVolume`).

The title intro is the one non-looping player of the same machinery
(`filemusicPlayIntro`, filemusic.c): `assets/logo/Halo-intro.wav` -
shipped in `assets/logo/`, deliberately not a manifest tune, so it never
joins the Combat Simulator list - starts on the legal screen
(`titleInitLegal`/`titleTickLegal`, restarted if the legal screen's own
stop-all lands after the first start) and plays across the Rare card
(2x: 480 ticks, `titleTickRareLogo`), the Nintendo card (half speed:
480/440-tick exits, doubled render divisors and preset,
`titleTickNintendoLogo`; the Microsoft Game Studios half of its slot is
forced off - `g_TitleXblaNintendoSplit = false` in init and
`nintendo = true` in the render, so the release mesh stays bypassed
and only the game's own Nintendo lettering ever draws there) and the
PD logo, which holds its finished
lettering (`g_PdLogoTriggerExit` suppressed while the slot lives) until
the file ends; `filemusicIntroEnded` reads the slot's output-frame
cursor against the WAV's total (`totalout` from its header). Both that
ending and an Escape cut it dead (`titleIntroBeginSnap`,
`filemusicPlayIntroSnap`) and at the same moment start
`assets/logo/PD-introSnap.wav` (primary slot) and
`assets/logo/Halo-main.wav` (menu slot, looping:
`filemusicPlayIntroMain`) - the snap's quiet tail overlaps the menu
music's start rather than gating it - then move to the menu at once.
The two path slots (tune -2) survive the stage-change stop-all
(`filemusicStopAll`/`filemusicStop` exempt them); Halo-main then *is*
the menu music: `musicStartMenu` leaves it playing (pausing the stage
tunes under it as stock does) and a sequenced MENU play queued over it
is suppressed in `musicHandlePlayEvent`, while menu-close fades,
level entry (`musicSetStageAndStartMusic` stops the intro slots for
any stage but title/CITRAINING/4MBMENU) and a title re-entry
(`titleInitLegal` stops them) end it through the normal hooks. With
no snap/main file the menu falls back to the stock sequenced tune.
Inside
PDLOGO the settled cube now holds two seconds before the lettering
presents (`g_PdLogoPreTitleTimer` 20 -> 120 ticks) and the lettering's
presenting step runs about two seconds (`step1inc` 0.09 -> 0.0083):
the custom lettering, opaque until now, fades in on the step fraction
(`titleObjRenderPdText` gained an alpha - translucent render mode below
255 - and a mesh-local Y slide, both driven from
`g_PdLogoTitleStepFrac` at the step-1 call site; later steps pass
255/0), rising a little as it solidifies; the 4J
card is untouched. No joypad button other than Start skips anything on the port (the
Nintendo card's any-button fast-forward is compiled out): Escape
(`inputKeyPressedThisFrame(VK_ESCAPE)`) or Start on any of the first
four pads (`joyGetButtonsPressedThisFrame(pad, START_BUTTON)`, through
the pad's usual binds, so Tab skips too) ends any intro card to the menu
stage (`titleIntroGoToMenu` clears `g_IsTitleDemo`, so `titleInitSkip`
picks CITRAINING over the demo's DEFECTION opening).
The stock sequenced title tracks (`MUSIC_TITLE1/2`) now only play on
the N64 build and the AI's skip-to-lettering path is port-dead.
Verified headlessly: Halo audible from the legal screen (disk-audio
capture, envelope-matched to the source), Nintendo slot 2279 built by
frame 900 with no PD lettering yet and PD init by 1400 (Rare 480 +
Nintendo 480), the lettering still completing inside the track in a
full run (titleobj lines before sequences 108/89 over `bg_dish.seg`),
and XTest Escapes during the intro reaching the menu with no PD
lettering at all. `musictest.sh` still passes (8/8).

The tune plays through `--audio-dump` verified: a menu play of the test wav at
the title screen is a pure 440 Hz at 12000 x 3/4 in the dump for as long as
nothing replaces it. `tools/ci/musictest.sh` runs `--test-filemusic` (decode,
mix, fade, loop - direct, since the queue accepts nothing under `--no-sound`)
and `--test-musicgroups` (mptrackfilters.c: named groups by tune identity -
sequence number, manifest filename, or displayed name for an appended
sequence - plus the remembered pool past the boss file's 48 bits, keyed the
same way, so a mod rewriting the rows cannot re-mean a tick).

## The title screen's sound after an update (2026-11-17)

`titleRenderLegal()` plays a sound once per run when `updateWasJustInstalled()`
is true: the first start of a build the updater put in place, with the version
in gold. It was the bank's `SFX_M2_TARGET_SIGHTED` (id 976, a guard's "target
sighted"), which is also the quip guards use in a firefight. It is now a loose
file: `sndFilePlayCue("sfx/title-screen")` (port/src/sndfile.c) tries
`sfx/title-screen.wav` and `.mp3` beside the game (the base data dir, or a
mod's `sfx/` over it), and the bank's cue when neither decodes.

The build carries `port/audio/title-screen.mp3` inside the executable
(`port/include/titleaudiodata.h`, generated by CMake; a configure dependency, so
a changed file is picked up by the next build). That is deliberate: the updater
replaces only the executable, so a file in `data/` would never reach a player
who already has the game. The external file is the override for testing, and
for a player who wants their own.

`sndfile.c` decodes WAV (SDL) or MP3 (the minimp3 in
`port/include/external/minimp3.h`) to mono s16 at 22020, and `audioEndFrame()`
mixes it into the buffers it queues, and the recorder's copy, before the mute
gain. It is not the sound bank's path: the bank carries the envelope, key map
and loop, and a file does not. The mix is at 3/4 to leave headroom over the
game's own sounds.

`--title-sound` forces the cue (and the gold version) on the title screen, so a
local build can be checked without waiting for an update.
