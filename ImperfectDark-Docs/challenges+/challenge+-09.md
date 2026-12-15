# Challenge+ 9

> Source config: `MPCONFIG_CHALLENGE+09` (index `0x16` in `g_MpConfigs`). Edit this file to change this Challenges+ entry; the standard Challenge 9 is unaffected.

## Identity

- **Display name**: Bullet Time 1 (generated; no separate language string)
- **Config index**: `MPCONFIG_CHALLENGE+09`
- **Arena**: `STAGE_MP_GRID`
- **Scenario**: `MPSCENARIO_COMBAT`
- **Description**:
    Combat a team of simulants in the Grid with standard weapons. Graded on finish time.

## Rules / limits

| Field | Stored value | Shown in game |
|-------|--------------|---------------|
| Time limit | 3 | 4 minutes |
| Start armed | none | - |
| Akimbo | off | - |
| Music | Matrix - Clubbed | - |
| Score limit (1p/2p/3p/4p) | `14, 19, 24, 29` | shown = value + 1 (400 = none) |
| Options | `MPOPTION_TEAMSENABLED` | see MPOPTION_* in constants.h |
| chrslots (sim bits) | `0` | filled from difficulty table at match start |

## Bonus requirement

| Field | Value |
|-------|-------|
| bonus_requirement | `FINISH_TIME` |
| silver (1p/2p/3p/4p) | `180, 180, 180, 180` |
| gold (1p/2p/3p/4p) | `120, 120, 120, 120` |
| perfect (1p/2p/3p/4p) | `90, 90, 90, 90` |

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

| Slot | Weapon |
|------|--------|
| 1 | `MPWEAPON_MAGSEC4` |
| 2 | `MPWEAPON_CMP150` |
| 3 | `MPWEAPON_AR34` |
| 4 | `MPWEAPON_SHOTGUN` |
| 5 | `MPWEAPON_COMBATBOOST` |
| 6 | `MPWEAPON_DISABLED` |

## Simulants

Difficulty per human-player count, one comma-separated cell per sim (1p/2p/3p/4p). **Off** = simulant absent at that tier; the star you earn is the same player count, so more stars = more/harder sims. Up to 16 sims may be listed; the row number is the sim slot.

| # | Type | Head | Body | Team | Difficulties (1p/2p/3p/4p) | Bot name |
|---|------|------|------|------|--------------------------|----------|
| 1 | `BOTTYPE_GENERAL` | `MPHEAD_PEER_S` | `MPBODY_CARREVENINGSUIT` | `MPTEAM_1` | `Normal, Normal, Normal, Normal` | Smith:1 |
| 2 | `BOTTYPE_GENERAL` | `MPHEAD_PEER_S` | `MPBODY_CARREVENINGSUIT` | `MPTEAM_1` | `Novice, Novice, Novice, Novice` | Smith:2 |
| 3 | `BOTTYPE_GENERAL` | `MPHEAD_PEER_S` | `MPBODY_CARREVENINGSUIT` | `MPTEAM_1` | `Off, Novice, Novice, Novice` | Smith:3 |
| 4 | `BOTTYPE_GENERAL` | `MPHEAD_PEER_S` | `MPBODY_CARREVENINGSUIT` | `MPTEAM_1` | `Off, Off, Normal, Normal` | Smith:4 |
| 5 | `BOTTYPE_GENERAL` | `MPHEAD_PEER_S` | `MPBODY_CARREVENINGSUIT` | `MPTEAM_1` | `Off, Off, Off, Novice` | Smith:5 |
| 6 | `BOTTYPE_GENERAL` | `MPHEAD_PEER_S` | `MPBODY_CARREVENINGSUIT` | `MPTEAM_1` | `Off, Off, Off, Off` | NSASim:5 |
| 7 | `BOTTYPE_GENERAL` | `MPHEAD_PEER_S` | `MPBODY_CARREVENINGSUIT` | `MPTEAM_1` | `Off, Off, Off, Off` | NSASim:6 |
| 8 | `BOTTYPE_GENERAL` | `MPHEAD_PEER_S` | `MPBODY_CARREVENINGSUIT` | `MPTEAM_1` | `Off, Off, Off, Off` | NSASim:7 |

## Goals / how it is won

- First team to the score limit wins; at the time limit, most kills wins.
- A challenge completes for the host when no player aborted and team 0 is top of the ranking; cheats used invalidate the completion.
- Completion ticks the record for the number of human players in the match (1-4 stars), independent of the standard challenge record.

## Editing notes

- Music can name a file tune by its manifest title (assets/music/music.txt);
  a machine without that tune falls back to its own selection.
- All values are C identifiers from `src/include/constants.h`; keep them verbatim.
- Keep 8 to 16 simulant rows, each with exactly 4 difficulties in the one cell.
- The `bonus_requirement`, `silver`, `gold` and `perfect` fields drive the Challenge+ medal stars. After editing, regenerate `mpconfigsplus.c` / `mpstringsplus.c` from these files.
