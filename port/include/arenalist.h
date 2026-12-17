#ifndef _IN_ARENALIST_H
#define _IN_ARENALIST_H

#include "types.h"

/*
Arena List File Format
	# header
	[version{1}]
	[numdisabled{2}]
	# the deselected arenas' stage numbers, as s16
	[stage_1{2}]
	...
	[stage_n{2}]

Written by the Arena List page (Imperfect Settings, optionsmenu.c) and read at
startup. What is kept is the stage numbers of the deselected arenas, not the
arena list's row indices: the rows move as mods load and unload, the reason
gungameladders.c and mpweaponsets.c keep weapon ids for the same reason.

A deselected arena leaves the Combat Simulator's arena list - the tabs included,
the same dialog is Create Room's Arena page - and Random's picks, offline and
online alike. A room's arena is one stage number on the wire, so nothing here
goes on the wire: each machine keeps its own list, and the host's resolves the
match.
*/

#define ARENALIST_FILENAME "arenalist"

#define ARENALIST_VERSION   1

// More deselections than this are not kept; no list comes near it
#define ARENALIST_MAXDISABLED 256

// The saved list read in, once, at startup
void arenalistInit(void);
// Whether that arena is deselected on the Arena List page
bool arenalistIsDisabled(s16 stagenum);
// Deselect or re-select an arena, and write the list out
void arenalistSetDisabled(s16 stagenum, bool disabled);
// --test-arenalist: a scratch file of our own, and what the store has to get
// right (tools/ci/arenalist.sh)
void arenalistTestFile(void);
void arenalistSelfTest(void);

#endif