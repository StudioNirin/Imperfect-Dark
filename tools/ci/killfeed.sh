#!/bin/bash
# killfeed.sh - the kill feed's headshot mark: the bit chrDamage notes, the
# byte DEATH carries, the skull glyph langfont draws for it, and the line the
# feed puts out - plus the projectile's gun (a shared bolt names the gun that
# fired it). Source pins and a shape check on the glyph's rows; the online
# half (a client listing the host's headshot kills) is neteventtest.sh's, which
# needs gdb.
#
#   tools/ci/killfeed.sh
#
# Standalone: run it by hand after touching killfeed.c, the DEATH event or the
# drawn glyphs.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SRC=$ROOT/src
PORT=$ROOT/port

status=0
fail() { echo "FAIL killfeed: $1"; status=1; }
pass() { echo "ok   killfeed: $1"; }
pin() { grep -qF "$1" "$ROOT/$2" || fail "missing '$1' in $2"; }

# --- the bit ---------------------------------------------------------------
# chrDamage() has the hit part in hand where it notes the feed's weapon, and
# the head is the same test mpstats counts for the headshot medal. A hat hit is
# not one (it deals no damage and mpstats keeps its own region for it).
pin 'killfeedNoteHit(chr, gset, aprop, explosion, hitpart == HITPART_HEAD)' src/game/chraction.c
pin 's_LastHead[index] = headshot ? 1 : 0;' port/src/killfeed.c
# Set or cleared on every hit, before the weapon's own early returns: a body
# shot after a head wound must not inherit the skull.
python3 - "$ROOT/port/src/killfeed.c" <<'PY' || fail 'the head flag is not set on every hit'
import sys, re
src = open(sys.argv[1]).read()
note = src[src.index("void killfeedNoteHit("):]
note = note[:note.index("\nvoid killfeedNoteExplosion(")]
set_at = note.index("s_LastHead[index]")
first_return = note.index("return;", note.index("if (index < 0"))
if set_at < first_return:
    sys.exit(1)
# and the flag is written once, so no path skips it
if note.count("s_LastHead[index]") != 1:
    sys.exit(1)
PY
pass 'chrDamage notes the head, cleared on every hit'

# --- the wire ---------------------------------------------------------------
# (57: the assist bytes ride after the headshot's, assists.sh pins those)
pin '#define NET_PROTOCOL_VERSION 58' port/include/net/netproto.h
pin 'netBufWriteU8(&b, (u8)killfeedDeathHeadshot(aplayernum, vplayernum)); // 56: whether it was a headshot' \
	port/src/net/netevents.c
pin 'e->i[3] = netBufReadU8(b); // 56: whether it was a headshot' port/src/net/netevents.c
pin 'killfeedSetWireWeapon(e->i[2], e->i[3]);' port/src/net/netevents.c
pin 'killfeedSetWireWeapon(-1, 0);' port/src/net/netevents.c
pin 's32 killfeedDeathHeadshot(s32 aplayernum, s32 vplayernum)' port/src/killfeed.c
# The client's replay takes both from the event, and clears the pair together.
python3 - "$ROOT/port/src/killfeed.c" <<'PY' || fail 'killfeedRecord does not take the headshot from both sides'
import sys
src = open(sys.argv[1]).read()
rec = src[src.index("void killfeedRecord("):]
rec = rec[:rec.index("\n/** A team's colour")]
if "headshot = s_WireHeadshot > 0;" not in rec or "killfeedDeathHeadshot(aplayernum, vplayernum)" not in rec:
    sys.exit(1)
PY
pass 'DEATH carries the headshot beside the weapon, protocol 56'

# --- the skull glyph --------------------------------------------------------
# One list of what can be drawn (latin.py), the table it writes, and the rows
# both renderers read: the PD font's (langfont.c) and GE's front end's.
pin '0x2620: (KIND_DRAWN, ' tools/langpack/latin.py
pin '{ 0x2620, 4, "X", 1, 0 }, // skull and crossbones' port/src/langfonttable.h
pin '#define LANGFONT_DRAWN_SKULL   1' port/include/langfont.h
pin 'static const char *const g_Skull[4][15]' port/src/langfont.c
pin 'langfontDrawnRows(r->mark1, size, NULL, NULL)' port/src/langfont.c
pin 'langfontDrawnRows(mark1, size == 1 ? 2 : size == 2 ? 3 : 1, &w, &h)' port/src/gexfront.c
# The rows themselves: four sizes, every row the width of the first (the cell
# takes its width from rows[0]), no more rows than a cell holds, and nothing
# drawn outside the columns the cell paints.
python3 - "$ROOT/port/src/langfont.c" <<'PY' || fail 'the skull rows are malformed'
import sys, re
src = open(sys.argv[1]).read()
block = src[src.index("static const char *const g_Skull[4][15]"):]
block = block[:block.index("};")]
sizes = re.findall(r"\{([^}]*)\}", block)
if len(sizes) != 4:
    sys.exit("expected four sizes, found %d" % len(sizes))
for i, body in enumerate(sizes):
    rows = re.findall(r'"([^"]*)"', body)
    if not rows:
        sys.exit("size %d has no rows" % i)
    if len(rows) > 15:
        sys.exit("size %d has %d rows, a cell holds 15" % (i, len(rows)))
    if len({len(r) for r in rows}) != 1:
        sys.exit("size %d rows are not all the same width: %r" % (i, rows))
    if len(rows[0]) > 14:
        sys.exit("size %d is %d columns, the cell paints 1..14" % (i, len(rows[0])))
    if not all(re.fullmatch(r"[.0-9a-f]+", r) for r in rows):
        sys.exit("size %d has a character that is neither '.' nor hex intensity" % i)
    # a skull needs eyes: a row that is ink with holes in it, above the jaw
    if not any("." in r and r.count(".") >= 2 for r in rows[:-2]):
        sys.exit("size %d has no eye sockets" % i)
PY
pass 'the skull is drawn per size, by latin.py, for both renderers'

# --- the line ---------------------------------------------------------------
pin 'line->head = headshot;' port/src/killfeed.c
# The skull is its own piece, so that it can have its own colour: a space
# before it, red, inside the brackets ("Nirin [AR ☠] Sim 2").
pin 'parts->text[parts->n] = " \xE2\x98\xA0";' port/src/killfeed.c
pin '#define COL_HEADSHOT    0xff4040ff' port/src/killfeed.c
pin 'killfeedFade(COL_HEADSHOT, alpha)' port/src/killfeed.c
# Five pieces on a headshot, so both renderers hold five and neither clips.
pin 'const char *text[5];' port/src/killfeed.c
pin 'const char *text[5];' port/include/gehud.h
[ "$(grep -c 'j < 5' "$ROOT/port/src/gehud.c")" = 2 ] || fail 'the GE feed still clips at four pieces'
[ "$(grep -c 's32 widths\[5\];' "$ROOT/port/src/killfeed.c")" = 1 ] || fail 'the PD feed measures four pieces'
pass 'a headshot wears a red skull, with a space before it, inside the brackets'

# --- the projectile's gun -----------------------------------------------------
# A projectile flies under its own number, and the damage path remaps it to the
# gun that fired - for the damage and for the feed's name. The plasma pistol's
# primary bolt is the one number two guns share (it flies as the Bowcaster's
# bolt, for the flight), so the remap reads the owner's held gun to tell them
# apart: a plasma pistol's bolt names the pistol, not the Bowcaster. The damage
# is the same either way (both bolts do 1), so this moves the name alone.
pin 'static s32 projectileOwnerHeldWeapon(struct prop *ownerprop)' src/game/propobj.c
pin 'if (projectileOwnerHeldWeapon(ownerprop) == WEAPON_PLASMAPISTOL)' src/game/propobj.c
pass 'a shared bolt names the gun that fired it'

# --- the rematch ---------------------------------------------------------------
# lvReset() zeroes lvframe60 at every match start and a rematch keeps the stage
# number, so the stage guard alone leaves the last match's lines in, and the new
# match's clock climbing back past their timestamps shows them again (the
# playtest, 2026-12-18: the previous game's last kill in the new game's feed).
# The clock going backwards drops them, at both the add and the draw.
pin 'static void killfeedClockRewound(void)' port/src/killfeed.c
pin 'g_Vars.lvframe60 < s_Lines[s_Count - 1].at' port/src/killfeed.c
[ "$(grep -c 'killfeedClockRewound();' "$ROOT/port/src/killfeed.c")" = 2 ] \
	|| fail 'the rewind check is not at both the add and the draw'
pass 'a rematch drops the last match lines when the clock goes backwards'

# --- the no-killer death mark --------------------------------------------------
# A fall or a self-explosion shows "Name ✖": the heavy multiplication X is a
# drawn glyph like the skull, red, so it reads at the feed's size.
pin '0x2716: (KIND_DRAWN, ' tools/langpack/latin.py
pin '#define LANGFONT_DRAWN_HEAVY_X 2' port/include/langfont.h
pin '{ 0x2716, 4, "X", 2, 0 },' port/src/langfonttable.h
pin 'static const char *const g_HeavyX[4][15]' port/src/langfont.c
pin 'parts->text[parts->n] = " \xE2\x9D\x96";' port/src/killfeed.c
python3 - "$ROOT/port/src/langfont.c" <<'PY' || fail 'the heavy X rows are malformed'
import sys, re
src = open(sys.argv[1]).read()
block = src[src.index("static const char *const g_HeavyX[4][15]"):]
block = block[:block.index("};")]
sizes = re.findall(r"\{([^}]*)\}", block)
if len(sizes) != 4:
    sys.exit("expected four sizes, found %d" % len(sizes))
for i, body in enumerate(sizes):
    rows = re.findall(r'"([^"]*)"', body)
    if not rows:
        sys.exit("size %d has no rows" % i)
    if len(rows) > 15:
        sys.exit("size %d has %d rows, a cell holds 15" % (i, len(rows)))
    if len({len(r) for r in rows}) != 1:
        sys.exit("size %d rows are not all the same width: %r" % (i, rows))
    if not all(re.fullmatch(r"[.f]+", r) for r in rows):
        sys.exit("size %d has a character that is neither '.' nor ink" % i)
PY
pass 'the no-killer death shows a chunky red X'

[ "$status" = 0 ] && echo "killfeed: as expected"
exit "$status"