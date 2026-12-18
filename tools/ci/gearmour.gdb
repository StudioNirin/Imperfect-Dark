# Disable GE Armour: the bit is on by default since 2026-12-18, so the
# gate's off case unticks it here before the stage's props are laid. The bit
# is MPOPTION_NOGEARMOUR (0x10000000); setupCreateProps is the load that lays
# OBJTYPE_SHIELD records, so clearing it there is unticking the box in the
# setup menu before the match starts.
set pagination off
set confirm off
handle SIGPIPE SIGUSR1 SIGUSR2 nostop noprint

break setupCreateProps
commands
	silent
	set var g_MpSetup.options &= 0xefffffff
	printf "GEARMOUR bit cleared at setupCreateProps, options=%d\n", g_MpSetup.options
	continue
end

run
