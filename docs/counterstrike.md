# CounterStrike (multiplayer scenario)

Counter-Strike-style rounds for teams. Every seat has one life per round;
the round ends when only one team has a living member, and a simultaneous
wipe goes to the team whose member died last. The match is best-of: the
Rounds slider is the total rounds on offer (odd, default five) and the
match ends as soon as a team reaches a majority. If the round clock runs
out, the team with more players alive takes the round; level counts draw
and replay without consuming a round.

The mode is id `MPSCENARIO_COUNTERSTRIKE` (13) and appears in the team
section of the scenario menu. Teams are forced on. Dead players spectate
their teammates until the next round; simulants stay down likewise.

## Weapons: Loadout, keyed by scenario

Slots 1-2 are the kit: every seat spawns each round with both, full
ammunition, cycled normally. Neither gun nor its crates places as a floor
pickup. Slots 3-6 are the floor guns: they place at arena spots as usual
and, when taken, regenerate on Loadout's long timer - so a gun taken late
in a round may simply be absent early in the next. Floor and dropped guns
are taken up normally mid-round. The Start Armed setting is inert in this
mode, which runs the Loadout hand-out by scenario instead.

## Where the rules live

- `src/game/mplayer/scenarios/counterstrike.inc` - round state machine
  (READY countdown, FIGHT, END), death-order tracking, score callback,
  HUD, options dialog, self-test.
- `src/game/mpstats.c` - the death hook feeding the last-death record.
- `src/game/player.c`, `src/game/chraction.c`, `src/game/modbodies.c` -
  the respawn gates (`counterStrikeRoundSpent`) beside Attrition's.
- `src/game/player.c`, `src/game/bot.c`, `src/game/setup.c`,
  `src/game/prop.c` - the four Loadout sites, extended by scenario.
- `src/game/chraction.c`, `src/game/player.c`, `src/game/bot.c` - the
  countdown freeze (damage, human control, simulant steps and attacks),
  beside Close Encounters'.
- `src/game/lv.c` - engine clock and score limits suppressed; match-over
  poll at the majority.
- `src/game/mplayer/mplayer.c` - rounds won as the score, counted once
  per team with kills breaking ties.
- `port/src/net/netscen.c` - rounds won per team, round, phase and phase
  clock published in the NETSCEN block; clients start new lives on the
  round turn. No protocol bump.

The Rounds total travels in the scenario's 32-bit save word (odd, clamped
to 1-15), so saved setups and net RULES carry it without a new field.

## Verification

`tools/ci/counterstrikes.sh` pins the registration, the Loadout keying,
the freeze and respawn gates, the NETSCEN mirror, and runs a headless
match through round transitions. `--test-counterstrike` covers the
majority and clamp arithmetic.
