# Challenge+ 8

> Source config: `MPCONFIG_CHALLENGE08` (index `0x15` in `g_MpConfigs`). Edit this file to change this Challenges+ entry; the standard Challenge 8 is unaffected.

## Identity

- **Display name**: 8. Capture Flag 1 (generated; no separate language string)
- **Config index**: `MPCONFIG_CHALLENGE08`
- **Arena**: `STAGE_MP_SKEDAR`
- **Scenario**: `MPSCENARIO_CAPTURETHECASE`
- **Description**:
    Capture the enemy's flag while defending your own. Killing the flag carrier means the flag returns to the base.

## Rules / limits

| Field | Stored value | Shown in game |
|-------|--------------|---------------|
| Time limit | 6 | 7 minutes |
| Start armed | none | - |
| Akimbo | on | - |
| Music | default | - |
| Score limit (1p/2p/3p/4p) | `8, 8, 8, 8` | shown = value + 1 (400 = none) |
| Options | `MPOPTION_TEAMSENABLED | MPOPTION_CTC_SHOWONRADAR` | see MPOPTION_* in constants.h |
| chrslots (sim bits) | `0` | filled from difficulty table at match start |

## Bonus requirement

| Field | Value |
|-------|-------|
| bonus_requirement | `KILLS` |
| silver (1p/2p/3p/4p) | `10, 10, 10, 10` |
| gold (1p/2p/3p/4p) | `15, 15, 15, 15` |
| perfect (1p/2p/3p/4p) | `20, 20, 20, 20` |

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
| 2 | `MPWEAPON_K7AVENGER` |
| 3 | `MPWEAPON_SHOTGUN` |
| 4 | `MPWEAPON_DMR392` |
| 5 | `MPWEAPON_HUNTINGRIFLE` |
| 6 | `MPWEAPON_DISABLED` |

## Simulants

Difficulty per human-player count, one comma-separated cell per sim (1p/2p/3p/4p). **Off** = simulant absent at that tier; the star you earn is the same player count, so more stars = more/harder sims. Up to 16 sims may be listed; the row number is the sim slot.

| # | Type | Head | Body | Team | Difficulties (1p/2p/3p/4p) | Bot name |
|---|------|------|------|------|--------------------------|----------|
| 1 | `BOTTYPE_OBJECTIVE` | `MPHEAD_DDSNIPER` | `MPBODY_DDSNIPER` | `MPTEAM_1` | `Hard, Hard, Hard, Hard` | FlagSim:1 |
| 2 | `BOTTYPE_OBJECTIVE` | `MPHEAD_DDSNIPER` | `MPBODY_DDSNIPER` | `MPTEAM_1` | `Normal, Normal, Normal, Normal` | FlagSim:2 |
| 3 | `BOTTYPE_OBJECTIVE` | `MPHEAD_DDSNIPER` | `MPBODY_DDSNIPER` | `MPTEAM_1` | `Off, Intermediate, Intermediate, Intermediate` | FlagSim:3 |
| 4 | `BOTTYPE_OBJECTIVE` | `MPHEAD_DDSNIPER` | `MPBODY_DDSNIPER` | `MPTEAM_1` | `Off, Intermediate, Intermediate, Intermediate` | FlagSim:4 |
| 5 | `BOTTYPE_OBJECTIVE` | `MPHEAD_DDSNIPER` | `MPBODY_DDSNIPER` | `MPTEAM_1` | `Off, Off, Normal, Normal` | FlagSim:5 |
| 6 | `BOTTYPE_OBJECTIVE` | `MPHEAD_DDSNIPER` | `MPBODY_DDSNIPER` | `MPTEAM_1` | `Off, Off, Intermediate, Intermediate` | FlagSim:6 |
| 7 | `BOTTYPE_OBJECTIVE` | `MPHEAD_DDSNIPER` | `MPBODY_DDSNIPER` | `MPTEAM_1` | `Off, Off, Off, Hard` | FlagSim:7 |
| 8 | `BOTTYPE_OBJECTIVE` | `MPHEAD_DDSNIPER` | `MPBODY_DDSNIPER` | `MPTEAM_1` | `Off, Off, Off, Off` | FlagSim:8 |

## Goals / how it is won

- Capture the case and carry it to your spawn point.
- A challenge completes for the host when no player aborted and team 0 is top of the ranking; cheats used invalidate the completion.
- Completion ticks the record for the number of human players in the match (1-4 stars), independent of the standard challenge record.

## Editing notes

- All values are C identifiers from `src/include/constants.h`; keep them verbatim.
- Keep 8 to 16 simulant rows, each with exactly 4 difficulties in the one cell.
- The `bonus_requirement`, `silver`, `gold` and `perfect` fields drive the Challenge+ medal stars. After editing, regenerate `mpconfigsplus.c` / `mpstringsplus.c` from these files.
