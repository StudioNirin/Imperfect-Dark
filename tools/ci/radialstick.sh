#!/bin/bash
# radialstick.sh - the radial weapon wheel takes either stick.
#
# amTick() read only the main stick field (joyGetStickX/YOnSample), so a
# pad's right stick - the aim stick, analog under DualAnalog - did nothing
# while the wheel was open, and only the left (movement) stick selected. It
# now reads the right stick field too and lets whichever stick is pushed
# further from centre win, per sample, so either stick (or both) drives the
# radial. Magnitudes are taken in s32 because a -128 reading negated into s8
# overflows. A pad whose right stick emulates the C buttons (stickCButtons)
# reads 0 for the right field, so that path is left exactly as it was. The
# main menu's own merge (menu.c, lobbysticktest.sh) is the same idea for the
# other menus; this one is per-stick rather than per-axis, to keep one
# stick's direction vector whole for the radial's angle mapping.
#
# Static half only: a physical pad's traversal cannot be staged headless.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
AM=$ROOT/src/game/activemenutick.c

fail() { echo "FAIL radialstick: $*"; exit 1; }

# The wheel reads the right stick field alongside the main one.
grep -qF 'joyGetRStickXOnSample(j, contpadnum)' "$AM" \
	|| fail 'the radial no longer reads the right stick X'
grep -qF 'joyGetRStickYOnSample(j, contpadnum)' "$AM" \
	|| fail 'the radial no longer reads the right stick Y'

# Whichever stick is pushed further from centre wins.
grep -qF 'if (rmag > mainmag)' "$AM" \
	|| fail 'the radial no longer takes the further-pushed stick'

echo "ok   the radial weapon wheel takes either stick"
echo "radialstick: as expected"