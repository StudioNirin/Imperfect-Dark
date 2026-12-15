# Disable GE Armour: tick the scenario option before the stage's props are
# laid, run by gearmourtest.sh. The bit is MPOPTION_NOGEARMOUR (0x10000000);
# setupCreateProps is the load that lays OBJTYPE_SHIELD records, so setting
# it there is setting it in the setup menu before the match starts.
set pagination off
set confirm off
handle SIGPIPE SIGUSR1 SIGUSR2 nostop noprint

break setupCreateProps
commands
	silent
	set var g_MpSetup.options |= 268435456
	printf "GEARMOUR bit set at setupCreateProps, options=%d\n", g_MpSetup.options
	continue
end

run
