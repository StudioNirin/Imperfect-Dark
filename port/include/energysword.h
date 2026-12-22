#ifndef _IN_ENERGYSWORD_H
#define _IN_ENERGYSWORD_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Register the Energy Sword's three aliases over the combat knife's view,
 * held and LOD files, and point the gun's model state and first-person rows
 * at them, falling back to the stock knife's files until the aliases exist.
 * Called at startup and again after a mod swap empties every file slot
 * (romdataResetFiles).
 */
void energyswordModelsRefresh(void);

/**
 * The self-test (--test-energysword): the three aliases, the model state,
 * the slash-only row, and the untouched stock combat knife.
 */
void energyswordSelfTest(void);

#ifdef __cplusplus
}
#endif

#endif
