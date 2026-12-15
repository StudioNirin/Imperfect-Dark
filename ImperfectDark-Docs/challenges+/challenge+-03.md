# Challenge+ 3

> Source config: `MPCONFIG_CHALLENGE+03` (index `0x10` in `g_MpConfigs`). Edit this file to change this Challenges+ entry; the standard Challenge 3 is unaffected.

## Identity

- **Display name**: Slaughter 1 (generated; no separate language string)
- **Config index**: `MPCONFIG_CHALLENGE+03`
- **Arena**: `STAGE_MP_PIPES`
- **Scenario**: `MPSCENARIO_COMBAT`
- **Description**:
    Fight a team of Skedar simulants in the Pipes with mixed weapons. Graded on kills.

## Rules / limits

| Field                     | Stored value            | Shown in game                               |
|---------------------------|-------------------------|---------------------------------------------|
| Time limit                | 2                       | 3 minutes                                   |
| Start armed               | FIRST                    |                                          |
| Akimbo | off | - |
| Music | Duel Fates Piano | - |
| Score limit (1p/2p/3p/4p) | `400, 400, 400, 400`         | shown = value + 1 (400 = none)              |
| Options                   | `MPOPTION_TEAMSENABLED` | see MPOPTION* in constants.h              |
| chrslots (sim bits)       | `0`                     | filled from difficulty table at match start |

## Bonus requirement

| Field                 | Value        |
|-----------------------|--------------|
| bonus_requirement     | `KILLS`       |
| silver (1p/2p/3p/4p)  | `15, 20, 25, 30` |
| gold (1p/2p/3p/4p)    | `20, 25, 30, 35` |
| perfect (1p/2p/3p/4p) | `25, 30, 35, 40` |

Valid `bonus_requirement` tags (all 17, no others):
`NONE`, `HEADSHOTS`, `ACCURACY`, `KILLS`, `DEATHS`, `KD_RATIO`, `FASTEST_2KILLS`,
`LONGEST_LIFE`, `MAX_SIMUL_KILLS`, `MULTIKILLS`, `LONGEST_SPREE`, `TOKEN_HELD_TIME`,
`BACKSHOTS`, `DISTANCE`, `DAM_RECEIVED`, `ITEM_USE`, `FINISH_TIME`.

Each tag maps to a `CHALBONUS_*` enum in `src/include/game/challenge.h`. See
`setup-guide.md` for each tag's team stat, whether a higher or lower
value wins, and its value format. `NONE` means bronze only. Values are integers, except `KD_RATIO` thresholds which are decimals like `1.5`;
`ACCURACY` is a percent and can exceed 100 when one shot hits several people; times and durations are seconds. Silver and gold
are the thresholds for the chosen requirement, one per player-count star (1p/2p/3p/4p); a single value is copied to all four. Bronze is always a win and needs no value; perfect is the hardest tier and earns a purple star. The selection screen's 1p/2p/3p/4p+ tabs show each tier's values in the description panel, which otherwise stays the same. `LONGEST_LIFE` and `ITEM_USE`
read playerstat fields that this build never fills, so avoid them for now.

## Weapons (fixed six-slot loadout)

| Slot | Weapon               |
|------|----------------------|
| 1    | `MPWEAPON_DBSHOTGUN`   |
| 2    | `MPWEAPON_AR34`    |
| 3    | `MPWEAPON_DY357MAGNUM` |
| 4    | `MPWEAPON_SHOTGUN`    |
| 5    | `MPWEAPON_ROCKETLAUNCHER`      |
| 6    | `MPWEAPON_SUPERDRAGON`  |

## Simulants

Difficulty per human-player count, one comma-separated cell per sim (1p/2p/3p/4p). **Off** = simulant absent at that tier; the star you earn is the same player count, so more stars = more/harder sims. Up to 16 sims may be listed; the row number is the sim slot.

| # | Type              | Head             | Body               | Team       | Difficulties (1p/2p/3p/4p) | Bot name  |
|---|-------------------|------------------|--------------------|------------|----------------------------|-----------|
| 1 | `BOTTYPE_GENERAL` | `MPHEAD_DARK_COMBAT` | `MPBODY_BUILTIN_SKEDAR` | `MPTEAM_1` | `Novice, Novice, Novice, Novice`   | Demon:1 |
| 2 | `BOTTYPE_GENERAL` | `MPHEAD_DARK_COMBAT`      | `MPBODY_BUILTIN_SKEDAR` | `MPTEAM_1` | `Easy, Easy, Easy, Easy`   | Demon:2 |
| 3 | `BOTTYPE_GENERAL` | `MPHEAD_DARK_COMBAT`   | `MPBODY_BUILTIN_SKEDAR` | `MPTEAM_1` | `Easy, Easy, Easy, Easy`     | Demon:3 |
| 4 | `BOTTYPE_GENERAL` | `MPHEAD_DARK_COMBAT`      | `MPBODY_BUILTIN_SKEDAR` | `MPTEAM_1` | `Easy, Novice, Novice, Novice`      | Demon:4 |
| 5 | `BOTTYPE_GENERAL` | `MPHEAD_DARK_COMBAT`    | `MPBODY_BUILTIN_SKEDAR` | `MPTEAM_1` | `Off, Easy, Easy, Easy`       | Demon:5 |
| 6 | `BOTTYPE_GENERAL` | `MPHEAD_DARK_COMBAT`      | `MPBODY_BUILTIN_SKEDAR` | `MPTEAM_1` | `Off, Off, Easy, Novice`       | Demon:6 |
| 7 | `BOTTYPE_GENERAL` | `MPHEAD_DARK_COMBAT`   | `MPBODY_BUILTIN_SKEDAR` | `MPTEAM_1` | `Off, Off, Off, Easy`       | Demon:7 |
| 8 | `BOTTYPE_GENERAL` | `MPHEAD_DARK_COMBAT`      | `MPBODY_BUILTIN_SKEDAR` | `MPTEAM_1` | `Off, Off, Off, Off`       | Demon:8 |

## Goals / how it is won

- Most kills wins: finish on top of the ranking when the time limit runs out.
- A challenge completes for the host when no player aborted and team 0 is top of the ranking; cheats used invalidate the completion.
- Completion ticks the record for the number of human players in the match (1-4 stars), independent of the standard challenge record.

## Editing notes

- The Skedar sims use the bundled PD Plus body (the one Close Encounters' infected wear), which carries its own head; the MPHEAD column is ignored for them.
- With the PD Plus character content missing, that body slot is the stock Pelagic Guard.
- All values are C identifiers from `src/include/constants.h`; keep them verbatim.
- Keep 8 to 16 simulant rows, each with exactly 4 difficulties in the one cell.
- The `bonus_requirement`, `silver`, `gold` and `perfect` fields drive the Challenge+ medal stars. After editing, regenerate `mpconfigsplus.c` / `mpstringsplus.c` from these files.
