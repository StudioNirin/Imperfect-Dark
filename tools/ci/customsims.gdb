# Seeded smoke match for the three custom simulants, run by customsims.sh.
# Types are patched into the first three bot configs at frame 30 so the match
# itself is the stock seeded 0x32 one. Every 600 frames log the types and the
# targets so a crash or a target-selection failure shows up as a missing line.
set pagination off
set confirm off
handle SIGPIPE SIGUSR1 SIGUSR2 nostop noprint

break lvTick if g_Vars.lvframe60 == 30
commands
	silent
	set var g_BotConfigsArray[0].type = 13
	set var g_BotConfigsArray[1].type = 14
	set var g_BotConfigsArray[2].type = 15
	printf "CUSTOMSIM types %d %d %d\n", g_BotConfigsArray[0].type, g_BotConfigsArray[1].type, g_BotConfigsArray[2].type
	# The four appended ranks must be real rows, readable by the menu and
	# enough on their own to lift a setup to the four-bit version.
	set var g_BotConfigsArray[3].difficulty = 6
	printf "CUSTOMSIM tiers=%d,%d,%d,%d/%d label=%s version=%d\n", g_BotDifficulties[6].shootdelay, g_BotDifficulties[7].shootdelay, g_BotDifficulties[8].shootdelay, g_BotDifficulties[9].shootdelay, mpNeedsWideDifficulty(), langGet(mpGetDifficultyLabel(6)), mpsetupLiveVersion()
	# The profile text fields must survive as positive port-bank ids. A signed
	# field wraps 0xfe3b to -453, langGet() then returns NULL and the type menu
	# crashes in textRender() when it reaches these rows.
	printf "CUSTOMSIM text ids=%d,%d,%d,%d,%d,%d ptrs=%d,%d,%d\n", g_BotProfiles[22].name, g_BotProfiles[23].name, g_BotProfiles[24].name, g_BotProfiles[22].description, g_BotProfiles[23].description, g_BotProfiles[24].description, langGet(g_BotProfiles[22].name) != 0, langGet(g_BotProfiles[23].name) != 0, langGet(g_BotProfiles[24].name) != 0
	# The five newer types, stat-checked on one bot at Normal difficulty:
	# Marksman fires later, Stormtrooper sooner, Comeback blends to Perfect,
	# Gunslinger reacts normally with a pistol and slower without one.
	set var g_MpBotChrPtrs[0]->aibot->config->difficulty = 2
	set var g_MpBotChrPtrs[0]->aibot->config->type = 16
	printf "CUSTOMSIM2 marksman=%d\n", botGetShootDelay(g_MpBotChrPtrs[0])
	set var g_MpBotChrPtrs[0]->aibot->config->type = 17
	printf "CUSTOMSIM2 stormtrooper=%d\n", botGetShootDelay(g_MpBotChrPtrs[0])
	set var g_MpBotChrPtrs[0]->aibot->config->type = 18
	set var g_MpBotChrPtrs[0]->aibot->comeback01 = 0
	printf "CUSTOMSIM2 comeback0=%d\n", botGetShootDelay(g_MpBotChrPtrs[0])
	set var g_MpBotChrPtrs[0]->aibot->comeback01 = 1
	printf "CUSTOMSIM2 comeback1=%d\n", botGetShootDelay(g_MpBotChrPtrs[0])
	set var g_MpBotChrPtrs[0]->aibot->config->type = 20
	set var g_MpBotChrPtrs[0]->aibot->weaponnum = 2
	printf "CUSTOMSIM2 gunpistol=%d falconinterval=%d\n", botGetShootDelay(g_MpBotChrPtrs[0]), botactGetShootInterval60(g_MpBotChrPtrs[0], 2, 0)
	set var g_MpBotChrPtrs[0]->aibot->weaponnum = 19
	printf "CUSTOMSIM2 gunother=%d\n", botGetShootDelay(g_MpBotChrPtrs[0])
	printf "CUSTOMSIM2 names=%d,%d,%d,%d,%d\n", langGet(g_BotProfiles[25].name) != 0, langGet(g_BotProfiles[26].name) != 0, langGet(g_BotProfiles[27].name) != 0, langGet(g_BotProfiles[28].name) != 0, langGet(g_BotProfiles[29].name) != 0
	# PredatorSim: general stats (Normal delay 30), handed the cloak device
	# and a full cell the way botSpawn does, then left cloaked. A draining
	# cell would read 17730 by frame 300; its must still read 18000.
	set var g_MpBotChrPtrs[0]->aibot->config->type = 21
	call botinvGiveSingleWeapon(g_MpBotChrPtrs[0], 49)
	call botactGiveAmmoByType(g_MpBotChrPtrs[0]->aibot, 20, 18000)
	printf "CUSTOMSIM2 predator=%d cloakammo=%d predname=%d\n", botGetShootDelay(g_MpBotChrPtrs[0]), g_MpBotChrPtrs[0]->aibot->ammoheld[20], langGet(g_BotProfiles[30].name) != 0
	# SpartanSim: the regenerating shield applies to it even with the match
	# option off. General stats, fights at full shield, refuses a distant
	# enemy once the shield is broken. One-hit-kills still opts it out.
	set var g_MpBotChrPtrs[1]->aibot->config->difficulty = 2
	set var g_MpBotChrPtrs[1]->aibot->config->type = 22
	set var g_MpSetup.options &= ~65536
	set var g_MpBotChrPtrs[1]->cshield = 0
	call spartanshieldGrant(g_MpBotChrPtrs[1])
	printf "CUSTOMSIM2 spartan=%d shield=%.0f fullpass=%d spartanname=%d applies=%d\n", botGetShootDelay(g_MpBotChrPtrs[1]), g_MpBotChrPtrs[1]->cshield, botPassesCowardCheck(g_MpBotChrPtrs[1], g_MpBotChrPtrs[2]), langGet(g_BotProfiles[31].name) != 0, spartanshieldAppliesTo(g_MpBotChrPtrs[1])
	set var g_MpBotChrPtrs[1]->cshield = 0
	printf "CUSTOMSIM2 spartanbrokenpass=%d\n", botPassesCowardCheck(g_MpBotChrPtrs[1], g_MpBotChrPtrs[2])
	set var g_MpSetup.options |= 1
	printf "CUSTOMSIM2 spartanonehit=%d\n", spartanshieldAppliesTo(g_MpBotChrPtrs[1])
	set var g_MpSetup.options &= ~1
	# SurgeSim: starts as an Easy sim and ramps up to the picked
	# difficulty. An Elite pick starts at Easy's speed scale (6.2/10.3),
	# its damage no longer scales, and its aim starts at Easy's delay.
	set var g_MpBotChrPtrs[2]->aibot->config->difficulty = 9
	set var g_MpBotChrPtrs[2]->aibot->config->type = 15
	printf "CUSTOMSIM2 surgespeedstart=%.2f surgedamage=%.2f surgeaimstart=%.0f\n", botGetStatScale(g_MpBotChrPtrs[2], 0), botGetStatScale(g_MpBotChrPtrs[2], 3), botGetSkillValue(g_MpBotChrPtrs[2], g_BotDifficulties[9].shootdelay, g_BotDifficulties[4].shootdelay, 0)
	# ComebackSim: strength is recomputed every tick, so a boost handed
	# out by hand drops back to zero on its own once the sim starts
	# ticking (from frame 145, when botTickUnpaused takes over). On
	# bot 1, whose Spartan checks above have all been printed - bot 0
	# must stay a Predator so its cloak cell is not drained again.
	set var g_MpBotChrPtrs[1]->aibot->config->type = 18
	set var g_MpBotChrPtrs[1]->aibot->comeback01 = 1
	continue
end

break lvTick if g_Vars.lvframe60 == 250
commands
	silent
	printf "CUSTOMSIM2 comebacklive=%.2f\n", g_MpBotChrPtrs[1]->aibot->comeback01
	continue
end

break lvTick if g_Vars.lvframe60 == 300
commands
	silent
	printf "CUSTOMSIM2 predcloak=%d ammo=%d\n", (g_MpBotChrPtrs[0]->hidden & 536870912) != 0, g_MpBotChrPtrs[0]->aibot->ammoheld[20]
	continue
end

break lvTick if g_Vars.lvframe60 % 600 == 0
commands
	silent
	printf "CUSTOMSIM f%d types=%d,%d,%d targets=%d,%d,%d gun=%d patience=%d surgespeed=%.2f\n", g_Vars.lvframe60, g_BotConfigsArray[0].type, g_BotConfigsArray[1].type, g_BotConfigsArray[2].type, g_MpBotChrPtrs[0]->target, g_MpBotChrPtrs[1]->target, g_MpBotChrPtrs[2]->target, botGetWeaponNum(g_MpBotChrPtrs[0]), g_MpBotChrPtrs[1]->aibot->vulturepatience60, botGetStatScale(g_MpBotChrPtrs[2], 0)
	continue
end

run
