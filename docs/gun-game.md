# Gun Game (multiplayer scenario)

A free-for-all mode on a fixed weapon ladder. Every seat starts on the same
first gun; one kill advances the attacker one rung and replaces the gun in
hand, with the normal draw animation as it happens. A kill with the final
rung - the unarmed punch - ends the match. Respawn is instant, floor pickups
are suppressed, teams are forced off, and ammo is topped up every tick so
nobody can run dry. Kills with anything that is not the attacker's assigned
gun (gadgets, explosions, falls, falls onto something) never advance anyone.

The ladder lives in one place, `g_GunGameLadder` in
`src/game/mplayer/scenarios.c`, as a `static const` array of `WEAPON_*` ids,
bottom to top: Falcon 2, Plasma Pistol, Magsec 4, Hunting Rifle, Bowcaster,
DB Shotgun (`WEAPON_GESHOTGUN`), DMR-392, Devastator, Battle Rifle, AM-99,
Moonrailer (`WEAPON_RAILLASER`), Shock Rifle, Shotgun, Plasma Pistol again,
then the unarmed punch. The last row must be `WEAPON_UNARMED`; the mode
refuses to run sensibly otherwise. Editing the weapon order is a one-file
change. An in-game editor is a documented follow-up; the table is the
single source of truth today.

The mode is id `MPSCENARIO_GUNGAME` (10) and appears in the free-for-all
section of the scenario menu.

## Rules and edge cases

- Ranking: the ladder level decides; ties go to the fewest deaths. The score
  column shows progress, not kills, so the match score limit is suppressed.
- A seat keeps its level across deaths by other people's hands; getting
  killed does not cost you a rung. A suicide does: it drops you one rung
  (the bottom rung holds), so throwing your own life away is never better
  than being killed. Once the winning punch has landed, nothing drops -
  and the winner always places first in the ranking, whatever happened in
  the match-over delay.
- Credit comes from the death itself, not a weapon name: one kill, one rung.
  Grenade kills (the Devastator, explosions) credit the person who made them
  with the property of the death, as the engine records it.
- The winning punch is whatever unarmed punch the host's settings select
  (stock or Falcon Punch); the mode does not override it.
- A seat that is out of play (an open seat) cannot score, and does not win.

## Where the rules live

- `src/game/mplayer/scenarios/gungame.inc` - the ladder helpers, the
  hand-out, the kill hook, the win condition, the HUD, the self-test.
- `src/game/mplayer/scenarios.c` - the const ladder, the scenario row, the
  options dialog, the fixed-loadout predicate, the name patch.
- `src/game/player.c`, `src/game/bot.c` - spawn hand-outs.
- `src/game/bondgun.c` - ammo top-up tick.
- `src/game/mpstats.c` - the kill hook (host-authoritative).
- `src/game/lv.c` - score limit suppression and the match-over poll.
- `src/game/mplayer/mplayer.c` - the ranking tie-break.
- `port/src/net/netscen.c` - the host publishes per-seat levels and the
  winner in the `OFF_BODY` region of the NETSCEN block; clients apply it
  and swap their own seats' hands.
- `tools/ci/gungame.sh` - the regression gate.

## Verification

`tools/ci/gungame.sh` pins the ladder shape, the kill and win wiring, the
netstate, and runs a headless 4-sim match asserting the spawn hand-out and
the mid-life swap. `--test-gungame` checks the ladder itself (29 checks).

The online case (`netscenariotest.sh`) is not added yet: it needs the gdb
staging machinery this gate does not yet cover for a new mode.
