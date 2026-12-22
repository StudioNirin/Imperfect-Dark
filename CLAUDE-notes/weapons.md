# Weapon behaviour belongs on the weapon

## Digest (moved from CLAUDE.md, 2026-09-30)

The entries CLAUDE.md carried for this note, verbatim. The sections below are
the long form.

- **The CamSpy launched into a wall** — a launch tests only the player's line of sight to the spot, so a wall beside the line put the CamSpy's body (radius 26) into it and every move after collided: it could not fly on or change height (pre-existing, every CamSpy mission). `eyespyFitLaunchPos()` finds the nearest spot the body fits in. See "The CamSpy's launch spot". A second cause, on a mod: the CamSpy's floor is 30 only on the stages `eyespyTryLaunch()` names (G5 Building, the CI) and 80 elsewhere, and a mod can move them - Offices did, for its vents (mods.md, "Offices (Oofjay)").
- **Weapon numbers, `flags2`, converting a `weaponnum` comparison** — [weapons.md](CLAUDE-notes/weapons.md): the four checks, and what is deliberately not converted; a launcher branch keyed on the number must test the function's type, or a mod's table crashes it; and **weapons past the stock table** (2026-09-15, GoldenEye's guns 0x5e-0x76): every switch or `==` on a weapon number asks `weaponHost()`, range tests were decided one by one because some guard arrays indexed by the real number, and the check that stock is unchanged is a seeded match compared pixel for pixel
- **Deployable sentry variants** - the three Laptop Gun variants, their deployment ammo and cadence, setup versions 22-24 and protocol 58; see "Deployable sentry variants (2026-12-21)" below.


The game decides a lot by comparing the weapon number - `if (weaponnum ==
WEAPON_SHOTGUN)` - which is a question a mod cannot answer, because a mod that
brings its own guns numbers them its own way. GE-X patched 28 functions in
`bondgun.c` and 31 regions in `propobj.c` for exactly that reason, nearly all of
them number swaps; `tools/modcodediff` says which functions a given mod cares
about.

So the behaviour moves onto the weapon:

- `struct weapon.flags2` - a second flags word, the first having all 32 bits
  spoken for; and `.flags3`, since the second filled up too (2026-09-07). 35
  behaviours so far, read with `weaponHasFlag2()` / `weaponHasFlag3()`; the
  name table in mod.c says which word each is in.
- `struct weapon.pickupsound` and `.unequippedreloadindex` - where the answer is
  a value rather than a yes.
- `struct weaponfunc.flags` - for what belongs to one *function* of a weapon
  rather than the weapon. The Dragon is a rifle until you throw it down and then
  it is a mine. Read with `weaponfuncHasFlag()`, or `gsetHasFunctionFlags()`
  where a `gset` is to hand.

A modconfig `weapon`, `weaponfunc` or `tvscreen` block sets any of them:

```
weapon 15 { unequippedreload 1 unequippedreloadindex 1 pumpaction 1 }
weaponfunc 21 1 { proximitymine 1 }
tvscreen 5 { sameas 3 }
```

## Converting another one

`bondgun.c` still has around 60 of these comparisons and `propobj.c` around 63
(2026-09-07; the `case WEAPON_X:` labels are another 170 and are dispatch, below).
Three checks before the edit, one after. Each of them has already caught a
silent bug.

1. **Is the weapon definition shared?** Three are: `invitem_keycard` by eight
   numbers, `invitem_hammer` by four, `invitem_rocket` by the rocket and the
   Skedar rocket. A field on the definition cannot tell those apart, and the
   rocket pair genuinely want different answers - opposite ones, in
   `objTestForPickup`. Those tests stay keyed on the number, with a comment.

2. **Is the *function* definition shared?** Ten are, and this bites harder.
   Flagging the five functions that leave a proxy also flagged the timed mine,
   which shares its threat detector with the proximity mine. "Is a proximity
   mine" ended up a weapon flag for the mine and a function flag for the three
   that only become one on their second function.

3. **Does the flag's set differ from the list *inside its enclosing
   condition*?** A flag can be exactly right in isolation and still change
   behaviour. Substituting `FUNCFLAG_PROXIMITYMINE` for the Dragon clause in
   `objDamage` would have armed the N-bomb, which carries that function flag but
   is not on the explodes-when-shot list. `FUNCFLAG_WALLHUGGER` would have set
   the Devastator hugging walls, because the wall hugger function is the
   launcher's own and already carries `FUNCFLAG_STICKTOWALL`.

4. **Afterwards, dump the sets and compare them against the lists you replaced**,
   resolved through the `g_Weapons[]` designators so a shared definition shows up
   as all of its numbers. For a function flag, enumerate all 188
   weapon-and-function pairs - a shared function is invisible from the weapon
   side. For a mapping, read the old chain back out of `git show HEAD:` and
   compare entry by entry.

   This is not optional. Appending a second `flags2` initialiser to a weapon that
   already had one is not a duplicate, it is the next field: that put
   `WEAPONFLAG2_LANDSONHIT` into `unequippedreloadindex` and gave the remote mine
   a reload index of 32, and it built cleanly.

`g_Weapons[]` is written with designated initialisers - `[WEAPON_SHOTGUN] =
&invitem_shotgun` - so a behaviour can no longer land on the wrong gun by
miscounting, with a `_Static_assert` tying its length to the enum. It was a
positional list until the first of these conversions.

## What is deliberately not converted

**Dispatch is not behaviour.** `objLand` picking `boltLand` or `knifeLand` by
weapon number, and the `case WEAPON_X:` labels in `bondgun.c`, are jump tables.
A function pointer on the weapon would do it and would be a different kind of
change - moving code identity into data rather than parameters.

**A weapon-and-function test keeps its function half literal.** `weaponTick`'s
grenade fuse is `FUSETIMER && gunfunc == FUNC_PRIMARY` (2026-09-07): the
number was the mod's to renumber, `FUNC_PRIMARY` is not, so the flag replaces
only the number and the function test stays beside it. The same shape did the
timed mine (`TIMEDFUSE`), the remote mine (`REMOTEDETONATED`), the grenade's
held time coming off its fuse and its secondary's bounce (`PINBALL`). What stays
by number there: the grenade round's and the rockets' ticks (projectile numbers
no mod renumbers), the N-bomb's storm (GE-X leaves 31 alone everywhere), and
the Devastator's wall hugger. Where a mod renumbers *both* halves - GE-X's
Moonraker streams from its primary, so the laser's `29 && 1` became `22 && 0`
at three sites - the test is a function flag, `FUNCFLAG_LASERSTREAM`, read as
(weapon, function) pairs by a `FUNCFLAG_SITES` row and written as a
`weaponfuncflags` block (mods.md, "The laser's stream is a function flag").

**Some are one weapon with one quirk** whose intent is not visible from the
surrounding window - the remote mine's left-hand rule before it was understood
as the detonator hand. Naming those from a guess is worse than leaving the
comparison in place. The combat knife's sites in the hand state machine were
this until read together (2026-09-07): four places that are one reload quirk,
`WEAPONFLAG3_KNIFERELOAD`.

**A list that is the function types can be the function types.** The bots'
throwable list was exactly the weapons with a throw function, and
`botactIsWeaponThrowable()` asks the table now - with the mines' rule kept
(a weapon thrown by its primary is throwable whichever function is asked
about), because the first draft lost it and the dumped set said so.

## A number does not say what the function is

`chrTickShoot()` decided "this is a launcher" from the weapon number and cast
`functions[weaponfunc]` to `weaponfunc_shootprojectile`. With stock's table that
is true by construction; with a mod's it is not: GE-X puts its timed mine in the
Crossbow's slot (0x1b), a throw function 0x24 bytes long, and the cast read
`projectilemodelnum` out of whatever followed it. Guards Alerted! with Random
weapons rolled that slot on GE-X's Runway, and the guard's first shot crashed in
`setupLoadModeldef()` (the tester's backtrace) or, when the garbage happened to
be a mapped address, built a projectile with no bbox and crashed in
`projectileTick()` a tick later - one bug, two faces (2026-09-06).

The rule: a branch keyed on the number tests the function's type before it
casts (`chrGetProjectileFunc()`; `bgunCreateFiredProjectile()` already did),
`weaponCreateProjectileFromGset()` refuses a model number outside
`g_ModelStates`, `bgunCreateThrownProjectile2()` refuses a function that is not
a throw, and the guard gun list goes through `modAlarmCanChrFire()` - the
primary function must shoot - because the list is stock numbers and the AI has
no attack for anything else.

The Reaper's mechanics are `WEAPONFLAG2_MINIGUN` (2026-09-06): the barrel
spin (`bgunUpdateReaper()`), the trigger-held spin-up in the melee state and
the switch into it, the shot every third burst tick, the three muzzles and two
eject parts, the aim jitter, the smoke, the grinder's boost scale and the
simulant spin-up. GE-X's Gold PP7 sits in the Reaper's number (0x14) and spun
in the hand with green smoke; its Reaper is at 0x23, at the stock Reaper's
address, so the import's by-address inheritance gives it the flag. The switch
into the secondary now also asks that a secondary exists - a mod's minigun has
no grinder. Still keyed on the number, as jump tables: the equip sound in
`bgunTickIncChangeGun()`, the spark colour in `propFindAimingAt()`, the beam
list in `bgunCreateFx()` and the chr weapon lists.

**The hit sounds are three flags, read out of the mod's code by running it**
(2026-09-07). `bgunPlayPropHitSound()` and `bgunPlayBgHitSound()` picked a
sound by number: the knife and the bolt ring (`WEAPONFLAG2_BLADEHIT`), the
laser crackles (`WEAPONFLAG2_LASERHIT`), and unarmed or the secondary function
of five pistols lands a blow (`WEAPONFLAG2_BLUNTMELEE`, with the function in
use being melee - `bgunIsBluntMelee()`; the type alone would have taken the
Reaper's grinder and the Tranquilizer's injection, check 3). GE-X renumbered
the first two (knife 26 -> 2, laser 29 -> 22, its Moonraker at the Dragon's
address, which inheritance by address could never have flagged) and rewrote
the pistol list to {3,4,5,17,19,20}, every one a pistol whose secondary is a
melee function. Following constants through a rewritten list is not a
reading, so the importer runs the function for every weapon number, on a chr
with either function and on an object, with the sound tables it copies to its
stack seeded with markers (`HITSOUND_SEEDS`), and reads which sound it stored
- the chr branch's in one stack local, the object branch's in another. The
result is `weaponflags FLAG { clear N... }` lines for the whole table, a
block that exists for this: a flag *list* rather than a weapon's flags, and
`clear` because a slot that sits at a stock definition's address inherits its
flags and the mod's code may not agree. GE-X's chr branch gives the blade to
nobody (its knife thumps on a chr and rings on a wall); one flag cannot say
that, so the flag follows the object branch and the report says so. Slots
41-43 share slot 3's definition and get its flag with it.

**A flag's list can be read from the mod's code** where the game tests one
number (2026-09-07): `FLAG_SITES` in both importers names a flag's sites as
(function, stock constant), the compare chain at each is read
(mods.md, "One weapon that became two"), and `weaponflags FLAG { clear ...
}` is written when every site agrees. Pump action, the small pistols'
casing (`WEAPONFLAG2_PISTOLCASING`, the four in `casingCreateForHand()`)
the magnums' no-eject (`NOCARTEJECT`, two sites), the sticks-where-it-lands
list (`STICKSTOWALL`), the thrown blade's four embed sites in
`projectileTick()` (`BLADEHIT`), the shotgun's distance falloff and the
FarSight's shield-piercing in `chrDamage()` (`SHOTGUNDAMAGE`,
`PIERCESSHIELD`), and the laser's beam in `beamRender()` and `beamCreate()`
(`LASERBEAM`, `CROSSBEAM`, `LASERFLIGHT`; the Cyclone's `FAINTTRACER`), the
shotgun's pellets in `handTickAttack()` and the simulants' laser clip and
RC-P120 cloak in `botTickUnpaused()` (`PELLETS`, `BOTLIMITLESS`,
`WEAPONFLAG3_CLOAKAMMO`), and the shot's no-bullet-hole, through-walls and
no-sparks tests in `shotCalculateHits()` and `objHit()` (`NOWALLHIT`,
`WEAPONFLAG3_XRAYSHOT`, `WEAPONFLAG3_NOSPARKS`) are read that way;
the chargeable flag's two sites disagree in GE-X and it is reported
instead. Adding a converted site to that table is how a mod's list reaches
the flag. The Reaper's two casing tests in `casingCreateForHand()` are
`MINIGUN` and are not in the table: GE-X zeroed them, as it did most of
its Reaper sites, and the flag stays on the definition on purpose.

**The thrown weapons' kinds and the gun models' updates are flags3**
(2026-09-07, mods.md "The number sites: weapon_tick ..."): eighteen of them,
each a `FLAG_SITES` row, every one of GE-X's renumberings in `weapon_tick`,
`bgun0f0a5550`, the two thrown-projectile functions, `obj_damage` and
`bot_is_obj_collectable` read. Two more shapes a row can name besides a chain:
`'imm'`, one immediate at an address (a constant hoisted into a register for
the whole function, or loaded in the delay slot of the branch that skips its
body - `weapon_tick` does both), and `'range'`, an `slti` pair (the Falcon 2
laser sight's `2 <= w < 5`). And `FLAG_BYNUMBER` takes out of a chain what is
not the flag's: a shared definition the port keeps testing by number (the
rocket in `obj_damage`'s list, the Skedar rocket in the bots'), or another
flag's test sharing the body (the Reaper's, `MINIGUN`, before the shotgun's in
`bgun0f0a4e44`). The per-weapon model updates (`SHOTGUNMODEL`, `SNIPERSCOPE`,
`LOADSLIDE`, `REVOLVER`, `HELDROCKET`) are the `MINIGUN` precedent: code
identity as a flag, because the alternative leaves GE-X's pistol at 19
animating as a shotgun. `HELDROCKET` tests the function's type before its
cast, like `chrGetProjectileFunc()`.

Reproduce a guard fight headlessly: copy the tester's `pd.ini` (Guards
Alerted!, Random, Akimbo) into the scratch savedir, boot Runway under gdb with a
Python breakpoint on `weaponCreateProjectileFromGset` that prints the calling
`chrTickShoot()`'s `gset` and the chr's `weapons_held`, and fire now and then
with a real mouse press; the guards arrive and shoot within a minute.

## How a mission arms the player, and why Start Armed has to go through the script

Three things put a gun in the player's hands at a mission start, in this order,
and only the last one sticks:

1. `playerReset()` reads the intro's `INTROCMD_WEAPON` commands into the
   inventory and `g_DefaultWeapons`, then calls `player0f0b9a20()`, which
   equips them. This runs **before** `playerSpawn()`.
2. `playerSpawn()`. In a match the `else` branch under `mplayerisrunning`
   gives Start Armed's gun; a mission never reached that branch at all, which is
   why Start Armed and Akimbo did nothing in solo until 2026-09-06.
   `playerSpawnWeapons()` is now called from both.
3. The stage script's `chr_draw_weapon` (`aiChrDrawWeapon()`, command 00ec),
   a few frames in, during the intro cutscene. The Villa has **no** default
   weapon (`g_DefaultWeapons[HAND_RIGHT]` is `WEAPON_UNARMED`) and draws the
   sniper rifle this way at frame 5; the command equips the right hand and
   empties the left, over whatever step 2 did.

So the spawn's choice lives in `player->spawnweaponnums[]` and
`aiChrDrawWeapon()` applies it instead of the script's gun when the spawn
changed the hands, or doubles the script's gun under Akimbo. The left hand is
equipped first: `bgunEquipWeapon2(HAND_LEFT, x)` records `leftwant`, and the
right hand's switch pairs against it; the other order carries the *previous*
right-hand gun into the left, which is the mixed-pair pickup behaviour.

Nothing re-equips at the cutscene's end. Trace it with gdb breakpoints on
`bgunEquipWeapon2` rather than reading for it - the frame-5 draw was invisible
from the code.

`mpGetSpawnWeapon()` now answers outside a match too: Random rolls every gun
(the unlock test is the Combat Simulator's), First Weapon is -1 there.

## Mission Respawn rides the co-operative restart

A solo death is `playerDieByShooter()`, the death animation, a fade to black,
then `mainEndStage()` from `playerTick()` (the "Handle mission exit on death"
block). `modrespawn.c` sets `dostartnewlife` there instead, and `lvRender()`
calls `playerStartNewLife()` for it - that call is not multiplayer-gated. The
solo death body lives in gunmem; nothing special takes it down, the ordinary
per-tick `playerRemoveChrBody()` does once `isdead` is false, and bgun takes
its memory back. What had to change in `playerStartNewLife()`: the position
(`posdie`, not the spawn pad), the inventory (the co-operative branch keeps
it), and the hands (`modRespawnGetWeapon()`, not another Start Armed roll).

Test it with `gdb -p PID -ex 'call (void)playerDie(1)'`; a death to respawn is
about five seconds. A HUD message of the default type lasts 80 ticks, so a
screenshot two seconds later misses it; `hudmsgCreateWithDuration()` is the
longer one. Reading `g_HudMessages[0].state` from an attached gdb showed 0
while the message was on screen - trust the screenshot, not that field.

## Weapons past the stock table (2026-09-15)

GoldenEye's guns are weapon numbers 0x5e-0x76 (`WEAPON_GE_FIRST`,
`NUM_WEAPONS` 0x77; ge-bean.md has the rest). Each stands on a Perfect Dark
host - its definition is built from GoldenEye's own row, drawn on the host's
model and run by the host's engine (ge-bean.md, "A GoldenEye gun's definition
is built, not copied from its host") - and **every test of a weapon by number
asks `weaponHost()`** (data.h,
static inline, identity for a stock number): a copy fires, sounds, animates and
aims as its host. What keeps the real number is what is the weapon's own - its
`g_Weapons` definition, name, model state, inventory item and pickup.

- **Switches and `==`/`!=` against a `WEAPON_` constant** were wrapped by a
  script (318 sites, everything in src/game but training*.c and invitems.c):
  a host is always a gun, so an item or placeholder test is unchanged by it.
  A new test of that kind wraps its number too. The script is
  `tools/weaponhost_codemod.py [--apply] FILES`: a switch whose own case labels
  name WEAPON_ constants, and either side of ==/!= opposite one, skipping
  NONE/UNARMED/MPLOCATION and comments, strings and `#` lines. Run without
  `--apply` it lists what it would wrap, which is 0 on a converted tree - a
  quick way to find a new test someone added by number.
- **Range tests were not scripted**: several guard an array indexed by the real
  number, and wrapping the test would let a copy overflow the array. Decided
  one by one: `gunfuncs` bits (the secondary-function choice) index by the
  host (`VALIDWEAPON()`, `FUNCISSEC()`, bondgun.c's three, the active menu's);
  "is a gun" (`<= WEAPON_PSYCHOSISGUN`, `<= WEAPON_RCP45` drop-on-death, pickup
  sound, text-override pickup, cycle back) asks the host; bounds that meant
  "a real weapon" (`> WEAPON_SUICIDEPILL` in setup.c, bondgun.c's equip and
  definition, botact.c, the deployable and drop-all loops) are `NUM_WEAPONS`;
  the All Guns cheat (`inv.c`, `<= WEAPON_PSYCHOSISGUN`) leaves the copies out;
  port/src/mod.c and moddata.c keep `WEAPON_SUICIDEPILL` (a mod edits stock).
- **Tables**: `g_AibotWeaponPreferences[]` is read at `weaponHost(n)`;
  `INV_CYCLEABLE()` lets next/previous weapon stop at a copy; the weapon wheel
  (`activemenu.c`) lists them; `playermgrGetModelOfWeapon()` gives each its own
  model state; `weaponsfound` (48 bits) and the firing range never see them.
- **Still keyed on the number with no answer for a copy**: anything that
  indexes by weapon number and was not listed above. `gunctrl`'s three
  weapon numbers are `s16` (they were `s8`, which capped the numbers below
  0x80 until the ROM hacks' pistols went there); a `gset` and a weapon prop
  keep a `u8`, so 0xff is the last number there can be.

Checked by a seeded fixed-step Combat Simulator match on the build before and
after: pixel-identical frames and identical simulant weapons and positions.


## GoldenEye's cheat guns (2026-10-10)

The owner's "as a toggle in weapon sets" (F3 pass 35, item 9): GoldenEye's
**Silver PP7, Gold PP7 and taser**, which its cartridge hands out only by
cheat (the Gold and Silver PP7 cheats, All Guns) and never in multiplayer, as
GoldenEye weapons of the port's.

- **Numbers** `WEAPON_GE_SILVERPP7` 0x84, `WEAPON_GE_GOLDPP7` 0x85,
  `WEAPON_GE_TASER` 0x86, after the ROM hacks' four pistols (0x80-0x83), so
  nothing before them moves; `NUM_GE_CHEATGUNS`. `GE_GUN_INDEX()`'s second
  range (past the gadgets) covers them with the pistols, and so does
  `INV_CYCLEABLE()`. Host: the PP9i, as the pistols'.
- **Definitions** built from GoldenEye's own rows like every other gun's
  (`tools/geguns/gen_gunstats.py` -> `gegunstats.h`: `silverwppk`, `goldwppk`,
  `taser`): the Silver PP7 a PP7 that does twice the damage and goes through 10
  (the PP7's penetration is 1), the Gold PP7 one that does 100 (a kill a hit),
  the taser 1 with no magazine and no AmmoType. Sounds 107, 107 and 100 (its
  rows' Sound); names "Silver PP7", "Gold PP7", "Taser"; held, the PP7s are
  GoldenEye's PP7 prop (`PROP_CHRWPPK`, which `getPropForHeldItem()` gives
  both) and the taser nothing (none there); on the floor the PP7s lie as that
  prop and the taser as its host's pickup.
- **The taser** fires as GoldenEye's does: no ammunition spent and none needed
  (`WEAPONFLAG3_FREESHOTS` - Perfect Dark's hand spent a round out of its empty
  clip, so `shotstotake` went to 0 and it fired nothing), no flash, lowered
  first and fired when lowered (`gegunsTriggerDelay60()` 16, gun.c's
  `taserFireKeyFrames`), held lowered with no second shot while the trigger
  is held (`gegunsOnePerPress()`, `bgun0f09aba4()`), and raised when it is let
  go (`taserRaiseKeyframes`, `gegunsOwnTaserTick()`, the knife's sampler).
- **Models**: GoldenEye's own first person models in either look, `Igx020Z`,
  `Igx021Z` and `Igx031Z` (geconvert.c no longer skips items 20, 21 and 31 of
  GoldenEye's own; a hack's loop is the other branch), always out of
  GoldenEye's conversion - on a hack's stage too, whose items 20, 21 and 31 are
  its own guns (`gegunsFindConverted()`) - and set wherever gebean.c sets the
  others' (`gegunsExtraModelsRefresh()`). Bean has `gun/silverPPK`,
  `gun/goldppk` and `gun/taser`; not wired (gebean.c's rows stop at the 25),
  so the HD look holds the N64 model, as it does the hacks' pistols.
  **Needs a converter bump to reach an install** (none made here: gfmission
  owns 125); until then they are drawn on the host, a PP9i. The same converter
  change gives items 20 and 21 their own weapons in GoldenEye's missions
  (`g_GeItemWeapon`: the PP7 before), where the only use is the ending
  cinema's check of what Bond holds (`if_chr_weapon_equipped(CHR_P1P2, ...)`:
  Archives, Facility, Caverns, Depot, Frigate, Jungle and Silo's, twelve
  setup files with the Japanese and revision-fix copies): a Silver or Gold PP7 is kept
  for the cinema, as the cartridge does, where the PP7 was tested twice.
- **Rows**: `MPWEAPON_GE_SILVERPP7` 0x4e-0x50, after the pistols' 0x4a-0x4d
  (`NUM_MPWEAPONS` 0x51; 7 bits in a setup file). Hidden (`MPFEATURE_NEVER`)
  unless **Mod.GePlusCheatGuns** is on, GoldenEye's guns are listed at all
  (the PP7's row shown) and the menus are not a hack's (`gegunsMenuSet()`):
  `gegunsCheatRowsRefresh()`, from `gegunsExtraRowsRefresh()` and
  `gebeanGunsRefresh()`. Every roll skips a hidden row and counts only the
  shown ones (Start Armed, Guards Alerted), the Randomizer rolls only the rows
  before the pistols (`MODRANDOM_MPWEAPONS`), so off, no seed changes.
- **Sets**: three of the port's after GoldenEye's fourteen in its group only,
  while the toggle is on (`g_GeCheatSets`, `geSetsGroupCount()`): "Silver
  PP7s" (Pistols with the Silver PP7 at the top), "Gold PP7" (Golden Gun with
  the Gold PP7 in its place) and "Tasers" (one gun all through, as Slappers
  Only and Throwing Knives are), eight slots taken to six as GoldenEye's are.
  The block changes length in place (`geSetsCheatGunsChanged()`), and so does
  it switching between GoldenEye's mode (17) and a hack's (14):
  `geSetsNumMoved()` moves Random Five, Random and Custom with the list's end
  (`WEAPONSET_RANDOMFIVE` is `g_MpNumWeaponSets`) and takes a set past the new
  end to the block's first that hands anything out. Off, a slot holding one of
  them is emptied.
- **The toggle**, off by default: "GoldenEye Cheat Guns" on the Weapons page
  (shown where the rows could be, `gegunsCheatGunsOffered()`), "GoldenEye:
  Cheat Guns" on Dab's Mod's Mission page beside Include Perfect Dark Guns,
  for GoldenEye's own folder, whose weapon set is a row, and on a lobby room's
  Room Rules. `gexPlusSetCheatGuns()` puts everything in step each call.
- **Online** the host's: a SYNC key (netrules.c), applied before the host's
  slots and set number (`netRulesApplyCheatGuns()`), since a set's number
  counts by a list the three lengthen, and the client's own again before its
  own setup comes back. No change of shape: keys are sent by name.
- **All Guns** on GoldenEye's own levels lists them where the cartridge's
  `equipallguns` does (after the Golden Gun; the taser after the detonator);
  a hack's level leaves them out (`invGeAllGunsHas()`), whose items 20, 21
  and 31 are guns of its own. The watch laser stays out (no weapon of its
  own).

Probes (`~/wt/f3-1010a-geplay-run/probes/`): `cheatguns.py` (each held, fired,
both looks), `damage.py`/`taser.py` (a sim's damage a shot: Silver 2x the
PP7's, Gold 100, taser once a press), `toggle.py` (rows, sets, set numbers,
GoldenEye's mode to Goldfinger 64's and back), `allguns.py`/`allguns-gf.py`
(the list on Dam and on a Goldfinger 64 mission), `menu.py` (the page).


## A ROM hack's guns in Perfect Dark's Combat Simulator (2026-10-10)

The owner said yes to Goldfinger 64's and TND64's guns in the Combat
Simulator on any map (F3 20261009-173850, pdplay's analysis). A hack's guns
are GoldenEye's gun numbers with the hack's versions put in (`gegunsStageSet()`
swaps `g_GeWeaponDefs` for the hack's `menu/geguns.bin` set), and until now
only on the hack's own stages. **Design: a match plays one game's guns** -
GoldenEye's, or one hack's - chosen on the Weapons page. Distinct weapon
numbers for every hack gun were the other way: ~60 weapons and rows, past the
7 bits a setup file keeps a row in, each needing a host, a model state and the
tables GoldenEye's 25 have; and mixing families in one match was never asked
for. The chosen set's family deciding was the third: no explicit choice, and
Custom would carry it invisibly.

- **The choice**: `Mod.CsHackGuns`, the hack's conversion tag ("gf64",
  "tnd64"; "" GoldenEye's own, the default): **"ROM Hack Guns"** on the
  Weapons page, Off or each hack converted and mounted here
  (`gexPlusCsHackNumOptions()`, by its `menu/geguns.bin`). Hidden in
  GoldenEye's own Combat Simulator (its mode decides there), under a mod with
  its own weapon list, and with no hack converted.
- **Sets and menus**: the block after Perfect Dark's sets holds the hack's
  fourteen, tagged [GF] or [TND], where GoldenEye's were
  (`gexPlusWeaponSetsAppend()`; the chosen set keeps its index, Random Five,
  Random and Custom their meaning: `geSetsNumMoved()`); the menus name the
  hack's guns and show its pistols' rows (`gegunsMenuSet()` falls back to
  the choice between matches); GoldenEye's cheat guns' toggle and rows go
  (they are GoldenEye's own).
- **A match** (`g_Vars.normmplayerisrunning`, not GoldenEye's mode): the
  hack's set on any stage but a ROM hack's own, which keeps its own as it
  always has (TND64 chosen on Goldfinger's Junkyard plays Goldfinger's);
  `g_GunSetLent` says the set is in off the hack's stages. GoldenEye's
  arenas take the choice too. Solo missions and co-op never do.
- **Looks**: the hack's own first-person models in either look
  (`gebeanGunsAreN64()` is true while a hack's set is in: the release has none
  of its guns). Its props, held and lying, are its own: nearly all of a
  hack's gun props differ from GoldenEye's under the same number (GF64's
  AK47 on 184 is not the KF7), so each gun's own model state
  (`MODEL_GE_FIRST`) takes the hack's file for its prop
  (`gegunsHackPropsRefresh()`, `modloaderRemakeModelFileOf()`), which works on
  GoldenEye's arenas too, whose remake slots are the arena's. A thrown or
  fired one: the per-weapon state where the gun is held as what it throws
  (the grenade, the mines), else lent from the hack on a stage of Perfect
  Dark's (`modloaderLendRemakeModelFrom()`); on GoldenEye's arenas
  GoldenEye's own then (Goldfinger's thrown Oddjob's Hat is GoldenEye's
  knife there). Neither hack has a rocket of its own (GoldenEye's, as their
  cartridges).
- **Shots** (F3 20261010-073856): out of the hack's own bank wherever its set
  is lent (`gegunsLentDir()` -> `geSfxGunShot()`: `sfxPropNumIn()` on
  `sfxBankAt()` of the hack's dir), on Perfect Dark's stages and GoldenEye's
  arenas alike; they were GoldenEye's samples under the same numbers, which
  both hacks re-recorded for many guns (goldfinger64.md "Its sounds", tnd64.md
  "Shot sounds"). Reload clicks and hits are still the host's / GoldenEye's.
- **Online**, the host's: `Mod.CsHackGuns` is a SYNC key, applied before the
  host's slots and set number (`netRulesApplyCsHackGuns()`) and the guest's
  own again before its own setup comes back. At STAGE_LOAD a guest with the
  hack installed but left out of Mod.MapMods mounts it, and one without it
  fetches it from the host as a map's conversion is
  (`netContentCsHackGunsFollow()`, reading the host's value out of the RULES
  before `netRulesApply()` writes them; the STAGE_LOAD kept meanwhile), which
  the host serves as a folder its session needs (`netContentSessionNeeds()`).
  Keys go by name, so RULES' shape is unchanged: no protocol bump. Gates:
  `netcontenttest.sh` gfcs and gfcsfetch (Goldfinger 64 fetched: 3491
  files, 19.9 MB in 3.9 s on loopback).

Probes (`~/wt/f3-1010a-geplay-run/probes/`): `hackmenu.py` (the choice, the
block, the rows, both hacks), `hackmatch.py` (Complex: names, models, props,
pickups, a sim), `hackcheck.py` (Temple, the HD look, a hack's own map with
the other chosen), `hackthrow.py` (a grenade and a rocket).

## The CamSpy's launch spot (2026-10-10)

Reported as "the CamSpy is at the wrong height and the objective can't be
done; up/down does nothing", every CamSpy mission. It was not the height code:
`eyespyTryLaunch()` puts the CamSpy 100 units in front of the player and asks
only `cdExamLos08()` (a ray with no width) whether the player sees the spot.
Launched along a wall, the wall is within the CamSpy's body (`cdTestVolume()`,
radius 26, the same body `eyespyTryMoveUpwards()` and the horizontal moves
test) at every point of the line, so every move it tries collides, including a
move of zero: forward moved it 0 units, 242 climbs in a row were refused, and
the height sat at its minimum. The obstacle pointer is NULL - it is the level.

Reproduce it without input: at G5 Building's start (`--boot-stage 0x1e
--fixed-step`, frame 300) set `vv_theta` and call `eyespyTryLaunch()` from gdb,
then `eyespyTryMoveUpwards(0)`: 1 is free, 0 wedged. 15 and 75 degrees wedged
on e19341b35. A held stick is `break joyGetStickY` with `return (s8)80` in its
commands (offscreen, no window needed). Run a sweep of angles in fresh
processes, or reset the CamSpy's chr between launches: one launch's leftovers
change the next one's line of sight.

`eyespyFitLaunchPos()` (PC only): when the body does not fit at the launch
spot, it tries back towards the player 10 units at a time and up to 30 to
either side, each spot tested as the move test does (`chr0f021fa8()` first, so
the rooms the body reaches into count - leaving it out passed a spot the move
test then refused) and in the player's sight. A launch with room, and one the
player cannot see ("Not enough room to launch"), are exactly as before. On the
G5 case the CamSpy lands 20 units aside and two seconds of stick up take it
from 30 to its ceiling of 160.


## COD Style Aiming holds the muzzle offset through a reload (F3 pass 39)

At the sights the pose moves the gun so its barrel, not the model's origin, sits under the crosshair:
`bgunRender()` stores the muzzle's sideways offset from the origin in camera space (`hand->codaimmuzzlex`,
6c3746d6a, 2026-09-29) and the next frame's pose subtracts it. An animated reload swings the muzzle, so the
whole gun chased it: GoldenEye X's RC-P90 (drawn on the RC-P120's reload) slid from -6.5 to +10.7 units and back
with jerks (F3 20261012-180519 "rcp90 reload now twitches"; Steam Deck, CodAiming=1). It is not a
frame-rate fault: at exactly 60 FPS v3.10.0, v3.13.0 and the base draw the reload identically when not
aiming; v3.10.0 predates the muzzle offset. The offset is now kept from before the animation while the hand
is in HANDSTATE_RELOAD or HANDSTATE_CHANGEFUNC (not for GoldenEye's own guns, left as they were).
Probe recipe: gdb on `bgunTickHand` giving the gun (`invGiveSingleWeapon`, `bgunEquipWeapon`), setting
`loadedammo[0]` and `modenext = HANDMODE_RELOAD`, `insightaimmode = 1` at `bgunTickGameplay` entry, and
`screenshotRequest()` per frame; frame jitter by rewriting `frametimeApply`'s diffframe240 ($rsi).

## GoldenEye multiplayer: License to Kill, the sight, the watch laser, shells on foot (F3 pass 40)

- **License to Kill** sets `MPOPTION_ONEHITKILLS` (`gexPlusSetScenario()`), but
  `mpStartMatch()` strips that option unless Perfect Dark's One-Hit Kills
  challenge unlock is earned, so on a fresh profile GoldenEye's scenario played
  as Normal. GoldenEye's scenario is exempt now. GoldenEye's own rule
  (bondview2.c's record_damage_kills()) sets a hit's damage to health plus
  armour, so body armour is no second life: in `chrDamage()`'s shield branch, a
  converted stage keeps the damage when it strips the shield.
- **The sight in a match**: GoldenEye's sight with the gun lowered is Always
  Show Target (sight.c). A match's players are the Combat Simulator's
  (`g_PlayerConfigsArray[0..3]`), which `mpPlayerSetDefaults()` starts with
  that option on and GoldenEye's folder never saves. So the Options menu's
  choice (the game file's players, `MPINDEX_SOLO`) did not reach a match.
  gexfront.c's `frontApplyAim()` now copies it in with the Aim row's sight
  and auto-aim.
- **The watch laser** (the Moonraker's number on Train, `gegadgetsWatchLaserActive()`)
  holds nothing in third person. GoldenEye's `getPropForHeldItem()` has no
  prop for ITEM_WATCHLASER (nor for the taser). It changes only the player's
  held model (playermgr.c, player.c's spawn). A death still drops the
  Moonraker pickup, and simulants still hold the host's model.
- **"Tank" on foot** (All Guns): GoldenEye's gunFireTankShell() with no
  running tank fires the shell from Bond along the sight. The only shells on
  foot come from an ammunition cheat (Infinite Ammo fills AMMO_TANK). With
  them the port now fires too (getank.c `tankFireOnFoot()`). The shell starts at the
  eye, 30 units along the line: started at the player's prop it went off on him. Without the cheat
  there are none, as on the cartridge.

## The fork's own guns, and every table a new weapon number has to appear in (2026-11-21)

`WEAPON_RAILLASER` (0x87), `WEAPON_BOWCASTER` and its `WEAPON_BOWCASTERBOLT`
(0x88, 0x89) and `WEAPON_SHOCKRIFLE` with its `WEAPON_SHOCKORB` (0x8a, 0x8b) are
appended past GoldenEye's block, each hosting itself (`weaponHost()` is identity
for them, so the look they borrow is not the number they behave as) except the
Bowcaster, which hosts on the crossbow on purpose. Their ammunition
is its own type each: `AMMOTYPE_RAIL`, `AMMOTYPE_BOWCASTER`, `AMMOTYPE_SHOCK`, with
`NUM_AMMOTYPES` derived from the newest (`constants.h`), which is what lets the next
gun append without a sweep of counts.

Adding one is a checklist, and the reason it is written down is that most of the
items fail *silently*: no log line, no crash, just a gun that is invisible, or
mute, or unnamed. `tools/ci/raillaser.sh`, `tools/ci/shock.sh` and
`tools/ci/forkbots.sh` are the gate for this list, and each of its source checks has
been proved to fail by mutation.

- **A body holding it** (`playermgrGetModelOfWeapon()`, `playermgr.c:865`): the
  default answers -1 for anything past `WEAPON_PSYCHOSISGUN`, which is the whole
  fork block, so an unnamed number is a body holding nothing.
- **The beam or tracer a player sees** (`bondgun.c:9812`, `bgunCreateFx()`), and
  the **equip sound** (`bondgun.c:4010`): whitelists, not fallbacks. A number that
  is not named draws nothing however many beam flags its row sets - the Rail-Laser
  fired invisibly for a week that way.
- **The beam other players see** (`chraction.c:12978`, `makebeam`), plus
  `WEAPONFLAG3_CHRSHOTBEAM` on the row: one is the code, the other the permission.
- **Ammunition** (`g_AmmoTypes[]` in `bondgun.c` for the carry cap, and the row's
  `clipsize`), and its **words** (`propobj.c`): `ammotypeGetDeterminer()`,
  `ammotypeGetPickupName()`, `ammotypePlayPickupSound()`, the three pickup
  quantity tables, and on PAL/JPN a `var8006a944pf` row whose text the static
  initialiser cannot carry, so `ammotypePortNames()` rewrites it at run time - a
  loop now, since it has more than one fork row to fill and stopped at the first
  until the second arrived. A type missing from a name switch is a pickup message
  that reads "Picked up ."; a type missing from the quantity tables is quieter
  and worse - all three start at `qty = 1`, so the gun simply refuses to be
  resupplied one round at a time, which is how the Moonrailer, the AM-99, the
  KAR-98 and the hunting rifle all shipped until `ammopickupRead()`
  (`port/src/ammopickup.c`) started asking them in their self-tests. The mod's
  `g_ModPickupQty` override cannot cover it: both guards stop at the ROM's last
  type.
- **Combat Simulator presence** (`g_MpWeapons[]`, `mplayer.c`), the curated random
  list's two width ternaries (`mplayer.c:6544`, `:6754`) with a new
  `MPSETUP_VERSION_*`, and a `port/include/net/netproto.h` bump: the row appends one
  bit to the list and one byte to `RULES.randomfilters`, and both fields' width is
  what a peer or an older file reads first.
- **Ammo crates need nothing new**: the growable `prop->extrapairs` list
  (`props.h`, `setup.c`) carries any type past the ROM's 19-pair record, simulants
  included. The record's stride is load-bearing (`setupGetCmdLength()`), which is
  why it is a list and not a wider record.
- **A saved mode choice**: `gunfuncBitIndex()` (`data.h`) is the weapon number
  itself, and `GUNFUNCS_BYTES` sizes the per-player `gunfuncs` block, so each of
  these guns remembers its own primary/secondary independently of the gun whose
  body it borrows.

**The bot preference table was short of the enum (found with the Shock Rifle,
fixed).** `g_AibotWeaponPreferences[]` (`botinv.c:29`) is indexed by weapon number
- by `AIBOTPREF()` (`data.h:643`), by `botinvScoreWeapon()`, and by the mod
importer, which clamps a mod's row count to `botinvGetNumWeaponPreferences()` - and
its length was a literal 128. GoldenEye's block escapes that only because
GoldenEye has its own array and its own branch of the macro; the fork's own numbers
escape nothing, so a simulant scoring a dropped gun read up to six rows past a
128-row table. The table's own comment had been warning about exactly this. It is
`BOTINV_MAX_WEAPONPREFS` now (`constants.h:5093`), derived from `NUM_WEAPONS` and
floored at the 128 it was so a mod's rows keep their numbers, with
`_Static_assert(BOTINV_MAX_WEAPONPREFS >= NUM_WEAPONS)` beside it
(`botinv.c:169`): rows past the last real weapon are zero-filled, which is already
the right answer for a gun a bot may not use.

**What a simulant needs in order to actually use one (2026-11-21).** Those zero
rows are also the wrong answer for a gun you have just dealt it, and the failure is
silent in the same way as every other missing row: `botinvScoreWeapon()` reads a
row's four scores only when the row's `haspriammogoal` / `hassecammogoal` flag for
that firing function matches what the caller asked, so a flag-clear row answers 0
however good its scores are - and a gun that scores 0 is never wanted, never walked
to, never fired. A guard handed one by the Randomizer stands holding it.

The fourteen columns, in the order the initialiser writes them (`types.h:6148`):
four scores, of which `unk00` / `unk01` are the ones ordinary calls read and
`unk02` / `unk03` only the one call that scores a *dual-wield* pickup
(`botinv.c`'s `arg4`); the two goal flags; the two `BOTDISTCFG_*` distance bands,
which are how far a simulant tries to stand from what it is shooting;
`targetammopri` / `targetammosec`, the amount of that gun's ammunition it stops
hunting at (set one above `bgunGetCapacityByAmmotype()` for the type and the
simulant never stops going after crates); `criticalammopri` / `criticalammosec`,
the amount it will leave a barely-held hill for, which the caller clamps to 1;
`reloaddelay` in seconds, three bits so 8 is 0, scaled by
`allowpartialreloaddelay` in `botScheduleReload()` against how much of the clip is
missing. A row is written by designated initialiser (`[WEAPON_RAILLASER] = ...`)
rather than by position: these numbers sit past the stock list's `0x5d`, and the
numbers in between are GoldenEye's, whose rows live in another array because
`AIBOTPREF()` branches for them.

`botinvScoreWeapon()` switches on `weaponHost()`, which is the right seam for
everything a copy really inherits and a trap for the rest. The Bowcaster hosts on
the crossbow, so the crossbow's case scored it: 49 for the primary, a figure
written for a gun that fires one bolt which sticks in whatever it hits and can be
walked back and pulled out again. `botScoringWeapon()` now routes that one number
to a case of its own, which keeps the crossbow's judgement about not spending a
slow bolt on a blurred target and none of its numbers. The Rail-Laser and the Shock
Rifle host themselves, so no case answers for them and their rows are the whole
decision - which is what a `case`-less gun looks like from the outside, and why
`--test-forkbots` scores all three through the scorer rather than reading the table.

`WEAPONFLAG_AICANUSE` is not what lets a simulant shoot. It is read by
`playerChooseThirdPersonAnimation()` (`player.c:9329`, where a gun without it makes
the wield mode `WIELDMODE_UNARMED`) and by the firing poses at `chraction.c:2293`,
so what a gun without it loses is the animation: anyone seen from behind holds it in
bare hands. All four of the hosts these guns stand on carry it, so all three carry
it, and the row is left to decide what a simulant makes of the gun.

A simulant's charge is `aibot->maulercharge[]` (`bot.c`) rather than a player's
`hand->matmot1`, and the firing loop only reaches the charge for a gun with no fixed
ticks per shot; `tools/ci/raillaser.sh` pins that the Rail-Laser's primary qualifies,
because a gun given ticks there stops charging with nothing logged.
`weaponChargeFunction()` (`raillaser.c`) says which function of a charging gun the
press belongs to - Mauler secondary, Rail-Laser primary, -1 for anything else - and
both the simulant's loop and the shot that clears the accumulator in `chraction.c`
ask it, so the two guns cannot drift apart about whose press is whose. The Mauler
pays a magazine round for every unit the charge crosses and so needs two in the
magazine to start; the Rail-Laser has one shot a magazine and pays that one when the
shot leaves, so the bot's rule splits by gun. Only the Mauler's shot carries the
figure into `gset.unk063a`, whose damage multiplier this gun deliberately does not
have - and that is why the wait is not decoration: its damage is the same at any
charge, so a simulant not held to the wait gets the same kill a second and a half
early, and that window is a target's only answer to a railgun.
`WEAPONFLAG2_BOTLIMITLESS` is how bot.c keeps the Moonraker's clip at 999; the
Rail-Laser's row must not carry it, and the flag is pinned present and absent in the
same test. What is *not* decided is whether a charging simulant should be audible:
the rising charge loop is hung off the player's hand, so today a bot's 90-tick
wind-up is invisible, which is an open question rather than a decision.

`tools/ci/forkbots.sh` (`--test-forkbots`) is the gate for this: table, scorer seam,
flags, and the simulant's charge as far as a self-test can reach it, with the charge
itself gated at the source. It also pins the two things a bot could get wrong in its
own shot path, both of which were live bugs: a fork gun missing from `chrTickShoot()`'s
launcher arm has its second function resolved as an instant trace (the Shock Rifle's
orb fired as a beam carrying the orb's damage number, bouncing nothing), and a
Bowcaster in bot hands created the stock `WEAPON_BOLT`, which embedded in the wall
and came back as crossbow ammunition.

**Tuning after the first playtest (2026-11-21).** The beam had the Falcon 2's
and the sniper's re-fire (16 ticks on a tap, 32 held), which felt too quick for
a hitscan shot with no spread and a 50-round clip. It now carries the Magnum's
timing: `unk24 = 8`, `unk25 = 16`, `recoverytime60 = 20` and `unk27 = -1`, so
both a tap and a held trigger repeat after 44 ticks (0.73s). The wait is
`unk24 + unk25 + recoverytime60` in `bgun0f09aba4()` and the first immediate
shot comes from `bgun0f09a3f8()`, where `unk27 >= 0` used to let a fresh press
jump the queue; with it negative there is no quick re-press.

The orb now has its own ammunition pool, the way the SuperDragon's grenades
do (`AMMOTYPE_SHOCKORB`, 0x24, twenty carried and ten per magazine). The beam
still spends `AMMOTYPE_SHOCK` cells; `invfunc_shockrifle_ball` carries
`ammoindex 1` and `invitem_shockrifle` carries a second `inventory_ammo`
pointer, so `bgunDrawHud()` switches to the orb count with the function square.
One orb costs one round of that pool (`shockAmmoCostForFunc()`, shock.c), and
the helper is still read at the player's ready check and deduction and a
simulant's gate and deduction. The old five-cell price was a workaround for
both modes sharing one reserve. The new type widens the local-player wire
block to 37 entries and is protocol 45.

`WEAPON_SHOCKORB` (0x8b) is a projectile identity, not a second gun: its row
has no functions, no ammo and no display name, it is excluded from
`INV_CYCLEABLE` and the weapon wheel, and `invGiveSingleWeapon()` refuses it.
The Bowcaster bolt (0x89) is treated the same way. Both numbers stay reserved
so saved data and the DB-Shotgun's numbering do not move. `invGiveDoubleWeapon()`
also refuses fork numbers, so Akimbo's global DUALWIELD override cannot turn a
second rifle into a pair that the wheel and the hands disagree about.

The orb's row `scale` is 0.01, which hides its borrowed flashbang mesh; it is
not a hitbox knob. `objTestHit()` special-cases the orb with a 45-unit sphere,
so the round light aimed at and the light hit are one figure. It travels about
130 units a second, bounces at full restitution (1.0, no speed lost), and frees itself after five
seconds.

Two things that look like bugs in a self-test and are not. The ROM's language
banks are not loaded at `--test-*` time, so `ammotypeGetDeterminer()` and
`ammotypeGetPickupName()` with a stock string (including the plural "s" the
function appends) segfault there: only port-bank text at quantity 1 is safe to ask
for, and the rest is gated at the source instead. And
`bgunGetAmmoTypeForWeapon(weaponnum, FUNC_SECONDARY)` still answers 0 for a gun
whose two modes share one reserve, since the engine indexes `ammos[func]` rather
than the function's `ammoindex` - which the AR34 does. The Shock Rifle no longer
does: its second `ammos` row means the question answers `AMMOTYPE_SHOCKORB`.

## The DB-Shotgun, and its model pack (2026-11-22)

`WEAPON_DBSHOTGUN` (0x8c) is a fourth gun of this fork's own, appended after
`WEAPON_SHOCKORB`. It is the GoldenEye shotgun's mesh fitted to the stock PD
Shotgun's spaces (`models-custom/db-shotgun/db-shotgun-game.obj`, 2398 vertices
/ 2728 faces, groups `node0`, `part1_if1`, `part2`, six `bean_N_0x...`
materials), but it needs **no GoldenEye release**: the fit is baked in, the
ammunition is the existing `AMMOTYPE_SHOTGUN`, and its models are port aliases
rather than anything in the XBLA pack. The stock PD Shotgun and the GE shotgun
(when that mod is installed) are unchanged, because each alias is a second file
number and the stock rows still name the stock files.

It is the two-round shotgun. The primary is one six-pellet blast for one round;
the secondary, **only while the two-round magazine is full**, is one shot of
twelve pellets for two rounds. With one round left the secondary is the ordinary
six-pellet single. The PD Shotgun's `FUNCFLAG_BURST2` is deliberately dropped
from the secondary clone: the engine's double is two bursts of six over two
frames, where this is one shot whose pellets and price are decided together.
Those two figures live in one place, `port/src/dbshotgun.c`
(`dbShotgunIsDouble` / `dbShotgunPellets` / `dbShotgunAmmoCost`): the pellet
helper is called where `prop.c` creates the shots, the price where `bondgun.c`
checks readiness and deducts, and a simulant's gate and deduction call it too
(`bot.c`, `chraction.c`), so a bot's double costs what a player's does.
`hand->dbshotgunShotClip` carries the pre-deduction clip from `bondgun.c` to
`prop.c`, which runs later in the frame with the rounds already spent. The Model
state `MODEL_PD_DBSHOTGUN = MODEL_PD_RAILLASER + 1` is filled by
`dbShotgunModelsRefresh()` at startup and again after a mod swap empties every
alias slot.

The double also **sounds** two barrels. The stock PD Shotgun's double rings twice
only because `FUNCFLAG_BURST2` fires twice, and giving up the burst gave up the
second report with it, so `dbShotgunReportLayers()` answers how many copies of the
row's report one shot plays - two for a full-clip double, one for everything else,
off the same gate as the twelve pellets. The extra copy is the *same sample* a
major third down and at nine parts in ten (`DBSHOTGUN_REPORT_BODY_PITCH`,
`DBSHOTGUN_REPORT_BODY_VOL`), started five ticks behind the crack
(`DBSHOTGUN_REPORT_BODY_DELAY60`, the one tuning knob for the separation), and
the crack of a double is pitched down a touch itself
(`DBSHOTGUN_REPORT_CRACK_PITCH`): started together the pair was a thicker
single blast with no second onset in it; fifteen ticks of separation then
read as an echo rather than a second barrel, so the weight went into the
levels and pitches instead - the double as a whole louder and deeper than a
single, where louder headroom exists (the body) and deeper everywhere (both
pitches), the crack already playing at full level at both sites. Neither playback primitive has
a delay, so both sites queue it - the hand's own slot for the shooter, the
fireslot's for everyone else (`fireslotTickDbShotgunBody`, ticked from
`chrTickBeams`/`playerTickBeams`) - and the queue is cleared with the slot
(`bgunAllocateFireslot`/`bgunFreeFireslot`, the stage reset in
`casingreset.c`). A thicker report of the same gun, where another bank's heavy
sound would have read as another gun. Both places a shot's sound starts play
it, or the shooter would hear a two-barrel hit while the room heard a single -
`bondgun.c`'s first-person `sndStart`, which wants the level as a share of
`AL_VOL_FULL`, and `chrUpdateFireslot()`'s `psCreate` for every other listener,
which wants a percentage on its own channel. The second site cannot know the
shooter's magazine - the netplay state carries a player's to that player alone -
so it passes `DBSHOTGUN_CLIP_UNKNOWN` and assumes the double, which is what the
secondary is almost always fired as; the one case heard heavier than it was fired
is a remote player on their last shell. Two details keep the pair honest: the body
is started off the hand's two handles, so the next shot cuts the crack and lets the
body ring out, and propsnd stops a body's shot sound only once two are playing
(`psStopOneShootChannel`), so a shot's crack and body stand together and the next
shot retires the older. Its level goes through `psSetChannelVolume()` rather than
`psCreate`'s `vol` argument, because `psCreate` ticks the channel once itself and
that tick recomputes the volume from the channel's own full-level figure, so a
number passed in is gone before the sound is heard - and `psSetVolume()`, the
game's own, takes a *prop* and would quiet the crack with it. In a crowded
firefight the cap on sounds playing can refuse the body and leave the crack alone
(`g_PsShootReplaces`, propsnd.c), which is the intended ordering: a double that
loses its body is a normal report, not a silent shot.

A gun has **two rest spaces**, and they are not the same. `GshotgunZ` is the
viewmodel: its barrel runs along +Z and `xblaMeshRenderNode()` poses it under
the matrix its GUNDL list loads. `PchrshotgunZ` is the held/floor model: its
barrel runs along -X from the chr's hand node, with +Z up
(`chr0f022214()` installs that node's matrix as the weapon model's root). One
mesh cannot be correct in both, which is why a third-person DB-Shotgun once
pointed into the air while first person was fine. Following the Rail-Laser's
two-alias pattern, `dbShotgunModelsRefresh()` registers `PpdDbShotgunZ` over
`FILE_GSHOTGUN` for `hi_model`/`lo_model` and `PpdDbShotgunChr` over
`FILE_PCHRSHOTGUN` for `g_ModelStates[MODEL_PD_DBSHOTGUN]`.

Both OBJs come from the same Blender export through
`models-custom/db-shotgun/fit-to-pd.py`, which is the last step of a three-script
path in `models-custom/`: `db-shotgun.blend` is the authored mesh,
`fix-export.py` puts back the `g node0` / `part1_if1` / `part2` group lines and
the material picture paths that a Blender OBJ round trip drops (the group number
is what `xblamesh.c` uses to index the release's group table, so it is not
decoration), and `fit-to-pd.py` fits the result to a PD space.
`make-viewer.py OBJ MTL OUT.html` writes the throwaway three-page viewer used to
look at a mesh without opening Blender; the generated HTML is not committed. Run
the fit once per target:

```
blender -b --python fit-to-pd.py -- db-shotgun-game.obj \
    ../../build/model-dumps/pd-n64/GshotgunZ.obj PpdDbShotgunZ.obj
blender -b --python fit-to-pd.py -- db-shotgun-game.obj \
    ../../build/model-dumps/pd-n64/PchrshotgunZ.obj PpdDbShotgunChr.obj
```

The script drops the `node0` muzzle-flash group, takes its forward sign from
that group, and aligns the mesh's forward and up to the target space's axes
(view = +Z/+Y, held = -X/+Z) before a uniform scale and bbox-centre fit. No
per-gun rotation is edited into the game. It joins everything into one
`node0` group and points the two remaining `bean_` materials at the pack's one
set of PNGs - by a path made relative to the MTL it writes, so the same run
yields `shotgun/NN.png` inside `model-packs/dbshotgun/n64/` and
`../../model-packs/dbshotgun/n64/shotgun` here, where the working area keeps no
PNGs of its own. Both scripts now end by checking that every picture they named
resolves: an MTL with a broken path loads the mesh untextured in Blender and
prints nothing, which is how the move into `db-shotgun/` went unnoticed for a
day. Regenerating `PpdDbShotgunZ.obj` from `db-shotgun.blend` on 2026-11-26
reproduced the pack's copy with identical counts (2366 v, 2712 f, one `node0`
group, 419 vt, 717 vn) and vertex data agreeing to 4e-6, so the pack is current
with the authored mesh rather than left behind it. Shape-matching `GshotgunZ` to
`PchrshotgunZ` over all 24 proper signed axis permutations picks the same
`(x,y,z) -> (-z,-x,y)` rotation the held fit uses.

The fitted meshes are **part of the weapon**, not an optional download. The
`model-packs/dbshotgun/n64/` folder is the source the build compiles in:
`tools/modelpack/embed.py` writes `modelpacks.c` from it at configure time, and
`modelpackInitBuiltin()` mounts those files in an in-memory directory at
startup (`$N/builtin-models/`). `objmeshRead()`, `objReadMtl()` and `pngRead()`
now open through `fsFileOpenRead()` so they can read `$N/` paths as well as
disk ones. `modelpackFindN64()` answers the built-in path for the two alias
names even with `Mod.LoadModels=0`, and a player-selected pack still wins if
one is installed. No config key, folder beside the game or updater asset is
needed to see the fitted gun. Because of that the release no longer builds a
separate `pd-assets-*.zip`; the docs go inside each platform's package.

A model rebuilt from an OBJ has no BBOX node of its own, and a dropped gun's
falling tick reads one unconditionally: `projectileFall()` faulted at
`bbox->xmax` (fault address 0x8) when a player killed by the shotgun dropped
it, on host and client alike. There are now two layers. The pack pipeline in
`xblaMeshBuildPack()` measures the OBJ's vertices before the group rest
offsets are removed and gives the model a whole-model BBOX node at the root's
matrix, owned in `xblamesh.c` outside the model's file buffer and freed at
model forget and stage reset. This applies to every pack-replaced model, not
just this gun, so a re-fitted OBJ reshapes its own box. `projectileFall()`
also keeps a guard for a box that is still missing, taking its default tumble
axes rather than faulting. `netammotest.sh` asserts a bbox is logged from the
OBJ when the DB-Shotgun is given to a client.

`--test-dbshotgun` (`tools/ci/dbshotgun.sh`) checks the alias and state, the
two-round row, all three firing states and the report layers they decide, the
untouched stock Shotgun and the MP row at both setup widths.

## Bowcaster bolts online (2026-11-25)

Two separate causes, both visible on an online host in a room passage:

- The bolt's `PROJECTILEFLAG_PROPHIT` collision (`func0f06cd00`) tests a line
  against model matrices posed in **view space** by whichever camera last
  rendered the model, but converted the line and the returned normal with
  `g_Vars.currentplayer`'s camera. On a host rendering several seats those are
  different cameras, so a horizontal surface normal acquired a bogus pitch and
  the bounce at `propobj.c:8435` kicked the bolt vertically on its first tick.
  `projectileHitCamera()` now recovers the camera pair that posed each model
  (`cam0f0b5050`/`cam0f0b53a4`) and threads it through `func0f06b610()` and
  `func0f06c28c()`; a one-tick grace keyed on `projectile->unk0d8` stops a bolt
  born in a frame from reflecting on its first step. Rooms and portals have no
  collision surface of their own, so passages only made the mismatch likely.
- The client had no bolt simulation: it interpolated snapshot poses and drew
  the glow beam from a snapshot delta once every six frames, with a trail about
  a fifth of the host's. `netPupObj()` now drives the beam from the blended
  pose every frame, laying the host's 180-unit trail along the movement since
  the last drawn pose. No wire or protocol change.

`tools/ci/boltnettest.sh` gives both seats a Bowcaster on a loopback host,
fires from the client, and asserts the puppet log's `bolt beams` count climbs
alongside source pins for the camera threading and launch grace.

### Feel tweaks (2026-11-26)

- The lance is a wider beam: `gunfx.c` gives `WEAPON_SHOCKRIFLE` a 85-unit
  half-width (the laser's usual 50), a 2.0 cross-beam halo (the usual 1.4142)
  and a slightly slower flight so the extra width is visible. The colour was
  already opaque white; thickness and the halo are what make it brighter.
- Its firing sound is `SFX_813E`, the Farsight's discharge, rather than the
  Moonraker pulse `SFX_8043` the orb still uses in flight.
- A player-fired orb now starts at `hand->muzzlepos` rather than the player's
  body root (`bgun0f09ed2c()`). Fast grenades hid the same difference; the
  slow orb did not. A simulant's orb was already correct.
- The projectile first used `MODEL_CHRFLASHBANG` at 1.8 scale, but that model
  is a held item: its POSITION rest offset is applied only to the mesh, so the
  ball drew beside the blue glow and seemed to arrive later. The mesh is now
  hidden at 0.01 scale (the trick the Bowcaster bolt already uses) and the
  blue glow is the visible orb: a 45-unit round sprite, drawn by
  `boltbeamSetBlue()`, driven each tick and replicated for clients.
  `objTestHit()` special-cases `WEAPON_SHOCKORB` with a 45-unit sphere at the
  projectile's own position, so a beam aimed at the light lands reliably.
  This is deliberately not a bbox change: the old hit test was triangle-based
  on the tiny borrowed mesh, which a larger bbox would not have fixed.
- A beam hit reaches `objDamage()` with the rifle's weapon number, which now
  zeroes a `WEAPON_SHOCKORB`'s timer. `weaponTick()` turns that into
  `propExplode(EXPLOSIONTYPE_SHOCKFLASH)`; the row still has no
  `EXPLODESWHENSHOT`, so only this gun's beam and blasts can pop an orb. All
  of it is host-authoritative. The blast it
  sets off is type 26, described below.

Two things made the orb hard to read and nearly impossible to hit, and the
visual half was misdiagnosed twice on the way, so it is all written down.

The hit test was the real bug, and the fix is one line: `objTestHit()`'s sphere
test transformed the orb's *world* position with `camGetProjectionMtxF()`, which
is view-to-world, while `shotdata->gunpos2d`/`gundir2d` are view space. It needs
`camGetWorldToScreenMtxf()`. The sphere was therefore somewhere else entirely and
a beam aimed at the light missed. Which matrix is which is settled by two existing
call sites rather than by the name: `beamRenderGeneric()` transforms its world
head and tail with `camGetWorldToScreenMtxf()`, and `objHit()` turns a camera-space
hit point back into world with `camGetProjectionMtxF()`.

The visual was never a texture problem, although it looked like one three times.
The first glow sprite wrote its own combine:

    #define G_CC_CUSTOM_00  TEXEL0, 0, ENVIRONMENT, 0,  TEXEL0, 0, ENVIRONMENT, 0
    #define G_CC_CUSTOM_01  0, 0, 0, COMBINED,  1, COMBINED, PRIMITIVE, COMBINED

Cycle 1's alpha is `(1 - COMBINED) * PRIMITIVE + COMBINED`, which floors every
pixel at the primitive alpha. The quad drew about 78% opaque whatever the texture
held, tinted by `texture_intensity * env_colour`, with `G_RM_PASS` and so no depth
test - which is the "rendered in front of all scenery". That one line produced
three different-looking bugs: `000d`, the shield's cubed pattern, gave a blue
cube; `0c92`, a white square with a circle drawn inside it, a blue square with a
round inside; and `000c`, the drop shadow, dark where its blob is, a black cube.
Swapping the texture could not have worked, and two commits did exactly that.

What the orb uses now is `orbGlowRender()` in `gunfx.c`, which calls
`beamRenderGeneric()` with `g_TexGroup03Configs[0]` - asset `000a`, the Laser's
halo, already a soft round blue-white glow with a round alpha mask - for a segment
along the camera's right axis whose length equals its width, so that mask lands
undistorted on a square quad. Every tracer in the game goes through
`beamRenderGeneric()`, so the blend and the depth test come from
`texSelect(&gdl, texconfig, 4, 1, 2, ...)` and nothing new: `texSelect`'s fourth
argument is the depth flag, and 1 selects `G_RM_ZB_CLD_SURF`. The rule the gate
holds is that the orb's renderer sets no `gDPSet*` state of its own at all. Its
radius is the same 45 units the hit sphere uses, and `tools/ci/shock.sh` reads
both numbers out of the source and fails if they part company: players shoot at
the light, so the light and the target are one figure and not two to keep in step.

The detonation, `EXPLOSIONTYPE_SHOCKFLASH` (26), is row 13's - a rocket's radii,
damage, smoke and sound - with the duration cut from 90 to 30. The flame frame
shown is `(part->frame - 1) / flarespeed` and `frame` advances once per step, so
the 15 frames take `15 * flarespeed` steps and the animation wraps exactly there;
a duration equal to it finishes the fire as the explosion ends instead of
restarting it on screen. It has no renderer of its own: `explosionRenderPart()`
draws it, which is the whole reason it is guaranteed visible. An unshot orb's
expiry now always lands on zero, so it detonates deterministically rather than
depending on where frame chunking left the counter.

Two side effects worth knowing. `g_GeExplosionReach[]` ends at row 20, so type 26
falls through `explosionGeHurtsWeapon()`'s bounds guard - which is how types 21 to
25 already behaved. And because the explosion net event carries the type as a
number the receiver uses to index `g_ExplosionTypes` directly, that index is now
bounded (`NUM_EXPLOSIONTYPES`, checked in `explosionCreate()` and in netevents.c);
before this, a peer on another build could read past the end of the table.

Both ammo pools are filled when the gun is handed out. `playerSpawnWeapons()`
gave a spawn gun only `ammos[0]`, so a Shock Rifle came into a match with cells
and no orbs and a SuperDragon with no grenade rounds, even though the weapon rows
name the second pool and the arena's row carries a quantity for it
(`g_MpWeapons`'s `secammotype` and `secammoqty`). `playerSpawnGiveGunAmmo()`
loops `ammos[]` for the Loadout and Zombies-survivor hand-outs, and the Start
Armed path fills `secammotype` with the same `bgunGetSpawnAmmoQuantity()` it
already used for the primary - that helper has handled a secondary correctly the
whole time (`bondgun.c`), it was just never asked. `netloadouttest.sh` plays a
real match with the Shock Rifle as the Loadout kit and asserts the reserves the
spawn actually left behind, 100 cells and 20 orbs, on host and client. Cutting
the loop back to pool 0 makes that gate read `ammo 100 0` and fail, which is the
exact shape of the bug as reported.

A third symptom showed up on G5: over a bridge whose room has no floor, the
bolt turned up or down at the edge. It is not the camera fix and not a portal
collision. The no-floor branch in `projectileTick()` (`propobj.c:8446`) moves
a projectile back to the start of its tick and zeroes X/Z speed to stop thrown
objects flying over voids; it excluded only `STICKY`, so a `PROPHIT` bolt was
caught by it, and being `POWERED` it had no accelerator to rebuild horizontal
speed, leaving only a drifting Y. Both kinds of shot are now excluded. The
same block now rejects a reported collision that has no real surface normal
(or where the bolt is already moving away from the surface), `sp5f4` is reset
each tick, and `cdClearResults()` clears obstacle geometry and position so a
stale normal cannot be reused. Bounces off real walls, floors and bridge
decks still use their own normals. `tools/ci/boltvoid.sh` fires over G5's
chasm and asserts the bolt keeps its horizontal speed, with source pins for
all three changes.

### Bolts through bodies with XblaMeshes=1 (2026-12-02)

With the XBLA meshes on, the Bowcaster bolt, Shock orb and crossbow bolt flew
clean through a player online - no damage, blood or spend - while
`XblaMeshes=0` hit reliably; hitscans were unaffected. The `BOLT winaccept`
line proved the mesh walk found the body (`spec 93 > seg 30`); the hit was then
thrown away one step later. `func0f06cd00()` (the `PROPHIT` collision) rejects
a contact whose surface normal points the way the bolt is travelling
(`approach = normal . travel >= 0` -> `NOCOLLISION`, propobj.c:4011), and the
bolt only applies a hit when `cdresult == CDRESULT_COLLISION` (propobj.c:8167).
`func0002f560()` hands back the bare winding normal, and the release's meshes
are wound opposite to the N64's, so the entry face's normal pointed *along* the
shot and every body hit read as a back face. Hitscans never enter
`func0f06cd00()`, which is why only projectiles were hit.

`xblaMeshHitTest()` now turns the normal to oppose the ray before storing it -
the nearest hit is the face the ray enters, so its outward normal must face the
ray. That is right for the back-face test, the sparks and the bounce alike. The
N64 and meshes-off paths never reach it. `tools/ci/boltduel.sh` takes
`XBLAMESHES=0|1` (default 0) and both settings are green; details in
xbla.md "The mesh normal must face the ray".

### The reticle converges onto the mesh (2026-12-02)

With two or more human players `shotCalculateHits()` is `cheap` and used to
answer the reticle dot and the muzzle-to-dotpos convergence from the box-only
path, so the visible dot and the bolt's target sat on an invisible fat N64 box
while the mesh-only hit test measured what was drawn. `chrTestHit()` now
skips that cheap path when the model draws a mesh, so the dot, the reticle and
the convergence target land on the skin. Headshots are unaffected: the hitpart
comes from the same bone the mesh walk already attributed, so the head/body/
limb split, the head stats and the death anims are unchanged. N64 and
meshes-off paths are byte-for-byte the same; only models with a drawn mesh
move (c536ab89e).

## Bowcaster damage and the shared round glow (2026-11-28)

A bowcaster bolt knocked a target back but did no damage, offline and online.
The knockback and the damage come from different places in `chrDamage()`:
`chraction.c:5727-5728` (players) and `:5845-5846` (sims) apply the shove from
the hit direction whether or not `damage > 0`, while the health change is
inside that gate. The damage itself was zero because the new chr-hit branch in
`propobj.c:8217` asked `gsetGetDamage()` of the projectile object. A launched
bolt is `WEAPON_BOWCASTERBOLT`, an identity row with `{ NULL, NULL }` functions
(`invitems.c:4613`), so `gsetGetWeaponFunction()` has nothing to read and
damage starts at zero; the 1 is on the firing functions
(`invitems.c:4507` and `:4547`). The hit now copies the projectile's `gset`,
renames it to `WEAPON_BOWCASTER` (keeping the bolt's `gunfunc`, so the burst
row is read correctly) and asks that. Passing the firing gset to `chrDamage()`
also gives shot statistics the gun rather than the empty identity row.
Netplay is not the cause: the projectile ticks and damage are host-only. A
client's bolt is not beam-only: it instantiates the borrowed mesh too, as the
follow-up below found. `--bolt-trace` logs every chr hit (identity damage,
firing damage, bounce count and hit prop), every bounce, every contact the
collision probe drops and every bolt whose lifetime ran out without a hit;
the drop line is how to tell a rebound hit from a surface contact in a real
game, and the four together account for every bolt the trace ever saw, so
"it hit and did nothing" can be split from "it never hit".

## Bowcaster follow-up: an invisible glow and a grenade in its core (2026-11-28)

The first swap passed white as `0xffffff00`. `beamRenderGeneric()` stores that
in `Col`, whose low byte is alpha, so the bolt's round sprite blended to
nothing while the Shock orb's `0xb0e0ffff` still drew. It now passes
`0xffffffff`. On a client the bolt's beam tail was also only written when the
puppet had moved that frame, while the new renderer reads only `tailpos`;
`boltbeamCreate()` does not clear the ends, so a fresh bolt could draw at the
last beam's position. The tail is now written every frame; the head's 180-unit
trail stays behind the movement gate for the retract timer.

The visible grenade core had a separate cause. The firing function's 0.01
scale is applied in `bgunCreateFiredProjectile()` alone. A simulant's launch
(`chraction.c`) and a client's `DYNWEAPON` puppet (`netpuppets.c`) create the
same projectile from the identity weapon number and put the borrowed
flashbang at its model state's 409/4096 scale, about ten times too big. The
wire has no scale field for a dynamic weapon, and `netents.c` deliberately
normalises the host's scale out of the rotation. `weaponProjectileHideGlowMesh()`
now derives the firing row from `WEAPON_BOWCASTERBOLT` or `WEAPON_SHOCKORB`
and applies that row's scale on both paths, so the mesh is hidden under the
light no matter who fired it. Crossbow bolts and grenades keep their own
scales; the rule touches only these two identities.

`--bolt-trace` now also logs each hit's part, shield and body damage after the
call. A headless bowcaster bot match showed an unshielded target's
`bodydamage` climbing 2, 4, 6, 8 on torso hits, so the host does apply body
damage. A network client is not shown that pool: `chrDamage()` is host-only,
`CHRDAMAGE` carries no damage amount, and the CHR state carries `cshield` but
not `chr->damage`. Shield depletion is therefore visible and health is not,
which is what the lobby report described.

The bolt's white dash streak is gone. `orbGlowRender()` in `gunfx.c` now takes
a radius and a colour, so the bolt draws the Shock orb's round halo sprite at
22.5 units (half the orb's 45) in the bolt's white, centred on the projectile
like the orb. The Shock call still passes 45 units, and `shock.sh` still pins
that figure to `objTestHit()`'s 45-unit sphere: the light aimed at and the
light hit are one object. The bolt's 180-unit head trail is still driven for
the beam pool and for the puppet code, but this renderer no longer draws it.
`raillaser.sh` pins both the damage source and the half-size glow; the
`--test-raillaser` self-test reads the two weapon rows directly (not through
`gsetGetDamage()`, which needs a current player and crashes at boot).

For the retest: what the numbers say the weapon should do. A sim's body pool
is 4 points at every difficulty (the difficulty table holds shoot delay, aim
and dizziness only; nothing scales sim health), and nothing multiplayer
raises it, so an unshielded sim dies to two torso bolts - a hit is 1 damage
doubled by the torso part. A player's bar is 8 points, so four torso bolts
or two headshots; a single bolt from full health is only lethal with the
arena's one hit kills option on (`chraction.c:5665`/`:5922`), or from a
different weapon. Weapon hits never knock a chr back at all - only flinch,
and explosion yeet - so "no knockback" only proves no flinch, and the flinch
sits behind the `damage > 0` gate with the sound. The expiry line closes the
last accounting hole: every fired bolt now ends as `BOLT hit` (with its
`BOLT after` showing hitpart, shield and the victim's running body damage -
a hit whose bodydamage does not move was zeroed by the hit-part table),
`BOLT expire` (it flew out untouched - the shot missed), or it is still
bouncing; plus `BOLT reject` for probe-dropped contacts. Both lines name the
firing chr as `owner`, and the expiry only logs for a bolt that still owns
its projectile struct - one a landing or a match event already freed has
ended elsewhere and a second line would double-count it. A first reading of
a real lobby log claimed this accounting showed the design working; that
reading was wrong in one important way - the trace could not say *which*
bolt a line belonged to, and what looked like a victim absorbing several
bolts was one bolt hitting it over and over. See the lodging section below.

## A plasma bolt lodged in its victim (fixed 2026-11-28)

Reported as "bolts don't disappear when they hit an enemy, and no blood
splatter". They were true, and worse than they looked. The chr-hit branch
set `handled = true` and relied on the generic `objLand()` below for the
spend - but that call sits inside `if (!handled && stick)`, which a bolt can
never enter (it is not sticky, and `handled` was just set), and the
`|| handled` added to its inner condition was dead code in a block reached
only when `!handled`. Nothing spent the bolt. It froze inside the victim,
kept drawing its glow, and re-ran its collision every tick: the same bolt,
the same victim, damage again every frame until the three-second timer freed
it. The bolt's own launch comment and the landing comment both promised "the
chr hit spends it" - the intent was documented in two places and executed in
neither. A headless match with the new per-bolt trace id settled it: twelve
bolts that ever hit logged 1217 hit lines (one bolt 383 of them), and every
one of the twelve later logged an expiry - hit bolts had never ended at the
hit at all. It also means the earlier lobby-log kill reading ("died on the
third hit") was one bolt's second and third ticks, not three bolts.

The fix is two calls where the hit's sparks already are: `func0f069c70(obj,
true, true)` (the stop every lander does) and `objLand(prop, &sp5e8,
&sp5f4, embedded)`, which runs the bolt's existing fizzle - so a body hit
and a timeout now end the bolt the same way, releasing the glow beam within
a couple of frames. The dead `|| handled` is gone, and the raillaser gate
pins both halves: the landing condition tests only STICKY (surfaces still
ricochet), and the bolt branch must call objLand between its hit sparks and
the BLADEHIT branch. Verified headless: no bolt logs a hit and then lives
out its timer, no tick-cadence hit chains remain, and a 4-point sim now dies
to two separate torso bolts (bodydamage 2 then 4, different bolt ids)
exactly as the part table says. Blood followed the fix for free: the hit
branch already called `chrEmitSparks`, which for an unshielded human or
Skedar in a body part emits the blood and flesh puffs - a lodged bolt
sprayed them for three seconds at once point, and a spent one sprays them
once, which is what "no splatter" really measured.

The Shock orb half of the same report is not a bug: the orb bounces off a
chr the way vanilla's does (`func0f034080` is a shield spark only; the orb's
damage is its blast, from the rifle's beam or its five-second timer), so an
orb that touches an enemy and keeps flying is the designed weapon working -
confusing next to a hitscan-looking glow, but designed. That verdict did not
survive the same evening's online game; see below.

## Shock Rifle online: an invisible blast, and the orb's unwritten stage 2 (2026-11-28)

Three more live reports, all real.

**The blast never went online.** `netEvExplosion()` refuses to record types
outside the table, and its upper bound was a literal `EXPLOSIONTYPE_HUGE25`
(25) - true when written, stale the day the fork added SHOCKFLASH (26). The
orb's burst therefore ran on the host, damaged everyone on it, and drew
nothing on any client. The sender's bound is now `NUM_EXPLOSIONTYPES`, the
same range the receiver and `explosionCreate()` already accepted; the
shock.sh gate pins the form so the bound cannot go stale again.

**Orb hits did nothing because the code doing them never existed.** The
orb's row has carried `2.5 damage: ... applied by the orb's own chr-hit
branch (stage 2)` since its first commit - and stage 2 was never written.
The orb has no PROPHIT or BLADEHIT, so the collision chain's chr-aware
block skipped it entirely: it touched a body, took the plain-bounce path,
and sailed on with zero damage, zero sparks, zero blood - the "passes
through and never vanishes" exactly as reported. It now launches through
`bgun0f09ebcc`'s PROPHIT arm like the bolt (the plain collision cannot name
a hit part, and `chrDamage` and `chrEmitSparks` both need one), and shares
the plasma chr-hit branch: the row's 2.5 asked of the rifle (the orb's own
row is a functionless identity, so the ternary picks `WEAPON_SHOCKRIFLE`
for its gset), blood and sparks as any body hit, and the hit spends the
orb through the same landing the bolt's does. No blast on a direct hit:
direct is 2.5 single-target, the blast stays 4 area - hitting a body
directly trades the bigger hit for the sure one, a torso hit folding a
4-point sim in one orb, which is what "above the Callisto's 2.4" was
reaching for. A shielded target eats it into the shield with white sparks,
mirroring the bolt.

The re-fire gap is the third live tuning call: the orb row carried the
Bowcaster's 15-tick wait, which on a five-second live area weapon reads as
unlimited spam. It is a 48-tick (about 0.8 s) Shotgun-rhythm wait now
(unk24 20 + unk25 28 + recovery 0), and unk27 is negative so a fresh press
cannot jump that queue either - tap and held both wait the full gap, the
same rule the beam was given. shock.sh pins the row's shape.

## Bolts through players: the sweep's window was one tick wide (2026-11-29)

**Every body hit past one segment was thrown away.** `func0f06c28c`'s on-screen
branch owns a body hit by testing `spec < *arg9`, where `*arg9` starts at the
tick's segment - 33 units for a Bowcaster bolt's 33/tick - but the walk names
whichever face of the body the ray *leaves by*. A bolt reaching a body from
more than one segment out always measures the exit face past 33 - duel logs
showed specs of 45, 55, 78 against the 33 window - so the hit was discarded on
every tick except a point-blank accident, and the bolt went on to bounce off
the body's clip cylinder: no damage, no blood, no spend, the reported "passes
through the player I'm aiming at". Hitscan escapes through the `cheap` bbox
path, off-screen bodies through the world-space cylinder, and singleplayer
rarely fires projectiles at remote players - which is why it read as an
online-only, projectile-only bug.

**The fix (port-only, `#ifndef PLATFORM_N64`):** inside the prefilter's own
hit cylinder, walk the geometry unconditionally (`hitpart <= 0` forces the
rooted scan, generalizing the `xblaMeshModelHasMesh` fallback - online bodies
are N64 models, so that fallback never fired, and `modelTestForHit`'s box walk
passes on only a fraction of true passes), and accept the hit `spec <= spe4`,
the same `chrGetHitRadius` reach the prefilter already granted the test. That
window is exactly the ghost-bounce regime: it owns the hit when the body is at
clip distance, one tick early at worst, and still cannot reach a body 150 out.
`--bolt-trace` prints the accepted `depth` on the `BOLT hit` line and a
`BOLT winaccept` line for every hit the old window alone would have discarded;
`tools/ci/boltduel.sh` asserts those across two duels - a run measured 14 body
hits, 14 of them window-owned, i.e. every hit in the duel came through the fix.

**The harness is the limit, not the fix.** `--net-test-aimat` tracks the
victim's *prop position* - the feet - from the shooter's eye height, at gain
0.5, so bolts arrive 8-70 units low and whether any of them reach the body's
cylinder at all is a per-run lottery: good runs land a dozen hits, bad runs
land zero on zero arrivals (their ~140 "bounce" lines are the bolt bouncing on
the *floor* - Y flipping with decaying magnitude, ~10-tick period - not ghost
bounces off the victim). Geometry was never the variable: 160-unit, 40-unit,
pitch 0 and +50 all showed the same bimodality. The gate therefore asserts the
count only the fixed window can produce, summed over two duels, and treats the
hit counts weakly; live retest on real machines is the end-to-end proof.

## Bolts past players, part two: a straight bolt never converged on the reticle (2026-12-01)

The user came back: after the window fix the orbs hit "slightly more reliably"
but bolts still went through ~9/10, still with auto-aim locked on a standing
target at any range. The window fix was real and is still in; it just wasn't the
whole story. The tell was the user's own eye: "the orbs seem to come from the gun
but the arrows did seem significantly off to one side." That is the bug.

**The fired bolt flies along the reticle, not at it.** `bgunCreateFiredProjectile`
sets `spawnpos = hand->muzzlepos` and takes its direction from
`bgunCalculatePlayerShotSpread`, which is the crosshair ray from the eye. Those
two are not the same line: the muzzle sits to the side of the eye (the gun is
held off-axis), so a bolt that travels *along* the crosshair direction from the
muzzle is the crosshair ray *parallel-shifted* by that sideways gap. It never
meets the crosshair. Auto-aim turns the view so the crosshair is on the body; the
bolt passes the body's centre by the muzzle gap at every range. Measured under
`--bolt-trace` (the `BOLT dotmiss` line, added for this): a steady **18 units**
(range 12.6-20.8) from a target 44 out to one 1355 out - invariant with range,
which is what a parallel shift looks like. A torso is about that wide, so the
bolt grazes or misses the mesh while the feet-sphere prefilter (spe4 ~118 for an
armed chr) still lets the ray through: the `func0f06bea0` walk then correctly
finds no face on a line that is genuinely beside the body. Not a walk bug.

**Why the orb looked better and the crossbow never had this.** The crossbow's
shoot row carries `FUNCFLAG_CALCULATETRAJECTORY`; its block in
`bgunCreateFiredProjectile` is the only thing that *converges* a bolt - it reaims
the direction from the muzzle toward the crosshair hit point (`propFindAimingAt`
-> `hand->dotpos`), so the bolt crosses the reticle on the target. The Bowcaster
(invitems.c:4504, comment "no trajectory assist, a straight bolt") and the Shock
orb (4768) both left that flag out to get a flat, gravity-free shot - and in
doing so dropped the convergence with the arc. Same 18-unit drift for both; the
slow orb partly covered it because its damage is a blast that still catches a
nearby body about half the time, while the fast bolt needs a clean hit.

**The fix (port-only, `#ifndef PLATFORM_N64`).** On the trajectory `if` chain, an
`else if` for `weaponHost == WEAPON_CROSSBOW || WEAPON_SHOCKRIFLE` (plain
crossbow still takes the arc branch above it): run the same `propFindAimingAt`
query and, when there is a hit point, set `gundir` to `normalize(dotpos -
spawnpos)`. That is the convergence without the gravity arc - `chrCalculateTrajectory`
is a ballistic solver and would over-elevate a `POWERED` bolt, so it is aimed
straight at the point instead. The bolt now leaves the muzzle and passes exactly
through the reticle: `BOLT dotmiss post` reads 0.0 on every shot at every range.
Only the host runs it (`bgunCreateFiredProjectile` returns for `NET_CLIENT`), so
the client gets the same converged bolt replicated; singleplayer runs it too,
which is why the report was both modes.

**Gate.** `tools/ci/boltconverge.sh` is deterministic where `boltduel.sh` is a
lottery: it does not need to deliver a bolt into a body (the harness aim cannot,
see the section above), only to show that a straight bolt aimed at a point flies
*at* it. It asserts every `BOLT dotmiss` line has `post < 1`. Green: 60 bolts,
post 0, pre up to 20. Disable just the convergence and it goes red (60 bolts, off
by up to 39), so it catches a regression. `boltduel.sh` still passes and now even
lands real body hits at feet aim (the converged bolts reach the victim the old
parallel ones passed beside).

## The DMR-392: one round to a press, in the sniper's edited body (2026-12-02)

`WEAPON_DMR392` (0x8D) is this fork's fifth own gun: the AR34's action wearing
the Perfect Dark **XBLA** sniper rifle's mesh, edited in
`models-custom/dmr392/DMR-392.blend`. Both halves are borrowed on purpose, so
what is new is only the firing rule and the body.

**The firing rule.** Both functions are `INVENTORYFUNCTYPE_SHOOT_SINGLE` - one
round, not the AR34's `FUNCFLAG_BURST3` three - and the round's numbers are the
AR34's own per-round figures (spread 8, penetration 1), with two exceptions:
the damage, which is the Magnum's 2 rather than the AR34's per-round figure,
and the shot's sound. The AR34 fires `SFX_8059`, but the DMR wears the
Dragon and Superdragon's gunshot, `SFX_8049` - the only PD gun row that shares
this look is the Dragon's, and its round, its fire mode and its body are all
different enough that its own shot reads as a different kind of gun.
Holding the trigger had to stop repeating, which the engine's numbers cannot say
on their own: in `bgun0f09aba4()` the tail offers two ways to be ready again, a
fresh press (`unk27 >= 0 && hand->triggerreleased && hand->triggeron`) and a
`recoverytime60` timer that answers however long the trigger has been down. The
timer is what makes a held trigger machine-gun, and it is what the stock sniper
uses - its single carries `unk24 6, unk25 10, recoverytime60 16`, the same
timings this gun wears, and it does repeat while the trigger is held. So the row
carries a new function flag, `FUNCFLAG_ONEPRESS` (`constants.h`, exposed to mods
as `onepress`), and the timer branch is skipped for a function wearing it. The
flag's second job is the release: with only the press branch and the timer left,
a one-press gun's hand was stuck in `HANDSTATE_ATTACK` after every shot, so
reload and the weapon wheel never ran (both are handled in idle) and the gun
could not be driven out until the trigger was pressed again, which is what
"the name changes, the weapon doesn't cycle, firing forces it" was. The one-press
branch now ends the attack the moment the trigger has been released (once the
round's frame count is out, `sum <= frames`, so the recoil plays through). The
press branch is untouched: `unk27 = 0` keeps it live, so release and press
again is the only way back, and a press arriving during the recoil still fires
the moment it is read.

**The recoil on a fresh press.** The flag-40 branch of `bgun0f09aba4()` both ends the attack on a fresh press and clears the recoil tween with `useposrot = false`; for the AR34 that is the same as its own rest. For a one-press gun with `unk27 = 0` it erased the recoil animation at the tap - the gun jumped back to rest as soon as the trigger went down again. The branch now skips the flag-40 path for `FUNCFLAG_ONEPRESS`: the attack runs and the recoil tween plays through to rest, the way the stock sniper does with its 16-frame recovery, and only the release takes the hand back to idle.

**The rate limit.** A tapped trigger still came round too fast - the attack's
own frame count (sum, 16 ticks) was all the DMR had to wait out, and the
release-exit made the hand drop as soon as the tap came round. The gate that
stops it is in `bgunTickIncAttackingShoot()`'s first minor state, held out the
same way the Rail-Laser's charge holds out of it: for a function carrying
`FUNCFLAG_ONEPRESS`, the shot stays in SHOOT_0 while the recovery window -
`unk24 + unk25 + recoverytime60`, 32 ticks for the DMR's numbers - has not yet
passed since the last shot (`hand->lastshootframe60`, 0 before the first shot,
so the first round fires at once). A tapped trigger has to wait out the window
for the next round, so the cadence is one round per window (~0.5 s at 60 fps),
the same shape the stock sniper and AR34 give their own timed re-fire - but
with that re-fire held off while the trigger remains down. The held trigger is
a different look: the hand stays in ATTACK with the gun up, and only the
release takes it back down, exactly as the one-press semantics mean. The shot's
sound still plays off `gsetGetFireslotDuration()` (the row's own 5), which is a
noise-playback cap, not a rate limiter.

**The scope.** The AR34's, not the sniper's. `invaimsettings_dmr392` copies the
AR34's row - `zoomfov` 20 and `INVAIMFLAG_ACCURATESINGLESHOT` - and
`bondmove.c`'s secondary-function zoom condition, which the AR34 and the
Moonrailer were already listed in, names this gun too: selecting the secondary
winds the view to 20 and holds it there, while the aim input stays a plain aim.
The stock sniper is the wrong model for that check, and the self-test says why:
its aim row is `INVAIMFLAG_MANUALZOOM` with `zoomfov` **0**, because its zoom is
the player's own stepped one and not a fixed angle. Everything else about the
body is the sniper's: pose, `muzzlez`, gun and part visibility commands, equip
and reload animations, and `WEAPONFLAG3_SNIPERSCOPE` so its scope parts slide as
the view winds in. The magazine holds fifteen rounds of its own pool, `AMMOTYPE_DMR`, with
seventy-five in reserve - see the ammunition paragraph below.

**The body, as three aliases.** The gun has three spaces to look right in, not
the DB-Shotgun's two: the first-person view mesh, the held and floor mesh under a
body's hand node, and the LOD the view swaps to at range. `port/src/dmr392.c`
registers one alias per space - `PdDmr392Z` over `FILE_GSNIPERRIFLE`,
`PdDmr392Chr` over `FILE_PCHRSNIPERRIFLE`, `PdDmr392Lod` over
`FILE_GSNIPERLOD` - and an alias is a *second file number* for the same host
file, so the stock sniper keeps drawing the ROM's mesh wherever it appears. The
edit touched the view mesh only (1,076 of 3,763 vertices), but all three ship:
an unedited held mesh or LOD under a different name is what keeps the stock
gun's rows and this gun's rows from sharing a modeldef.
`dmr392ModelsRefresh()` runs at startup and again in `modSwapFinish()`, which
empties every file slot and takes the aliases with it, and it drops the cached
modeldef whenever the state's file changes.

**Built in, not installed.** Like the DB-Shotgun's fits, the meshes are compiled
into the executable by `tools/modelpack/embed.py` (`model-packs/dmr392/xbla`
joins `model-packs/dbshotgun/n64` in the CMake list, and `--src` takes one folder
per pack now). `modelpackFindN64()` answers the built-in path for the three alias
names with `Mod.LoadModels=0`, and a player's own pack still wins, so no folder
beside the game, config key or updater asset is needed to see the gun as it was
drawn. The repo folder is a build input.

**The part a pack cannot hide.** The edited body kept the sniper's spare magazine
(`MODELPART_SNIPERRIFLE_MAGAZINE2`, 0x29) parked off to the side of the view mesh,
and in game it drew the whole time, floating there. The row does everything the
stock sniper does about it - `invpartvisibility_sniperrifle` and
`gunviscmds_sniperrifle` both hide 0x29, and `invanim_sniperrifle_reload` shows it
for a moment - but none of that reaches a pack mesh. The release's own meshes get
their toggled pieces from `xblamesh.c`'s build (the toggled-piece rules, the
toggled zeros 4J left behind); a pack's file is drawn group by group, one group per
node, and the runtime part visibility the N64 models switch through
`hand->unk0a6c` (`bgunSetPartVisible()`) is never read on that path. So the group
goes: `models-custom/dmr392/make-pack.py` drops `part2` from the view and LOD
exports on the way into `model-packs/dmr392/xbla/`, and then the vertices, UVs and
normals nothing else uses, because the pack loader measures a model's bbox from the
OBJ's vertices and a dropped group left behind would still stretch the box out to
where the magazine floats - and a dropped gun's falling tick reads that box. The
`.blend` and the working exports keep the part, so an engine fix that switches pack
parts again only has to stop calling the script. `tools/ci/dmr392.sh` pins both
sides: 1731 faces and no `g part2` in the pack, `part2` still in the working
export. The in-engine bbox went from `6.9..232.0` to `6.9..93.5` in x.

**Its own rounds.** The DMR-392 keeps fifteen in the magazine and seventy-five in
reserve, and it has its own pool for them (`AMMOTYPE_DMR`, 0x25, `g_AmmoTypes` in
bondgun.c) rather than a share of the AR34's rifle rounds: the reserve is the
type's capacity, so a rifle crate would have filled it past seventy-five, and the
two guns' ammunition is not interchangeable. A new type is the fork's own pattern
(the Shock Rifle's orb did the same) and it is not free - `NUM_AMMOTYPES` is
derived from it, the pickup name, determiner, sound and the three quantity tables
in propobj.c each need a row (a missing one is a pickup that reads "Picked up ."
or says nothing at all), and the local-player wire block's `ammoheld[]` grows from
37 entries to 38, which is protocol 48. Pickups are fifteen a box, five boxes to
fill the reserve.

**The reload that "did nothing".** It was not the reload. Asked directly on a
zeroed hand in a running match (`--test-reload`, since removed), the engine's own
path is fine: the hand goes to HANDMODE_RELOAD, the sniper's reload animation
plays, and the rounds move - 14 loaded and 10 in reserve came out 24 loaded and 0
in reserve. What the DMR-392 had in that state was an **empty reserve**, and a
reload with nothing to load is a reload that does nothing, silently. The row's
hand-out is the reserve (`priammoqty`, doubled and capped by
`bgunGetSpawnAmmoQuantity()`), so the fix is the seventy-five the row now carries:
the magazine is fifteen, the reserve is seventy-five, and there is something to
reload. A spawn or a crate that hands over the gun without its reserve will still
look like this, and that is stock behaviour rather than a bug in the gun.

**The tables, again.** The checklist in the section above holds, with three
things worth restating. The equip sound and the beam are both *default* answers
for this gun: `bgunTickChangeGun()`'s switch falls through `default:` to
`SFX_PICKUP_GUN`, and `bgunCreateFx()`'s whitelist is only for beam guns, which a
hitscan rifle is not - so neither needed a row, and adding one would have been
the mistake. The simulant's row is the AR34's, copied exactly, and the gun hosts
itself, so `botinvScoreWeapon()` reads the row rather than a borrowed case (the
`--test-dmr392` run scores it through the scorer to prove that). And the Combat
Simulator's row appends one bit to the curated random list, so both readers weigh
`MPSETUP_VERSION_DMR392` (12) and `NET_PROTOCOL_VERSION` went to 47.

**Two gates that assumed the DB-Shotgun was last.** Adding a row broke them, in
the useful way: `raillaserSelfTest()` asserted `NUM_MPWEAPONS ==
MPWEAPON_DBSHOTGUN + 1` and `dbShotgunSelfTest()` asserted its own row *is* the
last one. Both now assert what stays true as rows grow, and `geguns.c`'s
static assert on the fork's appended rows counts five where it counted four. Two
CI pins named the newest id literally (`shock.sh`, `dbshotgun.sh`) while their own
comments said the value was derived so the next gun would not need a sweep; they
match the shape now instead of the value, and the version and protocol pins moved
to 12 and 47.

**The staging folder.** `models-custom/dmr392/` holds the edited blend, the three
working OBJ+MTL pairs, the pristine dumps they are checked against, and the
scripts: `export-edited.py` (an object in a *hidden* collection is skipped by
Blender's exporter even when selected, which is why the script unhides all three
before exporting one at a time), and `restore-groups.py`, which puts the dump's
`g partN` and `usemtl` boundaries back on an export by face index and refuses a
changed face count. The dump is a skinned mesh, which OBJ does not carry; a
replacement is skinned by nearest vertex. See the folder's README for the run.

**The muzzle flash, in code.** The edited body carries no muzzle-flash nodes -
the model's parts list was never changed - and the game's flash path reads them
(`bgun0f0a4e44()` takes the flash position, the toggle and the sprites off the
model), so the gun fired with no flash of its own. `port/src/dmr392flash.c`
draws one instead, after the gun in the hand loop: a screen-parallel burst of
spikes radiating outward from a hot centre, centred on the mesh-space muzzle
tip and placed just past the barrel, wearing no texture at all - the flame is
drawn in code. The burst is a fan of triangles (centre, ring point, next ring
point) over a 15-point ring alternating tip and valley (eight tips at
48 degrees apart), with vertex colours going from white-yellow at the centre
through amber to deep orange-red at the tips, so a viewer reads a radius
spreading outward. Each shot rolls a random rotation and a per-tip length, so
the burst is not a regular star. The frame is the pack mesh's own: a pack gun
is drawn under the matrix its GUNDL list loads itself
(`gebeanListLoadedMatrix()` - for a PD gun, the pack file's own first list,
nothing else - and xblaMeshRenderNode() falls back to exactly that), so the
burst is drawn under the same matrix and rides with the mesh through the
recoil. The muzzle constants are the edited mesh's own tip (the verts past
z=563, mean x 55.425 y 63.035 z 564.025); the pack builder rest-shifts the
shipped mesh by the muzzle part's rest offset before drawing
(`xblaMeshBuildPack()`), so the burst is built at the same shifted place, the
offset taken from `xblaMeshNodeRestOffset()` at draw time rather than baked
into a constant - a re-export of the mesh cannot silently move the muzzle
away from the flame.

Three things stood between the function and a visible burst, and all three are
worth remembering for the next code-drawn sprite. The first was the texture:
the sprite was first drawn with texture 0x039b, which is a diagonal ramp, not
a starburst - the AR34's own flash sprite is a display list of opaque
vertices baked into the model, not a quad a port can draw from - so the flame
is drawn from the vertex colours alone instead. The second was the lighting:
the flash is drawn after the gun's mesh, whose lighting is still active, and
the vertex colours are read as int8 normals - without clearing G_LIGHTING the
burst renders black whatever the palette says. The third was the solid-sprite
path: the plain gSPColor/gSPVertex/gSPTri4 path needs the renderer's base
colour to be re-entered (`texSelect(NULL, ...)` with an untextured quad),
otherwise the triangles draw with whatever combiner the mesh left behind and
come out black. A screenshot at the shot frame is still the only thing that
catches all three, which is why the debug aid below exists.

`--test-flash N` (`g_ModTestFlash`/`g_ModTestFrame60`, `bondmove.c`'s per-frame
hook) is the aid: from thirty frames before N until N plus the hold, every frame
re-equips the named gun - `bgunEquipWeapon()` is idempotent, so the equip sticks
even through a scenario that hands the player something else - and the trigger
is held at frame N for `--test-flash-hold K` frames (one by default). A
`--screenshot-frame N` at the same frame is the picture of the shot. The flash
itself fires off the same shot path as any other gun, so in game the flash
follows the shot; the flag only gives the shot a known frame to be looked at.
`--test-flash-weapon 0x87` names another gun to equip and fire (the Moonrailer's
lance and the battle rifle's burst were both photographed this way, the latter
with a hold past the burst's three rounds).

`--test-dmr392` (`tools/ci/dmr392.sh`) runs 43 checks: the rule read off the
engine's own ready gate in five trigger states with the stock sniper and the
AR34 as controls, the three aliases and the model state, the built-in meshes
resolving with model packs off, the scope and the AR34's numbers on the sniper's
body, the simulant's row through the scorer, both widths of a saved setup, and
the stock sniper and AR34 unchanged.

## The AM-99: a direct clone of the DMR-392's body, four damage to a shot (2026-12-02)

`WEAPON_AM99` (0x8E) is this fork's sixth own gun: the DMR-392's edited XBLA
sniper body, cloned mesh for mesh, with its own numbers. One round to a press
(`FUNCFLAG_ONEPRESS`, as the DMR-392), four damage a shot, no auto aim on the
unscoped shot, a five-round magazine of its own pool (`AMMOTYPE_AM99`, ten in
reserve), and one round a second - the one-press window is `unk24 + unk25 +
recoverytime60`, 6 + 10 + 44 = 60 ticks. The secondary is the AR34's fixed
zoom (20 degrees), held while it is selected, as the DMR-392's; the shot's
sound is the DY357 Magnum's (`SFX_8066`).

The body is the DMR-392's own mesh, so the gun needs three files of its own -
view, held and LOD - on its own aliases (`PdAm99Z`/`PdAm99Chr`/`PdAm99Lod`
over the sniper files, `port/src/am99.c`), with its own model state
(`MODEL_PD_AM99`) so the two guns keep separate states. The meshes ship inside
the executable (`model-packs/am99/xbla`, compiled in by `tools/modelpack/embed.py`
beside the DMR-392's), so a player never has to find a pack to see the gun.

`--test-am99` (`tools/ci/am99.sh`) runs 46 checks: the rule read off the
engine's own ready gate in five trigger states with the stock sniper and the
AR34 as controls, the three aliases and the model state, the built-in meshes
resolving with model packs off, the scope and the firing numbers (four damage,
five-round magazine, one round a second, no auto aim), the simulant's row
through the scorer, both widths of a saved setup, and the stock sniper and
AR34 unchanged.

## The KAR-98 and the built-in GoldenEye meshes (2026-12-02)

`WEAPON_KAR98` (0x8F) is this fork's seventh own gun: the **GoldenEye XBLA sniper
rifle** mesh, built into the executable, with its own numbers. One round to a
press (FUNCFLAG_ONEPRESS, the sniper family's rule), four damage a shot, no auto
aim on the unscoped shot, a one-round magazine of its own pool (AMMOTYPE_KAR98,
ten in reserve), and the DY357 Magnum's gunshot (SFX_8066). The secondary is the
AR34's fixed 20-degree zoom, held while selected, as the DMR-392's and AM-99's.

**The built-in GoldenEye meshes.** The KAR-98 and the Moonrailer stand on
GoldenEye files (the sniper rifle and the Moonraker laser), and the Moonrailer
vanished on machines without the GoldenEye XBLA release installed. The fix is
the DMR-392's pattern, applied to both: the meshes are compiled into the
executable (`model-packs/kar98`, `model-packs/moonraker`, by
`tools/modelpack/embed.py`), mounted by `modelpackInitBuiltin()`, and drawn
through the pack mesh path (`xblaMeshBuildPack()`) on aliases of the host files
(`PdKar98Z`/`PdKar98Chr`/`PdKar98Lod` over the sniper files,
`PdMoonrakerZ`/`PdMoonrakerLod` over the Moonraker files, `port/src/gemodels.c`).
`gemodelsRefresh()` runs at startup and after mod swaps, points the KAR-98's and
Moonrailer's rows at the aliases, and fills the KAR-98's own model state
(MODEL_PD_KAR98) from the held alias. With the release installed the modeldef is
the release's own (the alias resolves to the same host file); without it the host
file is Perfect Dark's own (the Laser for the Moonrailer, the sniper for the
KAR-98) - either way the built-in mesh draws and neither gun vanishes.

`--test-kar98` (`tools/ci/kar98.sh`) runs 47 checks: the one-press rule read off
the engine's own ready gate, the three aliases and the model state, the built-in
meshes resolving with model packs off, the Moonrailer's built-in aliases, the
scope and the firing numbers (four damage, one-round magazine, ten in reserve, no
auto aim), the simulant's row through the scorer, both widths of a saved setup,
and the stock sniper and AR34 unchanged.

## The hunting rifle: the scope-less GoldenEye sniper, two damage to a shot (2026-12-02)

`WEAPON_HUNTINGRIFLE` (0x90) is this fork's eighth own gun: the GoldenEye XBLA sniper
rifle with the scope removed (the model edited in
`models-custom/hunting-rifle/Hunting-Rifle.blend`), built into the executable on
its own aliases (`PdHuntingRifleZ`/`PdHuntingRifleChr`/`PdHuntingRifleLod` over the
sniper files, `port/src/gemodels.c`). One round to a press (FUNCFLAG_ONEPRESS, the
sniper family's rule), two damage a shot, no auto aim on the unscoped shot, a
five-round magazine of its own pool (AMMOTYPE_HUNTINGRIFLE, fifteen in reserve), a
45-tick one-press window (0.75 s - unk24 6 + unk25 10 + recovery 29), the DMR-392's
gunshot (SFX_8049), and a slight 1.5x zoom on the secondary (zoomfov 40) named
"ADS" rather than the ROM's "Use Scope". The muzzle flash is the code-drawn
starburst (`port/src/huntingrifleflash.c`), as the sniper body has no flash nodes.

`--test-huntingrifle` (`tools/ci/huntingrifle.sh`) runs 46 checks: the one-press
rule read off the engine's own ready gate, the three aliases and the model state,
the built-in view mesh resolving with model packs off, the ADS zoom and the firing
numbers (two damage, five-round magazine, fifteen in reserve, 45-tick window, no
auto aim), the simulant's row through the scorer, both widths of a saved setup,
and the stock sniper and AR34 unchanged.

## One plasma pool: the Bowcaster and both Shock Rifle modes (2026-12-03)

The three plasma shots in the game drew three pools; they draw one now. The
Shock Rifle's beam and orb both name `AMMOTYPE_BOWCASTER` in their ammo rows, so
the Bowcaster's hundred-round pool is the Shock's reserve too, and the two
ammunition types the Shock used to carry (`AMMOTYPE_SHOCK`, `AMMOTYPE_SHOCKORB`)
are dead holes kept for the arrays that are indexed by type. The type's word is
the same in both languages now ("plasma round" / "plasma rounds"), so the HUD
reads the same whether the bolt or the beam spent it.

The Shock's magazines moved with the merger: the beam's is 20 (was 50 - half
the pool a shot used to be able to spend in one clip) and the orb's is 5, and
an orb costs five of the shared plasma to reload. The per-round reload price is
new: `struct inventory_ammo` gained a `reloadcost` field, and `bgun0f098df8()`
(the reload's take-from-reserve) reads it instead of the fixed one it used to
move. Everything else pays one; only the orb row prices up. `--test-shock`
(`tools/ci/shock.sh`) runs 50 checks, the merged rows and the priced reload
among them.

The level's own ammunition crates follow the pool: `ammoHandlePickup()` re-keys
a Shock cell or orb crate onto `AMMOTYPE_BOWCASTER`, so the box beside a Shock
Rifle fills the same hundred rounds as the Bowcaster's and the pistol's, and it
says "some plasma rounds" doing it (`ammotypePortNames()` gives the two dead
types the one plasma label, and the determiner switch folds them into the
Bowcaster's case). The re-key is only the give: the weapon the crate hands over
is still the one its own type names, so a Shock crate tops up the Shock rather
than the crossbow twin.

## The plasma pistol: the tranquiliser's body, plasma bolts, and a charge you hold (2026-12-03)

`WEAPON_PLASMAPISTOL` (0x91) is this fork's ninth own gun: the tranquiliser
gun's body (`FILE_GDRUGGUN`, which is in the executable - the first fork gun
that needs no model pack at all) with plasma work in it. The primary
(`invfunc_plasma_bolt`) fires the Bowcaster's bolt - one damage, the Bowcaster's
speed (traveldist 20) and the Laser's pulse for its voice (SFX_8043; it wore
the crossbow's release until a playtest asked for the laser's, 2026-12-06),
the Falcon 2's trigger (recovery 16
with unk24 3 and unk25 5, and unk27 0, no `FUNCFLAG_ONEPRESS`: a held trigger
repeats and a quick tap re-presses sooner than the sniper family allows). Both
modes draw the shared plasma pool the merger put under the Bowcaster and the
Shock Rifle: `invammo_plasma`, a ten-round magazine, a hundred carried.

The secondary (`invfunc_plasma_charge`) is a Mauler-shaped hold with the
Rail-Laser's gate turned inside out. `plasmaPistolTick()`
(`port/src/plasmapistol.c`, called beside `bgunTickMaulerCharge()`) spends the
magazine from the press: the first round at once, one more every 12 ticks to
the clip's ten, so a full charge is a hold just under two seconds.
`plasmaPistolCharging()` holds the shot in `bgunTickIncAttackingShoot()`'s
SHOOT_0 while the trigger is down - the Rail-Laser fires mid-press at the top
of its charge; the pistol holds to the release, so the press buys exactly the
charge the hold got, however little. Letting go passes the shot. The shot-start
sets `hand->primetimer60 = -1` as its marker - a trigger still held past the
shot must not start a second one - and `bgunSetTriggerOn()` clears the marker on
the next press, with the tick sweeping the field and the marker back to zero
after the shot. A charge interrupted by reload, switch or death is spent, not
refunded. A shot started by the dedicated alt-fire button selecting the charge
without a trigger press is a tap: the tick buys its one round there, so the
selection never fires the row's fallback damage for free.

The charge rides to the shot in `hand->matmot1` in whole rounds (1..10, the
Mauler's field but not the Mauler's continuous scale) and through the gset byte
the Mauler's charge rides on: `unk5e`/`unk063a` carry rounds * 10 (written in
`gsetPopulateFromCurrentPlayer()` and at the orb's spawn in bondgun.c), and
`gsetGetDamage()` reads the byte back at a twentieth a point - half a damage a
round, so a tap is 0.5 and the full ten are 5, the Shock orb's direct figure.
A byte of nothing - a simulant's orb, which never charges - falls back to the
row's 1. Against shields the charge counts double (2026-12-15): in
`chrDamage`'s shield block a plasma charge drains the shield at twice the
rate (`shieldmult` 2 on the pistol's secondary), regular shield and
Spartan alike - they are the one pool there - while health keeps the
shot's own damage and a broken shield's remainder is reckoned at the
doubled rate in a GoldenEye room. The release bills nothing: `shockAmmoCostForFunc()` answers 0 for this
gun's secondary, because the magazine paid on the way up, and a cost of 0 is
what lets a full charge fire from the empty clip the draining left.

The orb is `WEAPON_PLASMAORB` (0x92), its own number so the Shock Rifle's
detonation test in `objDamage()` - which names `WEAPON_SHOCKORB` only - cannot
find it: a beam stops on a charge orb rather than popping it, and an orb whose
timer runs out fizzles where the Shock's would explode. In flight it is the
Shock's orb's picture (the hidden ball mesh under the boltbeam's blue glow, the
45-unit sphere the beam's test and hits read), flying between the Shock's lob and
the bolt's line (traveldist 14, timer60 240), with the Laser's pulse as its
flight voice. The release fires with the bolt's own voice (`SFX_8043`, the
Laser's pulse) rather than the orb's: the Shock's launch (`SFX_8073`, the
Devastator's grenade) carries the weight of a full lob and reads wrong on the
taps most charges are, so the row borrows the primary's crack until the sound
is tuned per charge weight. Online a player's projectile shots now emit
PLAYERSHOT like a hitscan shot does (beam suppressed in `netEvPlayerShot`),
so the launch is heard at the shooter on every machine; before, only the
shooter's own report existed and every other player heard nothing.
While the charge builds, the same glow sprite waits at the muzzle and swells with
it (10 units plus 2.5 a round, `plasmaPistolChargeGlow()`): drawn in
`boltbeamsRender()` - the world's beam pass, where the camera matrices are the
world's - through `gunfxOrbGlow()`, the wrapper around the static
`orbGlowRender()`.

The hold sounds as it builds. `bgunHandChargeSound()` in bondgun.c is the
engine's own charge loop factored out of `bgunTickMaulerCharge()` - the Mauler's
rising `SFX_MAULER_CHARGE` on the hand's audio handle, pitched by a charge on
the Mauler's 0..5 scale with a tremolo, and its handle retired at the stop so the
next press sounds at all. The pistol calls it with its rounds halved, so the
tenth lands on the Mauler's top pitch; the loop runs the whole time the trigger
is held, at the top of the range included, and the release cuts it off as the
orb leaves. It is touched only while the pistol is the gun in the hand, because
the handle is the Mauler's and the Rail-Laser's field too.

The charge is the player's own press. The act layer keeps simulants on the
primary (the botinv row asks for no secondary ammunition, and `bot.c` leaves a
bot's gunfunc at the primary), the pistol's Combat Simulator row (0x59) stocks
the shared pool, and a landed orb never becomes an inventory item (inv.c,
activemenu.c). `--test-plasmapistol` (`tools/ci/plasmapistol.sh`) runs 42
runtime checks - the two rows, the gate in its states, the charge byte's
arithmetic, the arena and bot rows, the Shock's side of the merger - and both
widths of a saved setup (version 16, the pistol's curated-list bit); the gate
additionally pins where the byte is written and read and that nothing near the
detonation names the pistol's orb.

## The blast dropped again: the net receiver's parse gate still knew only 25 types (2026-12-03)

The 2026-11-28 fix above widened the sender and claimed the receiver already
accepted the table - true of the apply gate, missed of the parse gate in
`netEvParse()`, which refused the whole event as malformed before it was
queued. A live game found the blast invisible again exactly as before the
fix. The parse gate bounds by `NUM_EXPLOSIONTYPES` now, and the shock.sh
gate pins both wire bounds, not just the sender's; the full story and the
headless reproduction (give 0x8a with the -0x88 ammo carry, alt-tap 0x20 to
arm the orb, and read the client's applied/malformed counters) are in
netplay.md "Every event type is bounded three times".

## The Bowcaster's bolt flies half again as fast (2026-12-03)

Playtest call: the bolt read slow. The single shot's `traveldist` went 20 to
30 (33.3 to 50 units a tick) and the burst's 30 to 45 (50 to 75); `speed`
stays 0, so both are still a steady flight, and the Shock orb stays the
slowball at 8 for the shock.sh pin and the plasma charge sits between at 14
as before. boltduel.sh lands its hits at the new segment length (5 units
owned beyond a tick's segment stock, 8 with the meshes on; a head hit still
registers, so the hit part rides the faster bolt unchanged).

## The Moonrailer's lance: red, longer, thicker (2026-12-03)

The Moonrailer's fired beam is drawn by `beamRender()` in `gunfx.c`, the same
tracer pass the Moonraker Laser rides: one colour word washes the streak and
its crossed halos at once, one half-width (`sp130`, 50 for the laser's tracer
and 85 for the Shock Rifle's lance) sets how thick both are, `spf0` scales the
halo sprites, and the `speed` and `mindist` the beam is created with decide how
long the drawn bolt is and how many ticks it hangs. Every one of those figures
was the ROM's, shared by the stock Laser, GoldenEye's Moonraker (whose row
copies the host's beam flags wholesale) and the Shock Rifle.

The playtest ask was Halo's Spartan Laser, so the five figures now live with
the gun: `raillaserBeamColour()` (`0xff3030ff` through `PD_BE32`),
`raillaserBeamWidth()` (130), `raillaserBeamHalo()` (2.6),
`raillaserBeamSpeed()` (0.10 of the distance a tick, so about ten ticks rather
than the laser's four) and `raillaserBeamLength()` (0.95 of the flight, capped
at 9000 rather than 3000, so the bolt reads as reaching what it hit). `gunfx.c`
asks for them from three branches - the flight in `beamCreate()`, the colour
and the width/halo in `beamRender()` - all keyed
`weaponHost(beam->weaponnum) == WEAPON_RAILLASER` and wrapped in
`#ifndef PLATFORM_N64` beside the includes, so the N64 build keeps its ROM and
no stock beam takes any of the look. The secondary's thin stream beam carries
`weaponnum == -2`, never the gun's number, so it stays the white stream.

`--test-raillaser` reads the five figures back (a red word at full alpha, a
width past the Shock Rifle's, a slower flight, a longer drawn bolt with its
cap) and `raillaser.sh` pins the asks, the three key branches, and that the
shared figures - the tracer's 50, the Shock's 85, the laser's 0.25 flight -
are still in the file untouched. What it does not pin is the picture: there is
no PNG gate for a beam yet, and the look is checked by hand.

## The battle rifle: the AR53's own M16, fired as a burst rifle (2026-12-03)

`WEAPON_BATTLERIFLE` (0x93) is this fork's tenth own gun, and the first that
needs no mesh at all: it names `FILE_GM16`, Perfect Dark's own M16 file - the
one the stock AR53 wears (its row, `playermgrGetModelOfWeapon`'s AR53 answer
`MODEL_CHRM16`, the held-file swap, all reused untouched). A first attempt put
the GoldenEye XBLA AR33's own mesh in as a built-in pack fitted to the AR34's
rest space, and it worked; it was dropped because the native file does what the
pack was bent to do without any of it: the XBLA look's HD `Gm16Z` swap keys on
the file number, so the gun draws high-resolution wherever the AR53 does and
classic everywhere else, the ROM's own muzzle-flash parts light on the M16's
file (the AR33 pack had none and left a dark sprite at the muzzle), a body
holds it at the AR53's grip, and no alias, model state or embedded pack rides
along. `MODEL_PD_BATTLERIFLE` and the `model-packs/battle-rifle` pack are gone
with the attempt. One real edit to the ROM's file order came with it:
`invpartvisibility_classic`, which the AR53's row names, sat under the new
row's place in `invitems.c` and moved above it - C wants a definition before
the use, and the mingw build was the one to catch what the Linux objects had
dined out on.

The numbers are a burst rifle's: the primary (`invfunc_battlerifle_burst`) is
the engine's own single-shot type with `FUNCFLAG_BURST3 | FUNCFLAG_ONEPRESS`,
so the burst gate counts 1-0-1-2 and stops - three rounds to a press, each
about seven ticks apart to match the AR53's own 550-rpm automatic cadence (the
engine rounds 3600 / 550 to 7), and the trigger has to be let go before the
next burst (a press with fewer than three rounds left spends what is left, the
gate's `-1` answer). 1.5 damage a round on the AR34's spread and penetration
and the AR53's own report (`SFX_806F`), inside a thirty-tick one-press window
(unk24 6 + unk25 10 + recovery 14). The magazine is thirty-six rounds of its own pool
(`AMMOTYPE_BATTLERIFLE`, 0x29, a hundred and twenty carried - and the Combat
Simulator's doubled sixty is the whole reserve); a floor pickup hands over
thirty-six with it, which took naming the new type in all three of
`propobj.c`'s quantity tables. The secondary is the hunting rifle's slight 1.5x
ADS (zoomfov 40, no manual zoom, `bondmove.c` winds it in while held), named
"ADS". A simulant's or a remote player's burst draws its tracers:
`WEAPONFLAG3_CHRSHOTBEAM`, and explicit `WEAPON_BATTLERIFLE` cases beside the
AR34-keyed `bgunCreateFx()` and `chraction` beam sites, since `weaponHost()` is
the identity for a fork gun.

`--test-battlerifle` (`tools/ci/battlerifle.sh`) runs 40 checks: the burst and
ready gates read in the trigger states that make a held trigger buy nothing,
with the AR34's automatic row - whose BURST3 flag sits where the gate never
sees it - as the control; the file the rows name and the held model; the ADS
zoom; the scorer's row; both widths of a saved setup (version 17, protocol 52,
`NETLP_NUMAMMO` 42); and the AR34 itself unchanged. Because three other guns'
self-tests pinned "the newest row/type" to their own generation, those pins
moved with it: the hunting rifle's CS-row distance, the AM-99's version-12
read-back width, and the Moonrailer's newest-ammunition-type bound.

## The Bowcaster's voice, and the charge orb on a client (2026-12-08)

Two client reports, one line each. The Bowcaster's two modes still fired
with the crossbow's release (`SFX_8056`) - the host choice made when the
Plasma Pistol alone was moved to the Laser's pulse. Both rows are on the
pulse now (`SFX_8043`, the same sample their bolts already carried as the
flight voice), and the self-test reads it back off both firing rows; the
stock crossbow keeps its own release.

And a client's Plasma Pistol secondary was "just grenade": no orb at all.
On the host the charge orb's blue glow comes from `bgun0f09ebcc`, which
names `WEAPON_PLASMAORB` beside the Shock orb; the client's puppet paths
in `netpuppets.c` named only `WEAPON_BOWCASTERBOLT` and `WEAPON_SHOCKORB`
at both sites - at the making (`netPupMakeWeapon`, no `boltbeamCreate`)
and in the per-frame drive - so the replicated orb arrived as its hidden
flashbang mesh with no glow around it, for the shooter-as-client too
(their own orb comes back as a puppet). Both sites name it now, in the
Shock orb's blue (`orbglow` covers it, as the host branch does), and
`shock.sh` pins both conditions. The mesh hide already handled the
number; only the light was missing.

And every fork gun but two picked up with the keycard chirp. A zero
`pickupsound` falls to `weaponPlayPickupSound`'s past-Psychosis branch
(`SFX_PICKUP_KEYCARD`), and fork guns host themselves at 0x87+, so the
seven rows carrying 0 all chirped like an item to the picker (the room
heard the gun sound regardless, the positional path defaulting to it).
Every fork row now names its sound: `SFX_PICKUP_GUN` for the ballistic
guns, the laser's for the plasma family whole - Rail-Laser and Shock
Rifle already had it; Bowcaster (whose initializer now carries the
pickupsound and flags3 fields it used to zero-fill) and Plasma Pistol
join them, so the plasma guns pick up consistent with each other.

## ADS on the left trigger; the aim button keeps its own mode (2026-12-08)

COD Style Aiming was already in the fork - gun raised to the sights, a
little zoom, moving at sixty percent while sighting, Aim Lock holding the
crosshair centre with the stick turning the view - but it rode on the aim
button, was off by default, lived in Dab's Mods pages, and tightened
nothing (zoom alone cannot: the spread formula is fov-scaled, so angular
spread is unchanged by magnification). It is the left trigger's job now,
when one gun is held: `player->adsactive` (set in `bondmove.c` after the
sprint gate) is LT held with a gun in the right hand, nothing in the left,
COD aiming on and the gun not a view-covering scope; `codaimfrac` follows
it instead of `insightaimmode`. Dual-wielded, the same LT bit is
`fireleft` and the raise locks out entirely - both guns up is gone. The
aim button keeps the game's own manual aim exactly - free crosshair,
feet planted, crouch taps and lean as stock - so the codaiming terms came
out of its movement, crouch and lean branches; LT sighting keeps the
sixty-percent walk (stick and keys), the 1.25x fov zoom, and Aim Lock's
centred crosshair with fov-scaled stick sensitivity. What COD aiming
never had arrives with it: spread tightens with the raise, to half at
full sights (`bgunCalculatePlayerShotSpread`, crouch's own factor) - the
host computes it for a remote player's shot from the same replicated LT
bit. There is still no general look-sensitivity setting (only third-
person turn speed and Aim Lock's fov scaling); that stays a separate ask.

Settings followed the feature: COD Style Aiming, Aim Lock, the Aim Mode
bind, Falcon Punch and Weapon Melee (was Melee Button) moved from Dab's
Mods pages to Imperfect Settings, handlers and config keys unchanged, and
COD aiming defaults on for a fresh install (Aim Lock already did) - a
saved `CodAiming=0` still reads off. The Room Rules items keep their
place (Falcon Punch, Weapon Melee renamed there too): they are the
host's match rules, not this machine's settings.

## The Shock Rifle's beam locks its own orbs (2026-12-08)

Auto-aim only ever considered chrs, so detonating your own orb meant
placing the crosshair on a 45-unit sphere by eye. On the primary, the
standard auto-aim loop now also scores the player's own `WEAPON_SHOCKORB`
props in flight: centre and hit sphere through the same
`func0f06438c` box, LOS and score as a chr, competing on equal terms
(and winning ties by being in front, which is where the beam would hit
it anyway). The 30-tick lock hysteresis carries the moving orb, and
Aim Lock's LT centre-lock stands aside while an orb is the locked prop
- you raised the sights to detonate it. Own orbs only, by the
projectile's `ownerprop` where it has one; a puppet has none, so the
owner index rides the dynweapon record's previously-free `extra[1]`
(no record size or protocol change) and the puppet notes it at making.
No minimum distance: by the time you're on primary the orb has
travelled, so a just-fired exclusion would only miss the point of the
lock. Sims never auto-aim this way (autoaimTick is the player's), and
manual aim is untouched.

## Held meshes fitted: the KAR-98 and hunting rifle in third person (2026-12-13)

Both guns were the GE sniper in first person and the stock PD sniper in
third person. The KAR-98's pack carried a verbatim dump of PD's own
`PchrsniperrifleZ` as its Chr mesh; the hunting rifle's pack carried no
Chr or Lod at all, so its aliases resolved to the host files. The runtime
checks could not tell - both alias states filled and resolved either way.

GE does ship a held mesh (`new/prop/chrsniperrifle`, the same 3550-triangle
body as its view mesh in chr pose/units), so both fixes are fits of GE
geometry into PD rest spaces, the DB-Shotgun pattern, done in dump
coordinates by `models-custom/fit-to-pd-dump.py` (the chr/view dumps are
the same mesh with axes permuted, verified vertex-for-vertex, which pins
the rotation exactly): the KAR-98's Chr is the GE chr mesh fitted to
`PchrsniperrifleZ`; the hunting rifle's Chr and Lod are its scope-less
edited view mesh fitted to `PchrsniperrifleZ` and `GsniperlodZ`. The gates
pin the shapes the runtime cannot distinguish - Chr face counts (3550 GE
vs 1632 PD) and no slot-2141 dump header - and the hunting rifle's
self-test now resolves all three spaces. DMR-392/AM-99 were checked and
are correct: their Chr files are their edited PD body, shared.

## The Mauler charges in the left hand now (2026-12-15)

`bgunTickMaulerCharge` loops both hands, but its caller gated on
`gunctrl.weaponnum` - the right-hand gun - so akimbo with the Mauler (or
Rail-Laser) in the left hand and anything else in the right never ticked:
no charge, no rising loop, no red build. The gate now asks either hand,
and the Mauler branch inside is guarded per hand to Mauler hosts (both
the fill and the primary-function decay), so the other hand's non-Mauler
secondary cannot be filled or drained by a tick meant for its partner -
its `matmot1` may be the plasma pistol's charge rounds. The plasma
pistol's own tick already guarded per hand and needed nothing.

## The Phaser (2026-12-17)

`WEAPON_PHASER` (0x94), appended past the battle rifle: the Laser (0x1d) cloned
whole - its models, hand position, flags and pickup, no ammunition, one hand or
two - with two modes of its own. The Laser is untouched.

The primary is a killing beam: a stream like the Laser's, but its damage builds
the longer the beam stays on the one target, 0.1 a tick climbing to 0.2 after a
second of unbroken hits (`phaserRampMult()`, port/src/phaser.c), and a different
target or a gap of a few ticks between hits drops it back. The secondary is the
same ramp at half damage, staggers what it hits (`FUNCFLAG_MAKEDIZZY`) and gives
the damage back to the shooter as shield, to a full shield
(`phaserStunShield()`); the coop respawn code moves shield between players the
same way, so the primitives are the game's own. Both hooks are in `chrHit()`,
gated on the weapon number.

Its stream reaches as far as its pulse: the Laser's stream stops at 300 units
(`prop.c`), the Phaser's does not, so `streamreach` there is 65536 for it and 300
for everything else.

Combat Simulator: its own row last (`MPWEAPON_PHASER`), the setup version 21
carrying its bit, and the GE table's fork-gun count now eleven. `tools/ci/phaser.sh`
pins the number, the clone, the ramp and stun hooks, the reach and the row.

## The Phaser's heat (2026-12-18)

The Phaser runs on heat, not ammunition (port/src/heat.c): a per-hand value,
0 cool to 1 full, climbing while the trigger is held (2.5 s to full) and
falling while it is not (2 s to empty). At full the gun is locked out - the
firing path stops at `heatLocked()` in bondgun.c's shoot entry - and stays
locked until the heat drains all the way to empty, which is the overheat
punishment; then it is ready again. A red bar rises over the clip's place in
the HUD while the gun is held (`bgunDrawHudHeat()`).

The state and the gate are keyed by hand and armed per weapon number in
heat.c, so another gun or mode can put the same bar and gate on its own. No
ammo slot, no wire change: the Phaser still has no ammunition, and the Laser
is untouched. `tools/ci/phaser.sh` pins the constants, the gate, the tick and
the bar.

## The Phaser's visuals: a beam that draws, and a body that holds it (2026-12-18)

Two number-keyed whitelists did not know the Phaser, because it was appended
past the stock roster. **The beam:** bondgun.c's beam-creation switch names the
guns whose shot draws a tracer in the air, and a number it does not name draws
nothing however many beam flags its row sets - the comment in that switch is the
Rail-Laser's own week without a bolt. The Phaser is named now, so its stream
draws. It is tinted by mode: `struct beam` carries a fork `colourmode` byte
(defaulted to none in `beamCreate`, and set at the two autogun sites that write a
beam's fields directly, so no stock tracer is ever tinted), `beamCreateForHand`
and `chrUpdateFireslot` set it from the firing function, and `beamRender` writes
red for the killing beam and blue for the stunning one as bytes - the same way
the stream's own flicker writes them, so the hue holds on every platform. The
tinted beam flickers in alpha alone; the white-hot flash that washes the hue is
left to the untinted stream. **The body:** playermgr.c's weapon-to-held-model
switch answers -1 for any number past the stock block, so a body holding the
Phaser stood empty-handed with its arms at its sides - and the animation chooser
reads the empty hands as unarmed, which is the pose that was seen. It names the
Phaser beside the Laser (`MODEL_CHRLASER`, the same model the MP floor row
carries), so the body grips the gun and the chooser poses it as the one-handed
gun it is. `tools/ci/phaser.sh` pins both.

## The sims and the Phaser (2026-12-18)

Sims never fired it, even dealt one in a Phaser-only match - they dropped it
for their fists. The bot preference table (botinv.c) keys every gun a simulant
will want by a row, and its own comment states the rule: a zero row is a gun no
simulant picks up, holds or fires, however it was dealt. The Phaser, appended
past the stock roster like the beam and body whitelists above, had no row, so
it scored zero while unarmed scored thirteen and up. Its row is the Laser's -
cloned whole as it is - so sims want one, hold one and fire the killing beam
(the act layer gives the bot the primary, as it does for every gun).

## Falcon punch: one hit, and PD damage on converted levels (2026-12-18)

Two fixes. **One tap, one hit:** the fire-button Falcon path ran the stock
crosshair test (`handInflictMeleeDamage`) even when `meleeFalconLockOn()` had
armed a lunge, so a target both under the reticle and in the cone took damage
twice from one swing - once on the attack frame, once 8+ ticks later when the
lunge's strike landed. Against a sim (which dies to the first hit) the second
was invisible; against a human (a two-hit kill) it read as a double punch and a
one-tap front kill. The melee-button path already guarded this with
`if (!locked)`; the fire path does now too. The 60-tick cooldown stops a second
*swing*, not two hits from one.

**PD damage on a converted level:** on a GE map unarmed is the slapper
(geslappers.c - base 2, `geslappersDamageScale` 0.125 from the front, no
`BLUNTIMPACT`), so the Falcon punch did a quarter of a PD punch's front damage
and landed into the shield (no `forceapplydamage`): four or five hits to kill
instead of two. The player's two melee sites now substitute PD's punch damage
(`meleeHitDamage` -> `geslappersPdPunchDamage`), and `chrDamage` skips
`geslappersDamageScale` for it and applies `BLUNTIMPACT` instead, so it is PD's
punch end to end - front 0.2 with `forceapplydamage`, behind the one-hit KO.
(The behind one-hit KO was already the Falcon back-hit rule in `chrDamage`,
which is why behind still dropped in one.) AI slaps keep GoldenEye's model.

**Spartan Shield (2026-12-18):** the shield is a whole regenerating layer over
the health - `SPARTANSHIELD_MAX` 8, the same 8-unit pool as health (both bars
read `* 0.125`, so 8 is full). A punch that was a two-hit kill against 8 health
now needs two hits on the shield plus two on the health. With
`spartanshieldIsOn()`, `meleeHitDamage` doubles the Falcon Punch's base: front
4 becomes 8, one hit breaks the shield and the next the health, so it is the
two-hit kill again. Behind was already the one-hit KO and is untouched.
`tools/ci/falconmelee.sh` pins all of it.

## Falcon laser sight in PC multiplayer (2026-12-20)

The stock sight had three single-view restrictions. `bgun0f0a5550` only updated
it for one 8MB player, `bgunRender` only drew its beam for one view, and
`lvRender` only ran the crosshair query that writes the dot for single-player
or special modes. In an online match the player count is greater than one, so
the update path freed the sight slots. Enabling the update alone was not enough:
the dot query was still skipped, and `netHudAimFrame`'s temporary query restores
the old dot state after its own aim trace.

`bgunLasersightViewActive()` now centralizes the policy. N64 keeps the original
`PLAYERCOUNT() == 1 && IS8MB()` answer. On PC it requires 8MB and the local
drawn view: offline every local split-screen view is active, while an online
remote pass is not. The update and beam-render paths use that predicate, so
remote host passes cannot overwrite or draw the local sight slots. `lvRender`
also runs the existing `propFindAimingAt` query for a PC laser-sight gun, which
populates `hasdotinfo`, `dotpos` and `dotrot` before the online HUD saves and
restores them. No weapon definition or wire field changes.

`tools/ci/lasersight.sh` pins the policy. Loopback host and client checks with
Player Names off and on showed active sight slots, a live dot and local beam
rendering; the host did not render the remote pass. Offline solo also exited
cleanly, and the Linux and Windows builds pass.

## Combo kicks need a standstill (2026-12-20)

`chrPlayPunchAnimation` could choose the combo's kick while the body was
running. The one-shot body animation did not stop movement, which read as a
slide. `chrIsMovingForKick` now checks the existing player and bot movement
intent and forced velocities. A moving finisher uses an ordinary punch without
advancing the shared animation cursor or clearing the pending kick; a
stationary finisher still kicks and starts the next combo. Damage, the RNG
draw, and `punchtime60` are unchanged. Bot `speedmult` is the previous tick's
intent because the punch runs before `botTick` assigns this tick's movement.
`tools/ci/meleecombos.sh` pins the fallback.

## The plasma pistol's bolt in the kill feed (2026-12-19)

A plasma pistol kill read as "Bowcaster" in the feed. The projectile damage
path (propobj.c's `projectileTick`) remaps a projectile's own number to the gun
that fired it, for both the damage and the feed's name: Shock orb to Shock
Rifle, plasma orb to plasma pistol, Bowcaster bolt to Bowcaster. The plasma
pistol's primary bolt is the one number two guns share - it flies as
`WEAPON_BOWCASTERBOLT`, the Bowcaster's bolt row, for the flight (it neither
embeds nor comes back as ammunition) - so the remap's Bowcaster-bolt case named
the pistol's kill as the Bowcaster. The damage was never wrong (both bolts do
1); only the name. The remap now reads the owner's held gun for that case
(`projectileOwnerHeldWeapon`), the same signal the kill feed's own held logic
uses, so a plasma pistol's bolt names the pistol. A dedicated bolt number would
decouple them too, but the number is checked in two dozen places for the flight
and the orb already carries its own; the owner read is the one-line disambiguation.
`tools/ci/killfeed.sh` pins it.

## The Phaser's beam, seen by everyone, and thicker in first person (2026-12-19)

The Phaser's beam drew for the local player only. There are two number-keyed
beam-creation whitelists: bondgun.c's switch (the local player's
`beamCreateForHand`) and chraction.c's switch (the character beam a sim or
another player draws, via `chrUpdateFireslot`). The 2026-12-18 fix named the
Phaser in bondgun.c and in playermgr.c's body-model switch, but chraction.c's
whitelist was missed - so a sim or another player firing the Phaser fell to
`default: makebeam = false` and drew no beam at all (first person worked, which
is why it read as a tint bug rather than a missing beam). The Phaser is named
now, beside the Laser, the Rail-Laser and the Shock Rifle. The first-person
stream (`weaponnum == -2`, width 10) is also a little thicker for the Phaser
(16): only the Phaser tints its stream, so `colourmode != BEAM_COLOUR_NONE` is
the marker. `tools/ci/phaser.sh` pins both.

## The Phaser's damage runs on heat, and the bar overloads (2026-12-19)

The killing beam's damage is driven by the weapon's heat now, not time-on-target
- the old `phaserRampMult` is gone. `phaserHeatMult` (port/src/phaser.c) reads
the Phaser's heat, the higher of the two hands' bars since only the hand holding
it accumulates, and climbs from the cold base to twice it at two-thirds of the
bar, capped there: 0.05 a tick cold, 0.1 hot. The stun deals its base (0.05)
without scaling and gives half its damage back as shield. The multiplier is
applied in `chrHit` (chr.c), gated on `weaponfunc == FUNC_PRIMARY`.

The bar (port/src/heat.c) overloads: at full the beam cuts, the bar holds at
full and unfireable for five seconds, then drains quickly to empty before the
gun is ready again; releasing the trigger short of full just drains it back.
Heat is keyed by hand and only the current player's hands tick it, so a sim's
Phaser deals base damage.

The hit-push is cut for the Phaser alone. Every shot that lands shoves its
target by a fixed impulse in `chrDamage` (`bondshotspeed` for a player victim,
`aibot->shotspeed` for a sim), 0.75 for sims and norm multiplayer and 1.0 solo -
uniform across all ranged hits, no per-weapon field. The Phaser's beam
multiplies that by 0.25 at both sites, so it shoves a quarter as hard in both
directions; the Laser and every other gun keep the stock impulse. It is a
Phaser-specific branch, the way the minigun's melee push is 0.1.

## The Phaser's beam reflects off walls and props (2026-12-19)

Both beams bounce: a beam that strikes a wall or prop reflects off its surface
normal and carries on, up to three times, each reflection dealing three-quarters
of the last one's damage and hitting whatever it finds around the corner. A chr
absorbs the beam - it is damaged, not reflected off. `phaserReflectBeam`
(port/src/phaser.c) re-casts its own rays with the game's hit tests
(`bgTestHitInRoom` for walls, `chrTestHit`/`objTestHit` for props and chrs) and
records the segments, which `propsRenderBeams` draws with `beamRenderGeneric` in
the mode's red or blue.

Two hooks call it: the player's shot function (prop.c) and the sim's beam path
(chraction.c, after `chrUpdateFireslot`). The bounce rays resolve the rooms the
segment passes through themselves - `shotGeRooms` (un-staticed in prop.c for
this) over an empty seed, which collects every room whose box the line enters -
so they are deterministic and independent of the camera. The camera's own room
set is not enough for a reflection, and it took two rounds to see why: the
forced on-screen list alone came back empty on the Combat Simulator's stages
(several cycles of `found=0`), and a portal walk from `cam_room` plus those rooms
covers the beam's first leg but not a reflected ray that heads off at an angle -
sideways, back down a corridor - so it found the next wall on one frame and
missed it the next, the extra bounces flickering or stopping at one. The surface
normal is a second trap: the hit's `unk0c` is the triangle's raw face normal, an
unnormalized cross product (`func0002f560`, its length twice the triangle's area),
so `phaserReflectDir` scales it to unit first - reflecting off the long normal
over-subtracts the normal component and sends the beam off along the normal
instead of at the incidence angle, which also threw the later bounces off. Damage
goes through `func0f0341dc`, so a reflected kill shows in the kill feed and a
reflected stun still gives shield. No random number is drawn, so a replay plays
the same game.

## Deployable sentry variants (2026-12-21)

`WEAPON_SENTRYGUN`, `WEAPON_SENTRYSHOTGUN` and `WEAPON_SENTRYSNIPER` are appended
after the Phaser. They keep the Laptop Gun's held model, equip/unequip scripts
and reload script, while their own rows supply the gameplay numbers. The Sentry
Gun keeps its fire script too. The Shotgun and Sniper use the same Laptop animation
frames in `invanim_sentryvariant_shoot`, without the original script's
`GUNCMD_WAITFORZRELEASED` hold: the Shotgun's pump gate waits for the animation
to finish, and the AM-99's `FUNCFLAG_ONEPRESS` already owns the release. Keeping
that hold in the shared script stopped both handheld variants after one shot.
The original Laptop Gun still deploys with 200 rounds; the new Sentry Gun caps at
100, the Shotgun at 20 shells and the Sniper at 10 rounds. Deployment takes ammo
from the carried reserve, and picking the sentry back up returns the unused load.

The per-deployment state is a sidecar indexed by the thrown-laptop slot, not a
field added to `struct autogunobj`, whose ROM layout and setup-command size are
fixed. The Sentry Gun fires five-round bursts with a 60-tick pause. The Shotgun
uses six pellets at 0.6 damage and 30 spread per blast, one shell per blast and a
48-tick cadence. The Sniper uses 4 damage, 8 spread and penetration 5, with a
120-tick sentry cadence. Handheld Shotgun and Sniper fire use the normal weapon
paths. Deployed variants use a world-ray trace from the original muzzle to one
fixed endpoint. Each collision is detailed-tested with the stock model walkers
and the model's own camera pair, preserving child props, hit parts, display-list
nodes, matrices and `hitthing`; `hitCreate()` then owns penetration and
bulletproof trimming. Damage uses the captured world impact directly, not the
stock camera-depth reconstruction. Converted GoldenEye stages add the existing
`shotGeRooms()` supplement through `cdExamAToB()`; ordinary stages retrace with
`cdExamLos08()` from the original muzzle each time. A model with no allocated
matrices uses the broad-phase hit record instead of entering the camera walk.

The three new Combat Simulator rows use setup versions 22, 23 and 24. Both
random-filter read/write chains account for those rows, and older files default
the new rows to selected. `NET_PROTOCOL_VERSION` is 58: RULES carries the three
additional filter bytes, and autogun OBJ byte 20 carries variant and thrown-sentry
deactivation bits. Mission turrets leave those bits clear. Each new deployed
sentry has a world-space laser that follows its aim, stops at the first collision
and ends in a dot; it is rendered on host and client from replicated turret aim.
In code, the beam is drawn as a solid red, untextured, constant-width quad
(3 world units either side of the centreline, the generic beam's effective
halfwidth after its 0.1 matrix scale; the first version used the generic
30 unscaled and drew a 60-unit block) from the muzzle to one endpoint taken
from the stored traced beam, and the camera-facing dot (3 units either way)
is centered on that identical endpoint, so the beam and the dot never
disagree about where the trace ended. That is a statement about
`sentryLaserRender()` and `sentryTickLaser()`, not yet a verified statement
about rendered frames: see the verification paragraph below.
The laser tick does not require the turret to be on this player's screen:
when `PROPFLAG_ONTHISSCREENTHISTICK` is clear, `objTickPlayer()` has not
posed the model, so `sentryTickLaser()` allocates the matrices and poses
the autogun for the current player before reading the muzzle node (an
onscreen turret with no matrices still hides the laser). The renderer then
segment-tests the stored beam against the current player's screen box:
the beam is drawn when any sample along it is in view even if the muzzle
is offscreen, and the dot is drawn only when the endpoint itself is in
view. The beam and dot use the depth-tested `G_RM_AA_ZB_XLU_SURF` mode,
so geometry between the camera and the laser occludes it. The dot's
render centre is moved 4 world units toward the camera along the view
ray to avoid being culled by the wall at the endpoint; this leaves its
projected pixel and the gameplay endpoint unchanged.

The stored laser keeps `from` at the muzzle, `dir` normalized along the actual
traced `hitpos - gunpos` ray, and `maxdist` as that ray's range-capped distance
(10000); the renderer and the dot both use `far = from + dir * maxdist`, so
there is no second endpoint for the dot to drift to. The visual collision
query in `sentryTickLaser()` saves the prior `OBJHFLAG_PERIMDISABLED` state,
disables the perimeter only for the query, and restores exactly that state
afterwards, rather than unconditionally re-enabling it, so a perimeter that
was already disabled stays disabled and no other flag is touched.
`objTickPlayer()` has a sentry-only null-model guard before its first
`model->` dereference: for a laser-variant deployment with no model it
sets `laser->age` to -1, clears `PROPFLAG_ONTHISSCREENTHISTICK`, and returns
`TICKOP_NONE` without dereferencing the model. The deactivated,
missing-node, and missing-matrix (while onscreen) guards in
`sentryTickLaser()` remain.
Verification status, 2026-12-21: the laser is not yet visually verified.
`tools/ci/sentries.sh` pins the stored-ray, renderer, perimeter-restoration
and null-model-guard code, but source pins are not visual proof. The
`sentrylaser` netpuppet case collects host and client beam states for
`WEAPON_SENTRYGUN`, `WEAPON_SENTRYSHOTGUN` and `WEAPON_SENTRYSNIPER` at
near-wall, far-wall and open-space aims, projects the recorded
`from + dir * maxdist` endpoint through the recorded camera pose, and
measures the beam centreline and 3-unit halfwidth and the dot cap past the
endpoint against the actual pixels; its firing check requires each variant
to fire on the host and draw shots on the client. The reviewed runs still
failed on staging/deployment and client catch-up before any complete
host/client image set passed, so do not claim a visible beam on either
side until a run passes those measurements. The same case includes the
perimeter-preservation, offscreen-tick (age stays 0), deactivated,
missing-node, missing-matrix and null-model safety ticks synchronously;
the offscreen case is the one that used to hide the laser whenever the
turret left the camera.

A friendly hit cancels the whole trigger pull before damage is applied, so it
does not spend ammunition, advance cadence, play a sound or emit a client shot.
The host emits one cosmetic event per actual trigger pull, including a blast's
six pellets; clients queue those events instead of running a second cadence.
The queue survives the first variant snapshot arriving after an early event.
Object hits use the shared stock glass classifier and windowed-door `glasshits`
rule, preserve co-op anti immunity and recursive drops, and held guns and hats
keep their stock part effects and owner attribution. Only a final background
collision can produce a wall impact, and only when no hit was applied.

`tools/ci/sentries.sh` pins the rows and the main deployment/network invariants.
`tools/ci/randomgroupstest.sh` also round-trips setup versions 4, 20, 21, 22, 23
and 24, including the old-file sentry defaults. The loopback Laptop case in
`tools/ci/netpuppettest.sh` can be run with a new weapon id in `--net-test-give`
to check client-side deployment and firing.
