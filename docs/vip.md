# VIP (multiplayer scenario)

A team mode built on Pop a Cap's machinery. Each team has one VIP. Killing
an enemy VIP scores a point for your team; killing anyone else scores
nothing. When the VIP dies they respawn as a normal player, and the next
player to respawn on that team becomes the VIP - assignment is driven by
spawns, so the first spawner of a match holds it initially.

The VIP spawns with a standard shield bar (the same grant as picking up an
armour item - not the Spartan Shield) and the gun in weapon slot 1, fully
ammunitioned. The VIP cannot be disarmed: a disarm swing on them lands as
a plain punch instead of taking the gun, because there is no floor copy
guaranteed to take back up. Everyone else plays by ordinary Combat
Simulator weapons rules, floor pickups included.

The mode is id `MPSCENARIO_VIP` (14) and appears in the team section of
the scenario menu. Teams are forced on. The match ends on the clock, or
first to the team score limit ("first to X points").

## Where the rules live

- `src/game/mplayer/scenarios/vip.inc` - per-team VIP slots and points,
  spawn assignment, the death hook, score callback, HUD, options dialog,
  self-test.
- `src/game/mpstats.c` - the death hook (Pop a Cap's dispatch point).
- `src/game/player.c`, `src/game/bot.c` - spawn assignment with shield
  and slot-1 gun grants.
- `src/game/chraction.c` - the three disarm exceptions for a VIP victim.
- `src/game/mplayer/mplayer.c` - VIP points as the score, counted once
  per team with kills breaking ties.
- `port/src/net/netscen.c` - VIP chr slots and points per team published
  in the NETSCEN block; clients mirror both. No protocol bump.

Simulants fight by team as usual in v1: no escort or hunt-the-VIP AI.

## The Dr Caroll body

While a seat holds its team's VIP slot it wears the bundled PD Plus
Dr Caroll body (bodynum 112), and gets its own body back when it loses
the slot - the same spawn-time body swap Close Encounters uses for its
infected, minus the mid-life conversions. Humans go through the
`bodystale` mark (set on assignment and on slot change, consumed by
`playerTickChrBody()` and by the netplay puppet rebuild); simulants are
swapped inside `botSpawn()` right after the VIP assignment, with the
home body remembered so the next respawn restores it. With the PD Plus
set unavailable (`assets/pdplus` missing) everyone keeps their own body.

## Verification

`tools/ci/vip.sh` pins the registration, succession, shield and gun
grants, the disarm exceptions, the Dr Caroll body wiring and the NETSCEN
mirror, and boots a loopback two-team match asserting both teams field a
VIP and that each machine's log carries its VIP seat's body override.
`--test-vip` covers the gun resolver's fallbacks.
