#ifndef _IN_DBSHOTGUN_H
#define _IN_DBSHOTGUN_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Whether the DB-Shotgun's secondary is a full double blast. Only when the gun
 * is selected on the secondary and the two-round magazine is still full; with
 * one round left the secondary falls back to the ordinary single blast.
 */
bool dbShotgunIsDouble(s32 weaponnum, s32 funcnum, s32 loadedammo);

/**
 * Pellets in one trigger pull for a weapon carrying WEAPONFLAG2_PELLETS. Twelve
 * for a full DB-Shotgun double; otherwise exactly the old rule, six for a PD
 * gun and five for a GoldenEye one, so neither stock shotgun moves.
 */
s32 dbShotgunPellets(s32 weaponnum, s32 funcnum, s32 loadedammo);

/**
 * Rounds spent by one shot. Two for a full DB-Shotgun double, one for
 * everything else. This is a price, separate from hand->shotstotake, which
 * stays the number of projectiles (one shot, however many pellets it carries).
 */
s32 dbShotgunAmmoCost(s32 weaponnum, s32 funcnum, s32 loadedammo);

/**
 * The clip a listener cannot see. A body this machine does not drive - another
 * player's puppet, a chr seen in third person - has no magazine to ask: the
 * netplay state carries a player's magazine to that player alone. Its report is
 * therefore decided without one.
 */
#define DBSHOTGUN_CLIP_UNKNOWN (-1)

/**
 * How many copies of the row's report one shot sounds: two for a full-clip
 * double, one for everything else, including a double fired with one shell left.
 *
 * The stock PD Shotgun's double is the engine's two-frame burst, so its report
 * rings twice by accident of the burst. This gun fires one blast of twelve from
 * two shells, so the row's single report would be one barrel's voice for a
 * two-barrel hit. The extra copy is the same sample pitched down and kept
 * under the crack, started DBSHOTGUN_REPORT_BODY_DELAY60 ticks behind it: the
 * two attacks overlap heavily (the sample rings on for half a second) but the
 * second onset is audible as its own barrel, a thicker report of the same gun
 * rather than another gun. A double's crack is pitched down a touch too
 * (DBSHOTGUN_REPORT_CRACK_PITCH): deeper overall, where louder has no
 * headroom - the crack already plays at full level at both sites.
 *
 * `loadedammo` is the clip the shot was fired from, the figure the pellets and
 * the price are read from; DBSHOTGUN_CLIP_UNKNOWN assumes the double, which is
 * what the secondary is fired as almost every time it is chosen.
 */
s32 dbShotgunReportLayers(s32 weaponnum, s32 funcnum, s32 loadedammo);

/**
 * The body behind the crack: the same report a major third down, at nine parts
 * in ten, started this many 60ths behind the crack so the double reads as two
 * overlapping barrels rather than one thickened blast (playtest: with no
 * separation it "still sounds like a single blast"; at fifteen ticks the
 * separation itself read as an echo, so the weight went into the levels and
 * pitches instead and the delay came back to five). The level is a percentage,
 * the unit propsnd's psSetChannelVolume takes; sndStart wants it of full, so
 * the first-person site scales it by AL_VOL_FULL. The delay is counted on
 * lvframe60 like the fireslot durations; it is the one tuning knob for the
 * separation - five ticks (83 ms) with the sample ringing on past it.
 *
 * The crack of a double is pitched down by DBSHOTGUN_REPORT_CRACK_PITCH at
 * both sites: the double as a whole is deeper than a single, where louder
 * cannot be had - the crack already plays at full level (sndStart's default
 * and psCreate's), and psSetChannelVolume clamps at 100.
 */
#define DBSHOTGUN_REPORT_BODY_PITCH 0.79f
#define DBSHOTGUN_REPORT_BODY_VOL 90
#define DBSHOTGUN_REPORT_BODY_DELAY60 5
#define DBSHOTGUN_REPORT_CRACK_PITCH 0.94f

/**
 * Register the PpdDbShotgunZ alias over the stock PD Shotgun's file and point
 * the DB-Shotgun's model state and first-person rows at it, falling back to
 * FILE_GSHOTGUN until the alias exists. Called at startup and again after a
 * mod swap empties every file slot (romdataResetFiles).
 */
void dbShotgunModelsRefresh(void);

/**
 * The self-test (--test-dbshotgun): the alias and model state, the two-round
 * magazine, the pellets, price and report layers in all three states, the
 * untouched stock Shotgun, the simulant's row, the Combat Simulator's row and
 * both widths of a saved setup.
 */
void dbShotgunSelfTest(void);

#ifdef __cplusplus
}
#endif

#endif
