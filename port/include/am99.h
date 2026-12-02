#ifndef _IN_AM99_H
#define _IN_AM99_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Register the AM-99's three aliases over the sniper rifle's view, held and
 * LOD files, and point the gun's model state and first-person rows at them,
 * falling back to the stock sniper's files until the aliases exist. Called at
 * startup and again after a mod swap empties every file slot (romdataResetFiles).
 *
 * The AM-99 is a direct clone of the DMR-392's edited body, so its aliases
 * host the same files under their own names; the two guns keep separate model
 * states (MODEL_PD_DMR392 and MODEL_PD_AM99).
 */
void am99ModelsRefresh(void);

/**
 * The self-test (--test-am99): the three aliases and the model state, the
 * one-round-to-a-press rule read off the engine's own ready gate, the scope
 * zoom, the firing numbers (four damage, five-round magazine, one round a
 * second, no auto aim), the untouched stock sniper and AR34, the simulant's
 * row, the Combat Simulator's row and both widths of a saved setup.
 */
void am99SelfTest(void);


#ifdef __cplusplus
}
#endif

#endif