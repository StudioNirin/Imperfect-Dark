# bgunDisarm against a fork gun and a stock gun, in a live seeded match
# (tools/ci/disarmtest.sh). The local player is armed by hand at frame 30
# (DMR-392, a fork gun) and again at frame 240 (Falcon 2, stock), and
# bgunDisarm is called the way chrDamage calls it on a player victim, at
# frames 180 and 360. The switch to unarmed it queues is checked after it
# lands. Before the WEAPON_IS_FORK admission in bgunDisarm's gate, the
# DMR-392 fell out on weaponHost() <= WEAPON_RCP45 (a fork gun hosts
# itself, past the stock table) and frame 240 still read 141.
set pagination off
set confirm off
handle SIGPIPE SIGUSR1 SIGUSR2 nostop noprint

break lvTick if g_Vars.lvframe60 == 30
commands
	silent
	set var g_PlayerInvincible = 1
	call (void) bgunEquipWeapon2(0, 141)
	printf "DISARMTEST f30 queued DMR392 switchto=%d\n", g_Vars.currentplayer->gunctrl.switchtoweaponnum
	continue
end

break lvTick if g_Vars.lvframe60 == 180
commands
	silent
	printf "DISARMTEST f180 before weapon=%d switchto=%d\n", g_Vars.currentplayer->hands[0].gset.weaponnum, g_Vars.currentplayer->gunctrl.switchtoweaponnum
	call (void) bgunDisarm(0)
	printf "DISARMTEST f180 disarmed DMR switchto=%d\n", g_Vars.currentplayer->gunctrl.switchtoweaponnum
	continue
end

break lvTick if g_Vars.lvframe60 == 240
commands
	silent
	printf "DISARMTEST f240 after DMR weapon=%d gunctrl=%d (UNARMED=1)\n", g_Vars.currentplayer->hands[0].gset.weaponnum, g_Vars.currentplayer->gunctrl.weaponnum
	call (void) bgunEquipWeapon2(0, 2)
	continue
end

break lvTick if g_Vars.lvframe60 == 360
commands
	silent
	printf "DISARMTEST f360 before weapon=%d switchto=%d\n", g_Vars.currentplayer->hands[0].gset.weaponnum, g_Vars.currentplayer->gunctrl.switchtoweaponnum
	call (void) bgunDisarm(0)
	printf "DISARMTEST f360 disarmed FALCON2 switchto=%d\n", g_Vars.currentplayer->gunctrl.switchtoweaponnum
	continue
end

break lvTick if g_Vars.lvframe60 == 420
commands
	silent
	printf "DISARMTEST f420 after FALCON2 weapon=%d gunctrl=%d (UNARMED=1)\n", g_Vars.currentplayer->hands[0].gset.weaponnum, g_Vars.currentplayer->gunctrl.weaponnum
	continue
end

run
