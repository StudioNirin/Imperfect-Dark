# Challenge+ 4

> Source config: `MPCONFIG_CHALLENGE+04` (index `0x11` in `g_MpConfigs`). Edit this file to change this Challenges+ entry; the standard Challenge 4 is unaffected.

## Identity

- **Display name**: Instagib 1 (generated; no separate language string)
- **Config index**: `MPCONFIG_CHALLENGE+04`
- **Arena**: `STAGE_MP_SKEDAR`
- **Scenario**: `MPSCENARIO_INSTAGIB`
- **Description**:
    An Instagib challenge against a team of simulants. Moonrailers only - one hit kills.

## Rules / limits

| Field | Stored value | Shown in game |
|-------|--------------|---------------|
| Time limit | 9 | 10 minutes |
| Start armed | none | - |
| Akimbo | off | - |
| Music | default | - |
| Score limit (1p/2p/3p/4p) | `10, 16, 22, 30` | shown = value + 1 (400 = none) |
| Options | `MPOPTION_TEAMSENABLED` | see MPOPTION_* in constants.h |
| chrslots (sim bits) | `0` | filled from difficulty table at match start |

## Bonus requirement

| Field | Value |
|-------|-------|
| bonus_requirement | `KD_RATIO` |
| silver (1p/2p/3p/4p) | `1.5, 1.4, 1.3, 1.2` |
| gold (1p/2p/3p/4p) | `2, 1.8, 1.7, 1.6` |
| perfect (1p/2p/3p/4p) | `3, 2.8, 2.6, 2.4` |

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
| 1 | `MPWEAPON_DISABLED` |
| 2 | `MPWEAPON_DISABLED` |
| 3 | `MPWEAPON_DISABLED` |
| 4 | `MPWEAPON_DISABLED` |
| 5 | `MPWEAPON_DISABLED` |
| 6 | `MPWEAPON_DISABLED` |

## Simulants

Difficulty per human-player count, one comma-separated cell per sim (1p/2p/3p/4p). **Off** = simulant absent at that tier; the star you earn is the same player count, so more stars = more/harder sims. Up to 16 sims may be listed; the row number is the sim slot.

| # | Type | Head | Body | Team | Difficulties (1p/2p/3p/4p) | Bot name |
|---|------|------|------|------|--------------------------|----------|
| 1 | `BOTTYPE_GENERAL` | `MPHEAD_MARK2` | `MPBODY_CISOLDIER` | `MPTEAM_1` | `Normal, Normal, Normal, Normal` | CISim:1 |
| 2 | `BOTTYPE_GENERAL` | `MPHEAD_RUSS` | `MPBODY_CISOLDIER` | `MPTEAM_1` | `Novice, Novice, Novice, Novice` | CISim:2 |
| 3 | `BOTTYPE_GENERAL` | `MPHEAD_BRIAN` | `MPBODY_CISOLDIER` | `MPTEAM_1` | `Off, Novice, Novice, Novice` | CISim:3 |
| 4 | `BOTTYPE_GENERAL` | `MPHEAD_ROSS` | `MPBODY_CISOLDIER` | `MPTEAM_1` | `Off, Off, Novice, Novice` | CISim:4 |
| 5 | `BOTTYPE_GENERAL` | `MPHEAD_JAMIE` | `MPBODY_CISOLDIER` | `MPTEAM_1` | `Off, Off, Off, Normal` | CISim:5 |
| 6 | `BOTTYPE_GENERAL` | `MPHEAD_DUNCAN2` | `MPBODY_CISOLDIER` | `MPTEAM_1` | `Off, Off, Off, Off` | CISim:6 |
| 7 | `BOTTYPE_GENERAL` | `MPHEAD_CHRIST` | `MPBODY_CISOLDIER` | `MPTEAM_1` | `Off, Off, Off, Off` | CISim:7 |
| 8 | `BOTTYPE_GENERAL` | `MPHEAD_CHRIST` | `MPBODY_CISOLDIER` | `MPTEAM_1` | `Off, Off, Off, Off` | CISim:8 |

## Goals / how it is won

- First team to the score limit wins. One Moonrailer hit kills.
- A challenge completes for the host when no player aborted and team 0 is top of the ranking; cheats used invalidate the completion.
- Completion ticks the record for the number of human players in the match (1-4 stars), independent of the standard challenge record.

## Editing notes

- Instagib hands everyone a Moonrailer at spawn and clears the weapon
  slots, so Start armed has no effect here and the six slots above are
  placeholders.
- All values are C identifiers from `src/include/constants.h`; keep them verbatim.
- Keep 8 to 16 simulant rows, each with exactly 4 difficulties in the one cell.
- The `bonus_requirement`, `silver`, `gold` and `perfect` fields drive the Challenge+ medal stars. After editing, regenerate `mpconfigsplus.c` / `mpstringsplus.c` from these files.
