#ifndef _IN_DMR392_H
#define _IN_DMR392_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Register the DMR-392's three aliases over the sniper rifle's view, held and
 * LOD files, and point the gun's model state and first-person rows at them,
 * falling back to the stock sniper's files until the aliases exist. Called at
 * startup and again after a mod swap empties every file slot (romdataResetFiles).
 */
void dmr392ModelsRefresh(void);

/**
 * The self-test (--test-dmr392): the three aliases and the model state, the
 * one-round-to-a-press rule read off the engine's own ready gate, the scope
 * zoom, the AR34's firing numbers on the sniper's body, the untouched stock
 * sniper and AR34, the simulant's row, the Combat Simulator's row and both
 * widths of a saved setup.
 */
void dmr392SelfTest(void);


#ifdef __cplusplus
}
#endif

#endif
