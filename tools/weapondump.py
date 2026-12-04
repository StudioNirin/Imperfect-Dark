#!/usr/bin/env python3
"""
weapondump.py - Export every gun's damage and accuracy to CSV.

Parses the source tables directly (no build/run required):
  src/include/constants.h    - enum weaponnum (number -> name)
  src/game/invitems.c        - g_Weapons table (number -> invitem),
                               invfunc_* blocks (damage/spread/penetration/rpm),
                               invaimsettings_* blocks (zoomfov / aim flags)

One row per gun, primary and secondary firing modes side by side.
"""

import csv
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CONSTANTS_H = os.path.join(ROOT, "src", "include", "constants.h")
INVITEMS_C = os.path.join(ROOT, "src", "game", "invitems.c")

OUT_CSV = os.path.join(ROOT, "weapons.csv")

# Shoot function types whose damage/spread we report.
SHOOT_TYPES = {
    "INVENTORYFUNCTYPE_SHOOT_SINGLE",
    "INVENTORYFUNCTYPE_SHOOT_AUTOMATIC",
    "INVENTORYFUNCTYPE_SHOOT_PROJECTILE",
}

# Entries present in the weapon table but not part of the handheld gun roster:
# projectile identities / vehicle-mounted weapons the player does not select.
NON_GUN_EXCLUSIONS = {
    "WEAPON_GRENADEROUND",  # grenade-launcher round projectile
    "WEAPON_BOLT",          # crossbow bolt identity row (no damage of its own)
    "WEAPON_CHOPPERGUN",    # vehicle-mounted helicopter gun
}

# Readable overrides for enum names that don't clean up well.
NAME_OVERRIDES = {
    "WEAPON_FALCON2": "Falcon 2",
    "WEAPON_FALCON2_SILENCER": "Falcon 2 (Silencer)",
    "WEAPON_FALCON2_SCOPE": "Falcon 2 (Scope)",
    "WEAPON_MAGSEC4": "Magsec 4",
    "WEAPON_MAULER": "Mauler",
    "WEAPON_PHOENIX": "Phoenix",
    "WEAPON_DY357MAGNUM": "DY357 Magnum",
    "WEAPON_DY357LX": "DY357-LX",
    "WEAPON_CMP150": "CMP150",
    "WEAPON_CYCLONE": "Cyclone",
    "WEAPON_CALLISTO": "Callisto",
    "WEAPON_RCP120": "RCP 120",
    "WEAPON_LAPTOPGUN": "Laptop Gun",
    "WEAPON_DRAGON": "Dragon",
    "WEAPON_K7AVENGER": "K7 Avenger",
    "WEAPON_AR34": "AR34",
    "WEAPON_SUPERDRAGON": "SuperDragon",
    "WEAPON_SHOTGUN": "Shotgun",
    "WEAPON_REAPER": "Reaper",
    "WEAPON_SNIPERRIFLE": "Sniper Rifle",
    "WEAPON_FARSIGHT": "Farsight",
    "WEAPON_DEVASTATOR": "Devastator",
    "WEAPON_ROCKETLAUNCHER": "Rocket Launcher",
    "WEAPON_SLAYER": "Slayer",
    "WEAPON_COMBATKNIFE": "Combat Knife",
    "WEAPON_CROSSBOW": "Crossbow",
    "WEAPON_TRANQUILIZER": "Tranquilizer",
    "WEAPON_LASER": "Laser",
    "WEAPON_PP9I": "PP9i",
    "WEAPON_CC13": "CC13",
    "WEAPON_KL01313": "KL01313",
    "WEAPON_KF7SPECIAL": "KF7 Special",
    "WEAPON_ZZT": "ZZT",
    "WEAPON_DMC": "DMC",
    "WEAPON_AR53": "AR53",
    "WEAPON_RCP45": "RC-P45",
    "WEAPON_PSYCHOSISGUN": "Psychosis Gun",
    "WEAPON_TESTER": "Tester",
    "WEAPON_ROCKETLAUNCHER_34": "Rocket Launcher 34",
    "WEAPON_RAILLASER": "Rail-Laser (Moonrailer)",
    "WEAPON_BOWCASTER": "Bowcaster",
    "WEAPON_BOWCASTERBOLT": "Bowcaster Bolt",
    "WEAPON_SHOCKRIFLE": "Shock Rifle",
    "WEAPON_SHOCKORB": "Shock Orb",
    "WEAPON_GESHOTGUN": "DB-Shotgun",
    "WEAPON_DMR392": "DMR-392",
    "WEAPON_AM99": "AM-99",
    "WEAPON_KAR98": "KAR-98",
    "WEAPON_HUNTINGRIFLE": "Hunting Rifle",
    "WEAPON_PLASMAPISTOL": "Plasma Pistol",
    "WEAPON_PLASMAORB": "Plasma Orb",
    "WEAPON_BATTLERIFLE": "Battle Rifle",
}


def strip_comments(text):
    """Remove // line comments and /* */ block comments."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    text = re.sub(r"//[^\n]*", "", text)
    return text


def tokenize_block(body):
    """Split a struct body into top-level comma tokens, comments already stripped."""
    # Remove the outer braces already handled by caller; body is inner content.
    body = strip_comments(body)
    tokens = []
    depth = 0
    cur = []
    for ch in body:
        if ch in "([{":
            depth += 1
            cur.append(ch)
        elif ch in ")]}":
            depth -= 1
            cur.append(ch)
        elif ch == "," and depth == 0:
            tok = "".join(cur).strip()
            if tok:
                tokens.append(tok)
            cur = []
        else:
            cur.append(ch)
    tok = "".join(cur).strip()
    if tok:
        tokens.append(tok)
    return tokens


def extract_blocks(text, struct_prefixes):
    """
    Find all `struct <prefix> NAME = { ... };` blocks.
    Returns dict: name -> (struct_type, inner_body_string).
    Uses brace matching so nested braces are handled.
    """
    blocks = {}
    pattern = re.compile(
        r"struct\s+(" + "|".join(struct_prefixes) + r")\s+([A-Za-z_][A-Za-z0-9_]*)\s*=\s*\{"
    )
    for m in pattern.finditer(text):
        struct_type = m.group(1)
        name = m.group(2)
        start = m.end()  # position right after '{'
        depth = 1
        i = start
        while i < len(text) and depth > 0:
            if text[i] == "{":
                depth += 1
            elif text[i] == "}":
                depth -= 1
            i += 1
        # i is one past the closing '}'
        inner = text[start:i - 1]
        blocks[name] = (struct_type, inner)
    return blocks


def enum_names(text):
    """Parse `/*0xNN*/ WEAPON_NAME,` entries from the weapon enum."""
    entries = {}
    for m in re.finditer(r"/\*0x([0-9a-fA-F]+)\*/\s*(WEAPON_[A-Za-z0-9_]+)\s*,", text):
        num = int(m.group(1), 16)
        name = m.group(2)
        entries[name] = num
    return entries


def clean_name(enum_name):
    if enum_name in NAME_OVERRIDES:
        return NAME_OVERRIDES[enum_name]
    base = enum_name
    if base.startswith("WEAPON_"):
        base = base[len("WEAPON_"):]
    if base.startswith("GE_"):
        base = base[len("GE_"):]
    return base.replace("_", " ").title()


def parse_func(inner):
    """Parse an invfunc block body. Returns dict with type, damage, spread, penetration, rpm."""
    toks = tokenize_block(inner)
    if len(toks) < 10:
        return None
    ftype = toks[0]
    if ftype not in SHOOT_TYPES:
        return {"type": ftype}
    try:
        damage = float(toks[9].replace("f", "").replace("F", ""))
        spread = float(toks[10].replace("f", "").replace("F", ""))
        penetration = int(toks[21])
    except (ValueError, IndexError):
        return {"type": ftype}
    result = {"type": ftype, "damage": damage, "spread": spread, "penetration": penetration}
    if ftype == "INVENTORYFUNCTYPE_SHOOT_AUTOMATIC" and len(toks) > 23:
        try:
            result["initialrpm"] = float(toks[22])
            result["maxrpm"] = float(toks[23])
        except (ValueError, IndexError):
            pass
    return result


def parse_aimsettings(inner):
    """Parse an invaimsettings block body. Returns zoomfov and flags."""
    toks = tokenize_block(inner)
    zoomfov = None
    flags = None
    try:
        zoomfov = float(toks[0].replace("f", "").replace("F", ""))
    except (ValueError, IndexError):
        pass
    # flags is token index 8 (after zoomfov, guntransup/down/side, aimdamppal/aimdamp,
    # tracktype, unk). It's an expression like INVAIMFLAG_AUTOAIM | INVAIMFLAG_ACCURATESINGLESHOT.
    if len(toks) > 8:
        flags = toks[8]
    return zoomfov, flags


def flag_labels(flags_expr):
    """Convert an INVAIMFLAG_ expression to readable labels."""
    if not flags_expr:
        return ""
    labels = []
    if "INVAIMFLAG_AUTOAIM" in flags_expr:
        labels.append("Autoaim")
    if "INVAIMFLAG_ACCURATESINGLESHOT" in flags_expr:
        labels.append("AccurateSingle")
    if "INVAIMFLAG_MANUALZOOM" in flags_expr:
        labels.append("ManualZoom")
    return ", ".join(labels)


def main():
    with open(CONSTANTS_H, "r", encoding="utf-8", errors="replace") as f:
        constants_text = f.read()
    with open(INVITEMS_C, "r", encoding="utf-8", errors="replace") as f:
        invitems_text = f.read()

    # 1. Weapon enum: name -> number
    enum_map = enum_names(constants_text)

    # 2. g_Weapons table: invitem name -> enum name
    # Pattern: [WEAPON_X ] = &invitem_Y,
    weapon_map = {}
    for m in re.finditer(
        r"\[\s*(WEAPON_[A-Za-z0-9_]+)\s*\]\s*=\s*&(invitem_[A-Za-z0-9_]+)\s*,", invitems_text
    ):
        enum_name = m.group(1)
        invitem_name = m.group(2)
        weapon_map[invitem_name] = enum_name

    # 3. Parse all invfunc blocks
    invfunc_blocks = extract_blocks(
        invitems_text,
        ["weaponfunc_shootsingle", "weaponfunc_shootauto",
         "weaponfunc_shootprojectile", "weaponfunc_melee"],
    )
    invfuncs = {}
    for name, (stype, inner) in invfunc_blocks.items():
        parsed = parse_func(inner)
        if parsed:
            invfuncs[name] = parsed

    # 4. Parse all invaimsettings blocks
    aim_blocks = extract_blocks(invitems_text, ["invaimsettings"])
    aimsettings = {}
    for name, (stype, inner) in aim_blocks.items():
        zoomfov, flags = parse_aimsettings(inner)
        aimsettings[name] = {"zoomfov": zoomfov, "flags": flags}

    # 5. Parse all invitem blocks: functions + aimsettings + ammo
    item_blocks = extract_blocks(invitems_text, ["weapon"])
    items = {}
    for name, (stype, inner) in item_blocks.items():
        toks = tokenize_block(inner)
        if len(toks) < 15:
            continue
        # functions field: { &invfunc_A, &invfunc_B } or { &invfunc_A, NULL } etc.
        mfunc = re.search(
            r"\{\s*(?:&([A-Za-z_][A-Za-z0-9_]*)|NULL)\s*,\s*(?:&([A-Za-z_][A-Za-z0-9_]*)|NULL)\s*\}",
            inner,
        )
        primary = mfunc.group(1) if mfunc else None
        secondary = mfunc.group(2) if mfunc else None
        maim = re.search(r"&\s*(invaimsettings_[A-Za-z0-9_]+)", inner)
        aim_name = maim.group(1) if maim else None
        # clip size from inventory_ammo: hard to get reliably from invitem;
        # skip clip (not in required columns) but note ammo via function? skip.
        items[name] = {
            "primary": primary,
            "secondary": secondary,
            "aimsettings": aim_name,
        }

    # 6. Build rows for guns only (has at least one shoot function), excluding GE mod weapons.
    rows = []
    for invitem_name, enum_name in weapon_map.items():
        if enum_name.startswith("WEAPON_GE_"):
            continue  # exclude GoldenEye mod weapons
        if enum_name in NON_GUN_EXCLUSIONS:
            continue  # exclude projectile identities / vehicle weapons
        num = enum_map.get(enum_name)
        if num is None:
            continue
        item = items.get(invitem_name)
        if not item:
            continue
        pfunc = item["primary"]
        sfunc = item["secondary"]
        pdata = invfuncs.get(pfunc) if pfunc else None
        sdata = invfuncs.get(sfunc) if sfunc else None
        # Only include if at least one function is a shoot type.
        if not ((pdata and pdata.get("type") in SHOOT_TYPES) or
                (sdata and sdata.get("type") in SHOOT_TYPES)):
            continue

        aim = aimsettings.get(item["aimsettings"], {}) if item["aimsettings"] else {}
        zoomfov = aim.get("zoomfov")
        aim_labels = flag_labels(aim.get("flags"))

        def mode_cols(fdata):
            if not fdata:
                return ["", "", "", "", ""]
            rpm = ""
            if fdata.get("type") == "INVENTORYFUNCTYPE_SHOOT_AUTOMATIC":
                ir = fdata.get("initialrpm")
                mr = fdata.get("maxrpm")
                if ir is not None and mr is not None:
                    rpm = f"{ir:g}-{mr:g}"
            return [fdata.get("type", ""),
                    f"{fdata.get('damage'):g}" if fdata.get("damage") is not None else "",
                    f"{fdata.get('spread'):g}" if fdata.get("spread") is not None else "",
                    str(fdata.get("penetration", "")),
                    rpm]

        rows.append({
            "number": f"0x{num:02X}",
            "enum": enum_name,
            "name": clean_name(enum_name),
            "p_type": mode_cols(pdata)[0],
            "p_damage": mode_cols(pdata)[1],
            "p_spread": mode_cols(pdata)[2],
            "p_pen": mode_cols(pdata)[3],
            "p_rpm": mode_cols(pdata)[4],
            "s_type": mode_cols(sdata)[0],
            "s_damage": mode_cols(sdata)[1],
            "s_spread": mode_cols(sdata)[2],
            "s_pen": mode_cols(sdata)[3],
            "s_rpm": mode_cols(sdata)[4],
            "zoomfov": f"{zoomfov:g}" if zoomfov is not None else "",
            "aimflags": aim_labels,
        })

    rows.sort(key=lambda r: int(r["number"], 16))

    fieldnames = ["number", "enum", "name",
                  "p_type", "p_damage", "p_spread", "p_pen", "p_rpm",
                  "s_type", "s_damage", "s_spread", "s_pen", "s_rpm",
                  "zoomfov", "aimflags"]
    with open(OUT_CSV, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=fieldnames)
        w.writeheader()
        for r in rows:
            w.writerow(r)

    print(f"wrote {OUT_CSV} with {len(rows)} guns")
    return 0


if __name__ == "__main__":
    sys.exit(main())
