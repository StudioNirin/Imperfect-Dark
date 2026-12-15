# Dodge This (multiplayer scenario)

A free-for-all of one bullet. Every seat spawns with the gun in weapon
slot 1 - the DMR-392 by default, but slot 1 stays selectable on the Weapons
page - and exactly one bullet. There are no guns or ammunition pickups on
the map, one-hit kills are forced, and every credited kill banks one more
bullet in reserve. Miss, and you are down to melee - which is also one-hit,
and earns the bullet back the same way. Bullets stack: a melee kill made
while still loaded banks a second shot. Scoring and the match end are
ordinary deathmatch: most kills at the time limit, or first to the score
limit.

The mode is id `MPSCENARIO_DODGETHIS` (11) and appears in the free-for-all
section of the scenario menu. Teams are forced off, and the Spartan Shield
row is not offered (the shield granting is inert under one-hit kills, and
floor shield spots are suppressed in this mode). The unarmed disarm
function is locked out for every seat - the bot scorer refuses it, both
human function readers fire primary only while fists are held, and
`chrDamage` backstops a stray one into a plain punch - because there is no
gun on the floor to recover a taken weapon with.

## Where the rules live

- `src/game/mplayer/scenarios/dodgethis.inc` - the slot-1 resolver (with
  DMR-392 fallback for unset/disabled/no-ammo rows), the bullet helpers,
  the kill hook, the options dialog, the self-test.
- `src/game/player.c`, `src/game/bot.c` - spawn hand-outs (one bullet,
  reserve only, no unlimited-ammo flag for simulants).
- `src/game/mpstats.c` - the kill hook: any credited kill banks one bullet
  for the attacker. Suicides and no-attacker deaths grant nothing.
- `src/game/chraction.c` (existing) - `MPOPTION_ONEHITKILLS` semantics:
  any damaging hit kills a player or a simulant.
- `src/game/mplayer/mplayer.c` - the one-hit unlock exemption and the
  Start Armed guard.
- `src/game/mplayer/setup.c` - slots 2-6 greyed out per row (slot 1 stays
  selectable), offline and in the online lobby (same dialog).
- `src/game/setup.c`, `src/game/propobj.c`, `src/game/bot.c` - no floor
  guns or ammunition are placed or taken up, however the level spells them.
- `port/src/net/netscen.c` - the host publishes each seat's total bullets
  (loaded + reserve) in the NETSCEN block; a client applies the new total
  to its own seats on change. No protocol bump: the block already exists
  and the scenario id and options travel in RULES.

Slot 1 is seeded to the DMR-392 row whenever the mode is selected; the
host can then pick a different gun on the Weapons page (including a random
group, which rolls once per match on the host). Leaving the mode hands the
player's own weapon slots and options back, as with Close Encounters.

## Verification

`tools/ci/dodgethis.sh` pins the registration, the resolver fallbacks, the
per-row greying, the spawn hand-out, the grant, the floor suppression and
the NETSCEN mirror, and runs a headless 4-simulant match. `--test-dodgethis`
checks the resolver itself; `--test-fixed-loadout` covers the
snapshot/restore and the row locks. `tools/ci/netloadouttest.sh` carries
the online case (same DMR spawn on both machines, banked bullets crossing
to the client).
