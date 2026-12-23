# Settings, defaults and presets

## Digest (moved from CLAUDE.md, 2026-09-30)

The entry CLAUDE.md carried for this, verbatim; the code is the long form.

- **Defaults and the Settings Preset** — `src/game/modoptions.c` and `g_ModPresets` in `port/src/optionsmenu.c`: since 2026-09-09 a fresh pd.ini is stock Perfect Dark with the fixes on and the additions off (and since 2026-09-13 Smooth Text and Thin Text Outlines - "Clean Text Outlines" until 2026-09-12, and still that in pd.ini and in the code - are off too, in the defaults and in the Vanilla and Ghost Trials presets, so the text is the ROM's), because a tester met a game that jumped, rolled, tilted and flew (F was the Spectator); the fork's old defaults are the "Dab's Settings" preset, and a preset is applied on selection and remembered by nothing - the dropdown reads Custom once any covered setting differs. The third person camera has its own preset and is not covered; a pd.ini written by an older build keeps every value it has, including F


- **The five defaults that moved on 2026-11-11, and what a default can reach** — [settings.md](CLAUDE-notes/settings.md): `PLAYER_EXT_CFG_DEFAULT` (`src/game/mplayer/mplayer.c`) is the one macro behind all four `Game.PlayerN.CrosshairHealth` rows, so a per-player default is one edit; `Game.Language` is looked up **by code** among the packs this build embedded and falls back to English (US) with a log line, so its default is `"en-GB"` and never an index - and it is one setting for the whole game, however per-player the page it sits on looks; `Mod.AkimboTriggers` **rewrites the pad's binds** (`inputApplyAkimboTriggers()`: Fire off the right trigger onto Left Shoulder, the D-pad becoming the two fire-mode buttons), which is why it belongs to a fresh install and not to a migration - since 2026-12-16 only when ticked in the menu, with the layout baked into the PC defaults and nothing applied at startup (see the update under the 2026-11-11 section below); the Settings Preset dropdown now reads **Custom** on a fresh install, because every preset forces akimbo off and `menuhandlerModPresetMatches()` insists on it; and `Mod.SettingsRevision` was deliberately **not** bumped, so the way to hand an existing install one of these is to delete that one key's line from its pd.ini rather than the file - the binds, `[Net] Name=` and `DirectRecent=`, all of `[Video]` and `Mod.XblaPackage=` live in that file too

- **A new `g_ModOptions` field, and the string that holds them all (2026-11-14)** — the section of that name: `Mod.StartArmedAkimbo` defaults **on**, because the pair is what an Akimbo install already handed out and a default that changes what a player sees mid-match is a different decision from a fresh install's defaults; and the enhancements blob (`MODENHANCE_EXTRA_*`, `MODENHANCE_SAVED_VERSION`) grows a field by appending it to the enum and chaining a second "one field short" clause in the read path, so no saved note is dropped - which matters because a dropped note leaves the settings at Vanilla.

## A setting that is on online and off offline (Mod.KillFeed, 2026-10-12)

The kill feed (`port/src/killfeed.c`) was wanted on in online matches by default and, by the rule above, off offline
unless chosen. One key does both: Mod.KillFeed -1 (the default, "Online Only" in Extended Options > Dab's Mod >
Display) is on while `g_NetMode != NETMODE_NONE`, 0 off and 1 on everywhere. It is a picture setting of each
machine's own, so it is in no netrules.c list. Vanilla and Ghost Trials carry -1, Dab's Settings 1. The
Enhancements On/Off note (`Mod.EnhancementsSaved`) is the preset's fields in order: a note written before a field
was added has one value fewer, and `modEnhancementsSetOn()` now puts the new field's default in its place rather
than dropping the note (`modEnhancementsCapture()` had also never captured Sit In Chairs; it does now).

## Five defaults changed for a fresh install (2026-11-11)

The table in `src/game/modoptions.c` holds the mod options' defaults; the rest
live with their subsystem. What is on now, and where:

| key | default lives at |
|---|---|
| `Game.Player1..4.CrosshairHealth` = `CROSSHAIR_HEALTH_ON_GREEN` | `PLAYER_EXT_CFG_DEFAULT`, `src/game/mplayer/mplayer.c` |
| `Game.Language` = `en-GB` | `g_LanguageSetting`, `port/src/langpack.c` |
| `Audio.MuteWhenUnfocused` = 1 | `muteUnfocused`, `port/src/audio.c` |
| `Mod.Akimbo` = `MODAKIMBO_EVERYONE`, `Mod.AkimboTriggers` = 1 | `g_ModOptions`, `src/game/modoptions.c` |
| `Mod.MapMods` = `"*"` | `mapModsSetting`, `port/src/mod.c` (the Stage Loader's "Use maps from every installed mod") |

Three things this touched that the code does not say.

**A per-player default is one edit.** `g_PlayerExtCfg[MAX_LOCAL_PLAYERS]` is
initialised from a single macro, so the four `Game.PlayerN.CrosshairHealth` rows
in pd.ini all come out of that line. The Extended Options > Game page has a
Player dropdown and most of its rows are per-player, but **Language is not one of
them** - the handler says so in its comment, and `struct extplayerconfig` has no
language field - so "English (UK) for players 1 to 4" is one global setting.

**A language default is a code, not an index.** `langpackInit()` resolves
`g_LanguageSetting` with `langpackIndexOfCode()` and, finding nothing, logs and
uses English rather than nothing. So the default is `"en-GB"` and survives a pack
list that reorders itself. `--lang` still wins, and the packs are generated from
`lang/` alone (`build/langpacks.c`, tools/langpack/build.py) - not per ROMID -
which is why the PAL and JPN builds need no guard for this.

**Akimbo Triggers is a binds change, not a checkbox.** Turning it on runs
`inputApplyAkimboTriggers()` (`port/src/input.c`), which takes Fire off the right
trigger, puts it on Left Shoulder, frees the D-pad's four directions and binds the
left-hand and right-hand fire modes to them. As a fresh install's default that is
the point; aimed at somebody's existing config it would be a surprise, which is
the second reason (after the one below) that this is not a migration.

**Update 2026-12-16: nothing rewrites binds at startup any more.** The templates
used to be re-applied in `main.c` on every start, so a button cleared or moved on
the Key Bindings pages came back. Now `inputSetDefaultKeyBinds()` bakes the layout
into the PC defaults when the option is on (Akimbo first, then the melee button,
the old startup order), the templates only run when the option is ticked in the
menu, and the akimbo bind rows moved off Imperfect Settings onto the Key Bindings
pages, where they are edited per player like every other row - the rows there
wear their akimbo names while the option is on (`menubindRowName()`), the aim
button is PD-Aim (`CK_RTRIG`, still also on Imperfect Settings beside ADS Aiming,
the renamed COD Style Aiming), and Fire Left carries its second job as
"Fire Left / ADS-Aim". A config written by the first build (D-pad up on the
radial menu's own key) is no longer mended at startup; resetting that player's
binds to the PC defaults is.

### Why nothing moved for anyone who already has a pd.ini

The game writes every registered key on exit, so an install that has run any
recent build has a line for all of these and reads those instead of the defaults.
`Mod.SettingsRevision` (`port/src/main.c`) is the mechanism for reaching those
installs, and it was deliberately left at 3.

So to give an existing install one of the new values, **delete that key's line**
and start once:

```sh
awk '!/^(MapMods|XblaMeshes|MuteWhenUnfocused|Akimbo|AkimboTriggers|Language|CrosshairHealth)=/' pd.ini > pd.new && mv pd.new pd.ini
```

Filter by key name and not by section - a written pd.ini carries five separate
`[Mod]` sections - and know that `CrosshairHealth` appears once per
`[Game.PlayerN]`, which is the whole point. Deleting the file works too and is
the wrong tool: `[Input.PlayerN.Binds]`, all of `[Video]`, `[Net]`'s `Name=` and
`DirectRecent=`, `ModDir=`, the chosen pack names and `Mod.XblaPackage=` (the
hand-set path to the Xbox 360 content) are in it as well. Progress is not: that is
`eeprom.bin`, beside it.

To see what a fresh install gets without touching an install at all, run once with
a scratch `--savedir` - it has no pd.ini *and* no eeprom, so nothing of anybody's
is involved - and read the pd.ini it writes.

### The Settings Preset now reads Custom on a fresh install

Every preset ends with "the ways of playing, off in every preset" and writes
`akimbo = MODAKIMBO_OFF` (`port/src/optionsmenu.c`), and
`menuhandlerModPresetMatches()` requires that value to name the preset. Akimbo on
by default therefore matches no preset, and the dropdown says Custom. That is the
honest answer rather than a bug: the config genuinely is not any preset's set. A
preset chosen still switches akimbo back off, which is the preset doing its job.


## A new `g_ModOptions` field, and the string that holds them all (2026-11-14)

Start Armed's pair became its own setting, `Mod.StartArmedAkimbo`
(`weapon-sets.md`, *Start Armed, one gun or two*). Two things about it are
settings decisions rather than feature work.

**Its default is on, which is against the fork's rule.** A fresh pd.ini is stock
Perfect Dark with the fixes on and the additions off, and Akimbo itself is on for
a fresh install (the 2026-11-11 list below) - so the pair is what an install
without a line for this key already did, and a default of off would have reached
into existing players' matches and handed them one gun instead of two. The rule
is about what a *new* install plays like; this key is not an addition the player
has to discover, it is a decision they already made by turning Akimbo on. The
`g_ModOptions` initialiser in `src/game/modoptions.c` is positional, so the new
line goes where the field is in the struct, not at the end.

**The enhancements blob is a second store nobody thinks of.** `port/src/optionsmenu.c`
saves the player's Mods settings as one string when enhancements are turned off
(everything goes Vanilla) and restores them when turned on. Its shape: every s32
of `struct modpreset` from `jumpheight` on, then the `MODENHANCE_EXTRA_*` fields,
as a versioned comma list. The read path drops a note whose version or field count
it does not recognise - *"saved settings unreadable ... left as they are"* - which
means a player's whole Mods page falls back to Vanilla, so adding a field is the
whole risk and it is not in the field's own code:

- Append the new member to the enum, **before `_COUNT` and last**. The extras sit
  at the end of `values[]`, so an old note is short by exactly that one field and
  the fix is one appended default rather than a `memmove`.
- Then chain a clause after the kill feed's, both asking
  `count == ARRAYCOUNT(values) - 1`: the kill-feed clause inserts its field and
  bumps `count`, so a note that predates both passes the first and then the
  second. `MODENHANCE_SAVED_VERSION` stays **2** - the version means "the shape
  of the list", and the clauses exist precisely to absorb shape changes without
  paying for them in lost settings.
- Do **not** grow `struct modpreset` instead. `MODENHANCE_PRESET_FIELDS` is
  arithmetic on that struct, so every field count in every saved note moves, the
  insert lands in the middle, and the migration has to know where each field went.

A default reaches only a pd.ini with no line for it (the rule the 2026-11-11
section spells out), so `Mod.SettingsRevision` was not bumped: nobody's existing
file has the key, so everybody without one gets the default, and nobody with one
is overruled.

## Imperfect Settings (added 2026-11-12)

`Extended Options` opens a page called **Imperfect Settings**, one row above
**Dab's Mod Options** in that same list (`port/src/optionsmenu.c`: a
`MENUITEMTYPE_SELECTABLE` row carrying `MENUITEMFLAG_SELECTABLE_OPENSDIALOG` and
`(void *)&g_ImperfectSettingsMenuDialog`). It is for settings this fork *replaces*
rather than adds, so ours are not found by scrolling Dab's list.

It is a page of the same kind as the rest: a `struct menudialogdef` with a
`MENUITEMTYPE_END`-terminated item table, and its `next` dialog pointer set to
`&g_ExtendedDabsModMenuDialog` - the chain head of Dab's pages ("the one Extended
Options opens" says so at its definition). So the page turn carries on from ours
into Dab's, and nothing else in the tree had to change: `g_ExtendedDabsModMenuDialog`
is referenced by exactly one menu row.

**Only two rows have moved over**: Sprint and Combat Roll. The migration is one row
at a time, when something else touches a setting. Reshuffling every table in
`optionsmenu.c` beside a gameplay change is how a bind row ended up naming the
wrong setting and crashed Windows on a fresh install (crash-reports.md, "The Mod
Options bind rows name their binds, not their places in a table").

Rows are *moved*, not copied: a handler must live in one page. Item text is
`MENUITEMFLAG_LITERAL_TEXT`, so there is no text-bank work and the rows are English
until the language packs are redone, which is how new copy already behaves.

The two defaults that came with the page are fresh-install defaults like entry 74's:
`sprint` on, `roll` `MODROLL_OFF` since 2026-12-13 (was `MODROLL_EVERYONE`; `modoptions.c`'s positional defaults list -
**at the end of it**, never inserted into the middle).

## A command holds several bindings, and the two pages that show them

`binds[player][contkey][INPUT_MAX_BINDS]` in `port/src/input.c`, four slots, and
pd.ini writes them one line comma-separated (`CK_0100=LEFT_SHIFT,
JOY1_LSTICK`). So a command bound on both devices is one line with two names, and
it has always been able to be: the Sprint default ships that way.

Nothing records which slot belongs to which device, and the slots take codes from
one space that is itself laid out by device - scancodes, then the mouse buttons
from `VK_MOUSE_BEGIN`, then each controller's from `VK_JOY_BEGIN` - so
`inputBindFamily()` is range arithmetic and `inputBindFamilySlot()` answers "the
slot that is already this device's, else the first empty one, else -1". Those two
are the whole split, they take the four slots as an array, and
`--test-bindfamilies` (`tools/ci/bindfamilytest.sh`) runs them over arrays built
in the test, so a player's bindings are nowhere near it.

The Key Bindings page became two: **Keyboard & Mouse Binds** and **Controller
Binds**, both listing every command from the same `menuBinds[]`, each row showing
only its own device's binding or `NONE`, and Delete on one page cannot strip the
other's. A row is a dropdown with **one** option rather than the four slots, and
the page picks the slot - which is what makes rebinding a pad button replace it,
binding the other device add to the same command, and nobody have to know what
"slot 3" means. `inputBindFamilySlot` returning -1 is said in the log rather than
worked around: all four slots being the other device's is a state the player has
to make room in, and quietly overwriting a binding they can see on the other page
is not the answer.

The rows find their command by which array they live in (`bindDeviceRow`), not by
a positional index handed to the row: each page carries two reset rows, Back and a
terminator after the command rows, so an offset alone says nothing about whether
it names a command, and a row pointing past the table it reads is the crash this
file has already had (crash-reports.md).

**Left to delete:** the single page the two replace still exists unreferenced -
`g_ExtendedBindsMenuItems`, `g_ExtendedBindsMenuDialog`, `menutextBind`,
`menuhandlerBind` (`menuhandlerOpenBindsMenu` is gone, which is the only reason
the build is warning-free). It is inert, not slow, but it is two ways to edit the
same thing sitting in one file, and `menuhandlerBind`'s "first filled slot" fix
belongs to it. Deleting it is a line-range job across interleaved code: resolve
every boundary first and refuse to write if they overlap, which is the guard that
stopped one such attempt from corrupting this file rather than only warning.

## A punch on its own button, and the shield that comes back (2026-11-30)

Two Mods additions in one pass: **Melee Button** (`Mod.MeleeButton`, a checkbox
under Falcon Punch on the Mods page, the online Room Rules page and the Combat
Simulator's Weapons page) and **Spartan Shield** (`MPOPTION_SPARTANSHIELD`, a
checkbox on all ten Scenario pages).

**The melee button is not a second move.** `handTickAttack` (prop.c) reads
`BUTTON_MELEE` (`CONT_0200`, a slot no command had ever used, so `CK_0200` needed
no new bit) and runs the unarmed `FUNC_PRIMARY` gset - never the disarm, which is
a function of its own the route cannot reach. With Falcon Punch on it calls the
same `meleeFalconLockOn()` the fire button's punch does, so one melee is one move
and the cooldown is `ZOM_FALCON_COOLDOWN`; with it off the swing is in place and
the cooldown is `MELEEBUTTON_COOLDOWN` (36 ticks). The first-person look is the
pistol whip for every weapon: `meleewhip` on the player makes
`meleeFalconStartPunchAnim` take `weaponGetFunctionById(WEAPON_FALCON2,
FUNC_SECONDARY)->fire_animation` instead of the fist's. The Falcon 2's whip
animates the shared gun-hold node, so the whole view model swings together on
any gun. The tranquilizer's secondary is the lethal injection, not a whip: it
animates the tranquilizer's own parts and fires a dart, so it both detaches the
hand from the held gun and reads as a different move - it is never used for a
melee button. The read is at runtime, not a stored animation number, so a mod
that retargets the Falcon 2's whip anim is followed. The gates are alive,
eyespy not deployed, and not across a reload, a gun change or the function
switch. There is deliberately no local-slot gate (fixed 2026-12-08): a client's
swing must also run in the host's pass for that seat, or it is prediction the
host's snapshots overwrite. `Mod.MeleeButton` is RULES-synced like Falcon Punch
for the same reason. Two knock-on fixes from the same report: the lunge strike
radius (`ZOM_FALCON_HIT`) is 90, not 60, because two players' collision stops
the dash at about 68 units centre to centre, so 60 could never land on a human
while simulants still took it; and the melee button also
clears `hand->unk0d0f_02` after `handInflictMeleeDamage`: a missed melee swing
sets that flag, which triggers the shot path that fires a real hitscan bullet out
of the held gun with no ammo spent, which is not what a punch with a gun should do.

**RB moves to it only where fire mode can spare it.** The default pad table keeps
RB on `CK_LTRIG`; `inputApplyMeleeButton()` moves it to `CK_0200` only while
Akimbo Triggers is on, because there the D-pad carries both fire mode buttons and
RB is the duplicate that option's own note describes. Unticking the button hands
RB back to fire mode only if fire mode has no controller bind of its own. Player
1's keyboard R goes to the melee either way: it had sat in `CK_X`, and no code has
ever read `CK_X` or `CK_Y`, so that row is a dead slot the bind list hides - the
mend only moves R off it, or takes it when it is bound nowhere, so a player who
bound R themselves keeps it where they put it. Since 2026-12-16 neither mend
runs at startup (`main.c` used to apply both, Akimbo first): both layouts are
baked into the PC defaults in `inputSetDefaultKeyBinds()` and applied only
when the option is ticked, so the Melee row (`CK_0200` in `menuBinds[]`) is a
normal customisable bind - clearing RB off it, or moving RB to fire mode,
now sticks.

**The binds pages are indexed by row position, not by name.** `menuBinds[]` names
the rows, and `bindDeviceRow()` finds a row's command from `item - base`: the two
LIVE pages are `g_ExtendedBindsKbMenuItems` and `g_ExtendedBindsPadMenuItems`, and
`g_ExtendedBindsMenuItems` is the inert single page (settings.md's "Left to
delete"). A new command therefore needs one `DEFINE_MENU_BIND_DEVICE()` at the
same index in **both** device arrays, or every row after the insertion silently
wears the next row's name and the last row falls off the page. All four tables are
25 rows now; count them before adding a sixth command.

**The Melee Button's field is in `struct modpreset`, which the 2026-11-14 section
above says not to do.** It follows the committed Falcon Punch field rather than
the advice: `meleebutton` sits after `falconpunch`, off in every preset, and the
read path chains a second `count == ARRAYCOUNT(values) - 1` clause that inserts at
`offsetof(struct modpreset, meleebutton)` after the kill feed's clause has run, so
a note predating both is repaired by both, in that order, and
`MODENHANCE_SAVED_VERSION` stays 2. It works, but the warning still stands: the
insert lands in the middle of the list, so the clause has to know where each field
went, which is exactly the cost the note was written to avoid.

**Headless testing, what this box can and cannot stage.** `--falcon-debug` holds
the local seat's trigger in, so a run with it on cannot attribute a punch to the
melee button - the stock fire-button punch lands too. The right stick is not read
in the default control mode, so a headless run cannot turn the seat's head with
`rstick_x`; `inputMouseGetScaledDelta()` can (the net gates' `--net-test-aimat`
turns by the same channel, in the same units: the target's angle off the view axis
divided by 3.5, clamped). `--net-test-aimat`'s walk will not stage melee proximity
- the two seats circle or stop and the duel never closes to punching distance.
What does put a body in front of the seat is the Zombies scenario
(`--boot-stage <arena> --mp-scenario 9`), where the infected come to the human: the
landed punches (5.0 each, `func0f0341dc` attributed to the pressing seat's prop)
were seen there, with the lock-on arming off the button exactly as the fire button
arms it. Zombies do not run in a `--net-test-host` match, so a client's melee hit
over the wire is the one part left to a playtest.

## Melee Combos defaults on for a fresh install (2026-12-20)

`g_ModOptions.melee` now starts `true`, so a fresh `pd.ini` has the punch and
kick combo enabled. The Imperfect Settings row and the online Room Rules row
already use the same `Mod.MeleeCombos` key and `menuhandlerModMelee()` handler,
and the key remains `NETKEY_SYNC`, so the host's room value is what online
matches play by. This changes only the default: an existing `Mod.MeleeCombos=0`
line, a saved room value, and the Vanilla and Ghost Trials presets are left
alone. Dab's Settings already had the combo on.

## Falcon lockout halved (2026-12-15)

`ZOM_FALCON_COOLDOWN` is one second (`TICKS(60)`), not two. The lockout is
the one `meleecooldown60` every Falcon Punch melee shares - the fire
button's unarmed lunge, the melee button with Falcon Punch on (locked or
whiffed), and the gun whip that button swings - so all of them cycle in a
second now. The plain melee button without Falcon Punch keeps its own
36-tick swing. The closeencounters gate's dash-gap window follows
(50-80 frames for a lock that occurs).

## Disable GE Armour (2026-12-15)

**A match option, Spartan Shield's shape.** `MPOPTION_NOGEARMOUR` is a
checkbox on all twelve scenario Options pages (after Spartan Shield where
that row exists, after No Auto-Aim in GunGame and Dodge This, which have no
Spartan row), read through the generic `menuhandlerMpCheckboxOption`, so the
offline Combat Simulator setup and the online lobby's Scenario Options page
share the one row and the one bit, and RULES carries it to clients before
the stage loads (netrules.c writes `g_MpSetup.options` whole). Nothing goes
on the wire that was not already going.

**The bit is Start Armed's old one.** Bit 28 was
`MPOPTION_SPAWNWITHRANDOMWEAPON`, retired when Start Armed became a global
setting and reserved unread with a warning that handing it to something else
would read old setups as asking for it. It is handed over anyway, with the
warning answered: `MPSETUP_VERSION_NOGEARMOUR` (18) is the first format
whose bit 28 means this, `mpsetupfileLoadWad` clears the bit from anything
older, and `mpsetupLiveVersion` will not write a ticked setup below it.
Spartan Shield's own bit was reused the same way (constants.h), this just
clears at decode instead of in the data. The Jump bits (29-31) stay
reserved and unread.

**The gate is at the lay, in setup.c's OBJTYPE_SHIELD case**, after the
Japanese force-on so an explicit match choice beats the region flavour:
bit set, a norm MP match running, a remake stage
(`modloaderStageIsRemake`, so GoldenEye Arenas, Goldfinger and every other
GE map in MP), and the record is not `MODEL_CHRSHIELD` - the body-armour
test `gesfx.c` already uses. A PD shield spawns exactly as before, whether
the weapon set hands it out at a location slot or a PD setup lays one.
Solo and co-op GE missions keep their armour: the option only exists in MP
setup and `normmplayerisrunning` is false there. `tools/ci/gearmourtest.sh`
pins the rows and plays Complex with the bit patched in at
`setupCreateProps` (the log line per suppressed pad is the evidence), plus
the option-off and a PD-map control.

**The default flipped on 2026-12-18.** `mpInit`'s fresh-setup options carry
`MPOPTION_NOGEARMOUR`: new matches and resets start with GoldenEye's body
armour off the floor, as asked for. Saved setups keep whatever they were
saved with (a version-18 file ticked or unticked is an explicit state), and
files older than 18 still clear the bit at decode. The gate's runs swapped
roles with it: a plain boot on Complex is now the on case, and
`gearmour.gdb` unticks the bit for the off one.

## The pad defaults: bumpers aim, D-pad cycles and wheels (2026-12-16)

**The PC pad table is the default-controls list now.** Fresh installs and
Reset to PC Defaults both write it through `inputSetDefaultKeyBinds()`:
RT shoots, RB is the right hand's alt button, LT shoots left, LB is both
Fire Mode Left (`CK_0080`) and PD-Aim (`CK_RTRIG`), A is Use, B is Melee,
X Reload, Y Next Weapon, right-stick click Cycle Crouch (and with it the
dodge tap). The Akimbo template no longer puts fire modes on the D-pad and
no longer lets the melee template take RB; `inputApplyMeleeButtonCtrl()`'s
pad half is gone (its off branch stays as a cleanup for configs that still
carry RB on Melee). Existing pd.ini binds are untouched, as everywhere.

**Neither aim works with two guns up.** ADS already required one gun
(`adsactive`, `bondmove.c`). PD-Aim now refuses entry while a left gun is
held in both aim branches, clears when one is picked up mid-aim, and its
forced-scanner case is gated the same way; scoped *weapons* forced-aim is
also gated, since insightaimmode is the one flag both read. LB does one
job per state because the reads are gated complementarily: the left alt
processor ignores the button with no left gun, PD-Aim ignores it with one.

**Hold the alt button for the secondary, left hand too.**
`bgunProcessInputAltButtonLeft()` mirrors the right hand's state machine
with `leftaltdowntime`; `bgunConsiderToggleGunFunctionForLeft()` sets
invert on the chord and toggles the saved choice on a tap.
Chord-refusing weapons (Mauler, CMP150, K7, AR34, Farsight, Timed Mine)
stay toggle-only; the temporary-function weapons get momentary only, no
saved toggle, and the sniper's stand/crouch timing is not mirrored for
the left. `leftaltdowntime` is a prediction field (netpredict.c), reset
with the other downtimes in player.c.

**Hold binds: tap and hold on one button.** A bind can be flagged hold
(the bind rows' dropdown carries "Set hold"/"Clear hold" beside the key -
a Set/Clear pair, not one flip, because the dropdown row shows its selected
option and a flip pressed twice undid itself): its contkey bit arrives
only once the key has been held `INPUT_BIND_HOLD_MS` (250ms, the ms the
15-frame count ran at 60fps), and a tap bind sharing the key earns a pulse
on an early release instead - both in `inputBindPressedPad()`, so bondmove
just reads bits. The count runs in milliseconds off `SDL_GetTicks` in
`inputUpdate()` (delta clamped to 50ms so a stall cannot cross it whole),
and the pulse latches until a pad read consumes it (`inputConsumeHoldPulses`
in `inputReadController`) - not one frame of the timer. Online the pad is
sampled once per 60Hz net tick (`netTickReadPad`) while `inputUpdate()`
runs once per rendered frame, so the old frame count made the threshold
shrink with framerate (a tap that reloaded in the 60fps combat simulator
crossed the hold and opened the wheel in the faster lobby), and a pulse
could start and end between two tick reads (the tap vanished). A tap bind
whose key carries no hold bind presses immediately. The flag
is per slot (`bindHold` beside `binds`)
and rides the pd.ini bind string as a `/HOLD` suffix. The Akimbo template
makes the hand menus hold binds on the bumpers (RB/LB beside their tap
jobs - Fire Mode, Fire Mode Left
and PD-Aim - whose alt processors now skip the release toggle when the
wheel bit fired during the hold), so D-pad up/down no longer open wheels
in a match - the double path is gone; keyboard Q/G keeps its immediate
slots. Menus read D-pad left again (menu.c gained L_JPAD beside
BUTTON_FIREMODELEFT, whose button moved to the bumper).

**The alt button switches the gun function on the press (2026-12-16).**
`bgunProcessInputAltButton` and its left mirror commit the function toggle
on the press edge (`bgunAltSwitchOnPress`), the way the N64's B switches
mid-hold - the old PC state machine committed on release, which read as a
lag on a dedicated button. `altdowntime`/`leftaltdowntime` -5 says the press
is spent so the release does not toggle twice; the wheel-owns-the-hold -4
still wins first, and the sniper, RCP-120 and the temporary-function guns
are excluded from the press commit and keep the release path.

**Menu hardcode edges latch across frames (2026-12-16).** The physical
D-pad/face edges `menuProcessInput` reads are latched in `inputUpdate()`
(render rate) and consumed once by the next menu read, cleared on menu
open - the first cut compared against the previous `inputUpdate`, so at
refresh rates above the 60Hz tick an edge could vanish before a tick saw
it or live for two ticks (skipped rows, taps going the wrong way).

**Menus read the pad's D-pad directly (2026-12-16).** `menuProcessInput()`
ORs `inputDpadButtons()` - the assigned pad's physical D-pad bits, with
pressed edges tracked in `inputUpdate()` - into its button masks, so
gamepad menu navigation cannot be rebound away (sticks already arrived
via the axes). The D-Pad Right bind row went with it: menu right was its
only job in PC mode, and its tap job lives on Next Weapon's D-pad Right
bind. The bind labels also lost their square-bracket N64 contkey tags
(`[ZT]`, `[+ ]` and friends): with the row gone no two rows share a name,
and the tags only ever echoed the contkey the row already sits on.
Prev/Next Weapon are a named pair again (`CK_DPAD_L`/`CK_Y`).

**...and the latch is indexed by controller, not by seat (2026-12-20).** The
hardcode read `inputDpadButtons`/`inputPadFaceButtons` by `contpadnums[i]`
(the seat's contpad number, `contpad1 = mpindex`), but `pads[]` in input.c is
indexed by SDL controller. Online the local pad is always controller 0
(`netContGetReadData` reads `inputReadController(0)` and places it at sample
slot `s_LocalPad`), so for any client at a nonzero seat the latch read
`pads[seat]` = NULL and died - menu navigation fell back to bind bits, and
with the Akimbo layout D-pad up/down have no bind bit at all (they became
bumper hold-binds), so clients could go left/right but not up/down while the
host (seat 0) was fine. The latch now uses controller 0 online and
`contpadnums[i]` offline; the joy-layer reads stay seat-based. Hosts and
clients navigate identically, whatever is bound.

**Menus also read the pad's A/B directly, and the N64 names are gone
(2026-12-16).** `inputPadFaceButtons()` ORs physical A/B into the menu
masks beside the D-pad hardcode, so accept is A and cancel is B on a
gamepad whatever is bound for the match; the bindable UI Accept/UI Cancel
rows remain for other keys. `CK_A`/`CK_B` are gameplay binds now and are
named for it - Use, and Use / Alt Function (the non-PC chord button; on
PC pads `CK_B` has no default button, B being Melee and UI Cancel there).
The extcontrols-off "N64 ..." row names are deleted with the `n64name`
field: every row always shows its plain name.

**The bind list is ordered by job, sticks on top (2026-12-16).** Both
device pages now lead with Movement Stick / Aim Stick dropdowns - not
binds, but the per-player Swap Sticks setting (`inputControllerSet-
SticksSwapped`, the same one the Controller Options page carries) shown
from each stick's point of view. `bindDeviceRow()` subtracts the two
rows, so command indices are unchanged; the inert single page has no
stick rows. The bind rows themselves are reordered to match the jobs:
movement keys (C-buttons), the right hand's group, the left hand's group,
weapon cycle, PD-Aim, Use and friends, Pause, then UI Accept/Cancel last.
The C-button rows hide on the Controller page in the PC scheme
(`MENUOP_CHECKHIDDEN` in `menuhandlerBindDevice`): no C-buttons exist on
a modern pad, the sticks cover movement and aim there, and menus read
the physical D-pad. The Keyboard page keeps them (WASD), as does the
pad page in the N64 scheme.
ADS-Aim has no row of its own - it is Fire Left held, so the combined
row sits in the left group. Use / Alt Function (`CK_B`) stays after Use:
the non-PC chord button, and a second Use key on PC keyboards.

**Jump is out, temporarily.** `modIsJumpEnabled()` returns false whatever
the setting says; the Jump row greys out (`MENUOP_CHECKDISABLED` on
`menuhandlerModJump`, Room Rules included) and Jump For already greyed
with it. Setting, preset field and net sync stay. There is no Jump bind
row to remove - jump shared the Use button, which doors still need.
Simnav still computes jump-height links; bots jump through
`modCanChrJump()`, which now answers false. `replaytest.sh`'s optmatch
goldens were recorded with JumpHeight=3 playing, so they diverge until
re-recorded.

## Aim Mode: one button, two aims (2026-12-17)

**The two aim buttons merged into one bind and one mode.** PD-Aim
(`CK_RTRIG`, the game's own manual aim) and the "Fire Left / ADS-Aim" row
(`CONT_0040`, the port's sight raise) became the **Fire Left / Aim** bind,
and a new per-player **Aim Mode** dropdown below the stick toggles on each
device page chooses what the empty left hand does with it: "PD Default" (0,
the game's manual aim through `insightaimmode`, honouring the Aim Control
tap/hold option) or "ADS Mode" (1, the sight raise through `adsactive`).
The ADS Aiming checkbox (`g_ModOptions.codaiming`) is retired - the field,
its pd.ini key and the preset wiring stay for compatibility, nothing reads
them; `modIsCodAimingOn()` is gone and the four ADS gates (adsactive, the
ADS zoom fov, its tween, bondgun's raise) read `PLAYER_EXTCFG().aimmode`.
Aim Lock no longer hides behind or gates on codaiming.

**Mechanics:** the PC scheme's `aimbuttons` is `BUTTON_FIRELEFT` in PD
Default and nothing in ADS Mode (it was `R_TRIG`; the raise reads the same
bit through `adsactive` instead, and the toggle path clears any residue of
a mid-aim mode switch); `fireleft` is read with Akimbo Triggers on *or* the
mode set, so the bind fires the left gun dual-wielded and aims otherwise, in
either mode, and only with the left hand empty (the guards were already
there). Defaults: Fire Left takes PD-Aim's keys - LT on pads, RMB/Z on
keyboards - and the Akimbo toggle no longer moves `CK_RTRIG` or `CK_0040`
(the defaults keep LT on Fire Left in both states). `CK_RTRIG`'s enum slot
stays for old configs; its bind is inert now. The N64 and 1.x schemes keep
their stock aim buttons - those read the physical R/L trigger bits, not the
retired bind.

**Fix (2026-12-18): PD Default aimed by firing.** The one-gun fire branch in
`bgunTickGameplay` (`lefttrigger && !adsactive` -> `triggeron = true`) also
fired the right gun in PD Default, where the Fire Left bind *is* the manual
aim button: with Akimbo Triggers on, `fireleft` reads that bind, `adsactive`
is ADS-only and so false here, and pressing the bind to aim put a single shot
through the right hand. The branch is gated to ADS Mode now
(`&& PLAYER_EXTCFG().aimmode`), matching the rule above - the bind fires the
left gun dual-wielded (the split branch, untouched) and otherwise only aims,
in either mode. ADS Mode's scoped-gun fallback (raise disabled by the scope,
bind fires) is unchanged at the time (superseded 2026-12-19, below). Pinned by
`tools/ci/aimmodefire.sh`.

**Fix (2026-12-19): lock-ons and scoped guns keep the stock aim in ADS Mode.**
That scoped-gun fallback fired a scoped gun at the Fire Left press, and ADS Mode
force-disabled `insightaimmode` for every gun - which also killed the CMP150's
and the rocket launchers' lock-on reticle and the FarSight's x-ray and auto-seek,
all of which ride on that flag (`bmoveIsInSightAimMode()` gates the tracked-prop
code in `lv.c`; `movedata.zooming` pulls the scope's fov). `bgunWeaponHasOwnAimMode()`
(bondgun.c) now spares them in all four ADS spots - the two `insightaimmode`
force-disables, the `aimbuttons` choice, `adsactive` and the fire fallback - so
the Fire Left bind stays the manual aim for them and the lock-on reticle, the
x-ray and the scope zoom come up as they do in PD Default. A scope
(`bgunScopeCoversView`: the FarSight's x-ray, the Sniper's and Falcon 2 Scope's
zoom) always takes the manual aim - the x-ray wants the feet planted, as PD aim
mode has them. A lock-on (`WEAPONFLAG_AIMTRACK`) takes it only while its lock-on
function is up - the CMP's and the launchers' secondary, whose ordinary fire
mode is a plain gun and takes the raise like any other; the RL34 has no
secondary, so its one lock-on function always aims with the reticle. A scoped gun
zooms instead of firing; an ordinary gun's raise is untouched. `insightaimmode`
is a predicted field, but the change is in the input computation, so prediction
and the wire follow. Pinned by `tools/ci/aimmodefire.sh`.

**And the FarSight's auto-track vs Aim Lock (2026-12-19).** The FarSight's
secondary turns the view toward its target - `bondmove.c`'s FarSight block sets
`aimturnleftspeed` / `speedvertaup` - and the look code reads those only with the
natural turn/pitch off. Aim Lock, on by default, forces both on, so it discarded
the track: the secondary zoomed but never followed the enemy. While the track is
actively turning (the target off-centre) it now switches the natural turn/pitch
off, so the track wins as it does in the stock game; centred, the flags stay as
they were and the stick/mouse look is untouched. Pinned in
`tools/ci/aimmodefire.sh`.

**The FarSight never takes Aim Lock (2026-12-20).** The FarSight aims as stock
PD does in both its primary and secondary modes, whatever `Mod.CodAimLock` is
set to: `bmoveProcessInput`'s `aimlock` flag skips it when the right hand holds
`WEAPON_FARSIGHT`, so the crosshair moves about the screen and the body stays
put instead of the view turning under a held crosshair. The GoldenEye tank's
own held sight is untouched. This also leaves the natural turn/pitch unforced
for the FarSight, so the secondary's auto-track reads as in the stock game.

**PD Aim Crouch (2026-12-20).** Holding aim and pushing the stick down (or
up) crouches and uncrouches in PD aim mode for every gun, as stock PD does -
the two `bondmove.c` crouch blocks, one on the aim pad's stick and one on
the movement pad's buttons (PC: the right stick). That is what made the
lock-on guns moved to PD aiming (CMP150, the rocket launchers) drop to the
floor while aiming. The **PD Aim Crouch** checkbox on the Imperfect Settings
page gates both blocks on `modIsPDAimCrouchOn()`, and ships unticked, so the
stick stays movement while aiming until it is turned on. It is a
`NETKEY_PLAYER` key (`Mod.PDAimCrouch`, next to `Mod.CodAimLock`), read
through `modOwn()`, so a host simulates a client's seat by the client's own
choice. ADS Mode never had the behaviour - its aim button is not held - so
the setting is PD aim mode only. The tap-aim-to-crouch (`AIMCONTROL_HOLD`)
path is a different mechanism and is not gated.

## Menu edges fire once per frame, not once per net tick (2026-12-18)

Online a rendered frame can run several net ticks (catch-up after a stall;
60Hz ticks against the render rate), and `menuProcessInput()` runs per tick
while the edges it reads are per frame: `buttonspressed` (computed once per
frame by `joyConsumeSamples`), the keyboard's `vkFrameState` and the
physical D-pad/face latches. One physical press therefore fired the menu
once per tick - an A opened the End Game confirmation and activated it again
the same frame (it closed instantly, reading as a double-tap), and D-pad
taps - bound `CK_C_U`/`CK_C_D` in the standard pad layout, so they arrive as
`U_CBUTTONS`/`D_CBUTTONS` through `buttonspressed` - leapt rows. Offline
there is one tick per frame and none of it shows. The state-gated actions
self-cancelled, which is why the pause menu itself still opened: START's
toggle is gated on `PAUSEMODE_UNPAUSED` and respawn on the dead state, so
their second fire was a no-op.

The fix is the latch the physical edges already had, extended to the rest:
`inputFrameSeq()` (bumped in `inputUpdate()`, once per frame) and a
`struct menu` `inputframe` stamp - the frame's first `menuProcessInput`
spends `inputs.select`/`back`, `starttap`, `ytapdir`/`xtapdir`; later ticks
of the same frame keep the held directions and the repeat timers (hold
repeat pacing is per tick and unchanged). Per menu, so split-screen players
each still get their press. The GE Plus frontends (gecinema's skip,
gewatch/gexfront's watch and inventory, gecredits/geintro/gedeathcam) read
the same per-frame state at tick rate online: their toggles self-cancel and
only gecinema's double-advance is left as a known remainder.

**...and once per press, not once per frame (2026-12-18, the End Game
popup).** The per-frame latch above did not fully fix it: online a physical
press can be announced to the menu on two consecutive frames, not two ticks
of one frame - the physical face/D-pad latch (`inputUpdate`, render rate)
latches the rising edge on one frame and `buttonspressed`
(`joyConsumeSamples`, sample rate) announces the same edge on the next, a
present-only frame between them (present-only frames exist only online, which
is why this never showed offline). The DIAG log caught it: the End Game
confirmation pushed on frame N and `sel 1` popped it on frame N+1, one A
press. So select/back also carry a per-menu release latch (`sellatch`/
`backlatch`): the button bits that fired are held until released, and a
re-announcement of a still-held press is dropped. The per-frame latch stays
for the taps and the within-frame case; the release latch is what the popup
needed. The D-pad taps (`ytapdir`/`xtapdir`) ride the same two sources and
may have the same cross-frame duplication (left unfixed for now, to confirm).

## Lists page with left/right (2026-12-20)

`menuitemListTick()` now takes left/right as a page step: a window's worth
of options (`viewheight / g_LineHeight`, min 1) per press, clamped at the
first/last option rather than wrapping like up/down (a page that wrapped
would throw you back to the top). Hold repeats through the menu's repeat
system, and the press consumes left/right so the dialog's horizontal focus
move does not fire alongside it. Only a list longer than one window takes
left/right - a short list leaves it to `dialogChangeItemFocus`'s horizontal
move, and sliders, carousels and tabs keep left/right for their own item
types (menuitemListTick never read it before).

## Music volume default is 30% (2026-12-20)

`gamefileLoadDefaults()` set the new-file music volume to 0x5000 (full
scale, gewatch.c's VOL_MAX) and `g_MusicVolume`'s initial value was the
same. Both are now 0x1800 (30% of full scale), so a new file or a defaults
reset starts the music quiet. Existing files keep the volume saved in them
- gamefileLoadDefaults only runs for new files and defaults resets (filemgr,
pak, modmode, menutick), and the save/load path restores the stored volume.
The SFX volume default is unchanged (still 0x5000). Only the NTSC 1.0+
branch changes; the older-version branches keep their 0x7f80/0x7fff
defaults (those ROM versions are not released).

## Energy Sword melee (2026-12-22)

`WEAPON_ENERGYSWORD` uses the same lock-on and dash as the unarmed primary
when `Mod.FalconPunch` is on, with the sword's own slash gset, damage 4 and
range 70. The Melee Button uses that gset too; a gun still uses the whip and
an ordinary weapon still uses the unarmed punch. Only the right hand arms a
lunge, so a left-hand sword swing is an ordinary slash rather than a lunge
whose timer has no ticking hand.

The lunge timer now decreases by `g_Vars.lvupdate60`, like the cooldown and
movement, rather than by one per rendered call. The strike delay comes from
the selected gunscript: 8 ticks for the punch, 23 for the Falcon 2 whip and
24 for the knife slash used by the sword. The horizontal lock cone is
normalized so looking up or down does not shrink it.

`s_MeleeLungeHit` is a synchronous hit-context flag, not a wire field. It lets
`chrDamage` give the sword the Falcon shove and launch only when the actual
lunge strike lands; an ordinary sword slash does not inherit that physics.

Sims held nothing because the sword's preference row copied the combat
knife's 20/24. Against an armed target the unarmed secondary (the disarm)
scores 26 in `botinvScoreWeapon()`, and the `equipextrascores` added to a
setup weapon (never to unarmed) can take another 15 off at normal or
harder difficulty, so a dealt sword was dropped for fists on the first
target. Raising it to 28 did not fix it either: the extra term moves.
The row is 42 single and dual alike (unk00 and unk02): picking up a
second dropped sword turns the item dual, and the dual score is read
then. Verified with `--bot-weapon-trace` in a sword-only match: before,
sims switched 152 to 1 func 1 repeatedly; after, zero switches over
3600 frames on two seeds.
The blue lock reticle is a common sight overlay, so it also works with the
Classic, Type 2, Skedar and Maian renderers and respects Sight On Screen.
Sword-only constants and the new lock flag are excluded from N64 builds, and
the existing non-N64 body-combo call is guarded as well.
