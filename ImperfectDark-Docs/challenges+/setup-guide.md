# Challenges+ setup guide

How to author a challenge in this folder. Each `challenge-NN.md` is the source
of truth; the build regenerates the C datasets from them automatically.

## Converting a challenge

Templates start as `challenge-NN.md`. When a challenge is ready, rename it to
`N. <Display name>.md` (e.g. `3. Slaughter 1.md`: the challenge number and
its in-game list name) and change both `MPCONFIG_CHALLENGE NN` references
inside the file to `MPCONFIG_CHALLENGE+NN`. Only renamed challenges appear
in the in-game Challenges+ list. Then just rebuild: `cmake --build build -j8` runs the
importer as a pre-build step.

## Rules / limits

| Field | Format |
|---|---|
| Time limit | stored value; shown in game = value + 1 minutes, `60` = none |
| Start armed | `none`, `first`, `fiesta`, or `loadout` |
| Akimbo | `off` (default) or `on` |
| Lives/Rounds | Attrition: the shared team pool per player count (1p/2p/3p/4p), 1-99 each. CounterStrike: total rounds on offer (odd, 1-15; even rounds up). One value = all tiers; absent = the scenario default (15 / 5). The old `Lives` label still parses |
| Gun Game ladder | Gun Game only: the name of a ladder in the ladders' list - the built-in presets `Gun Game` (the full ladder) and `Pistol Game`, or a ladder the player saved in the ladder editor, 1-17 chars. The host resolves it at match start and RULES carries it to clients; a name nobody saved leaves the live ladder as it stands. Absent = the live ladder as it stands |
| Music | `default` (default), a `MUSIC_*` track id, or a file-tune title |
| Score limit (1p/2p/3p/4p) | one value or four comma-separated values, in star order; `400` = no limit |
| Options | `MPOPTION_*` bits; challenge lists use `MPOPTION_TEAMSENABLED` |
| chrslots | `0`; sim slots are filled from the difficulty table at match start |

All challenges are team games. The score row feeds the team score limit; the
player score limit is off. The stock player-count scaling is bypassed for
Plus, so each authored value is the exact limit for that tier.

`Start armed` is applied at match start. It maps to the game's `Mod.StartArmed`
option (`none` = off, `fiesta` = random), which is synced to clients in net
play, so every machine spawns with the same gun. `first` gives everyone the
first weapon in the loadout, and `loadout` gives each player their own saved
loadout.

`Akimbo` overrides the challenge lock that normally switches Akimbo off for
the whole match. `off` (every template's default) keeps that forced-off test.
`on` puts players and simulants akimbo for this challenge whatever
`Mod.Akimbo` says - dual-wield pickups and paired hand-outs included, with
the hand-out still following the player's own Akimbo Start? tick. Guards
stay single-handed either way. The setting is uniform across the room, so a
client plays the same kit as the host.

`Gun Game ladder` applies only to a challenge whose Scenario is
`MPSCENARIO_GUNGAME`; every other scenario ignores the row. The value is the
name of a ladder in the Gun Game ladders' list, and the list has two kinds of
entry. The built-in presets are always there: `Gun Game` is the full
33-rung default ladder and `Pistol Game` the ten-rung pistol ladder, seeded
in memory at startup under those names. The rest are ladders a player saved
themselves on the Gun Game ladder editor's page (`port/src/gungameladders.c`,
up to 16, name plus rungs, kept in their own save-side file). At match start
the host looks the name up in its list, copies the rungs into the live ladder
and normalizes it (bounds, and the final rung's unarmed punch); clients never
resolve the name - the host's resolved rungs cross to them in the RULES
packet, the same way the editor's ladder does - so a room plays one ladder
even when the machines' saved lists differ. A name nobody saved leaves the
live ladder as it stands and says so in the log, so a typo degrades to the
default ladder rather than failing the match. Authoring tip: a built-in
preset name plays the same on every machine out of the box; a saved-ladder
name plays on the machine that saved it (and in net play wherever the host
has it), so prefer the presets for a challenge meant to read the same
everywhere. Adding a new built-in preset is a code change, not a template
one: a rung table in `src/game/mplayer/scenarios.c` (X() rows of `WEAPON_*`
ids, the final row `WEAPON_UNARMED`) and a seed call under a name in
`mpGunGameLaddersSeedPresets()`.

`Music` pins the song for the match. Normally a multiplayer match's music is
each player's own selection: their chosen track, or a random pick from their
multiple-tunes pool, changing whenever a track ends. `default` keeps that.
Any other value is a `MUSIC_*` identifier from the `g_MpTracks` table in
`src/game/mplayer/mplayer.c` (for example `MUSIC_MAIAN_TEARS`), or the
manifest title of a file tune in `assets/music/music.txt` (for example
`Clubbed To Death`), stored as the tune's filename and resolved against
each machine's track list because file tunes join that list per machine
(the filename is the same everywhere even if a machine's manifest retitles
the tune). Either way that song
plays on every machine for the whole challenge, restarting when it ends.
The ambient track is unaffected. If a machine does not have that track (a
shorter track table) or it is still locked in that save, that machine falls
back to its own normal selection instead.

The **Display name** in the Identity section is the challenge's list name
when it differs from the generated `Challenge+ N` placeholder (max 20
characters); leaving the placeholder keeps the numbered name.

## Bonus requirement

| Field | Format |
|---|---|
| bonus_requirement | one tag from the table below, or `NONE` |
| silver (1p/2p/3p/4p) | one value or four, in star order |
| gold (1p/2p/3p/4p) | one value or four, in star order |
| perfect (1p/2p/3p/4p) | one value or four; `0` disables the tier |

Bronze is always a win and has no value. Silver, gold and perfect are graded
team-wide at match end using the player count, and the matching star is tinted
bronze, silver, gold, or bright purple for perfect. Bonus stars (silver and
above) also require finishing inside the challenge's time limit: if the clock
runs out with the team in front, the challenge still completes but only at
bronze, whatever the bonus value reached.

Values are integers, except `KD_RATIO` and `AVG_LONGEST_SPREE` thresholds which are decimal ratios
authored plainly (`1.5` means 150%) and stored x1000. `ACCURACY` is a percentage. `FINISH_TIME`,
`TOKEN_HELD_TIME`, `LONGEST_LIFE` and `FASTEST_2KILLS` are seconds in the
template and stored as 60 Hz ticks. For lower-is-better conditions, silver is
the loosest limit and perfect the tightest.

### Requirement tags

| Tag | Team stat | Better |
|---|---|---|
| `NONE` | no bonus tiers | - |
| `HEADSHOTS` | head-region hits | higher |
| `ACCURACY` | mean accuracy of the human team members | higher |
| `KILLS` | kill score: enemy kills minus teammate kills | higher |
| `DEATHS` | `numdeaths` | lower |
| `KD_RATIO` | kills / deaths, as a decimal | higher |
| `FASTEST_2KILLS` | shortest gap between two kills | lower |
| `LONGEST_LIFE` | longest life | higher |
| `MAX_SIMUL_KILLS` | most simultaneous kills | higher |
| `MULTIKILLS` | kills that extended a streak | higher |
| `LONGEST_SPREE` | most kills in one life | higher |
| `AVG_LONGEST_SPREE` | mean of the humans' best single lives, as a decimal | higher |
| `TOKEN_HELD_TIME` | objective hold time | higher |
| `BACKSHOTS` | `backshotcount` | higher |
| `DISTANCE` | `distance / 10000` summed | higher |
| `DAM_RECEIVED` | `damreceived` x 8, weapon-damage units (a full life bar = 8) | lower |
| `ITEM_USE` | `cloaktime` | higher |
| `FINISH_TIME` | match mission time | lower |

`ACCURACY` is the mean of the calculated accuracies of the human players on
team 0, rather than all of their hits and shots pooled. It is not capped at
100%: one shot that hits several people (a penetrating round, a blast) counts
once per person hit. Simulants on the team do not enter the mean. A human who
fired no counted shots has an accuracy of 0% and still counts in the mean.
Melee (punches, whips, knife strokes) never counts as a shot or a hit, and
neither do shots that only struck an object. Gun and hat hits deal no
damage but still count - the shot connected - as does a hit a shield
absorbs. The end screen's "Shots fired", "Total hits" and "Headshots" rows
show the same counted figures.

`KILLS` grades the kill score, not the raw kill count: each enemy killed adds
one and each teammate killed takes one away, the same sign the match's default
score gives friendly fire. Suicides are not kills. Objective points are left
out, so the tag still means kills in a mode whose score is about holding a hill
or a briefcase. The end screen's "Kill score" row shows the same number for
the selected player or simulant.

`LONGEST_LIFE` and `ITEM_USE` read playerstat fields that this build never
fills, so they always grade as zero. Avoid them for now.

The three kill-streak tags count different things. `MAX_SIMUL_KILLS` and
`MULTIKILLS` both come from the two-second kill window: the first is the largest
single streak in the match, so it can never pass 4, and the second adds up every
kill that extended a streak, so a four kill spree is worth 3 and several sprees add
together. `LONGEST_SPREE` ignores the window entirely and counts the kills of one
life, from spawn to respawn, so it is the tag for surviving as much as for shooting
fast; a team is graded on its best single life, not on every life added together.
A player who never chains a kill has 0 of the first two but still has 1 spree per
life it killed in. `AVG_LONGEST_SPREE` grades the same field the other way: the
humans' best lives summed and divided by the human count, as a decimal like
`KD_RATIO` (a two-human team with a 4-kill life and a 2-kill life grades 3), so
one carrying life cannot carry the medal alone. Simulants and open seats stay
out of the mean, as everywhere else on team 0.

## Simulants

8 to 16 rows; the row number is the sim slot. Slots 9-16 live in Plus-only
arrays, so the ROM-resident config stays at 8 sims. The four difficulties are
one comma-separated cell in 1p/2p/3p/4p order.

```
| # | Type | Head | Body | Team | Difficulties (1p/2p/3p/4p) | Bot name |
| 1 | `BOTTYPE_TURTLE` | `MPHEAD_GRANT` | `MPBODY_CARRINGTON` | `MPTEAM_1` | `Normal, Normal, Hard, Hard` | TurtleSim:1 |
```

`MPBODY_BUILTIN_SKEDAR` is the bundled PD Plus Skedar body, the one Close
Encounters' infected wear. It is a sentinel, not a slot: the Skedar is
appended to the body list after Agent 4 (its place moves with what else is
listed), and the preset resolves to it when the config is applied. It
carries its own head, so the Head column is ignored for sims in that body.
Without the bundled character content those sims take the stock Pelagic
Guard.

### Behaviour types (Type column)

| Identifier | Behaviour |
|---|---|
| `BOTTYPE_GENERAL` | standard AI |
| `BOTTYPE_PEACE` | collects weapons, won't engage |
| `BOTTYPE_SHIELD` | prioritises getting a full shield |
| `BOTTYPE_ROCKET` | prefers explosives |
| `BOTTYPE_KAZE` | closes distance, never backs off |
| `BOTTYPE_FIST` | fists only |
| `BOTTYPE_PREY` | hunts freshly spawned, weak or poorly armed players |
| `BOTTYPE_COWARD` | runs away, attacks only with a better weapon |
| `BOTTYPE_JUDGE` | targets the current leader |
| `BOTTYPE_FEUD` | fixes on one player for the whole match |
| `BOTTYPE_SPEED` | moves faster |
| `BOTTYPE_TURTLE` | slower, carries a double-strength shield |
| `BOTTYPE_VENGE` | targets whoever last killed it |

The bot-name cell is just a label, so change it to match the type. Any feature
unlock a type needs is granted automatically by the challenge config. Names are
limited to 14 characters: the field they are stored in is 15 bytes including
the trailing newline, so a longer name would run into the next entry.

### Difficulty values (Difficulties column)

`Meat`, `Casual`, `Easy`, `Novice`, `Normal`, `Intermediate`, `Hard`, `Elite`,
`Perfect`, `Dark`, or `Off` (absent at that tier), in menu order. The importer
maps these to `BOTDIFF_*`.

## Description panel

Do not type bonuses into the `Description` field. The importer generates one
complete description per tier from the template values, and a row of tabs
labelled `1p / 2p / 3p / 4p+` on the selection screen picks which is shown.
Only the bonus lines change; the description stays fixed:

```
A challenge against normal simulants using standard weaponry.

Bonus - Finish Time
Bronze - Win
Silver - 120s
Gold - 90s
Perfect - 75s
```

Times get an `s` suffix, ACCURACY a `%`, KD_RATIO and AVG_LONGEST_SPREE a plain decimal, other tags a plain integer.
`NONE` adds no bonus lines. The tabs are a preview; the tier actually applied
is the real player count at match start.

## End-game panels

On the Challenge Completed / Failed / Cheated screens, a result line shows the
bonus requirement and the team's achieved value for it. It only appears for
converted Plus challenges that actually set a requirement. A finished challenge
names the star the thresholds give (Bronze, Silver, Gold or Perfect); an ended or
abandoned one says `Unfinished`, and a run with cheats active says `Not awarded`,
because only a finished challenge stores a medal. The thresholds are still graded
either way, so the value shown is the real one. When a star is earned the line is
tinted with that tier's colour, matching the star in the challenge list; the
palette's alternative label colour cannot be used, because the success dialog sets
it fully transparent.

A second end-game panel, reached by swiping after Player Ranking, shows the
hidden per-player stats in two columns of seven: accuracy, K/D ratio, headshots,
back shots, longest life, fastest two kills, multi-kills, max multi-kills, longest
spree, distance, damage taken and dealt, objective time and cloak time.
Rows are small-font labels whose text comes from the item's `param`, so a row is
one `EXTSTAT_ROW(n)` line and no drawing code. Swipe navigation reaches it in every multiplayer
mode. The player is chosen with the same dropdown the standard stats panel uses,
and the panel shares that choice with the standard panel. Fastest two kills shows
`-` until the player gets two kills in a row, as the stat is otherwise unused.

## Checks

Stars are kept in `challengeplus.bin` beside the other save files, one block
per agent so two players using different agent saves on one computer do not
share progress. A missing file starts blank. On an N64 build there is no side
file and Plus stars do not survive a reload.

The online lobby's Challenge picker uses the same layout as the offline list:
four player-count tabs above a description panel tall enough for every bonus
line, with the highlighted row setting which challenge the panel describes.

`tools/ci/challengesplusmedals.sh` verifies all 30 templates parse, the
generated C matches them, and the runtime wiring is intact.
