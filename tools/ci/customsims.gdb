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
	continue
end

break lvTick if g_Vars.lvframe60 % 600 == 0
commands
	silent
	printf "CUSTOMSIM f%d types=%d,%d,%d targets=%d,%d,%d gun=%d patience=%d surgedmg=%.2f\n", g_Vars.lvframe60, g_BotConfigsArray[0].type, g_BotConfigsArray[1].type, g_BotConfigsArray[2].type, g_MpBotChrPtrs[0]->target, g_MpBotChrPtrs[1]->target, g_MpBotChrPtrs[2]->target, botGetWeaponNum(g_MpBotChrPtrs[0]), g_MpBotChrPtrs[1]->aibot->vulturepatience60, botGetStatScale(g_MpBotChrPtrs[2], 3)
	continue
end

run
