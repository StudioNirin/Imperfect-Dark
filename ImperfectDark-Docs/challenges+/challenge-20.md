# Challenge+ 20

> Source config: `MPCONFIG_CHALLENGE20` (index `0x21` in `g_MpConfigs`). Edit this file to change this Challenges+ entry; the standard Challenge 20 is unaffected.

## Identity

- **Display name**: Challenge+ 20 (generated; no separate language string)
- **Config index**: `MPCONFIG_CHALLENGE20`
- **Arena**: `STAGE_MP_SEWERS`
- **Scenario**: `MPSCENARIO_COMBAT`
- **Description**:
    One-hit kill combat with a twist - protect the weaker simulants on your team. Pistols and shields.

## Rules / limits

| Field | Stored value | Shown in game |
|-------|--------------|---------------|
| Time limit | 9 | 10 minutes |
| Start armed | none | First/Fiesta/Loadout |
| Akimbo | off | - |
| Lives/Rounds | `15, 15, 15, 15` | attrition pool / counterstrike rounds |
| Music | default | - |
| Score limit (1p/2p/3p/4p) | `9, 19, 24, 29` | shown = value + 1 (400 = none) |
| Options | `MPOPTION_ONEHITKILLS | MPOPTION_TEAMSENABLED` | see MPOPTION_* in constants.h |
| chrslots (sim bits) | `0` | filled from difficulty table at match start |

## Bonus requirement

| Field | Value |
|-------|-------|
| bonus_requirement | `NONE` |
| silver (1p/2p/3p/4p) | `0, 0, 0, 0` |
| gold (1p/2p/3p/4p) | `0, 0, 0, 0` |
| perfect (1p/2p/3p/4p) | `0, 0, 0, 0` |

Valid `bonus_requirement` tags (all 18, no others):
`NONE`, `HEADSHOTS`, `ACCURACY`, `KILLS`, `DEATHS`, `KD_RATIO`, `FASTEST_2KILLS`,
`LONGEST_LIFE`, `MAX_SIMUL_KILLS`, `MULTIKILLS`, `LONGEST_SPREE`, `AVG_LONGEST_SPREE`, `TOKEN_HELD_TIME`,
`BACKSHOTS`, `DISTANCE`, `DAM_RECEIVED`, `ITEM_USE`, `FINISH_TIME`.

Each tag maps to a `CHALBONUS_*` enum in `src/include/game/challenge.h`. See
`setup-guide.md` for each tag's team stat, whether a higher or lower
value wins, and its value format. `NONE` means bronze only. Values are integers, except `KD_RATIO` and `AVG_LONGEST_SPREE` thresholds which are decimals like `1.5`;
`ACCURACY` is a percent and can exceed 100 when one shot hits several people; times and durations are seconds. Silver and gold
are the thresholds for the chosen requirement, one per player-count star (1p/2p/3p/4p); a single value is copied to all four. Bronze is always a win and needs no value; perfect is the hardest tier and earns a purple star. The selection screen's 1p/2p/3p/4p+ tabs show each tier's values in the description panel, which otherwise stays the same. `LONGEST_LIFE` and `ITEM_USE`
read playerstat fields that this build never fills, so avoid them for now.

## Weapons (fixed six-slot loadout)

| Slot | Weapon |
|------|--------|
| 1 | `MPWEAPON_MAULER` |
| 2 | `MPWEAPON_FALCON2` |
| 3 | `MPWEAPON_MAGSEC4` |
| 4 | `MPWEAPON_DY357MAGNUM` |
| 5 | `MPWEAPON_SHIELD` |
| 6 | `MPWEAPON_DISABLED` |

## Simulants

Difficulty per human-player count, one comma-separated cell per sim (1p/2p/3p/4p). **Off** = simulant absent at that tier; the star you earn is the same player count, so more stars = more/harder sims. Up to 16 sims may be listed; the row number is the sim slot.

| # | Type | Head | Body | Team | Difficulties (1p/2p/3p/4p) | Bot name |
|---|------|------|------|------|--------------------------|----------|
| 1 | `BOTTYPE_GENERAL` | `MPHEAD_GRANT` | `MPBODY_PILOTAF1` | `MPTEAM_1` | `Hard, Perfect, Perfect, Perfect` | PilotSim:1 |
| 2 | `BOTTYPE_GENERAL` | `MPHEAD_PENNY` | `MPBODY_PILOTAF1` | `MPTEAM_1` | `Off, Hard, Hard, Perfect` | PilotSim:2 |
| 3 | `BOTTYPE_GENERAL` | `MPHEAD_VD` | `MPBODY_STEWARDESS` | `MPTEAM_0` | `Off, Off, Off, Off` | AirSim:6 |
| 4 | `BOTTYPE_GENERAL` | `MPHEAD_DAVEC` | `MPBODY_STEWARD` | `MPTEAM_0` | `Off, Off, Off, Off` | AirSim:5 |
| 5 | `BOTTYPE_GENERAL` | `MPHEAD_KEITH` | `MPBODY_STEWARD` | `MPTEAM_0` | `Off, Off, Off, Off` | AirSim:4 |
| 6 | `BOTTYPE_GENERAL` | `MPHEAD_VD` | `MPBODY_STEWARDESS` | `MPTEAM_0` | `Off, Off, Off, Normal` | AirSim:3 |
| 7 | `BOTTYPE_GENERAL` | `MPHEAD_STEVEM` | `MPBODY_STEWARD` | `MPTEAM_0` | `Off, Normal, Normal, Normal` | AirSim:2 |
| 8 | `BOTTYPE_GENERAL` | `MPHEAD_VD` | `MPBODY_STEWARDESS` | `MPTEAM_0` | `Normal, Normal, Normal, Normal` | AirSim:1 |
| 9 | `BOTTYPE_GENERAL` | `MPHEAD_KEITH` | `MPBODY_STEWARD` | `MPTEAM_0` | `Off, Off, Off, Easy` |  |
| 10 | `BOTTYPE_GENERAL` | `MPHEAD_VD` | `MPBODY_STEWARDESS` | `MPTEAM_0` | `Off, Off, Easy, Easy` |  |
| 11 | `BOTTYPE_GENERAL` | `MPHEAD_STEVEM` | `MPBODY_STEWARD` | `MPTEAM_0` | `Off, Normal, Easy, Easy` |  |
| 12 | `BOTTYPE_GENERAL` | `MPHEAD_VD` | `MPBODY_STEWARDESS` | `MPTEAM_0` | `Normal, Normal, Easy, Easy` |  |

## Goals / how it is won

- Reach the score limit (most kills). Win when team 0 finishes on top.
- A challenge completes for the host when no player aborted and team 0 is top of the ranking; cheats used invalidate the completion.
- Completion ticks the record for the number of human players in the match (1-4 stars), independent of the standard challenge record.

## Editing notes

- All values are C identifiers from `src/include/constants.h`; keep them verbatim.
- Keep 8 to 16 simulant rows, each with exactly 4 difficulties in the one cell.
- For a Gun Game challenge (`Scenario: MPSCENARIO_GUNGAME`), add a `Gun Game ladder` row to the table above: the name of a ladder in the ladders' list - the built-in presets `Gun Game` (the full ladder) and `Pistol Game`, or a ladder saved in the Gun Game ladder editor, 1-17 chars. The host resolves it at match start and RULES carries it to clients; an absent row leaves the live ladder as it stands. See `setup-guide.md`.
- The `bonus_requirement`, `silver`, `gold` and `perfect` fields drive the Challenge+ medal stars. After editing, regenerate `mpconfigsplus.c` / `mpstringsplus.c` from these files.
