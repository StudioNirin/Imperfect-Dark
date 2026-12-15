# Challenge+ 7

> Source config: `MPCONFIG_CHALLENGE+07` (index `0x14` in `g_MpConfigs`). Edit this file to change this Challenges+ entry; the standard Challenge 7 is unaffected.

## Identity

- **Display name**: Spartan KOTH 1 (generated; no separate language string)
- **Config index**: `MPCONFIG_CHALLENGE+07`
- **Arena**: `STAGE_MP_WAREHOUSE`
- **Scenario**: `MPSCENARIO_KINGOFTHEHILL`
- **Description**:
    Take control of the hill against a team of advanced simulants in the Warehouse. All weapons kill with only one hit.

## Rules / limits

| Field | Stored value | Shown in game |
|-------|--------------|---------------|
| Time limit | 9 | 10 minutes |
| Start armed | First | - |
| Akimbo | off | - |
| Music | Halo - Reach Overture | - |
| Score limit (1p/2p/3p/4p) | `4, 9, 11, 14` | shown = value + 1 (400 = none) |
| Options | `MPOPTION_SPARTANSHIELD | MPOPTION_TEAMSENABLED | MPOPTION_KOH_HILLONRADAR | MPOPTION_KOH_MOBILEHILL` | see MPOPTION_* in constants.h |
| chrslots (sim bits) | `0` | filled from difficulty table at match start |

## Bonus requirement

| Field | Value |
|-------|-------|
| bonus_requirement | `KD_RATIO` |
| silver (1p/2p/3p/4p) | `1.5, 1.5, 1.5, 1.5` |
| gold (1p/2p/3p/4p) | `2, 2, 2, 2` |
| perfect (1p/2p/3p/4p) | `3, 3, 3, 3` |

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
| 2 | `MPWEAPON_PLASMAPISTOL` |
| 3 | `MPWEAPON_AR34` |
| 4 | `MPWEAPON_SHOTGUN` |
| 5 | `MPWEAPON_DMR392` |
| 6 | `MPWEAPON_AM99` |

## Simulants

Difficulty per human-player count, one comma-separated cell per sim (1p/2p/3p/4p). **Off** = simulant absent at that tier; the star you earn is the same player count, so more stars = more/harder sims. Up to 16 sims may be listed; the row number is the sim slot.

| # | Type | Head | Body | Team | Difficulties (1p/2p/3p/4p) | Bot name |
|---|------|------|------|------|--------------------------|----------|
| 1 | `BOTTYPE_SPARTAN` | `MPHEAD_XBLA_AGENT4` | `MPBODY_XBLA_AGENT4` | `MPTEAM_1` | `Normal, Normal, Normal, Normal` | Spartan:1 |
| 2 | `BOTTYPE_SPARTAN` | `MPHEAD_XBLA_AGENT4` | `MPBODY_XBLA_AGENT4` | `MPTEAM_1` | `Normal, Normal, Normal, Normal` | Spartan:2 |
| 3 | `BOTTYPE_SPARTAN` | `MPHEAD_XBLA_AGENT4` | `MPBODY_XBLA_AGENT4` | `MPTEAM_1` | `Off, Normal, Normal, Normal` | Spartan:3 |
| 4 | `BOTTYPE_SPARTAN` | `MPHEAD_XBLA_AGENT4` | `MPBODY_XBLA_AGENT4` | `MPTEAM_1` | `Off, Off, Normal, Normal` | Spartan:4 |
| 5 | `BOTTYPE_SPARTAN` | `MPHEAD_XBLA_AGENT4` | `MPBODY_XBLA_AGENT4` | `MPTEAM_1` | `Off, Off, Off, Intermediate` | Spartan:5 |
| 6 | `BOTTYPE_SPARTAN` | `MPHEAD_XBLA_AGENT4` | `MPBODY_XBLA_AGENT4` | `MPTEAM_1` | `Off, Off, Off, Off` | Spartan:6 |
| 7 | `BOTTYPE_SPARTAN` | `MPHEAD_XBLA_AGENT4` | `MPBODY_XBLA_AGENT4` | `MPTEAM_1` | `Off, Off, Off, Off` | Spartan:7 |
| 8 | `BOTTYPE_SPARTAN` | `MPHEAD_XBLA_AGENT4` | `MPBODY_XBLA_AGENT4` | `MPTEAM_1` | `Off, Off, Off, Off` | Spartan:8 |

## Goals / how it is won

- Hold the hill for the hill-time to score.
- A challenge completes for the host when no player aborted and team 0 is top of the ranking; cheats used invalidate the completion.
- Completion ticks the record for the number of human players in the match (1-4 stars), independent of the standard challenge record.

## Editing notes

- All values are C identifiers from `src/include/constants.h`; keep them verbatim.
- Keep 8 to 16 simulant rows, each with exactly 4 difficulties in the one cell.
- The `bonus_requirement`, `silver`, `gold` and `perfect` fields drive the Challenge+ medal stars. After editing, regenerate `mpconfigsplus.c` / `mpstringsplus.c` from these files.
