# Custom weapon sets

## Digest

Custom weapon sets: why a saved set keeps its guns rather than the page's rows;
the Combat Simulator's list and the block that never moves; why the player's
sets lead that list and what "the first entry" stopped meaning; why the six
weapon slots are locked and what unlocks them; where the online room's Weapons
page actually lives; what the wire carries and what it does not carry yet.

Random weapon groups: the four preset buttons as rules, and the bug that hid in
one of them; why a saved group keeps gun names rather than row numbers too; why
the page is a level deeper than the row that opens it; what Start Armed's Random
reads now, and the two 64-bit places that were quietly dropping the fork's rows
past the 64th.

A weapon slot holding a random group: why the marker cannot live in
`g_MpSetup.weapons[]`; who re-applies the weapon set behind the game's back, and
what that did to the first version of this; why a match is rolled exactly once and a client never
draws; what the saved setup file and the saved set each had to grow to hold (5 and
2), and the fact that the two halves of a setup block are one hand on the same bit
stream.

A weapon number this fork appends (the Rail-Laser): why there was nowhere under
GoldenEye's block to put one, and the segfault in a constructor that said so;
why `NUM_WEAPONS` is a count and not a bound; the four tables indexed by the
thing being scaled, one of which was exactly full; the two bit-level formats
that grow by one bit and one byte; where a charge gate can sit that costs no
ammunition, whose charge field it runs on, the two other writers of that field
that come near it, and the damage multiplier that must not be widened along
with it; and the whitelists a new number has to be named in, which fail not by
crashing but by drawing nothing at all - the sweep is every `case` of the gun you
are modelled on.

Three later rounds: the pickup message and the pickup sound are switches over the
ammo type, so a new type has to be named in three of them or the message reads
"Picked up ." and the pickup is silent; an arena's multi-ammo crate is nineteen
pairs by the cartridge's command size, so a type past the nineteenth is not
stockable there and the gun's own pickup carries it instead; and the "live bugs"
that were checked at the call site and were not - `g_AmmoTypeWeapons[]` (only
ammo types that are a whole weapon, and a floor gun never reads it),
`ammotypesheld[33]` (guarded, so the type is excluded rather than overrun), and
`g_ModPickupQty` (a mod's table, which can only name stock types). Akimbo was on
the same list and works, with no `DUALFLIP`: the two-handed rifle arms are
authored for a right-handed gun across the body.

Start Armed, one gun or two: why the pair is its own setting rather than
`Mod.Akimbo`; why keeping the values 0/1/2 is what made the rename free; the
ammount rule and the mines' exception to it, and the hidden tick that still
doubles a mission's gun; that a dropdown popup is a text loop and cannot hold a
widget, and that row measurement re-runs every frame, so the note above it about
rows never appearing was wrong; why Random Five's sixth slot came to be a
GoldenEye Remote Mine, and why the check for it had to unlock a row to mean
anything; how the enhancements blob grows a field without dropping a player's
settings.

## A saved set keeps its guns, not the page's rows

`g_MpSetup.weapons[]`, the six slots the weapons page shows, are **option
indices**: which row of the page's list a slot is on, where row 0 is
`MPWEAPON_NONE` and the rows past the stock guns belong to whatever mod is
mounted (`g_MpWeapons[]`, and `moddata.c` rewrites those rows). So a saved set
that stored the six values as they stand would mean another gun on another
machine, or on this one with another mod mounted.

What the game's own sets store is weapon numbers, and `mpApplyWeaponSet()`
(`mplayer.c`, the `ptr` loop) turns those into option indices by looking each
one up in `g_MpWeapons[]`. A saved set stores weapon numbers
(`struct mpweaponsetentry.slots`) for exactly that reason: `mpWeaponSetsSave()`
converts option index to gun on the way in, and reading a set back is
`mpSetWeaponSet()` and nothing else - the same call the `Set:` dropdown makes -
so the six rows fill themselves and nothing outside that lookup needs to know
a set is a player's rather than the game's. `--test-mpweaponsets` holds this
down twice: "the set keeps its guns, not the page's rows" and "picking the set
puts the six slots back".

One set also carries a **second group of six** (`unk0c`-`unk11` in the decomp
layout): what the set hands out when its own guns are not earned yet.
`mpApplyWeaponSet()` reads `slots[]` when all four `requirefeatures` are earned
and the alternative otherwise, and `challengeIsFeatureUnlocked(0)` is true - so
a player's set, whose requirements are all 0, always reads `slots[]`, and its
alternative group is left `WEAPON_DISABLED`.

## The list's block never moves

`g_MpWeaponSets[]` is 64 rows and holds the stock twelve, a borrowed mod's
(`modborrow.c`), GoldenEye's (`gexplus.c`), and now `MPWEAPONSET_MAXSAVED` rows
of the player's own. Each group records where it put itself and puts nothing
after itself, and GoldenEye's already lifts its own choice and sets it down
again when the list's length moves (`geSetsNumMoved()`) - so a third group that
grew on a save and shrank on a delete would leave those records pointing at
rows that are no longer theirs. That is the Mod Options bind rows reading a
table by position in a new costume (crash-reports.md), and the first version of
this code did it: lifting the block out and setting it down again also
truncates whatever was appended after it.

So the block is `MPWEAPONSET_MAXSAVED` rows wide from the first frame
(`mpWeaponSetsPlace()`, called once at startup after the mod's sets are in) and
its size never changes again. Saving and deleting rewrite one row in place. A
row with no set behind it is hidden, and **both** halves of the game's test for
a set worth showing have to say no - `requirefeatures[0] = MPFEATURE_NEVER`
*and* an alternative group of `WEAPON_DISABLED`, because a zeroed alternative is
`WEAPON_NONE`, which is a gun, and `mpCountWeaponSetThing()` offers a set whose
first alternative entry is any gun at all. The gate failed on precisely this the
first time it was run.

## Where the room's Weapons page lives

`handlerSetupWeapons()` (`netlobbymenu.c`) pushes `g_MpWeaponsMenuDialog` -
whose items, `g_MpWeaponsMenuItems`, are in **`src/game/mplayer/setup.c`**, the
decomp side, and are the same table the Combat Simulator opens. There is no
online copy of the page to keep in step, which is why Start Armed (a room rule,
`Mod.StartArmed`, `NETKEY_SYNC` in `netrules.c`) moved there in one edit and
appeared in both places. Rules are keyed rather than paginated: nothing in
`netrules.c` names a menu page, so moving a rule's row moves nothing on the
wire, and neither page has a host check (`handlerSetupPage()` only hides pages
in co-op setup).

Everything this fork adds to that page lives inside its existing
`#ifndef PLATFORM_N64` block, and the whole custom-set code is inside it:
`setup.c` is compiled for the N64 build too, where `WEAPONSET_CUSTOM` is a fixed
`0x0e` rather than `g_MpNumWeaponSets + 2` and there is no borrowed-mod list to
append to.

## What the wire carries, and what it does not yet

`RULES` carries `g_MpSetup` including the resolved `weapons[6]` **and**
`s32 weaponsetnum` and the random filters (`netproto.h`). A client applies the
slots it is given and never re-derives them from a foreign index:
`netRulesRead()` range-checks the received number against
`MP_MAX_WEAPONSETS + 2` and `netRulesApply()` maps an over-list number to
`Custom` with a log line, which is what a saved set already survives - the
client plays the host's guns whatever it calls them. Two things remain:

- a saved set's **name** does not travel, so a client shows `Custom` where the
  host typed something better; and
- a host's saved-set index that happens to fall *inside* the client's own list
  makes the client's `Set:` row display its own set with that number while
  playing the host's slots. Unavoidable with a bare index, and the name is the
  fix: a non-empty name is also the signal "this index is the host's, do not
  read it against my own list".

Rooms already refuse a joiner on `NETREFUSE_PROTOCOL` and `NETREFUSE_BUILD`, so
appending a field to a message cannot split a room that could otherwise have
formed; `NET_PROTOCOL_VERSION` still goes up with it.

Both of those are fixed (protocol 34 was the name, protocol 35 the filters):
`weaponsetname` travels, and nothing on a client renders it because the room's
Settings page belongs to the owner alone. `randomfilters` is now one byte per row
of `g_MpWeapons` rather than a u64 - see *The two 64-bit holes* below.

A fourth thing the wire does not carry, and does not need to: a group's **name**.
The filter array travels and the group is a thing only the page shows, so a
client receiving the host's list has nothing to label it with - the same rule as
"no field without a receiver", which is why the saved-group names are not on the
wire at all. A live room's own change detection is a different matter, and was
broken: see *A live room has to notice the list changed*.

## What the page shows

`Save Set` and `Remove Set` are rows of the weapons page, and both are keyed off
the table index of the set being looked at (`g_MpWeaponSetNum`, which the
`Set:` dropdown's `GETSELECTEDINDEX` reaches through `mpGetWeaponSet()` as an
*offered* index - the two are not the same number):

- Save Set is there when the current set is Custom or one of the player's own,
  and is **disabled** while the slots still match a saved set
  (`mpWeaponSetsIsDirty()`) - picking a set and leaving it alone has nothing to
  save again. Pressing it puts down a name page (`menuPopDialog()` then
  `menuPushDialog()`, as Save Settings does) rather than stacking one, since a
  room's setup pages already sit a layer deeper (netplay.md, the
  `menuPushDialog()` cap that is silent when it refuses).
- Remove Set is there only for the player's own sets, and leaves the six slots
  holding those guns with the page back on `WEAPONSET_CUSTOM`: the name goes,
  the loadout stays, and Save Set comes back to give them another.
- The `CX: ` mark is on the row only. `struct mpweaponsetentry.name` keeps what
  the player typed - that is what a wire field and a management list want - and
  the prefix is composed per row into `s_Shown[]` because `langAddPortText()`
  keeps the pointer it is handed, so one shared buffer would leave the whole
  block showing whichever name was written last. Deleting re-puts **every** row:
  the sets above the deleted one move up, and writing only from the deleted
  index down leaves the rows below showing sets they no longer hold (the gate
  caught exactly that).

## Why the six slots are locked, and what unlocks them

The six weapon rows are not disabled by their handler - `menuhandlerMpWeaponSlot`
has no disabled check, which is what makes this hard to find from the setup
side. **Menu.c routes their input away**: the rows carry
`MENUITEMFLAG_MPWEAPONSLOT`, and `menu.c`'s per-row input choice sends them a
`spd8` (an empty input set, so a click lands nowhere) for as long as the set
being shown is not Custom - `mpGetWeaponSet() != func0f189088()`, and
`func0f189088()` is `mpCountWeaponSetThing(MP_NUM_WEAPONSETS + 2)`, the offered
index of `WEAPONSET_CUSTOM`. A named set's slots are a picture of what
`mpApplyWeaponSet()` will put back, so the game refuses the edit rather than
letting one be silently undone.

The rule is `mpWeaponSlotsAreLocked()` (`mplayer.c`, beside the function it
compares against), and it lets the player's own sets through as well as Custom:
editing a set they saved is the point of saving it. The dropdown keeps naming
the set - it is not switched to Custom on the first edit, which would throw the
name away for the sake of an edit - and `mpWeaponSetsIsDirty()` is what says
whether what is on screen still is that set, which the Save Set row shows by
greying out. `--test-mpweaponsets` pins all three cases: a saved set unlocks
them, one of the game's sets does not, Custom does.

So Save Set means two things, and which one it is depends on what is on screen:
for Custom it asks for a name and appends; for the player's own set with its
slots moved it writes the guns **back into that set** (`mpWeaponSetsUpdate()`)
and never asks, because the name is already chosen and a second entry with the
same name and other guns is not what the button pressing means. Renaming is
still Custom's business: pick the set, and save as Custom under the new name.
- The name on the wire, and `Custom (my pistols)` in the client's rules page.
- `mpsetups.bin` has an export/import pair (`mpsetups-ext.bin`); the weapon
  sets' file has no such thing, and sharing sets between machines means copying
  `mpweaponsets.bin` by hand.

## The player`s sets lead the list, and what that quietly meant

The list has no order of its own: it is the order of `g_MpWeaponSets`, and both
directions of its numbering walk that order - `func0f188f9c()` counting on
through the shown rows to turn a row number into a table index, and
`mpCountWeaponSetThing()` (which is what `mpGetWeaponSet()` is) counting back to
go the other way. So showing the player`s sets first means passing over their
block first **in both**, and the rows themselves stay where they are: a saved
setup keeps its set by number, `mpSetWeaponSet()` of a stock row still means
that stock row, and the sets a mod borrows and GoldenEye`s keep the positions
they recorded for themselves. The predicate both walkers duplicated is
`mpWeaponSetIsShown()` now, kept as the game wrote it - `!= WEAPON_DISABLED` and
its `@bug?` comment and all.

Two traps, both found by the gate rather than by reading the code:

- **Counting under yourself is not counting the block.** The block sits
  *numerically above* the game`s own rows in the array, so a "how many shown rows
  come before table row 0" loop sees nothing at all - block included - and every
  stock row came back with the rank of one of the player`s sets. The block has to
  be counted over the whole list, and only the same-kind rows counted under the
  row being asked about.
- **"The first entry" is no longer a default.** `mpInit()` ends with
  `mpSetWeaponSet(0)`, and `menuhandlerMpQuickTeamOption` clamps a stale
  selection the same way: with the block first, every fresh setup would have
  started on whatever the player saved first, and a quick-team change could drop
  a room quietly onto one of their sets. Both now ask
  `mpWeaponSetStockOfferedFirst()` - the first shown row that is not one of
  theirs. Any future "pick the first set" is the same question.

With the store empty - every CI gate, which runs a scratch `--savedir` - the
block holds no shown rows, both walkers reduce to the walks they were, and the
ordering is a no-op. So the ordering`s own coverage is `--test-mpweaponsets`:
the player`s sets are the list`s first rows, the numbering round-trips on every
shown row (`func0f188f9c(mpCountWeaponSetThing(x)) == x`), the game`s sets still
follow them, and a default lands under the block.

`--mp-weaponset` (`pdmain.c`) is still an offered-list index, so on a machine
with saved sets it counts theirs first: a debugging knob, and no gate uses it.

## Not done

- A saved set`s **name** does not travel to a client yet, and the index it
  travels by can collide with the client's own list (above, "What the wire
  carries").
- `mpsetups.bin` has an export/import pair (`mpsetups-ext.bin`); the weapon
  sets` file has none, so sharing sets between machines means copying
  `mpweaponsets.bin` by hand.

## Three menu facts the name page paid for (2026-11-13)

**A keyboard row cannot close the dialog it sits in.** `menuPopDialog()` walks the
menu's layers, and from a keyboard row's handler it takes the current frame down
under itself - `menuUpdateCurFrame` through `menuPopDialog`, and the crash looks
the same whether it comes from `MENUOP_SETTEXT` or `MENUOP_SET`, which was assumed
otherwise for one round here. The gate drives both operations
(`menuhandlerMpSaveCustomSet` under `MENUOP_SET`), so it is what found this rather
than a reading of menu.c. Closing a page goes through a selectable row, which is
why the overwrite question's Yes row carries
`MENUITEMFLAG_SELECTABLE_CLOSESDIALOG`.

**A selectable row with no `MENUOP_CHECKHIDDEN` case is never hidden.** The
question is three rows and only the label was hidden, so the page offered
`Yes`/`No` about a collision that had not happened, and pressing them did nothing
visible. A row that should disappear has to be asked, each of them, and
`mpWeaponSetOverwriteIsAsking()` is named and non-static so the gate can assert the
predicate rather than the screenshot having to.

**Push on top of the page you came from; pop only when leaving it is the point.**
This page copied `menuhandlerMpSaveSetupCopy` ("Save a Copy"), which pops then
pushes - correct for a copy, where the page you were on is done with. Here it meant
closing the name page landed the player on the main menu with the Weapons page gone
under them. `menuhandlerMpSaveSettings` two rows away is the save shape: push, and
leave what is underneath. Worth checking which of those two a new page is like
before copying either.

**Any name already in the store asks, the set's own name included.** The first cut
saved silently when the page was standing on that very set, on the reasoning that a
page asking about its own name asks twice; the owner's call was that overwriting a
set's guns is worth a question whoever typed the name, and the question's Yes is
first so the cursor lands on it.

## The overwrite question was built twice and neither shape worked (2026-11-13)

Both shapes are gone; the page now states the rule instead of asking. Recorded
because three rounds went into it and the reasons are not visible in the code.

**A row cannot appear inside an already-laid-out page.** *(This diagnosis is
wrong; the failure it explains was real. See the correction under* Start Armed,
one gun or two *below: the measurement this rests on re-runs every frame.)*
`MENUOP_CHECKHIDDEN` is consulted in `src/game/menu.c`'s row measurement, where a
hidden row is measured to `*width = 0; *height = 0`. That is done when the dialog
is laid out, so three rows hidden at open never get a size back when a collision
is detected later - the flag was set correctly, nothing drew, nothing wrote, and
the player saw a silent failure. Pages that do reveal rows do so after the player
activates a row, which re-lays-out; a keyboard commit does not.

**A keyboard row cannot change the dialog stack in either direction.** Popping its
own dialog from `MENUOP_SETTEXT` or `MENUOP_SET` crashes in `menuUpdateCurFrame`;
pushing a dialog from the same place crashes in `dialogCalculateContentSize`
measuring text for a page mid-edit - both symbolised, both found by the gate
driving `MENUOP_SETTEXT`, which is the only operation a keyboard row is ever given
(`menuitem.c`, OK at line 1722). So the game's own `menuhandlerMpSetupName` pushing
`g_FilemgrFileSavedMenuDialog` from a `MENUOP_SET` case is code that has probably
never run in anybody's copy, and is not evidence that the shape works.

**What shipped instead:** one `Save Set` row, the name page, and a line under the
keyboard - *"Entering an existing custom set name will overwrite that set."* A name
already used writes that set with the guns on screen; a new name adds one. No
question, because the store holds only this player's own sets, so nothing but a set
they made themselves is reachable by typing a name, and the name is the thing they
just typed on purpose. A name matching one of the game's own sets cannot collide
with anything (those are not in the store) and shows as `CX: Pistols` beside them,
which is what the prefix is for.

Ask-before-overwrite is not a bad idea, but in this menu it has to be a dialog
pushed from a **selectable** row, before the name page opens - which is the
two-row shape (Save Set / Save Set As) the owner rejected for failing silently when
a taken name was typed into Save As. Either the ask comes before the typing, or the
page says what the typing does. It cannot come after.


## Random weapon groups, and the curated list (2026-11-14)

`g_MpWeaponSetRandomFilters[]` - one byte per row of `g_MpWeapons` - is the list
the `Random` weapon set draws the arena's six slots from (`mpSetRandomWeapons()`),
and since 2026-11-14 also the list Start Armed's `Random` draws from
(`mpGetSpawnWeapon()`). One list, two readers, edited on one page.

- **The four presets were rules, not buttons.** "Select Dark / Classic / All /
  None" were the last four rows of the checkbox list, each writing the whole
  array and vanishing - a selection a player built by hand could only be rebuilt
  by hand. They are `mpRandomGroupBuiltInBits()` (`setup.c`) now, four rows of the
  new page's `Group` dropdown alongside the player's saved groups, so the dropdown
  and the checkboxes describe one thing.
- **Dark was selecting GoldenEye's guns.** Its rule ended in `i >=
  MPWEAPON_SHIELD`, written when `MPWEAPON_DISABLED` was the table's last row; the
  fork's table runs on through `MPWEAPON_GE_FIRST` to row 80, so "Dark" switched on
  every GoldenEye row including the cheat guns. Invisible for years because those
  rows are `MPFEATURE_NEVER` and so absent from `mpGetNumWeaponOptions()` - the
  checkbox list never showed a row it had just selected. Any rule written as
  "everything from X up" against this table should ask what has been appended.
- **A saved group keeps gun names, for the same reason a saved set does.** The
  store (`port/src/mpweaponfilters.c`, `$S/mpweaponfilters.bin`) serialises the
  selection as the `weaponnum`s it selects and expands back by looking each one up
  in `g_MpWeapons[]`, because a mod's import rewrites those rows from the top
  (`moddata.c`) - see *A saved set keeps its guns* above. `--test-randomgroups`
  proves it by shifting every row's weapon number along one (a bijection, which is
  the shape of an import) and checking the group still selects the same guns and
  not the rows it was saved from.
- **The page is a level deeper than the row that opens it, on purpose.** Buttons
  that set the list and a checkbox list that shows it cannot share a page without
  the list lying about what is in use, so the row opens a page (Select guns /
  Group / Save group / Remove group) and the page re-derives the group in use on
  `MENUOP_OPEN` (`mpRandomGroupInUse()`: saved groups first, then the built-ins,
  else `Manual`). `Manual` is a real row because a dropdown cannot display
  "nothing", and picking it changes nothing - which is what "leave my boxes alone"
  has to mean. A hand-ticked box sets it immediately.
- **Three doors, one page.** `g_MpRandomWeaponsMenuDialog` is pushed from the
  Combat Simulator's weapons page, from an online room's (they are the same
  dialog: `handlerSetupWeapons` pushes `g_MpWeaponsMenuDialog`, netlobbymenu.c -
  so the room needs no row of its own), and from Mods: Player under Start Armed,
  because that page is where a solo or co-op player sets the roll that adds a gun
  to a mission's kit and they should not have to enter the multiplayer menu to
  reach the list. It carries no `MENUDIALOGFLAG_MPLOCKABLE`: the popup it replaced
  does not either, and `menu.c` blocks flagged dialogs for a locked-out player.
  The two doors' rows do not hide on the same test, and should not: the weapons
  page's comes out for **either** reader of the list - the random set, or Start Armed
  being on Random, because that page carries the Start Armed row too and the roll
  reads the same list (`mpGetSpawnWeapon`) - while the Mods: Player row comes out for
  Start Armed alone. A row on a page hides on what that page is standing on.
- **The row that opens it says what the list is.** `RX Selection: All`,
  `RX Selection: RX: Pistols`, `RX Selection: Manual` - from
  `mpMenuTextRandomWeaponGroup()`, on both rows that open the page. Named from the
  list (`mpRandomGroupInUse()`) and not from the page's own dropdown state, because
  the row is drawn on pages whose player never opened the page, and after a restart,
  when only the list comes back; and a saved group is asked before the built-ins, so
  a group that happens to spell `All` is named as itself. Getting there cost a menu
  fact: the rows were `MENUITEMFLAG_LITERAL_TEXT`, and **a literal row can hold no
  text function** - see `languages.md`, same list as `param2`'s lookup.
- **Nothing selected means nothing handed out.** `mpGetSpawnWeapon()` intersects
  the curated list with `mpCanRollSpawnWeapon()` - so the list can only narrow the
  roll, never widen it past `MPFEATURE_NEVER` or a stage's own set of guns - and a
  zero-candidate list returns -1 *before* the roll. That ordering is load bearing:
  the empty answer consumes no rng, so a peer that drew anyway would take a
  different number of draws from the stage's stream (netplay.md, the split stream).
  `--test-randomgroups` asserts both halves, including that `g_RngSeed` is
  untouched - the trick player.c already uses to keep one roll off the stream.

### The two 64-bit holes, and why they were invisible

`NUM_MPWEAPONS` is 81 in this fork (`constants.h`: the GoldenEye rows, a ROM hack's
pistols, the cheat guns). Two places carried the list in a `u64`:

- **the wire** - `RULES`' `randomfilters`, written, read and applied with
  `i < NUM_MPWEAPONS && i < 64`, so rows 64-80 were never sent and a client kept
  its own bits there;
- **the saved setup** - `pack/unpackWeaponSetRandomFilters()` (`mplayer.c`), so
  those rows came back as the boot default (all on) after a restart, silently
  undoing anything a player had switched off.

Neither showed, because nothing on a client *read* the array: the client writes the
host's six arena slots straight through (`netrules.c`) and never re-runs
`mpApplyWeaponSet()`. Give it a reader inside the sim - which `mpGetSpawnWeapon()`
is, called from `playerSpawn()` and `bot.c` on every peer - and both become a
mismatch in what peers spawn holding *and* in how many draws they take. So:

- `RULES` now sends `u8 randomfilters[NUM_MPWEAPONS]` (protocol 35).
- The setup file grew to `MPSETUP_VERSION_RANDOMFILTERS` (4), which writes one bit
  per row. The older versions are still written when they lose nothing, decided by
  `mpNeedsWideRandomFilters()` alongside `mpNeedsSimStats()` in
  `mpsetupLiveVersion()` - the oldest format that loses nothing of the live setup.
  Reading a version < 4 sets rows 64+ to selected, since that is the only state
  such a file could describe, and doing it explicitly is what keeps a decoded block
  equal to a live setup for the re-encode walk in `mpsetups.c`.
- `mpsetupfileSaveWad()` ends with a check that the block's bits fit
  `MPSETUP_BLOCKSIZE`, and says so at `LOG_ERROR` if not. `savebufferOr()` writes
  wherever `bitpos` points, so a format that outgrows its block was silent.

### A live room has to notice the list changed

`dialogRoomSettings` (`netlobbymenu.c`) re-sends the room's settings on close only
if its snapshot differs: `g_MpSetup`, the bots, co-op, and `settingsExtra()`. The
filter array is in none of those - not a config key, so not in
`netRulesSyncHash()`, and not in `g_MpSetup`. A host who unticked a gun in Room
Setup > Weapons > Random Weapons had changed what `RULES` would carry without
anything deciding the room had changed, so no `netLobbySendSettings()` and no new
`RULES`. Invisible while nothing on a client read the array; a real difference now.
`settingsExtra()` hashes `g_MpWeaponSetRandomFilters` for that reason.

The general shape to keep: **the room's change detection is a snapshot
comparison**, so any new editable thing that is not a config key and not in
`g_MpSetup` has to be added to that hash or the room will not send it.

### A confirm is fine from a selectable row

The delete confirm on the group page is a `MENUDIALOGTYPE_DANGER` dialog with two
`MENUITEMFLAG_SELECTABLE_CLOSESDIALOG | ..._CENTRE` rows, "No" with a NULL handler
and "Yes" with the one that deletes, pushed from the Remove row's `MENUOP_SET`. The
model is the texture pack delete (`optionsmenu.c`). What cannot pop a dialog is a
*keyboard* row - it is only ever given `MENUOP_SETTEXT` (the name-page sections
above) - and that is the failure the earlier attempts at a confirm hit. The index to
delete is stashed in a static when the asking row pushes, because the Yes handler is
a dialog away from anything that knows which group was in use.

## A weapon slot holding a random group (2026-11-14)

A slot on the weapons page can name a saved group instead of a gun: the dropdown
offers the groups below the guns, the row reads `RX: Automatics`, and the gun the
arena gets is drawn from that group at the start of each match
(`mpRollRandomWeaponSlots()`, `mplayer.c`). The rules this took to find:

- **The marker cannot live in `g_MpSetup.weapons[]`.** Those six bytes are read as
  row numbers of `g_MpWeapons[]` by about fifteen places, several of them
  decompiled and none of them bounds-checked (`botinv.c`, `activemenu.c`,
  `modalarm.c`, `mpGetMpWeaponByLocation()`), so any sentinel value put in the
  array is an out-of-bounds read waiting for the one path that forgot to
  translate. The marker is a separate `static s8 s_MpWeaponSlotGroup[]` beside it,
  `-1` for an ordinary slot, and the worst a missed roll can now do is leave a slot
  holding a gun the page does not claim. `mpGetMpWeaponByLocation()` clamps and
  says so at `LOG_ERROR`, as the last line of that defence rather than the first.
- **Initialized by hand.** `= { -1, -1, -1, -1, -1, -1 }`, because a bss zero means
  group 0 in all six - the shape this fork keeps meeting, where 0 is a real answer
  rather than "nothing yet".
- **Something has to remember what the roll chose.** The marker outlives the match
  (the row should still read `RX: Automatics` afterwards), so
  `s_MpWeaponSlotRolled[]` records what each random slot was rolled to, and
  `mpReconcileRandomWeaponSlots()` - called from `mpReset()`, so on every way into
  a stage - retires any marker whose slot stopped holding its own roll. **It never
  re-rolls, and that is the load-bearing part**: a host that re-drew at stage entry
  would move what its clients were given at the match's start, and the two sides
  would stock an arena's floor from different guns, which the stage hash calls a
  mismatch. A match is rolled once, in `mpStartMatch()` before
  `netHostMatchStarting()` writes `RULES`; `RULES` already carries the six slots per
  match, so no new message and no protocol bump. **A client never draws** - its
  candidate list is its own unlock state, and a draw it took alone would put it out
  of step with the stage's stream - and retires all of its markers, on the theory
  that the guns it carries are the host's whatever its own file said. `netRulesApply()`
  clears them at the `RULES` handover rather than waiting for `mpReset()` to notice,
  because a host migration inside that window would otherwise roll the local group
  instead of keeping the host's choice.
- **The game re-applies the weapon set behind your back, at the end of every setup
  load.** `mpsetupfileLoadWad()` finishes with `challengeForceUnlockBotFeatures()` -
  which is `challengeDetermineUnlockedFeatures()` - which calls `func0f1895e8()`, and
  that calls `mpApplyWeaponSet()` whenever `g_MpWeaponSetNum < MP_NUM_WEAPONSETS`.
  So loading a saved setup whose set is one of the game's rewrites all six slots from
  the set, after the decode put the file's values (and markers) in. That is what the
  first version of this lost the round-trip check to: the file gave slot 2 back
  honestly and the load's own set re-application replaced it with the set's gun while
  the marker went on claiming the group. Two consequences written down:
  `mpApplyWeaponSet()`'s deriving path clears the markers *unconditionally* (not only
  for a player's own set, which is how it was first), then puts back the ones a saved
  set was saved with; and a random slot is a thing a **Custom** setup or a saved set
  has, never a set of the game's - which the page already enforces
  (`mpWeaponSlotsEditable()`), and which `--test-randomgroups` now asserts both ways.
  The hunt for it is a gdb watchpoint on `g_MpSetup.weapons[2]` from a breakpoint on
  `challengeForceUnlockBotFeatures()`, which named the writer in one hit after an
  afternoon of reading the load path sideways.
- **The two halves of a setup block are one hand on one bit stream.** The v5 group
  names are written after the stat sliders and were first read *before* them. Nothing
  failed: the decode read somebody else's fields, and the symptom was one slot of six
  coming back as 1 instead of 0. Any format change here has to be written and read in
  the same order and checked by a round-trip that puts a value in the new field, not
  by a check that the old fields still decode (they do, when the shift is after them).
  `MPSETUP_BLOCKSIZE` grew again for it (`MPSETUP_BLOCKSIZE_V3` is what 3 and 4 used,
  the macro itself is version 5's) - a v5 block needs 5651 of its 6032 bits, which
  `--test-randomgroups` prints, and `mpsetupfileSaveWad()`'s overflow check from the
  section above is what catches the next one.
- **Saved setups and saved sets name the group, never its number.** Both files are
  saved apart from `mpweaponfilters.bin`, and deleting a group shifts every number
  above it down, so a stored `3` would quietly start naming another group - the
  mistake this file records as *the first entry* elsewhere. A name that does not
  resolve leaves the slot plain and playing the concrete gun the group last rolled,
  which is why the saved set (`mpweaponsets.bin`, version 2) stores the six guns as
  before *and* a name per slot: the gun is the fallback, the name is the intent.
  `--test-mpweaponsets` grew the checks for that; deleting a group also renumbers the
  live markers and clears the one that named it (`setup.c`).
- **A slot's roll rule is not Start Armed's.** `mpCanRollWeaponSlot()` is not
  `mpCanRollSpawnWeapon()`: the spawn rule demands a *gun*, so it would drop the
  Shield and the gadgets an arena's slots do hold (a slot naming the Shield becomes a
  `shieldobj`; `mpApplyConfig()` clears the Shield slots when the feature is not
  earned). The slot rule is the dropdown's own: never `WEAPON_DISABLED`, never
  `MPFEATURE_NEVER`, and the stage's set. And it is asked always, not behind
  `normmplayerisrunning` as the spawn roll has it - at `mpStartMatch()` that flag
  still describes the previous stage, since `mpReset()` sets it on the next
  `mainLoop()` iteration.
- **Auto Random wins, on purpose.** `MPOPTION_AUTORANDOMWEAPON_START` writes the six
  slots through `mpSetWeaponSlot()`, which clears the marker, so a match that takes
  the slots for itself takes the random ones too. That was the agreed behaviour; a
  slot made random is the player's pick for the *slot*, not a reservation against a
  rule they switched on.
- **A closed dropdown shows its option's text**, so `RX: ...` on the row itself comes
  from `MENUOP_GETSELECTEDINDEX` returning `numguns + group`, and everywhere else the
  gun would have been named needs the same answer (`mpMenuTextWeaponNameForSlot()`)
  or a row beside the dropdown quietly shows the gun standing in for the group.

### What the gate does and does not see

`tools/ci/randomgroupstest.sh` runs `--test-randomgroups` and needs all five
verdicts (it counts them, so a half that never ran cannot pass silently): the store
(`mpWeaponFiltersSelfTest`), the roll (`mpRandomRollSelfTest`), the slots
(`mpRandomSlotSelfTest`), the saved setup (`mpRandomSetupFileSelfTest`) and the page
(`mpRandomGroupMenuSelfTest`, driving `MENUOP_SETTEXT` and never `MENUOP_SET` on a
keyboard row, and no row that would push a dialog while no menu is up). The roll and
slot halves live in `mplayer.c` because `mpCanRollSpawnWeapon()` and the slot markers
are private there. Measured 3s, so a 180s budget is generous. It cannot see the
layout: the new page's rows, and the two rows added to the weapons pages, are the
sort of thing only a screen shows - the same limit `weapon-sets.md` records for the
bind pages.

## Start Armed, one gun or two, and how much of it (2026-11-14)

Start Armed had two options and one of them meant three things at once: *Random*
was a fresh gun each spawn, a pair of guns when Akimbo allowed it, and a full
reserve of both. Four ways to start armed came out of that as **two settings**:
`Mod.StartArmed` (Off / First / Fiesta, values 0 1 2 unchanged) and
`Mod.StartArmedAkimbo` (Akimbo Start?, default **on**). Notes that cost time:

**The pair could not stay inside `Mod.Akimbo`.** That setting decides who is
*handed* two of a gun and who may *hold* two of what they picked up, and which
simulants and guards (`MODAKIMBO_EVERYONE / _PLAYERSANDSIMS / _GUARDS`), so
"one gun at the spawn, Akimbo still on for the rest of the match" is not
reachable through it. `modGetSpawnAkimbo()` is the spawn's own switch, and
`modSpawnIsAkimbo(weaponnum)` is the three-term answer - Akimbo for players, the
tick, and the gun pairing at all - because both spawn sites used to spell those
terms out (`playerSpawnWeapons()`, `botSpawnChr()`'s armed branch) and the
mission branch spelled two of them. Same reason `modSpawnWantsMaxAmmo()` exists
rather than `== SPAWNWEAPON_RANDOM` written at each site: the sites are three
(player, the mixed second hand, the simulants) and the rule is a player's
decision, not a detail of each.

**Keeping the values 0/1/2 is the whole reason this was small.** `mpGetSpawnWeapon()`
still means "row of slot 0, or roll the curated list", so the roll, the RX
Selection row's visibility, `modCanChrSpawnArmed()`, the saved setups, the presets'
`== OFF` test and `netrules.c` all went untouched by the rename of *Random* to
*Fiesta*. **Mines are the exception to the ammunition rule, by ammo type.** The
two First options hand out `min(capacity, 2 * priammoqty)` - `priammoqty` being
exactly what `setup.c:1306` fills a multiplayer crate with, so "the hand-out plus
one crate" is the doubling, and the map keeps the rest - and Fiesta keeps the
whole reserve. The three mine types are the hand-out alone, 5 of a carrying limit
of 10: doubling them lands on the limit, so First would hand out precisely what
Fiesta does, and a mine's arena spot is a crate and nothing else, so they are the
class where the difference is most visible. Keyed off `AMMOTYPE_TIMED_MINE /
_PROXY_MINE / _REMOTE_MINE` and **not** off the row's `hasweapon` flag, which is 0
for the grenade and the NB bomb as well - the detonator's Plastique row (also 5 of
10) is out of the list and the gate says so. `bgunAmmotypeAllowsUnlimitedAmmo()`
(Chicago's remote mines, Air Force One's timed mines) is a *pickup* rule read where
a crate is collected; a spawn figure must not consult it.

**One means one in a mission too, and that is where a hidden setting is still
live.** `playerSpawnWeapons()`'s mission branch (`!g_Vars.normmplayerisrunning`)
doubles the mission's own starting gun on `modIsAkimboForPlayers()`; it asks
`modGetSpawnAkimbo()` now. With Start Armed on Off the row that edits the key
**hides** - both pages hide it, `modSpawnAkimboRowHidden()` - so this is the
setting's remaining reach while it has no visible row. Hiding a row has never
meant the value stops being read anywhere; this is the one place it nearly did.

**A dropdown's popup cannot hold a widget.** `menuitemDropdownOverlay()`
(`src/game/menuitem.c:1069`) draws the open list as a text loop over
`MENUOP_GETOPTIONTEXT` strings and the tick maps a highlighted row to an index ->
`MENUOP_SET`, which is what closed the "put a tickbox in the popup" idea. A row
*underneath* is the shape, and it is the shape the fork already uses elsewhere
(Akimbo Triggers' bind rows).

**Correction to "a row cannot appear inside an already-laid-out page"** (the
2026-11-13 note above): `dialogCalculateContentSize()` - where `MENUOP_CHECKHIDDEN`
is consulted - runs **every frame** for a dialog without
`MENUDIALOGFLAG_DISABLERESIZE` (`src/game/menu.c:5183`), and neither
`g_MpWeaponsMenuDialog` nor the Mods: Player dialog sets that flag. So a row can
appear and disappear while the page is open: *Akimbo Start?* reveals itself the
moment Start Armed moves off Off. The fork's own Akimbo Triggers rows have been
doing this on Mods: Player all along, which is the evidence the old note should
have weighed against. The 2026-11-13 failure was real, so if that shape is ever
revisited, diagnose it again rather than from that note. This section's row is
asserted by the gate (`MENUOP_CHECKHIDDEN`), not by a screen, so treat the visual
as unconfirmed until one is looked at.

**`Akimbo` moved off Room Rules to the Weapons page**, above the Start Armed row
it changes, on both pages that carry Start Armed (the room's Weapons page *is*
`g_MpWeaponsMenuDialog`, so a room's host gets it there - and `MENUDIALOGFLAG_MPLOCKABLE`
on that dialog blocks the whole page for a locked-out player (`menu.c:4963`),
which is why neither the moved row nor Start Armed's needs `MENUITEMFLAG_LOCKABLEMINOR`).
`g_NetRoomRulesMenuItems` is referenced only by its own definition and its dialog,
so deleting a row from it moves nothing else.

**Random Five's sixth slot was "the last unlocked row", which is not the Disabled
row.** `mpApplyWeaponSet()` filled five slots and wrote `mpSetWeaponSlot(i,
mpGetNumWeaponOptions() - 1)` for the sixth. An *option* index, converted by
`mpSetWeaponSlot()` walking the rows beneath it - so the answer is whatever row
last unlocks, and on a GoldenEye stage list that is row `0x49`, **GoldenEye's
remote mine** (`geguns.c` lists `0x31..0x49` and leaves the hack pistols and cheat
guns behind), which is exactly what the report said the slot held. The fix names
the row: `mpGetDisabledWeaponRow()` finds it by `weaponHost(...) == WEAPON_DISABLED`
- not by `MPWEAPON_DISABLED`, which is where the stock table keeps it and a mod's
import rewrites the table from its top (`moddata.c`) - and `mpSetWeaponSlotRow()`
writes a row index where `mpSetWeaponSlot()` wants an option index. That pair is
the lesson: anything that knows which row it wants should not have to count the
rows around it to say so. The `#ifdef PLATFORM_N64` arm (`- 2`) is untouched, this
tree not building N64.

**The gate had to break the rule to test it.** On the test's own table, with
nothing above it unlocked, "the last unlocked row" *is* the Disabled row, so the
check would have been a tautology: `mpRandomSlotSelfTest()` unlocks
`MPWEAPON_GE_FIRST` for the duration and asserts the sixth slot is still the
Disabled row and the five it fills are not. Reverting the fix by hand turns it into
`FAIL ... the sixth slot row 73 holding gun 79`, which is `0x49`, the mine. Same
trick as that half's `numunoffered` guard: a check whose failure and success are
the same value proves nothing.

**The enhancements blob takes a new field without dropping anyone's settings.**
`g_ModOptions` reaches a preset through `MODENHANCE_EXTRA_*` (`optionsmenu.c`), and
the read path drops a note whose field count it does not recognise with *"left as
they are"* - settings silently Vanilla. Appending the new member to the enum and
chaining a second `count == ARRAYCOUNT(values) - 1` clause after the kill-feed's
appends the default, so `MODENHANCE_EXTRA_COUNT` grows, `MODENHANCE_SAVED_VERSION`
stays 2, and a note predating *both* fields passes the first clause and then the
second. Appending last also means appending a value rather than `memmove`-ing the
block. `struct modpreset` was left alone: growing it moves
`MODENHANCE_PRESET_FIELDS` and every note's field count.

### What the gate does and does not see

`tools/ci/startarmedtest.sh` runs `--test-startarmed`
(`mpStartArmedSelfTest()`, `src/game/mplayer/setup.c`, living there because the
rows' handlers are the things under test) and wants all six verdicts: the tick's
hide predicate and the value surviving the hiding; `modSpawnIsAkimbo()` across
Akimbo off, tick off, Guards-only, and a location that is not a gun; the four
combinations; the amounts over the whole table (never above the capacity, the
capacity when maxed, and **under** it for at least one row, which is what stops a
helper that just returned the capacity passing); the mine rows at their hand-out;
and Start Armed's three option strings. Mods: Player's copy of the tick row is
`static` in `optionsmenu.c`, so what is asserted is the one predicate both rows
answer. Nothing here sees the layout, the mission branch, or the simulants'
hands - the same limit as every gate above.

## A weapon number this fork appends: the Rail-Laser (2026-11-14)

`WEAPON_RAILLASER` (patchnotes 90) is the first weapon number added to this tree
that is neither Perfect Dark's nor GoldenEye's. The weapon list calls it
**Moonrailer** - one string, `s_RailLaserName` in `raillaserInit()` - while the
code keeps Rail-Laser through the enum, the ammo type, this file and the gate, so
`grep Moonrailer` finds the text and nothing else. The gate pins both halves, in
case a copy of the enum's name ever lands in the list.

It is **not** in the built-in multiplayer weapon sets (`mpconfigs.c`'s five), and
that is a decision rather than an omission: a stock preset should not roll a gun
whose numbers are still moving. It reaches a player through a custom `CX` set, an
`RX` group, or the Combat Simulator's list, where it is the last unlocked row.
Neither does any stage's item table name it - a mission cannot hand out a number
the ROM never had - and no guard carries one, since `g_ModAlarmGuns[]` is the pool
a guard is drawn from and the gun has no `WEAPONFLAG_AICANUSE` either. Its
discharge plays the Mauler's charged-shot animation (`invanim_mauler_shoot`) and
fires with its sound, both pinned by comparing against
`g_Weapons[WEAPON_MAULER]->functions[FUNC_SECONDARY]` rather than by literal, so
the pair is one machine's output and cannot drift from it. The Moonraker's own
function has no fire animation at all, which is why the hand sat still on a
discharge until it was given one. Nothing about the row in
`invitems.c` shows where the bodies are buried, and two of the three traps cost
a detour.

### There was nowhere to put the number

Perfect Dark's guns end at `WEAPON_SUICIDEPILL` 0x5d and GoldenEye's run 0x5e to
`WEAPON_GE_TASER` 0x86, contiguous, so a new number either renumbers GoldenEye's
block - whose numbers are in players' saved setups, saved sets, mods and a
match's RULES - or goes after it. Going after it killed three gates before a
single log line, because **`NUM_GE_WEAPONS` was `NUM_WEAPONS - WEAPON_GE_FIRST`**:
GoldenEye's block was defined as *everything to the end of the enum*, and
`NUM_WEAPONS` is the enumerator count, so an appended number made it a 42nd
GoldenEye gun. `gegunsInit()` is a `PD_CONSTRUCTOR`, its `names[]` has a NULL for
the slot that does not exist, `langAddPortText(NULL)` does a `strcmp` on it, and
the process dies during static initialisation - which is why the gate logs were
empty and only gdb named it.

`NUM_GE_WEAPONS` is now anchored on `WEAPON_GE_TASER + 1 - WEAPON_GE_FIRST`, and
`WEAPON_IS_GE()` and `weaponHost()` in `data.h` are bounded by
`<= WEAPON_GE_TASER`. Eight sites read a bare `>= WEAPON_GE_FIRST`, and six of
them mean "one of GoldenEye's" rather than "one of the new ones": whose HUD a
gun draws (`gehud.c`), the watch's gun list (`gewatch.c`), the borrowed-set count
(`modborrow.c`), Slappers Only (`gexplus.c`), whether a Combat Simulator row is
visible (`mplayer.c`), and the remake test in `inv.c`. All six now say
`WEAPON_IS_GE()`. The rule for next time: **`NUM_WEAPONS` is a count, not a
bound**; anything that means "one of a set" has to name that set's end.

### The tables indexed by the thing you are scaling

- `player.ammoheldarr` was `s32 [33]` - exactly full at `AMMOTYPE_ECM_MINE`
  0x20, with nothing spare and no assert. There is now `NUM_AMMOTYPES` in
  `constants.h`, a `_Static_assert` beside `g_AmmoTypes` in `bondgun.c` (a table
  with one row per `AMMOTYPE_*` and only a trailing comment to say so), and
  `modrun.c`'s hard-coded `s32 ammo[33]` - the one copy of that length kept by
  hand, with the comment `// ammoheldarr's length`.
- `multiammocrateslot slots[19] /* indexed by ammotype minus 1 */` looks like the
  same trap and is not: those objects are built from a stage's own records, and
  no stage record can name an ammo type the ROM never had.
- `gunconfig[][5]` in `mainmenu.c` is indexed `weaponnum - 2`, and the fear that
  a new number reads past it is wrong - `menuGetWeaponModelConfig()` bounds-checks
  and returns false, and GoldenEye's guns are already past it. A new number
  without a row simply has no inventory menu-model entry, like every GE gun.
- `botinv.c`'s preference table stops with Perfect Dark's guns and is indexed by
  weapon number. Nothing asks it about a gun without `WEAPONFLAG_AICANUSE`, which
  is how the Rail-Laser is kept out of the simulants' hands *and* off that table
  at the same time. A simulant needs its own charge state to have the gun
  (`aibot->maulercharge[]` is the Mauler's copy), so the flag stays off.

### Two formats grow, one by a bit and one by a byte

A saved setup keeps the curated random weapon list as **one bit per row**, so a
row appended to `g_MpWeapons[]` moves every field written after it by one bit:
`MPSETUP_VERSION_RAILLASER` is 6, and both directions read at
`version >= 6 ? NUM_MPWEAPONS : NUM_MPWEAPONS - 1`. A file that predates a row
selects it - the same reasoning the rows past the old `u64`'s reach already use,
and it keeps a decoded block equal to a live setup, which `mpsetups.c`'s
re-encode of stored blocks depends on. The wire's `RULES.randomfilters` is one
**byte** per row, so that is protocol 36.

Appending is also what the Combat Simulator rows are checked by: `tools/ci`'s
gate asserts `g_MpWeapons[0x21].weaponnum == WEAPON_LASER` and
`0x50 == WEAPON_GE_TASER` by *literal index*, because a check written with
`MPWEAPON_LASER` and friends would pass no matter where the rows actually were.

### Where a charge can sit, and whose charge it is

The gun fires only when its charge is full, and the seam is
`HANDSTATEMINOR_ATTACK_SHOOT_0` in `bgunTickIncAttackingShoot()`: forcing that
minor state not to advance holds the gun up without a shot, which is exactly how
GoldenEye's trigger delay (`gegunsTriggerDelay60()`) and the grenade cook
(`bgunTickIncAttackingGeThrow()`) work, and it is three lines. The shot itself
leaves in `SHOOT_1` (`bgun0f09a6f8()`). `hand->primetimer60` (an `s16`, and the
cook's own field, which is free because one hand cannot be holding both guns) is
the marker that *this press* has fired: one shot to a press, cleared in
`bgunSetTriggerOn()`, which is the only place `triggerreleased` is set - the
release edge.

What the gate counts is `hand->matmot1`, and the reason to move the clock onto
that field rather than keep a frame count is that **everything the player needs
to feel a charge is already hung off it**, all of it in `bondgun.c`:

- the loop that winds up and cuts out - `SFX_MAULER_CHARGE`, started above
  `matmot1 > 0.1f` while the tick says it is charging, pitch
  `0.5 + matmot1/3 + sine wobble` posted every frame, `audioStop`ped the moment
  it is not (`:10689`);
- the model building red, which is not a model part at all: `renderdata.envcolour
  = colourBlend(0xff00007f, envcolour, matmot1 * 50)` (`:13653`). It follows the
  weapon number, so it works over a borrowed model, which is the only reason a
  gun on someone else's mesh gets a glow;
- the shot's own voice, pitched by the charge when the gun has
  `WEAPONFLAG2_CHARGEABLE`: `1.0f - min(matmot1 / 3, 1) * 0.4` (`:2470`), so a
  full charge plays the shot at 0.6 - lower *and* longer, for nothing.

The machine is run from **one** place, `:10781`
(`if (weaponHost(player->gunctrl.weaponnum) == WEAPON_MAULER) bgunTickMaulerCharge();`),
and `weaponChargesLikeMauler()` in `port/src/raillaser.c` is what it asks now -
by `weaponHost()`, so a mod's reskinned Mauler keeps its charge. Inside the tick
this gun has its own branch, because the Mauler's rules are wrong for it: the
Mauler fills whenever its charged *function* is selected, needs two rounds in the
magazine and **pays one out for each unit of charge** (`:10653`), which with
`clipsize 1` would bill a reset its own shot. This one fills only while
`hand->triggeron` with the hand in `HANDSTATE_ATTACK`, pays nothing until the
shot leaves, gives the field back to zero the moment the press is not live (so
the loop stops on the release and the next press starts again at the bottom of
its pitch), and fires itself when the gate is no longer holding it. Its full is
the Mauler's `5.0f` *on purpose*: the cues above are written against that number,
so a lower full would fire a shot that sounds nothing like a Mauler at full
charge and a higher one would sit at the same pitch and colour while the charge
ran on.

`hand->matmot1` is per-hand scratch - the muzzle flash writes it, the RCP-120's
cloak ammo writes it (`:7313`, `:10803`) - so borrowing it means auditing its
writers, and two of them come close enough to matter: `bgunUpdateLaser()`
(`:10095`, wants `FUNCFLAG_LASERSTREAM` on a *function*) and
`bgunUpdateShotgun()` (`:10360`, wants `WEAPONFLAG3_SHOTGUNMODEL` on the gun).
Either would fight the charge and neither is visible from the row, so both are
asserted in the gate. (What was written here the first time - *do not borrow
`matmot1`* - was the right caution and the wrong conclusion: the bot readers go
through `weaponHost() == WEAPON_MAULER` and so cannot pick up a new number, and
the writers are flag-gated.)

**The trap that decides what is *not* widened** is `game_0b0fd0.c`. Two sites
name the Mauler there: `:602` carries the charge into the gun state other
players see (`gset->unk063a = matmot1 * 10`), and `:686` is the Mauler's damage
scale - `damage = (gset->unk063a / 3.0f + 1.0f) * damage`, which at full charge
is about eighteen times the function row's own 1.2. Widening the carry for a gun
whose shot is a fixed Farsight-class 100 would have multiplied it by that same
eighteen. So the presentation sites are widened and the `gset` carry is not:
**the charge is not yet visible on another player's body**, and whoever wants it
must find a path that is not that multiplier. The self-test pins the Mauler's
charged shot as still the damage that scales.

Two flags with one letter between them, and the gun wants exactly one:
`WEAPONFLAG2_CHARGEABLE` is the shot's voice (one reader, `:2470`) and is set;
`WEAPONFLAG3_CHARGEBEAM` is `beam->weaponnum = -3 - (s32)matmot1` at
`gunfx.c:161` and `:192` with the Mauler's texture at `:374`, and would replace
the Moonraker's white bolt with the Mauler's ball. The shot's sound is now the
Mauler's charged shot's (`SFX_805B`), pinned by comparing against
`g_Weapons[WEAPON_MAULER]->functions[FUNC_SECONDARY]` rather than by literal.

Last, a risk taken rather than fixed: the decomp's own comment at `:10674-10687`
records that other places which start a sound and then re-pitch it raise the
main thread above the audio thread between `sndStart` and `audioPostEvent`, that
this block does not, and that there is a *"known issue where the Mauler charge
sound is played correctly then the game proceeds to play other unrelated sound
effects before eventually crashing"*. The Mauler enters that window rarely; a
gun that charges on every press and on every aborted one enters it constantly.
If a crash ever lands in `audioPostEvent` off a charge loop, that is the place.

### The lists a number has to be named in

The gun fired for a week with nothing in the air, and the row's `flags2` were not
the reason: **the beam is created from a whitelist**, not from the row. In
`bgunCreateFx()` (`bondgun.c`) a `switch (weaponHost(weaponnum))` names every gun
that gets `beamCreateForHand()`, and a number it does not name draws nothing -
`LASERBEAM`, `CROSSBEAM` and `LASERFLIGHT` on the row change nothing at all.
Nothing is logged, nothing crashes, and the shot still does its damage, so the
only sign is a bolt that is not there. Three siblings of the same shape, each
found by the same sweep - `grep -rn "case WEAPON_LASER:" src/game`, then decide
every switch that names the gun you are modelled on:

- `chraction.c`'s `makebeam` switch, `default: makebeam = false` - what **other
  players** see trailing from a body. Ours joins beside the Moonraker's.
- `playermgrGetModelOfWeapon()`, whose `default:` is
  `weapon <= WEAPON_PSYCHOSISGUN ? MODEL_CHRSNIPERRIFLE : -1`. Everything this
  fork appends is past `WEAPON_PSYCHOSISGUN`, so the default for a fork number is
  **-1: a body holding nothing**. Named with `MODEL_CHRLASER`, which is the same
  model the `g_MpWeapons[]` row already hands out - and that row is not what this
  switch reads, so a correct row and an invisible gun went together happily.
- **The same switch also decides what the gun looks like on the floor**, and that is a
  different question from what it looks like in the hand: `hi_model` is read only by
  `weaponGetFileNum()` (`src/game/game_0b0fd0.c:553`), the first-person hand and the
  menu picture, while `weaponCreateForPlayerDrop()` and every held-prop site ask
  `playermgrGetModelOfWeapon()`. So the Rail-Laser wore the release's Moonraker in the
  hand and Perfect Dark's wrist laser on the ground until it was given a model state of
  its own, `MODEL_PD_RAILLASER` (`src/include/constants.h`, derived from `MODEL_GE_FIRST`
  because that moves with the version) - the whole of which is in ge-bean.md, "The same
  gun on the floor". **And the switch is not the only path to the floor**: the Combat
  Simulator's weapon spots (`src/game/setup.c:850`) and the Randomizer's crates
  (`src/game/modrandom.c:876`) read the static `g_MpWeapons[].model` and pass it through
  `gegunsFloorModel()`, so fixing the switch alone leaves a spot and a crate wearing the
  old model - and that row's model column has to stay the literal `MODEL_CHRLASER`,
  because a static initialiser cannot name a runtime answer and pointing it at the new
  state makes the pickup invisible for every player without the release installed.
- `currentPlayerGetSight()`, `default: SIGHT_DEFAULT`. Ours joins `SIGHT_ZOOM`,
  where the AR34 whose zoom it copies already sits.
- The equip-sound switch in `bondgun.c`, silent by default: a gun drawn without a
  sound. Named beside the Moonraker's `SFX_PICKUP_LASER`.

Left out on purpose: `chraction.c`'s accuracy-taper list (simulants cannot have
the gun), `training.c`'s mission-help ids (no mission hands it out), and
`botinv.c`'s preference row. Worth knowing while you are in there: the mod hooks
alongside these - `g_ModWeaponSight[]`, `g_ModWeaponBeamTexture[]` - are bounded
by `MODRULES_NUMWEAPONS` 256, so a number this fork appends is still inside a
mod's reach, unlike the weapon-number-keyed `CX`/`RX` files.

This is the fixed-array trap from `CLAUDE.md` in `switch` form, with one
difference that makes it worse: an array read past its bound crashes, and a
whitelist omission draws nothing.

### Where it is held, and what it may not borrow

Three more things the row got wrong in ways no test could see, all found by a
player looking at it.

**`posx` is where the gun sits on the screen, not on the model, and the Moonraker is
this file's one exception.** The row's `posx/posy/posz` reach the hand as its
camera-space translation (`func0f0b131c`, `src/game/game_0b0fd0.c:171`, read at
`src/game/bondgun.c:9851`), and `invitem_laser`'s `-12` is **the only negative `posx`
in `invitems.c`** - every other gun sits 0 to 35, and GoldenEye's own `geOwnPos[]`
(`port/src/geguns.c:1992`) is all positive. A gun copied from the Moonraker therefore
draws left of the crosshair and reads as "held in the left hand", which is a
misdiagnosis worth pre-empting: the hands are two slots (`HAND_RIGHT 0`, `HAND_LEFT
1`) and the primary always goes in the right one (`src/game/player.c:1111-1143`), so
`HAND_LEFT` means a *second* gun, and `struct weapon` names a hand nowhere.
`WEAPONFLAG_ONEHANDED` is what picks the arm set (the held pose at
`src/game/player.c:9205-9237`, a body's grip at `src/game/chraction.c:1508`); a
two-handed row is one without it and without `WEAPONFLAG_DUALFLIP`, which is why
rifles are centred and never mirrored.

**Do not name another gun's animation for a model that has never had one, because
the script carries that gun's part numbers too.** The Moonraker's model has exactly
two animations, equip and unequip, and no reload - it never needed one. Filling the
Rail-Laser's `reload_animation` with `invanim_rocketlauncher_reload` was wrong twice
over: it played the Rocket Launcher's animation on a Laser-shaped model, and its
`showpart`/`hidepart` on `MODELPART_ROCKETLAUNCHER_ROCKET` toggled a part id that on
this model is part of the gun - so **the gun vanished mid-reload**. The class is on
the record with a crash at `port/src/geguns.c:2143` ("the host's part commands name
the host's parts, which on GoldenEye's model are other things entirely"), and it is
the same reasoning that sends the GoldenEye rows' reloads through
`bgunWantsLoweredReload()`. NULL is the stock answer - the PP90, the CC13 and the
watch's own laser all use it - and the engine's lower/raise path takes it from there
(`bondgun.c:1971`), with the noise from `SFX_RELOAD_DEFAULT` unless
`WEAPONFLAG2_NORELOADSOUND` is set on the row.

**The same trap in its purest form: a bare animation id, no script at all.** The
row's `fire_animation` was `invanim_mauler_shoot` - the Mauler's charged-shot
animation, chosen on purpose so the discharge had a hand in it, since the Moonraker's
own shot has none. Every first trigger press twisted the gun through 90 degrees and
back. `ANIM_GUN_MAULER_SHOOT` is the Mauler model's animation data, and the hand's gun
here is posed by the Moonraker's bones, which are not the same joints in the same
places; the id is legal, the model is wrong, and nothing validates it. `NULL` is the
answer - `invfunc_laser_pulse` and `invfunc_laser_stream` both name none, which is how
this model has always shot. A shot animation for this gun means a first-person model of
its own.

So the rule, once: **an animation id is a claim about the model in the hand, not about
the gun.** It appears in two places on a row - the item's equip/unequip and a
function's `fire_animation` - and in an ammo row's `reload_animation`, where the script
carries that model's part numbers as well (above). Sweep all three whenever a fork gun
stands on another gun's model.

**Correction to `4d809eb6f`** ("The discharge plays the Mauler's shot"), also public
and so not rewriteable: the animation half of that is what this bullet is about. The
sound half stands - `SFX_805B` with `WEAPONFLAG2_CHARGEABLE` is a sound id and pitches
with the charge in any model's hand.

**A gate can pin a bug as firmly as it pins a fix.** The self-test asked for
`reload_animation != NULL`, which is what made the borrowed script look like a
decision instead of a guess; the player found the vanishing. When a check is really
"I did not want this field empty", say so in its message and name the alternative
that is actually correct.

**Correction to `41783f6df`'s commit message**, which is public and cannot be
rewritten: it names `leftmodel` and `heldmodel` fields that do not exist here
(`struct weapon`, `src/include/types.h:3325`, has no hand-model field) and says
`WEAPONFLAG2_CAN_DUAL_WIELD` "is what puts it in the LEFT hand", which the paragraph
above disproves - and the row never had `CAN_DUAL_WIELD` anyway. Those came from
reading the donor's GoldenEye tables hours earlier and carrying their field names
into Perfect Dark's. The notes were not wrong; only the message was.

### Can it be reached at all: the wheel, the cycle, and the gadget tests

The gun fired for days before anyone tried to *select* it, because none of this is
driven by `g_Weapons[]` - it is driven by enumerations that stop inside the ROM's own
number space, so a fork number is absent **by construction**, silently, with no model
and no log involved.

- `INV_CYCLEABLE()` (`src/include/constants.h:198`) decides whether next/previous
  weapon stops at an item: `weaponnum < NUM_CYCLEABLE_WEAPONS` (45) plus four
  spelled-out GoldenEye clauses. Read by `invChooseCycleForwardWeapon()` and
  `...BackWeapon()` (`src/game/inv.c:1034`, `:1114`) and by the cheat's step
  (`inv.c:608`). A number past both ranges is never selectable by the cycle.
- `amAssignWeaponSlots()` (`src/game/activemenu.c:790`, `:821`) decides which inventory
  items get a slot in the radial ring - the fork calls that the weapon wheel
  (`port/src/gehud.c:699`). Its filter is `weaponnum <= WEAPON_DISGUISE41 ||
  weaponHost(weaponnum) != weaponnum`, plus three gadgets named by hand. **GoldenEye's
  guns pass the second half for free** - their host is a Perfect Dark weapon - which is
  why this never bit before a fork gun of our own existed: hosting yourself admits
  nothing.
- `bgunIsCycleItem()` (`src/game/bondgun.c:7566`) is the inverse trap: `weaponHost(n) >
  WEAPON_PSYCHOSISGUN` means "gadget", so a fork gun is classed as one and the wheel
  steps *backwards* off it to the pair it was drawn from - the exact behaviour the F3
  note at `bondgun.c:7556` (Surface II, the detonator) exists to prevent, met again
  from the other side.

Name `WEAPON_IS_FORK(weaponnum)` (`src/include/data.h`, beside `WEAPON_IS_GE()`) at such
sites rather than inventing a bound each time: it is `>= WEAPON_GE_TASER + 1 && <
NUM_WEAPONS`, bounded below by the end of GoldenEye's block rather than by
`WEAPON_RAILLASER` so that the *next* number appended is included too - which is the
point - and above by the count, which is one past the last number that exists. It is
`(false)` on the branch of `data.h` where `weaponHost()` is identity. `INV_CYCLEABLE`
spells the bounds out instead of calling the macro: a header naming GoldenEye's numbers
is not guaranteed to have the `weaponHost()` half of the seam, and that macro expands in
three files.

**Still not named, all of them silent rather than fatal** - the sweep that found them is
worth repeating whenever the next number is appended: `menuGetWeaponModelConfig()`'s
`gunconfig[][5]` (`src/game/mainmenu.c:3850`, bounds-checked, so the picture is framed by
its own box rather than a measured one); `var8006aa94pf[]` (`src/game/propobj.c:18845`,
the pickup message's name and determiner, `{ 0 }`-terminated so nothing overruns);
`bgunAutoSwitchWeapon()`'s lists (`bondgun.c:7850`) - it is never switched to
automatically; `g_GeAllGuns[]` and `invAllGunsGives()` (`inv.c:385`, `:561`, both
`<= WEAPON_PSYCHOSISGUN`) - the All-Guns cheat does not give it; and two loops in
`port/src/xblamesh.c` (`:5870`, `:5935`) so its mesh borrows no reflection or sheen.

**Akimbo was listed here as "no Akimbo pair" (`bgunIsPairGun()`, `bondgun.c:7147`) and
that was wrong twice.** Akimbo does not ask `bgunIsPairGun()`: it asks `modCanAkimbo()`
(`modoptions.c:842`), which is "is this a gun" plus GoldenEye's `gegunsNeverPairs()`, and
a Rail-Laser passes both. The tester confirmed it: it holds in either hand. So the row
carries no `WEAPONFLAG_DUALFLIP`, and that is **correct** - the flip mirrors a model into
the left hand, and every gun that carries it is a pistol held with one arm pose in both.
This row is held with the two-handed rifle arms (`ONEHANDED` off), whose left-hand pose is
authored for a right-handed gun brought across the body; the AR34, the sniper rifle and
the Slayer are drawn unmirrored there too (`bgunLeftHandSkipsFlip()`'s note). Akimbo is
centred by hand position alone (`func0f0b131c`), and a mirrored mesh would have its
ejection side and its lettering reading backwards while the arms posing it did not. The
comment on the row used to say the gun "is not one to hold one in each hand", which was
never tested; it now says what is true.

**Two of those are ammunition-type arrays, and neither is the live bug it looks
like.** `g_AmmoTypeWeapons[AMMOTYPE_ECM_MINE + 1]` (`src/game/propobj.c:19446`) has no
`AMMOTYPE_RAIL` row, and that is correct rather than a gap: the table is for ammo
types that *are a whole weapon* (a grenade pickup gives you the grenade), and its
only caller is `ammoHandlePickup()` (`:19544`). A gun on the floor reaches the player
through `invGiveWeaponsByProp()` in the `OBJTYPE_WEAPON` case, which never consults
it - which is why stock leaves `AMMOTYPE_PISTOL`..`AMMOTYPE_RIFLE` at 0. **Nothing to
add, and a row would be wrong.** `bool ammotypesheld[33]` (`src/game/player.c:760`)
has no room for 0x21 either, but its loop is guarded by
`ammotype <= AMMOTYPE_ECM_MINE` (`:771`), so the type is simply excluded from the
co-op / mission-respawn bookkeeping that zeroes unheld types. Not a fault; the
hardening is to size it by `NUM_AMMOTYPES` and drop the guard, so the next appended
type is not excluded by an upper bound nobody re-read. `g_ModPickupQty` and the mod's
ammo setters (`port/src/mod.c:1071`, `:1504`) reject the type too, and that is also
right: those are a **mod's** code's tables, and a mod can only name ammo types that
existed in the stock ROM's. A native fork gun does not go through modconfig, so
nothing here is a bug. The ones that *were* grown are `s32 ammoheldarr[NUM_AMMOTYPES]`
and the `g_AmmoTypes[]` row. This paragraph used to call the first two live bugs;
both were checked at the call site and were not.

**And a third one, which this sweep missed, ended a match with an abort.**
`botFindPickup()` (`src/game/bot.c`) declares `struct prop *ammoproplist[33]` and
`f32 ammodistlist[33]` on the **stack** and indexes them by
`botactGetAmmoTypeByFunction()` with no bound, so a bot heading for a dropped Moonrailer
wrote one element past both and the stack canary caught it. It is the same error as
`ammoheldarr`, in the same batch, and `ammoheldarr` even carries a comment saying "not
33, since the fork's Rail-Laser's AMMOTYPE_RAIL" - so the rule was known and applied
where somebody was already editing the line. **The sweep stopped at the tables with
names**, and a stack local has none. So grep the *number* as well as the enum
(`grep -rn "\[33\]" src/`): a hard-coded old count does not contain the word AMMOTYPE and
answers to no search for it. Now sized from `NUM_AMMOTYPES` with the write bounded too,
because that index comes from a function which answers with any type the game has and
being one behind there costs a smashed stack, not a wrong score. In a crash report the
signature is signal 6 with `__stack_chk_fail`/`__fortify_fail` among the libc frames
(crash-reports.md), and from the player's side it was "crashes at the start when there is
a simulant in the game" - which is the whole diagnosis, since only a bot runs a pickup
scan. `--test-raillaser` now walks every weapon through that function and asserts its
type fits, and asserts ours is the highest type there is, which is why not one stock gun
could ever have tripped this.

### The pickup message, and the crate that held nothing (2026-11-15)

A tester's one line - "picking up rail ammo seems to say 'picked up .'" - was the whole
report, and it named two bugs that neither a build nor a gate could see.

**The message.** `ammotypeGetPickupName()` and `ammotypeGetDeterminer()`
(`src/game/propobj.c`) are switches over the ammo type, and neither had an
`AMMOTYPE_RAIL` case. A type with no case appends nothing: no name from the first, no
"a"/"some" from the second, and the plural "s" is skipped too, so the message came out
as exactly `Picked up .`. `ammotypePlayPickupSound()` was missing the same case, so the
pickup was **silent** as well - the one pickup class with no sound at all. The name is
`langAddPortText("rail charge")`, the golden bullet's own route
(`AMMOTYPE_GOLDENGUN`), because no language file has a string for a type the ROM never
had. The rule: a new ammo type has to be named in **three** switches, and the failure
is a message that reads like a formatting bug, which is why it invites a hunt in the
string code rather than in the enum.

The Bowcaster learned the same lesson twice over. It had no case in any of the three, and
where the crossbow's case sent it to `L_PROPOBJ_045` ("bolt"), a crate beside the gun read
"some bolts" as though it held crossbow supplies, for ammunition the two guns cannot
swap. It is a **plasma bolt** (`ammotypeBowcasterText()`), and it needed a determiner case
of its own rather than the crossbow's "some" group, which would have said "some plasma
bolt". The NTSC builds name ammunition through those switches; PAL and JPN read a static
`nameinfo` table instead (`var8006a944pf`), and a static initialiser cannot hold
`langAddPortText()`, so `ammotypePortNames()` fills the row's words the first time a
pickup message asks. That table has **no row at all** for `AMMOTYPE_RAIL`, so the
Moonrailer's message is empty on those two builds - the same class of bug, found and left.

**The crate.** Every multiplayer weapon spot is followed by two multi-ammo crates
(`mp_setup*.c`), and `setupCreateProps()` stocks the crate beside a spot from the
spot's own `priammotype` - but only while it fits the record. An arena's crate is
nineteen `{ modelnum, quantity }` pairs, one an ammo type minus one, and that length is
not merely cosmetic: `setupGetCmdLength()` answers with `sizeof(struct multiammocrateobj)`,
and that is the **stride the whole setup stream is walked by** - the same walk reads
GoldenEye's own stage files (`setup.c:1813` loads a stage's setup by offset and steps
command to command). Widen the record and every command after the first crate in a stock
level is read out of alignment, which is the trap in "just raise the nineteen". The
macro in `props.h` and the struct in `types.h` have to move together for the same reason.
`AMMOTYPE_RAIL` is 0x21 and `AMMOTYPE_BOWCASTER` 0x22, so both were dropped by the old
`type < 20` guard, and the crate beside such a spot was drawn **holding nothing at all** -
and a crate with nothing in it is not a thing to pick up (`objTestForPickup()`'s `ignore`
scan), so it was never offered either. From the sofa that is indistinguishable from a bug
in the gun, which is what it was read as.

What the record cannot carry now goes on the crate's **prop** instead, as a list:
`struct ammocratepair { ammotype, quantity }`, one `extrapairs` pointer per prop
(`types.h`, NULL from `propAllocate()`, since props are recycled). A list rather than a
fixed array of every ammo type, because the prop table is `maxprops` deep and sized by
`sizeof` - a per-prop array of `NUM_AMMOTYPES` pairs would pay for ammunition types on
every door, camera and lift in the level. `setup.c`'s `setupAddAmmoCratePair()` fills it
from the spot's row after the crate is built, from the stage pool, so it is gone with the
level; it writes only the types the record has no pair for, so a type inside the nineteen
is never handed over twice. Both halves of the pickup read it - `objTestForPickup()`
offers the crate, `propPickupByPlayer()` gives it through the same `ammoHandlePickup()`
the record's pairs use - and so do the bots, in three places (`bot.c`: the give, the
"worth walking to" test, and the interest scan). Those three were hand-typed `19` /
`0x13` loops, so a bot would have stood beside a crate of plasma bolts and never taken or
even approached one. Only the prop grows (8 bytes), and the prop crosses the net as an
index and is allocated by `sizeof` (`varsreset.c`, `netents.c`), so nothing else moves.
The single-ammo-crate record (`ammocrateobj`) has never had this problem: one type, no table.

So a new ammunition type needs nothing new here: give the spot's `g_MpWeapons` row a
`priammotype` past the nineteen and its crate carries it, in single-player, co-op, Combat
Simulator and net alike.

Diagnosing it was the harder half, because every refusal is silent. `--pickup-trace`
(with `--log`) says which gate refused and with what numbers: `out of space for it` names
the reserve against the type's capacity, `nothing in it Bond cannot already carry` names
the empty crate, and `regenerating` in `prop.c` covers the respawn cooldown, which looks
identical from the sofa. Note that with Infinite Ammo every reserve is full and the crate
gate - unlike the weapon gate - has no cheat exemption, so every crate reads `out of
space`. The gun's own pickup remains the other way in (`OBJTYPE_WEAPON`), as it is for
the Laser and the Moonraker, which have no ammunition type of their own.

### What the gate sees

One warning about editing that gate: it uses a `fail()` helper, and for a while
`raillaser.sh` was the only gate under `tools/ci/` that *called* one without defining it.
Bash answered `fail: command not found`, carried on, and printed `as expected` with exit
0 - five checks that could not have failed, looking exactly like five checks that passed.
Put a check in and then break the code on purpose to watch it report. The other 24 gates
define `fail()` and accumulate a status; this one leaves at the first bad thing.

`tools/ci/raillaser.sh` runs `--test-raillaser` (`raillaserSelfTest()`, in
`port/src/raillaser.c`, which is also where `raillaserOwn()`,
`raillaserCharge60()`, `raillaserChargeFull()`, `raillaserChargeRate60()` and
`raillaserCharging()` live so that `bondgun.c` has a handful of one-line hooks
instead of a weapon number sprinkled down it). 49 checks: the row through the
accessors the game itself uses (`bgunGetAmmoTypeForWeapon()`,
`bgunGetAmmoCapacityForWeapon()`, `aimsettings->flags`, the name id, the absent
`WEAPONFLAG_AICANUSE` and `WEAPONFLAG3_FREESHOTS`), the number's neighbours by
literal index, `NUM_GE_WEAPONS == 41`, `WEAPON_IS_GE()` both ways and
`weaponHost()` on itself, the charge by *level* (a hair short of full holds, at
full fires, spent holds, and the rate fills it in the length the gun says),
`weaponChargesLikeMauler()` three ways, `WEAPONFLAG2_CHARGEABLE` set and
`WEAPONFLAG3_CHARGEBEAM` absent, neither of the two other writers of the charge
field asked for, the shot's sound equal to the Mauler's charged shot's, that the
reload names **no** animation rather than another gun's, that `posx` is positive and
`WEAPONFLAG_ONEHANDED` is off, `playermgrGetModelOfWeapon()` giving the Moonraker's
model rather than the -1 its default reserves for a fork number, `INV_CYCLEABLE()` on
the gun itself with `WEAPON_IS_FORK()` false for the Moonraker's and GoldenEye's
numbers, and a setup block written and read at version
6 next to a version 5 block read at 81 bits.

The two beam whitelists have no accessor, so the script greps for the number
sitting beside the Moonraker in each and says which one fell out. That is a text
check, and it is the honest shape for a failure that writes nothing: a missing
bolt has no log line to grep and no stack to symbolise.

The rows themselves - `invitem_raillaser`, `invfunc_raillaser_charge`,
`invammo_raillaser` - have **no declarations outside `invitems.c`**, so the test
asks the questions the game asks rather than naming the objects. The gun's name
text comes from `langAddPortText()` (the port text bank, 512 entries, ids
`(LANGBANK_PORT << 9) | i`, the string static and ending in a newline like the
language files') because `L_GUN_*` ids are the ROM's and this name is not; that
is set in `raillaserInit()` from `port/src/main.c`.

What it cannot see: that one and a half seconds feels right, that the reload
animation is the Rocket Launcher's borrowed for now, that the zoom is the AR34's
20° on the aim input, and everything about the look - the gun still wears the
Moonraker's model, hands, firing sound and pickup sound, and GoldenEye XBLA's
Moonraker over it is the step still to do.

### Why that step is not the `geslappers.c` shape it looked like

The borrowed-model precedent is `geslappers.c:245-289`: register a file, put the
file id in `hi_model`/`lo_model`, swap `g_Weapons[n]` between two defs on the
stage boundary. For a *GoldenEye XBLA* gun it is not that, and the two reasons
are worth having down before anybody tries it:

- **An alias name is one slot and one host, globally - so a second gun needs a
  second name.** `romdataRegisterAliasFile(name, hostFileNum)` (`romdata.c:743`)
  keys on the *name* and keeps a single `alias` host number that every later
  registration **overwrites**, and the first-person lookup recognises a row by
  *pointer* on that name (`gebean.c:1158`). So `gun/laser` - the name the
  Moonraker's row already owns - cannot be skinned onto two hosts at once, and a
  Rail-Laser that registers it would silently move the Moonraker's own gun.
  This one is solvable, and solved in the tree already: the name and the XBLA
  asset are separate fields of the row, and `fpWatchRows` gives `gun/ppk` a
  second name for the watch face (`gebean.c:569`, `607`). A Rail-Laser row needs
  its own name literal over the same `gun/laser` asset - not a new asset, which
  matters because the geometry is the player's and cannot ship with us.
- **A Bean gun is not a model, it is a pile of per-index machinery.** The first
  person slot lives in `gebean.c`'s `fpSlot[ARRAYCOUNT(fpRows)]`, and the grip
  placement, the sight cards, the muzzle flash and the round state all sit behind
  guards of the form `!fpSlot[i] || g_GeWeaponDefs[i].hi_model != fpSlot[i]`
  (`gebean.c:14064`, `14268`, `14288`, `14332`) with `i` the *GoldenEye* index.
  Point a non-GoldenEye weapon's `hi_model` at that slot and the mesh draws
  without the placement pass that makes it sit in a hand.

So the seam looked like one of: teach `fpRows[]` and its per-index machinery that a
row can be a Perfect Dark weapon; or reuse the Moonraker's slot only when the Bean
look has already registered it, and stand in otherwise (small, cannot move the
Moonraker, but the railgun's own look then only exists where GoldenEye's does). The
first is what was built, and the alias-name sharing that made it look hard turned
out to be the way in rather than the obstacle: two names over one release asset is
what `fpWatchRows` already does, so the Moonrailer got a row of its own -
`GpdMoonrailerZ` over `gun/laser` - and the Moonraker's fit stayed exactly where it
was. The whole thing, and the Covert Modem an unguarded GoldenEye accessor reads
instead of this row, is in ge-bean.md ("As built: the Moonrailer's row").

The stand-in - `FILE_GLASER`, Perfect Dark's own Laser, which is what
`invitem_raillaser` is written with - is not a placeholder to be ashamed of either:
it is the answer for a player with no GoldenEye XBLA package, and it is the file the
gun's own definition carries, which is what another player's hand holds (a body's
gun comes from `playermgrGetModelOfWeapon()`, a chr model, not from this file).
What the alias reaches is the file number, and the hand draws whatever `hi_model`
holds - loading that file is what makes the built mesh exist, since the build is
keyed on the name (the `g_GeWeaponDefs[i].hi_model != fpSlot[i]` guards in the
accessors at `gebean.c:14161, 14429` are that convention written down: the def
carries the alias). GoldenEye's 25 rows do the same to their own defs, so a gun
dropped on the ground spawning from an aliased `hi_model` (`game_0c0920.c:78`) is a
case that already happens for them; still worth a glance for ours.

The accessors that ask for a muzzle offset, a watch face or a card are
`GE_GUN_INDEX`-guarded and read `g_GeWeaponDefs[]`, so all of them answer "nothing"
for the Moonrailer: those are the slice that maps a weapon number to the row, and
without them the gun draws and simply has no muzzle flash origin.

## Start Armed: Loadout mode (2026-11-24)

A fourth Start Armed option, Loadout, makes the first two weapon-select slots
the two guns every player starts with each round (single wield, first equipped,
full magazine). Those two slots place no map pickup - the players already have
them - while the spare slots do spawn and take TICKS(4800) to come back instead
of the usual 1200. Zombies uses the same mechanism: its survivors get the two
guns (default Falcon 2 + PD Shotgun, half ammo), host-customisable from the
Weapons page's first two slots; infected players and sims keep fists and cannot pick
up guns (the existing role guards). In every other mode, Loadout is for all
players and sims on every machine.

The guns come from the Weapons page's first two slots ("1:" and "2:") in
every mode - that is where a player editing a Loadout expects to set them.
Those slots are already carried to clients in RULES. Zombies uses the same
two slots, seeded with Shotgun + Falcon 2 when the mode is selected; slots
3-6 are greyed out there (the floor pickups a Zombies arena never places).
A host who wants different zombie guns changes slots 1-2 in the Weapons page
rather than a second set of rows in Zombies Options - those duplicate rows
were removed. The separate Mod.LoadoutWeapon1/2 config keys (NETKEY_SYNC)
remain as a fallback for a slot left unset (row 0). Protocol bumped to 43: an
older peer would clamp Start Armed=3 back to Fiesta and disagree about kits
and pickups. Rows resolve against the live g_MpWeapons[] at startup
(mpLoadoutResolve) so a mod renumbering its guns cannot leave a row naming
nothing; the defaults are found by weapon number.

Zombies joins the two fixed-loadout modes in the loadout snapshot/restore:
selecting it saves the player's own six slots and leaving it hands them back,
so a later Combat match does not inherit the zombie pair. The Weapons tab
itself stays open in Zombies (slots 1-2 are editable) - only the whole-tab
grey of Instagib and Plasma Tag is not applied.

The per-row grey is a `MENUOP_CHECKDISABLED` case in
`menuhandlerMpWeaponSlot` (`src/game/mplayer/setup.c`); the six rows carry
their slot index in `param3`, and the handler disables the ones at 2 and up.
It used to also require `g_Vars.normmplayerisrunning`, but that flag is set
only in `mpReset()` at match boot and is false while a player sits in the
Weapons page choosing Zombies - so in the one place that matters all six
rows stayed selectable and slots 3-6 merely showed "Nothing" (2026-12-04).
The scenario field alone now gates the check. `fixedLoadoutSelfTest()`
(`scenarios.c`) calls the handler with the running flag false and checks all
six rows, so `tools/ci/raillaser.sh`'s fixed-loadout run catches a return of
the old guard; `tools/ci/closeencounters.sh` pins the return statement itself.

mpGetMpWeaponByLocation() counts the nth enabled slot with wraparound - a
location is not a slot index - so placement now asks for the chosen slot via
an out-param and suppresses pickups for slots 0-1. Clients have no regen timer
(objTick defers to netPuppetObjTick); a taken pickup is published as NETOBJ_GONE
and the host owns the countdown, so the long respawn needed no wire change.

tools/ci/loadouttest.sh pins the self-tests and the spawn/suppression wiring;
tools/ci/netloadouttest.sh runs a loopback pair and checks both machines hand
out the same pair in Combat and that Zombies survivors get it while the
infected get fists.

## A bot's two ways to an item, and the one scorer that matters (2026-11-29)

A simulant reaches a world item one of two ways, and only one of them
considers the item at decision time. The walk-over path (botCheckPickups →
botTestPropForPickup → botPickupProp, all src/game/bot.c) scans the current
room and its neighbours and fires the eligibility guards at arrival. The
fetch path is botFindPickup() (src/game/bot.c): the one scorer that assigns
`aibot->gotoprop` and plans a route to it - every fetch entry point (the
main loop, the last-resort ANY pass, and the critical-pickup polls that
bounce a bot out of ATTACK/FOLLOW/DEFEND) goes through it. It consults
neither walk-over guard, so guards written only there are silent at decision
time: the original Zombies infected guards did nothing to stop a Skedar
deciding, walking, and being refused at the prop, re-deciding every tick -
the fetch veto now sits inside botFindPickup itself. The only role-aware
filter it asked was botinvAllowsWeapon() (botinv.c), which the BOTTYPE_FIST
melee-only profile also relies on as its one enforcement point - so a
fist-sim keeps fetching close-range-configured guns too; there is no
profile to switch to, only scenario gates in the shared engine (the pattern
the infected speed multiplier already used).

The fetch stamp is the other trap: OBJFLAG3_ISFETCHTARGET marks a prop a
bot is heading for so other bots' scans skip it, and the stock code cleared
it only on a successful pickup (botPickupProp) - a fetch that was refused,
or that the bot died walking, hid the item from every bot for the rest of
the match. botReset() now releases the stamp when it forgets a respawn's
gotoprop. And role flips need no state work of their own: Zombies respawns
sims in place each round through botSpawn(chr, true), whose reset clears
the fetch target and re-kits survivors.

netcloseencounterstest.sh asserts the veto's `zombies: fetch refused` trace line on
the host per case (the host runs the bot AI); the first run logged 38
infected and 35 survivor refusals across the four cases.
