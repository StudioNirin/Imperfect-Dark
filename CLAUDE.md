# Perfect Dark port — simulant/mod fork

Fork of the [fgsfdsfgs/perfect_dark](https://github.com/fgsfdsfgs/perfect_dark) port.
`port` tracks upstream; work happens on `dabs-mod`.

`git checkout port` returns to stock at any time.

## What is written down here

Each note in `CLAUDE-notes/` is a thing that was got wrong once. Read the note
for an area **before** touching it — none of them are inferable from the code,
and each one cost a detour. Every note opens with a **Digest**: one entry per
topic it covers (these used to live here). Read the digest first, then the
section it names. The notes are large (`ge-bean.md` is 850KB): grep the digest
or a section heading, don't read one whole.

- [windows-build.md](CLAUDE-notes/windows-build.md) — The Windows build, wine, the pd.ini format; a longjmp that unwinds through GCC's SEH tables on Windows only (the Goldfinger 64 24/27 freeze)
- [chrs-and-memory.md](CLAUDE-notes/chrs-and-memory.md) — chrs, bodies, heads, simulants, memory pools, mpconfig; Simulants running on the spot at the head of a ladder; A head on a body it was not made for; A simulant's stat sliders, and what the player count really changes; A head past the Combat Simulator's list; Chrs above 60 FPS (AI lists and off-screen props' turns once per 60th)
- [save-format.md](CLAUDE-notes/save-format.md) — Saves, eeprom, where pd.ini lives, the migration
- [text-rendering.md](CLAUDE-notes/text-rendering.md) — Menu text, `textMeasure()`, reaching the widescreen pillars
- [stage-numbers.md](CLAUDE-notes/stage-numbers.md) — Adding stages
- [mods.md](CLAUDE-notes/mods.md) — A mod entered from the Perfect Menu without a restart (modmode.c, the swap at the stage boundary in port/src/pdmain.c); The Stage Loader: every mod's maps as arenas beside the mod loaded; The Arena list in tabs, one a game (arenatabs.c, MENUITEMTYPE_TABS); Mod directories, Load Mods, modconfig, `modcodediff`, the ROM symbol file, the data segment and importing a mod's weapon definitions; A rule or colour a mod's code changes that is not a weapon's; Offices (Oofjay): the CamSpy's low floor by stage, a stage's siren, a mod's longer texture list; Built-in PD Plus characters: `assets/pdplus/`, `fsBuiltinModDir()`, `modBuiltinInit()`, and why the import runs after `romdataInit()`
- [vulkan.md](CLAUDE-notes/vulkan.md) — The Vulkan renderer
- [gpu-vertices.md](CLAUDE-notes/gpu-vertices.md) — The XBLA/Bean meshes posed, lit and transformed on the GPU (`G_MESH_EXT`, `Video.GpuVertices`, `--cpu-vertices`); every kind of room drawn from a copy on the GPU (`roommesh.c`, palette colours, kept runs across a texture change, dyntex's s and t streamed a frame at a time); the N64 look's models too (`modelmesh.c`, each vertex's segment 3 matrix and colour learnt, the model's matrices as the palette, lists compared and arrays summed because the game rewrites them); what still goes through the CPU; checking a change against `--cpu-vertices`
- [post-process.md](CLAUDE-notes/post-process.md) — SMAA and FSR 1 upscaling
- [recording.md](CLAUDE-notes/recording.md) — Screenshots, the recorder, ffmpeg, GL capture; `bool` is two sizes here
- [ge-bean.md](CLAUDE-notes/ge-bean.md) — GE Plus (GoldenEye converted from the ROM) and GoldenEye XBLA "Bean": conversion, HD levels/characters/skies, missions, cinema, HUD, sounds, guns, guards, vehicles, CE. Topics: GE Plus's level music; GoldenEye's death replay; Music a mod or a conversion adds; GoldenEye 007 XBLA (Rare's "Project Bean" build) characters on GoldenEye X; GoldenEye XBLA's HD levels on the levels converted from the ROM; GE Plus's arenas converted from the player's GoldenEye ROM at startup; GoldenEye's HUD on GE Plus's levels; A converted level's doors and pickups sound like GoldenEye's; Every other sound of a converted level; A tester's seven on Dam, and the four conversion rules behind them; GoldenEye's tank; GE Plus's Cinema, and staying inside GE Plus; A converted mission ends on GoldenEye's report and statistics pages; GoldenEye's credits after the Cradle; A converted mission's opening and its ending; GE Plus's EXTRA page, the Cinema's Intro/Outro, and GoldenEye's monitor programmes; A converted mission's character rows, and testing the way a tester runs; GoldenEye's own 2-D collision on a converted level; A converted stair's rail and the wall beside it; A converted level's line tests follow the line; A guard skipping waypoints on a converted level; A converted level's hanging TVs under their mount; The sky's cloud plane and the two projection matrices; A converted prop's skeleton, and Caverns' eyelid and iris doors; A converted level's door in an outside wall; A guard inside a converted door, and a destroyed prop that stayed whole; A converted level's vents and crawl spaces; A converted level's ladders; An arena's weapon spots and ammo crates; Anything that rolls the weapon table on a converted level; The room a converted level's picture is drawn from; A converted level's portals are slabs; GoldenEye's Japanese and PAL cartridges; A converted mission's civilian casualties; A converted mission's switches and its truck's heading; A converted mission's truck is solid and waits at a shut gate; GoldenEye's gadgets, the dive off Dam, and rooms named by a pad; A converted mission's ending: the animation scale of four, and the room a cutscene camera draws from; Bond seen twice through Dam's dive; Black mirrors floating in the air on Dam and Facility; The GoldenEye XBLA Community Edition's fixes, taken as GoldenEye's own; GoldenEye XBLA's skies over an HD level; Guards invisible up close on an HD level; GoldenEye's own cameras outside an HD level; An HD model's UV scale is in its vertex shaders; A converted level's own backdrop drawn over the HD level; The release's look on a screen that is not a level; GE Plus's folder screens in the release's art; The folder screens' second and third pass, and Bean's own menu files; The GoldenEye XBLA Community Edition, applied by the game; A level's instancing records, and the pines that were one tree; A Xenos primitive 5 is a triangle fan, and the HD truck's wheels; GoldenEye's sight at the edge of the view; Frigate's sky and water, and the port's flat sea; Runway's table in the air, its plane's ending, and an opening shot of nothing; The tick a converted vehicle is given its animation; A long fall on a converted mission; Judging a conversion against GoldenEye itself; A converted GoldenEye level's floor vanishing under the player; A model whose two lists came out crossed at the load: Jungle's black vines; An HD prop's logos fighting its own walls; A helicopter's rotor is a held position; A GE Plus guard kneeling with his gun upright; GE Plus guards that never hit at all; Bullets through the HD look's railings; How often a GE Plus guard hits; A converted autogun, and a weapon standing on an object; Bond's parka hood, and anything a head cut off a body carries on the body's picture; A GoldenEye gun's definition; GE Plus in third person, and a converted pane's tail; GoldenEye's clones; HD light shafts, monitor recesses, cut-out rims and magenta placeholders; A GoldenEye hat on an HD head; Fog per vertex, the sea through the palette, GoldenEye's portal walk and the GE Plus timer; Dam's snow banks and its chasm walls in HD; Shots, mines and sight through GE Plus's doors, trees and railings; Mines, the detonator, a spinning knife, wreckage and the HD lens
- [goldfinger64.md](CLAUDE-notes/goldfinger64.md) — Goldfinger 64, a GoldenEye ROM hack converted beside GE Plus: where it comes from, the converter's per-ROM layouts, a variant's arenas, no XBLA on its stages
- [tnd64.md](CLAUDE-notes/tnd64.md) — Tomorrow Never Dies 64 (Expanded 06-22), the second hack: its row, animations read by id, names in two banks, wide rooms cut into pieces, its AI hooks; at run time its Perfect Menu row, fourteen missions (getimes.bin), blue watch, eight men a level
- [ghost-trials.md](CLAUDE-notes/ghost-trials.md) — Ghost Trials networking; the account page's one Sign In (a new name makes the account) and the PC on-screen keyboard (types at once, Enter OK, Escape CANCEL)
- [crash-reports.md](CLAUDE-notes/crash-reports.md) — Crash reports; and a SIGABRT read from its libc frames, where `__stack_chk_fail` means a stack array overrun and a gate whose `fail()` is undefined checks nothing at all; the Mod Options bind row that read past its table (a row's index outliving the table entry it pointed at, and why only Windows faulted); reports now go to `Mod.CrashServer`, which is empty by default, so a fork build posts a player's log to nobody, and the pages say to mail contact@studionirin.com
- [updater.md](CLAUDE-notes/updater.md) — Check for Updates
- [texture-packs.md](CLAUDE-notes/texture-packs.md) — Texture packs
- [xbla.md](CLAUDE-notes/xbla.md) — The Xbox 360 XBLA release: its textures, and drawing its models; `Mod.XblaMeshes` is the last of the switches `xblaSwitchGetEnabled()` ANDs and the release's data tables follow it, so it is a gameplay switch (2026-11-11)
- [level-sheen.md](CLAUDE-notes/level-sheen.md) — Level Reflections, and the all-surface Level Sheen that was removed
- [model-packs.md](CLAUDE-notes/model-packs.md) — Model packs and the asset dump; a one-list-node pack may carry an XBLA alternate pose group (the Energy Sword held/floor fix)
- [fojo-collab.md](CLAUDE-notes/fojo-collab.md) — The Friends of Joanna collab tree, `../pd-fojo-monorepo-collab/`
- [performance.md](CLAUDE-notes/performance.md) — Measuring a crowded match, `--rng-seed`/`--fixed-step`/`--exit-frame`, where the frame goes; above 60 FPS: `--fixed-fps N` and the shapes the framerate fixes took
- [third-person.md](CLAUDE-notes/third-person.md) — The third person camera, and why melee, rockets and beams came out of it; Sitting in the Institute's chairs
- [sprint.md](CLAUDE-notes/sprint.md) — Sprint: the speed made of the ROM's own run-up, the bit that was free, and crouch onto pad B
- [dodge.md](CLAUDE-notes/dodge.md) — The dodge: a crouch button's double tap in place of the roll button; the raw input and the look basis and not the eased speeds; why the back arc's cosine is not on 135°; why the back is a hop and the rest are rolls; why a first person player never sees their own dodge; and why `Mod.XblaMeshes` shifts a dodge's animation variant through the male guard head list and the RNG, which is the only thing it changes about a dodge
- [settings.md](CLAUDE-notes/settings.md) — Defaults and the Settings Preset; the five defaults that moved on 2026-11-11, `PLAYER_EXT_CFG_DEFAULT` as one macro for four players, a language default written as a code, why a default reaches only a pd.ini with no line for it, and the enhancements blob that holds the Mods settings as one versioned string (append to `MODENHANCE_EXTRA_*` and chain the "one field short" clause, or every saved note falls back to Vanilla); the Melee Button's `CK_0200` and the RB mend, why a new binds command needs a row in both device pages by position, and Spartan Shield and Disable GE Armour as match options (the reused bit 28 and its save version)
- [weapons.md](CLAUDE-notes/weapons.md) — Weapon numbers, `flags2`, converting a `weaponnum` comparison
- [weapon-sets.md](CLAUDE-notes/weapon-sets.md) — Custom weapon sets saved by name: a set keeps its guns rather than the page's rows; the Combat Simulator's list and the block that never moves; where the room's Weapons page actually lives; random weapon groups (the four presets as rules and what one of them was quietly selecting, a group keeping gun names rather than row numbers too, one list read by the Random set and by Start Armed's Random, and the 64-bit shortfall that dropped the fork's rows past the 64th from a saved setup and from a hosted match; a weapon slot holding a group instead of a gun (the marker kept out of `g_MpSetup.weapons[]`, the weapon set the setup load re-applies behind your back, one roll per match with clients never drawing, and the two files that grew to keep a group's name rather than its number); Start Armed as two settings rather than four options (`Mod.StartArmedAkimbo`, why the pair cannot live in `Mod.Akimbo`, why keeping values 0/1/2 made the rename free), the hand-out-plus-a-crate ammo rule and the mines' exception to it, a hidden tick that still doubles a mission's gun, that a dropdown popup is a text loop and that row measurement re-runs every frame - so the older note about rows never appearing inside a laid-out page is wrong; and why Random Five's sixth slot became a GoldenEye Remote Mine; and a weapon number this fork appends (the Rail-Laser, `WEAPON_RAILLASER`, in the weapon list as Moonrailer) - why there was nowhere under GoldenEye's block to put one and the constructor segfault that said so, `NUM_WEAPONS` being a count and not a bound, the four tables indexed by the thing being scaled (one of which was exactly full), the saved-setup bit and the wire byte that grow, and the seam a charge gate can sit in that spends no ammunition - whose `hand` field it now counts on, the two other writers of that field that come near it, the Mauler's damage multiplier that must not be widened along with it, and the whitelists a new number has to be named in - which fail by drawing nothing at all, not by crashing, so the sweep is every `case` of the gun you are modelled on; and the row's `posx` being the screen and not the model, which is why a row copied off the Moonraker sits left of the crosshair, plus why a reload animation borrowed from another gun takes that gun's part numbers with it, and the enumerations that decide whether a weapon can be selected at all (`INV_CYCLEABLE`, the ring's `amAssignWeaponSlots`, `bgunIsCycleItem`) which a `weaponnum` appended past GoldenEye's block fails silently, so name `WEAPON_IS_FORK()`
- [randomizer.md](CLAUDE-notes/randomizer.md) — The Randomizer: a mission dealt again from its own pieces
- [randomizer-run.md](CLAUDE-notes/randomizer-run.md) — The Randomizer's run: a room at a time across every map
- [project-list.md](CLAUDE-notes/project-list.md) — Projects we can do, not started (a server for crash reports is one of them)
- [languages.md](CLAUDE-notes/languages.md) — the Language setting, translations, CJK fonts
- [netplay.md](CLAUDE-notes/netplay.md) — Online matches: the netcode's layers in `port/src/net/`, the wire (`netproto.h`), pdlobbyd rooms and the connectivity ladder, the gates and how to run them (the Windows lobby client under wine too), the traps phases 1-8 met; the online HUD (joins and leaves, chat, the players, a player's name under the crosshair: `nethud.c`, protocol 18); online co-op (the solo missions for up to twelve players: `netcoop.c`, `src/game/coop.c`; a death online, protocol 22: open seats never hold the end, Mission Respawn's rules for the respawn (Mission Lives the team's), the dead who stay dead watch, the last death's GoldenEye replay); a player's own look (N64 or XBLA/HD, F6 live in a match) with the look's load-time data the host's, characters by row, menu picks to the host (protocol 15); a player's own settings (NETKEY_PLAYER, protocol 20): rules vs own vs picture, the swap window and reads outside it; per-hand state is per player (GoldenEye's slap); F3's [netplay] section (`nettrace.c`); host migration (protocol 21, `netmigrate.c`): a lobby room outlives its host, a match carries on under the next one; weak spots found and fixed (2026-10-08): a client's death music on the host, text from the wire the font trusts, connections that never say CONNECT, lag compensation's limits, the seat and lobby edges; the online pages' windows (2026-10-11): each page one dialog in a column held to its side of a widescreen display, windows drawn around it (`s_LobbyPages`), the menu's 320x220 frame making a side alignment move *in* at 4:3, the roster grouped and coloured by team in a team match; LAN and Direct Connect (protocol 33): the online pages' first page, rooms with no lobby server served by their host's game (`netlan.c`), the LAN finder, Direct Connect's addresses and port; a saved weapon set's name on the wire (protocol 34): the name is what says a set number is the host's rather than the client's - but nothing on a client renders it, because the room's Settings page is host-only, so read that section before wiring anything to it, and it lives in mpweaponsets.c because the game side cannot reach the net code; counter-op online (protocol 32): a room's Counter-Op Mission, each player's side its room team, `g_Vars.anti` widened to a mask of players, the host's takeover of a guard kept off the shared random (the stage hash's rng), the clients following by the mission block, which converted guard may be taken, Guards Alerted!'s guards as bodies; `netpredicttest` red on a loaded dev box, what that does and does not say, and how to measure it properly; a live room's Simulants pages, and a room rule that moves onto the Combat Simulator's own Weapons page, and the menu's dialog-stack cap that killed them (`MENU_MAX_LAYERS`, `MENU_MAX_DIALOGS`: a refused `menuPushDialog()` used to be silent, and a room's page stack stands one deeper than Create Room's: `tools/ci/netlobbysimtest.sh`; the whole curated random weapon list on the wire (protocol 35): it was a u64 over an 81-row table, so rows past the 64th reached neither a client nor a restart, and a live room's settings snapshot did not contain the array at all (`settingsExtra()`); and one more `NETKEY_SYNC` key (`Mod.StartArmedAkimbo`) riding the protocol bump the same unpushed batch already carried - 35 in the tree, 34 at `HEAD`, so check which number is in players' hands, and note `NET_MAXKEYS`' 48 against a SYNC class of 31; and a host who launches before everyone is ready being asked to force it instead of being refused (`force` was in both backends already; the refusal is remembered in `netlobby.c` and asked by the room's frame, and `tools/ci/netlantest.sh`'s `force` case runs it end to end); and **the setup stream's prop field (2026-12-09)** - word 5 of a setup command is the `prop` pointer on the N64 and padding on x86_64, where the field sits at 0x18, so `setupGetCmdIndexByProp()` reading the word always missed on the host and broke the regen reparent of props inside other objects in matches; the fix is the struct-member read, `tools/ci/setuppropfield.sh` pins it, and `netents.c`'s setup table keeps its own mapping for the entity protocol
- [audio.md](CLAUDE-notes/audio.md) — Sound Mode Surround: the microcode's phase bits the port's mixer dropped (Dolby Surround over two channels again), 5.1 on a six-channel device, Headphone Surround (a modelled head); testing it headless
- [simnav.md](CLAUDE-notes/simnav.md) — The simulants' navmesh and its links; Mod.SimBrain (stock is bit-identical, modern walks stock's decisions along the navmesh); the traps met doing it
- [chrs-and-memory.md](CLAUDE-notes/chrs-and-memory.md) — Boomstick, Vulture and Surge: why the profile table needed a description field, why their names are port text, why Surge blends stat values instead of changing difficulty (Easy up to the picked difficulty since 2026-12-19), and the netplay RULES gate
- [chrs-and-memory.md](CLAUDE-notes/chrs-and-memory.md) — Marksman, Stormtrooper, Comeback, Objective and Gunslinger: the field-keyed skill seam, Comeback's live score-gap tracking (every tick since 2026-12-19, respawn-only before), Objective's close-threat gate, and Gunslinger's per-weapon tap cadence in bot-only code
- [chrs-and-memory.md](CLAUDE-notes/chrs-and-memory.md) — PredatorSim: `maxdamage` cut to 3.2 for 20% less health, and a cloak cell `chr.c` will not drain for this type only, instead of the all-ammo unlimited flag
- [chrs-and-memory.md](CLAUDE-notes/chrs-and-memory.md) — SpartanSim: with Spartan Shield on, Kaze aggression at full shield, a point-blank-only refusal and a directed fallback once the shield breaks
- [chrs-and-memory.md](CLAUDE-notes/chrs-and-memory.md) — SpartanSim always has its shield: the per-chr `spartanshieldAppliesTo()` makes the regenerating shield follow the sim type, with a regular-shield spawn where one-hit kills or a GoldenEye room rules the refill out
- [chrs-and-memory.md](CLAUDE-notes/chrs-and-memory.md) — Casual, Novice, Intermediate and Elite: why difficulty values were appended rather than inserted, why menu order is a separate table, and why the ROM's old "disabled = 6" needs translating on read

**Judging GE Plus against GoldenEye itself: `tools/gefidelity/`** (start at its README). `twin.py` runs one gdb
scenario on the GoldenEye decomp's native port (the oracle on 10.8.0.3, never modified) and on ours, same mission
and difficulty; `world/sweep.py` diffs every setup record, object, chr, pad and Bond's spawn over all twenty
missions; the other instruments (view, guns, AI trace, converter read census and parity, the HD draw census) are
listed in its contract table. Every instrument runs its own null and refuses to report when it fails. Reach for it
before writing a one-off probe for a GE Plus F3.

What each area does, and why it is that way, is in `CLAUDE-notes/`: one file
per area (`netplay.md`, `weapons.md`, `simnav.md`, `mods.md`, `performance.md`
and the rest), written up as the decisions were made, traps included.
Long-range plans were kept in `~/perfect-dark/PLANS/`, outside this tree, and
that directory is gone; a citation that named one now points at the notes file
that covers the same ground, and the commit named beside it has the detail.

The GE-X import's pick-up list (2026-09-05) is in mods.md's digest.

**[DabDavisGitHub.md](DabDavisGitHub.md)** is the companion to this file: the
GitHub remote, how commits are written, how a push becomes a release, and how the
stable and dev channels reach a player. Read it before pushing or tagging —
`dabs-mod` is a public default branch and a push to it rebuilds what every
dev-channel player's Check for Updates points at. A push that changes only
`CLAUDE.md`, `CLAUDE-notes/` or `DabDavisGitHub.md` does not build.

When a session gets something wrong that the code could not have told it, write
it down: a new note, or a section in the one for its area, and a line here.

## Build and run

```sh
cmake -G"Unix Makefiles" -Bbuild .     # only after adding/removing source files
cmake --build build -j8
./build/pd.x86_64                      # needs build/data/pd.ntsc-final.z64
./build/pd-modded.sh                   # with the All in One mod
```

Release builds use `-Og` for the decomp except the hot files (`PD_HOT_O2`) — see the comment in `CMakeLists.txt` and [performance.md](CLAUDE-notes/performance.md). Warnings
about uninitialised locals in `collision.c`, `model.c`, `menu.c` and `mplayer/setup.c`
are pre-existing decomp artifacts; check `git diff` before assuming one is yours.

`build/` is gitignored, including the mod directories and `pd-modded.sh`. Keep the
mod zip: a clean rebuild takes them with it.

The Windows cross-build is in [CLAUDE-notes/windows-build.md](CLAUDE-notes/windows-build.md).

PAL and Japanese builds (`-DROMID=pal-final` or `jpn-final`, each in a build dir of its own) compile and
link again since 2026-10-10 (eda19ac00). The releases are NTSC only and there is no PAL or JPN ROM here, so
they are compile-checked, not played. Port code that leans on something only the NTSC build has (the
importer's NTSC symbols, a function the PAL cartridge lacks, a name PAL uses for its own) needs a version
guard: build pal-final after touching such code.

## This is a decompilation

Much of `src/` is decompiled N64 code. Two consequences that matter:

**Structs with offset comments** (`/*0x1be7*/`) document the original ROM layout.
Growing them breaks matching builds. Ours sets `MATCHING=0`, but treat it as a real
cost when considering upstreaming.

**Some code is unreachable by construction on N64** and becomes reachable the moment
a limit is raised. Every bug in this fork's history was of that shape: a fixed-size
table or an assumption nobody wrote down. `chrInit()` dereferenced NULL when the chr
pool was exhausted; `mpCreateBotFromProfile()` looped forever once chrs outnumbered
the 53 available heads; `langGetLangBankIndexFromStagenum()` had `default: while(true){}`.
When raising any cap, grep for fixed-size arrays indexed by the thing you are scaling.

## Debugging

Guessing from source failed repeatedly here; the stack was right every time.

```sh
# crash: symbolise the offsets the game prints
addr2line -f -C -e build/pd.x86_64 0x11abf5

# hang: main thread only, Mesa worker threads are noise
gdb -p $(pgrep -x pd.x86_64) -batch -ex "thread 1" -ex "bt 14"
```

**A Windows crash dialog** gives `PC` and `MAIN MODULE: [base]`, and a
backtrace of `[base]+offset` lines. The offset is from the image base, which
the release exe has at `0x140000000`. Releases from 82b7a71 (2026-10-10) on
ship the DWARF beside the exe rather than in it (`pd.x86_64-windows.exe.debug`,
`pd.x86_64-linux.debug`: most of each binary, which Check for Updates no
longer downloads - Windows 66 MB to 26, Linux 53 to 21), so `-e` the `.debug`:
it gives exactly what the whole exe gave. Older releases, v3.1.2 here, keep it
inside the exe, so `-e` the exe for those:

```sh
gh release download v3.1.2 -p 'pd.x86_64-windows.exe*' -D <scratch>/v3.1.2
x86_64-w64-mingw32-addr2line -f -C -i -e <scratch>/v3.1.2/pd.x86_64-windows.exe 0x1401ba7a3   # 0x140000000 + offset
# from 82b7a71 on:                           -e <scratch>/<tag>/pd.x86_64-windows.exe.debug
```

A CI run's own copies are the `pd-imperfect-dark-x86_64-windows-debug` and
`pd-imperfect-dark-x86_64-linux-debug` artifacts, for a dev build the rolling
release has moved past.

Plain `addr2line` says `??` for every line. When the report does not say
which build, try each stable exe: the right one symbolises to a stack that
makes sense as a call chain, the wrong ones to functions that could never
have called each other. The reporter's data is not ours: a crash in a mod's
model that no stage here reproduces is a model their import has and ours does
not, and the question to ask them is which mission and what the first line of
their `mods/<mod>/IMPORT.txt` says.

stdout is block-buffered when redirected, so log lines sit unwritten. Flush a live
process before reading or killing it — `SIGKILL` discards the buffer:

```sh
gdb -p $(pgrep -x pd.x86_64) -batch -ex 'call (int)fflush(0)'
```

A hung process ignores `SIGTERM`, because the shutdown handler cannot run.

For "state disappears" bugs, instrument every mutating path rather than reading code.
The simulant-clearing hunt was solved by logging that showed a count of zero at every
suspected site — nothing was being cleared; nothing had ever been created.
