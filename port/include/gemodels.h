#ifndef _IN_GEMODELS_H
#define _IN_GEMODELS_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Register the built-in GoldenEye XBLA meshes the fork's guns need, and point
 * the guns' rows at them, so the guns draw their own mesh with or without the
 * GoldenEye XBLA release installed.
 *
 * Two guns stand on GoldenEye files that only exist when the release is
 * installed: the Moonrailer (the Moonraker laser, FILE_GLASER) and the KAR-98
 * (the GoldenEye sniper rifle, FILE_GSNIPERRIFLE). The meshes are compiled
 * into the executable (model-packs/moonraker, model-packs/kar98), mounted by
 * modelpackInitBuiltin(), and drawn through the pack mesh path
 * (xblaMeshBuildPack()) on aliases of the host files - the same trick the
 * DMR-392 and AM-99 use for their edited bodies. romdataRegisterAliasFile()
 * gives one name a second file number for the same host file, and the aliases
 * are what the guns' rows and the KAR-98's model state name instead.
 *
 * Called at startup and again after a mod swap empties the file slots
 * (romdataResetFiles).
 */
void gemodelsRefresh(void);

/**
 * The self-test (--test-kar98): the KAR-98's three aliases and model state,
 * the one-round-to-a-press rule read off the engine's own ready gate, the
 * scope zoom, the firing numbers (four damage, one-round magazine, ten in
 * reserve, no auto aim), the Moonrailer's built-in aliases, the untouched
 * stock sniper and AR34, the simulant's row, the Combat Simulator's row and
 * both widths of a saved setup.
 */
void kar98SelfTest(void);

/**
 * The self-test (--test-huntingrifle): the hunting rifle's three aliases and
 * model state, the one-round-to-a-press rule read off the engine's own ready
 * gate, the ADS zoom, the firing numbers (two damage, five-round magazine,
 * fifteen in reserve, 45-tick window, no auto aim), the built-in meshes, the
 * untouched stock sniper and AR34, the simulant's row, the Combat Simulator's
 * row and both widths of a saved setup.
 */
void huntingrifleSelfTest(void);

/**
 * The battle rifle's own checks: its number and burst flags read off the
 * engine's own burst and ready gates, 1.5 damage, the thirty-tick window, the
 * thirty-six-round magazine of its own pool, the ADS zoom, the M16 file it
 * wears as the AR53's, the AR53's report and the untouched AR34, and the
 * saved-setup width.
 */
void battlerifleSelfTest(void);


#ifdef __cplusplus
}
#endif

#endif