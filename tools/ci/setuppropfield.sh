#!/bin/bash
# setuppropfield.sh - the setup stream's prop field is read through the struct.
#
# Word 5 of a setup command (0x14) is the prop field on the N64 and padding on
# x86_64, where the eight-byte-aligned field sits at 0x18: the setup
# preprocessor (port/src/preprocess/filesetup.c) converts the cartridge's
# commands into the host layout at load, and nothing ever writes 0x14.
# setupGetCmdIndexByProp() read the word, so on the host it compared padding
# against a live prop, never matched and always returned -1 - which broke the
# reparent of a regenerated prop inside another object in MP and bot matches
# (the regen path in propobj.c's objTick). The gate pins the member-access
# read and the absence of the word read. CLAUDE-notes/netplay.md, "The setup
# stream's prop field".
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SRC=$ROOT/src

fail() { echo "setuppropfield: $*"; exit 1; }
pass() { echo "setuppropfield: ok - $*"; }

SETUPUTILS=$SRC/game/setuputils.c

# Patterns are grep -F: the pinned text contains brackets and parens, so a
# check cannot pass or fail on an escaping accident.
grep -qF '((struct defaultobj *)cmd)->prop == prop' "$SETUPUTILS" \
	|| fail 'setupGetCmdIndexByProp does not read the prop field through the struct'
pass 'the prop lookup reads the field through the struct'

if grep -qF '(struct prop *)cmd[5]' "$SETUPUTILS"; then
	fail 'setupGetCmdIndexByProp reads word 5 again: padding on x86_64, always -1'
fi
pass 'no word-5 read of the prop field remains'

# The note the netents.c comment and this gate cite must exist, or the trap
# is recorded only in code again (it was, once: the comment cited a section
# of netplay.md that was never written).
NOTE=$ROOT/CLAUDE-notes/netplay.md
grep -qF 'The setup stream'"'"'s prop field' "$NOTE" \
	|| fail 'netplay.md has no "The setup stream'"'"'s prop field" section'
pass 'the note the code cites exists'

echo "setuppropfield: all checks passed"