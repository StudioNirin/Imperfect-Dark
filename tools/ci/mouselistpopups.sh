#!/bin/bash
# mouselistpopups.sh - the list/dropdown popups take the mouse pointer.
#
# The weapons picker (click a slot, the list of guns opens) and the scenario /
# game-mode list are MENUITEMTYPE_LIST / MENUITEMTYPE_DROPDOWN popups. Like the
# dialog's rows (dialogChangeItemFocusWithMouse()) and the tabs
# (g_MenuTabsDrawn), they take the pointer: the popup's on-screen box is recorded
# as menuitemListRender() draws it, and menuitemListTick() maps the pointer's Y
# back to an option with the renderer's own inverse (menuitem0f0e5d2c(), which
# accounts for group headers), so hovering highlights the option under it and a
# click selects it. Both item types tick through menuitemListTick(), so one
# wiring lights both. These pins hold that.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
MI=$ROOT/src/game/menuitem.c

fail() { echo "FAIL mouselistpopups: $*"; exit 1; }

# The popup's box is recorded as it is drawn, per pad, the way the tabs record
# theirs - the item it belongs to and its on-screen rectangle.
grep -qF 'g_MenuListDrawn[g_MpPlayerNum].item = context->item;' "$MI" \
	|| fail 'menuitemListRender does not record the popup box'
grep -qF 'g_MenuListDrawn[g_MpPlayerNum].y1 = context->y;' "$MI" \
	|| fail 'menuitemListRender does not record the popup box top'
grep -qF 'g_MenuListDrawn[g_MpPlayerNum].y2 = context->y + context->height;' "$MI" \
	|| fail 'menuitemListRender does not record the popup box bottom'

# The tick maps the pointer's Y back to an option with the renderer's own inverse
# (so group headers come out accounted for), and only acts within the recorded
# box and on the item that box belongs to.
grep -qF 'menuitem0f0e5d2c(listpos, item)' "$MI" \
	|| fail 'menuitemListTick does not map the pointer to an option'
grep -qF 'g_MenuListDrawn[g_MpPlayerNum].item == item' "$MI" \
	|| fail 'menuitemListTick does not check the popup box belongs to this item'
grep -qF 'inputs->mousey >= g_MenuListDrawn[g_MpPlayerNum].y1' "$MI" \
	|| fail 'menuitemListTick does not confine the pointer to the popup box'

# The mapping runs inside menuitemListTick(), the one tick both MENUITEMTYPE_LIST
# and MENUITEMTYPE_DROPDOWN (via menuitemDropdownTick()) go through.
awk '/^bool menuitemListTick\(/{found=1} found && /menuitem0f0e5d2c\(listpos, item\)/{ok=1} END{exit !ok}' "$MI" \
	|| fail 'the pointer mapping is not inside menuitemListTick'

# The pointer holds the scroll it leaves the list in. A dropdown re-centres its
# option at the top of every tick - right for the stick and wheel, wrong for the
# pointer, which would scroll the list on every option the highlight passes. The
# pointer sets the hold flag when it moves the highlight, the re-centring skips
# while it is set, and the stick and wheel clear it to take the scroll back.
grep -qF 'g_MenuListPointerScroll[MAX_PLAYERS]' "$MI" \
	|| fail 'the pointer-scroll hold flag is missing'
grep -qF 'g_MenuListPointerScroll[g_MpPlayerNum] = 1;' "$MI" \
	|| fail 'the pointer does not take the scroll from the stick and wheel'
grep -qF 'g_MenuListPointerScroll[g_MpPlayerNum] = 0;' "$MI" \
	|| fail 'the stick and wheel do not take the scroll back'

# and the list only moves to bring an option off the window into it, edge-aligned
grep -qF 'off < wtop' "$MI" \
	|| fail 'the pointer hover does not reveal off-window options edge-first'

echo "ok   list/dropdown popup mouse wiring pinned"