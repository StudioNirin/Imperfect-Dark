# The bundled PD Plus bodies after the unswap, run by builtinbodies.sh:
# stock slots 55/56 restored, Skedar (bodynum 132) and Dr Caroll (112)
# appended as their own slots, FistSim/GunslingerSim profile bodies
# resolving to Pelagic Guard again, and the preset sentinel resolving to
# the Skedar slot. Profile indices 14 (Fist) and 29 (Gunslinger) are
# g_BotProfiles rows.
set pagination off
set confirm off
handle SIGPIPE SIGUSR1 SIGUSR2 nostop noprint

break lvTick if g_Vars.lvframe60 == 30
commands
	silent
	set $sk = -1
	set $ca = -1
	set $i = 0
	while $i < mpGetNumBodies()
		if g_MpBodies[$i].bodynum == 132
			set $sk = $i
		end
		if g_MpBodies[$i].bodynum == 112
			set $ca = $i
		end
		set $i = $i + 1
	end
	printf "BUILTINBODIES pelagic=%d maian=%d skedarslot=%d carollslot=%d fistres=%d gunres=%d sentinelres=%d num=%d file132=%d unk132=%d name132=%d\n", g_MpBodies[55].bodynum, g_MpBodies[56].bodynum, $sk, $ca, mpGetBodyId(g_BotProfiles[14].body), mpGetBodyId(g_BotProfiles[29].body), mpGetBodyId(mpPresetBodySlot(255)), mpGetNumBodies(), g_HeadsAndBodies[132].filenum, g_HeadsAndBodies[132].unk00_01, romdataFileGetNumForName("Cskedar2Z")
	continue
end

run
