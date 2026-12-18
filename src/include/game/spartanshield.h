#ifndef _IN_GAME_SPARTANSHIELD_H
#define _IN_GAME_SPARTANSHIELD_H

#include <ultra64.h>
#include "types.h"

/**
 * Spartan Shield: a shield that refills after a lull in the fighting.
 *
 * It is a property of a normal multiplayer match, not an item. When the
 * MPOPTION_SPARTANSHIELD flag is ticked, every participant starts with a full
 * shield and no shield pickups are placed. Damage still drains it exactly as
 * before; once nothing has hit the chr for SPARTANSHIELD_DELAY, the shield
 * climbs back to full over SPARTANSHIELD_REFILL. Timing lives in
 * spartanshield.c so it can be tuned in one place.
 */

bool spartanshieldIsOn(void);
bool spartanshieldAppliesTo(struct chrdata *chr);
bool spartanshieldIsRegening(struct chrdata *chr);
void spartanshieldNoteDamage(struct chrdata *chr);
void spartanshieldGrant(struct chrdata *chr);
void spartanshieldTickAll(void);

#endif
