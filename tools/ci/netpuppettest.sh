#!/bin/bash
# netpuppettest.sh — does the client pose the host's world?
#
# Loopback (CLAUDE-notes/netplay.md): a listen host (its own
# player 0 on a scripted pad) and clients on 127.0.0.1, offscreen on the GPU,
# with 8 sims. The host dumps what it offered each client, unquantized, for
# every snapshot (--net-snap-dump); each client traces its puppets as drawn
# every few ticks, sampled after the frame's lvRender so any later write in
# the frame shows (--net-puppet-trace): its render tick
# (the host tick it shows, about two snapshots behind), and each puppet's
# prop position, yaw, anim, action, door frac, object presence. Checks:
#
#   skedar  (0x32, 3400 host frames): the client lives to the end; on the
#           traced ticks every sim and player puppet's position and yaw are
#           the host's at the client's render tick (interpolated between the
#           host's two snapshots around it) within a small error, and its anim
#           the host's; every sim death and respawn on the host shows on the
#           client (ACT_DIE, then alive again); dropped weapons the host
#           offered appear on the client while offered and are gone after.
#   lossy   the same at --net-sim 5,60 (both ends): wider bounds, gaps
#           interpolated across or extrapolated at most 100 ms.
#   doors   (Area 52, 0x3b): door fracs the same as the host's at the render
#           tick, and doors did move.
#   two     host + two clients: on each client the other client's player is a
#           puppet that walks where the host has it.
#   alarm   (Ravine, 0x17, no sims, Guards Alerted! on the host: 4 at once,
#           fast) the host spawns its guards (--chr-trace's "alarm: guard"
#           lines); the client spawns none of its own (it had: chrs of its
#           own in the T pose, F3 20261010-034140) and makes each of the
#           host's from its descriptor, head and all (its puppets' "Guards
#           Alerted! guards" count; they had been missing unless a chr there
#           wore the same body and head, F3 20261010-034414).
#   cloak   (0x32, no sims, two clients) the first client's player is given
#           the RC-P120 and switches its cloak with the alt mode button: on,
#           off, on until the magazine runs dry (the host switches it off),
#           on again. Every 30 ticks (--net-test-trace) the client's switch,
#           its own player's cloak and its magazine, and the second client's
#           puppet of it must be the host's (a sample either side allowed).
#           The client's own player never cloaked (its body is ticked only
#           in other players' passes), so its magazine never drained there,
#           and the host's switch-off at an empty magazine never reached it:
#           its next press cloaked the host's player and uncloaked its own.
#   held    (Grid, 0x47, no sims, two clients, the first with Quick Weapon
#           Swap on) the host hands the client's player the RC-P120, PP9i,
#           Phoenix and Mauler in turn (--net-test-give) and it fires each:
#           on the host its body must hold every gun it holds (the quick swap
#           took the old gun out and put the new one in on one tick, and
#           every second swap left the hand empty for everyone: F3
#           20261013-102408, -103444, -104201, -102018, -103931), and the
#           host must hear its shots (it heard no client's gun: F3
#           20261013-053505).
#   laptop  (0x32, 2 sims, the client's player invincible) the client's player is given the Laptop Gun
#           (--net-test-give) and fires it with the alt mode button held
#           (its second function): thrown to deploy as a sentry. The host's laptopDeploy makes an
#           autogun (a DYNOBJ, kind 6) the moment it leaves the hand; the
#           client must make it too and pose it where the host has it, in
#           flight and standing (it had made none: nobody but the host saw
#           a thrown laptop, F3 20261012-014545). Its aim and firing ride in
#           the record (protocol 31): the sims come for the client's
#           player, the sentry fires at them, and the client must draw some
#           of its shots. A gdb probe (the sentrylaser helpers) places a sim
#           in front of the deployed Laptop Gun until it actually fires, and
#           requires the stock, non-laser deployment (laser->age == -1) and
#           the client's drawn shots: a run that never fired is a failure,
#           not an untested fallback.
#   mines   (0x32, no sims, two clients, the first's player invincible) the
#           first client's player is given remote mines and five times
#           throws one, turns away, switches to the detonator (the alt mode
#           button) and fires it: every mine must go off at the press (the
#           client's detonator had worked only on a frame its player's view
#           came last of the host's views, F3 20261014-031758).
#   slayer  (0x32, no sims) the client's player is given the Slayer, switches
#           to its fly-by-wire rocket and steers it with the mouse: the
#           client's camera must ride the rocket (its local-player block's
#           rocket, protocol 33) and the mouse turn the rocket, not the
#           player (F3 20261014-031918, "the camera does not change to the
#           missile").
#   sentrylaser (0x32, 2 sims, every player invincible) the client's
#           player is given each of the three laser sentries (0x95, 0x96,
#           0x97) in turn and throws it like the laptop case. A gdb probe
#           (sentrylaser.py) first makes every variant actually fire at
#           a sim placed in front of it (ammo untouched, until its
#           stored firing flag is seen), then samples the host's trace
#           at every 30 degrees staged side-on, and picks a near ray
#           (60-220 units) and a far ray (250-450 units) from the
#           live samples. For each of near, far and an upward open
#           ray it stages both machines perpendicular to the beam at
#           a distance scaled to the trace, screenshots host and
#           client, and keeps only a PNG that itself carries a thick
#           solid-red beam, restaging on the other side or another
#           distance until one does. The check projects the stored
#           from + dir * maxdist endpoint through the camera pose
#           recorded with each screenshot and requires the beam's
#           centreline and constant width at the projected segment
#           and the dot centred on the projected endpoint, on top
#           of the stored-state agreement: a hidden, stale or
#           one-sided laser fails, as does a probe or screenshot
#           failure. Stale screenshots from an earlier run are
#           deleted before the probe starts, so a variant that never
#           deployed cannot pass on its previous PNGs.
#           Both machines' players are made invincible first, or a sim
#           kills the staged host player and its screenshots are the
#           death screen. On the last sentry a pre-set
#           OBJHFLAG_PERIMDISABLED must survive the laser's collision
#           query. An offscreen tick still updates the laser (age 0:
#           the renderer segment-tests it per view), while deactivated,
#           missing-node, missing-matrix (while onscreen) and
#           null-model ticks leave laser->age at -1 and resume at 0
#           after restoration.
#   turret  single-player Maian SOS (0x09): the stock mission turrets are
#           setup autoguns, not thrown laptops. A gdb probe enumerates
#           every OBJTYPE_AUTOGUN and requires at least one that is
#           neither a thrown laptop nor in the thrown-laptop array, so
#           the laser-deployment path never touches a mission turret.
#           It then stages the player behind a stock turret and takes a
#           screenshot: the frame must be a real scene, the staged
#           player must be facing the turret it was staged for, and the
#           frame must carry no thick solid-red beam (a stock turret
#           has no sentry laser, so one there is a leak).
#   falcon  (0x32, no sims) the client's player is given the Falcon 2
#           (0x02) and stands: its held-gun lasersight (beam and dot
#           from bgunUpdateLasersight, not the sentry renderer) must
#           draw a thin red beam ending in a dot near the crosshair,
#           with no thick solid-red sentry beam in the frame.
#
# Side-by-side screenshots (shots: host and client a moment apart, the
# host's player stood just behind the client's, both looking at the same
# sim) go to build/net-shots/shots-{host,client}.png.
#
#   netpuppettest.sh [BIN]   BIN a file name in build/ (pd.x86_64) or a path
#
# Env: OUT (build/netpuppet-out), PORT (27200; uses PORT..PORT+4), MODDIR
# (mod_allinone), CASES (skedar lossy doors two alarm laptop cloak held mines slayer sentrylaser shots turret falcon; shots only takes the
# screenshots, its players invincible and moved, so it gates on nothing but a
# clean run).
# Exit status: 0 all good, 1 a check failed, 2 a run failed to start.
set -u
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${BUILD:-$ROOT/build}
OUT=${OUT:-$BUILD/netpuppet-out}; PORT=${PORT:-27200}
MODDIR=${MODDIR:-mod_allinone}
CASES=${CASES:-skedar lossy doors two alarm laptop cloak held mines slayer sentrylaser shots turret falcon}
BIN=${1:-pd.x86_64}
case $BIN in /*) ;; */*) BIN=$(realpath "$BIN") ;; *) BIN=$BUILD/$BIN ;; esac
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
SHOTDIR=$BUILD/net-shots
rm -f "$OUT"/*.log "$OUT"/*.dump "$OUT"/*.trace

# pngred.py: shared PNG geometry for the visual checks below. Decodes an
# 8-bit PNG without Pillow, builds a strong-red mask (saturated red, not
# the pink damage tint: that has green/blue well above 110), and answers
# the two questions the old red-count could not: is there a THICK beam
# (a long run, with thick neighbours, not a 1-2px sight line or HUD
# icon), and is there a compact round blob (a dot, not a square)?
cat > "$OUT/pngred.py" <<'PY'
import struct, zlib
def decode_png(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        return None
    pos, idat, plte = 8, b"", None
    w = h = bd = ct = None
    while pos < len(data):
        if pos + 8 > len(data):
            return None
        ln, typ = struct.unpack(">I4s", data[pos:pos + 8]); pos += 8
        if pos + ln + 4 > len(data):
            return None
        chunk = data[pos:pos + ln]; pos += ln + 4
        if typ == b"IHDR":
            w, h, bd, ct, *_ = struct.unpack(">IIBBBBB", chunk)
        elif typ == b"IDAT":
            idat += chunk
        elif typ == b"PLTE":
            plte = chunk
        elif typ == b"IEND":
            break
    if bd != 8 or ct not in (0, 2, 3, 4, 6) or not w or not h:
        return None
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ct]
    try:
        raw = zlib.decompress(idat)
    except zlib.error:
        return None
    stride = w * ch
    rows, prev, q = [], bytearray(stride), 0
    for _y in range(h):
        if q + 1 + stride > len(raw):
            return None
        filt = raw[q]; q += 1
        line = bytearray(raw[q:q + stride]); q += stride
        if filt == 1:
            for x in range(ch, stride):
                line[x] = (line[x] + line[x - ch]) & 255
        elif filt == 2:
            for x in range(stride):
                line[x] = (line[x] + prev[x]) & 255
        elif filt == 3:
            for x in range(stride):
                a = line[x - ch] if x >= ch else 0
                line[x] = (line[x] + ((a + prev[x]) >> 1)) & 255
        elif filt == 4:
            for x in range(stride):
                a = line[x - ch] if x >= ch else 0
                b = prev[x]; c = prev[x - ch] if x >= ch else 0
                pp = a + b - c; pa, pb, pc = abs(pp - a), abs(pp - b), abs(pp - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else (b if pb <= pc else c))) & 255
        rows.append(bytes(line)); prev = line
    rgb = []
    for row in rows:
        out = bytearray(w * 3)
        for x in range(w):
            o = x * ch; v = row[o:o + ch]
            if ch >= 3:
                out[x * 3:x * 3 + 3] = v[:3]
            elif ch == 1 and plte:
                out[x * 3:x * 3 + 3] = plte[v[0] * 3:v[0] * 3 + 3]
            else:
                out[x * 3:x * 3 + 3] = bytes((v[0], v[0], v[0]))
        rgb.append(bytes(out))
    return w, h, rgb
def strong_mask(w, h, rgb):
    mask = []
    for y in range(h):
        row = bytearray(w)
        r = rgb[y]
        for x in range(w):
            cr, cg, cb = r[x * 3], r[x * 3 + 1], r[x * 3 + 2]
            if cr > 190 and cg < 110 and cb < 110 and cr - cg > 90 and cr - cb > 90:
                row[x] = 1
        mask.append(row)
    return mask
def mask_stats(w, h, mask, x0=0, y0=0, x1=None, y1=None):
    x1 = w if x1 is None else x1; y1 = h if y1 is None else y1
    total = 0
    for y in range(y0, y1):
        total += sum(mask[y][x0:x1])
    return total
def longest_runs(mask, w, h):
    """(max horizontal run, max vertical run) over the whole mask."""
    mh = mv = 0
    for y in range(h):
        run = 0
        for x in range(w):
            run = run + 1 if mask[y][x] else 0
            if run > mh: mh = run
    for x in range(w):
        run = 0
        for y in range(h):
            run = run + 1 if mask[y][x] else 0
            if run > mv: mv = run
    return mh, mv
def thick_beam(w, h, mask):
    """True if some row in the central frame has a strong run >=20 and
    the two rows either side have runs >=12 overlapping it: a thick
    beam, not a thin sight line, a HUD bar or a single-pixel artefact.
    The central window excludes the HUD corner icon and bottom bars,
    which are saturated red in their own right."""
    x0, y0, x1, y1 = w // 10, h // 10, w * 9 // 10, h * 8 // 10
    for y in range(y0 + 1, y1 - 1):
        x = x0
        while x < x1:
            if not mask[y][x]:
                x += 1; continue
            a = x
            while x < x1 and mask[y][x]:
                x += 1
            if x - a >= 20:
                for dy in (-1, 1):
                    # neighbour row must cover at least 12 of this run's span
                    cnt = sum(1 for xx in range(a, x) if mask[y + dy][xx])
                    if cnt < 12:
                        break
                else:
                    return True
    return False
def solid_block(w, h, mask, n=5):
    """True if any n x n window is entirely strong-red (a solid square
    fill, e.g. a dot drawn with G_CC_SHADE leaking into it)."""
    for y in range(h - n + 1):
        for x in range(w - n + 1):
            if all(mask[y + dy][x:x + n] == b"\x01" * n for dy in range(n)):
                return True
    return False
def scene_variance(rgb, w, h):
    # mean absolute deviation from the sampled mean, on a coarse grid:
    # a real scene is far above a blank or flat-colour frame.
    vals = []
    for y in range(0, h, 16):
        for x in range(0, w, 16):
            vals.append(rgb[y][x * 3] + rgb[y][x * 3 + 1] + rgb[y][x * 3 + 2])
    if not vals:
        return 0.0
    mean = sum(vals) / len(vals)
    return sum(abs(v - mean) for v in vals) / len(vals)
def round_blob(w, h, mask):
    """True if some 21x21 window is a dense centre with empty corners:
    the round dot texture, as opposed to a square quad fill or a beam.
    Searches the central 80% of the frame only."""
    n = 21
    for y in range(max(0, h // 10), min(h - n, h * 8 // 10), 3):
        for x in range(max(0, w // 10), min(w - n, w * 8 // 10), 3):
            centre = sum(sum(mask[y + dy][x + 8:x + 13]) for dy in range(8, 13))
            if centre < 20:
                continue
            # corner fill, counted cell by cell (rows are bytearrays)
            corner_cells = 0; corner_total = 0
            for dy, dx in ((0, 0), (0, 16), (16, 0), (16, 16)):
                for yy in range(y + dy, y + dy + 5):
                    for xx in range(x + dx, x + dx + 5):
                        corner_total += 1
                        if mask[yy][xx]: corner_cells += 1
            fill = sum(sum(mask[y + dy][x:x + n]) for dy in range(n)) / float(n * n)
            if 0.30 <= fill <= 0.88 and corner_cells * 2 < corner_total:
                return True
    return False
PY
# no controller may reach a run (see replaytest.sh)
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-offscreen} SDL_GAMECONTROLLER_IGNORE_DEVICES=0x054c/0x0ce6,0x045e/0x028e \
	SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0000/0x0000 SDL_JOYSTICK_HIDAPI=0

status=0
fail() { echo "FAIL $*"; status=1; }
pass() { echo "ok   $*"; }

# the clients walk, turn and fire; the host's own player walks the other way
# (the late taps of fire also ask for a respawn after a death)
cat > "$OUT/client.script" <<'EOF'
60 400 0008 0 0 0 0 0 0
300 360 0 0 0 0 0 0.5 0
420 421 2000 0 0 0 0 0 0
600 900 0008 0 0 0 0 -0.3 0
1000 1001 2000 0 0 0 0 0 0
1150 1151 2000 0 0 0 0 0 0
1200 1500 0008 0 0 0 0 0.2 0
1600 1601 2000 0 0 0 0 0 0
1750 1751 2000 0 0 0 0 0 0
1900 1901 2000 0 0 0 0 0 0
2000 2300 0008 0 0 0 0 -0.2 0
2400 2401 2000 0 0 0 0 0 0
2550 2551 2000 0 0 0 0 0 0
2700 2701 2000 0 0 0 0 0 0
2850 2851 2000 0 0 0 0 0 0
3000 3001 2000 0 0 0 0 0 0
3150 3151 2000 0 0 0 0 0 0
EOF
cat > "$OUT/client2.script" <<'EOF'
60 500 0008 0 0 0 0 0.15 0
700 1000 0008 0 0 0 0 -0.25 0
1300 1700 0008 0 0 0 0 0.3 0
EOF
# laptop: the alt mode button (L) held and fire pressed with it - the
# Laptop Gun's second function while L is down: the throw - turned a little
# first so it flies into the room
cat > "$OUT/laptop.script" <<'EOF'
400 430 0 0 0 0 0 0.4 0
450 499 0020 0 0 0 0 0 0
500 504 2020 0 0 0 0 0 0
505 560 0020 0 0 0 0 0 0
EOF
# sentrylaser: the same throw, once per variant, timed to the
# --net-test-give ticks (300, 5100, 9900): 0x95 at 500, 0x96 at 5600,
# 0x97 at 10400, so each deployment is settled by the probe's next
# 300-tick snap summary (600, 5700, 10500) and replaced only after it.
# The variants are 4800 ticks apart: the probe pauses both games on
# every gdb attach, so its wall time per variant is several times
# the game's tick time, and a 1200-tick window let the next throw
# replace the variant under test mid-aim. The give-to-throw
# gap is 500 ticks, not 200: the give's equip can lag the throw
# input, and a throw fired at a Falcon 2 in the hand does nothing.
# Each throw turns +0.4 first and turns -0.4 back afterwards, so
# every variant is thrown from the same facing and lands in the
# same place: a cumulative turn sent the third throw off a ledge
# into a pit, where its laser never updated.
cat > "$OUT/sentrylaser.script" <<'EOF'
400 430 0 0 0 0 0 0.4 0
450 499 0020 0 0 0 0 0 0
500 504 2020 0 0 0 0 0 0
505 560 0020 0 0 0 0 0 0
600 630 0 0 0 0 0 -0.4 0
5500 5530 0 0 0 0 0 0.4 0
5550 5599 0020 0 0 0 0 0 0
5600 5604 2020 0 0 0 0 0 0
5605 5660 0020 0 0 0 0 0 0
5700 5730 0 0 0 0 0 -0.4 0
10300 10330 0 0 0 0 0 0.4 0
10350 10399 0020 0 0 0 0 0 0
10400 10404 2020 0 0 0 0 0 0
10405 10460 0020 0 0 0 0 0 0
10500 10530 0 0 0 0 0 -0.4 0
EOF
# falcon: stand still holding the given Falcon 2 so its lasersight is
# drawn every frame; no firing, so the sight is the only red in play
# apart from the HUD.
cat > "$OUT/falcon.script" <<'EOF'
60 90 0 0 0 0 0 0.2 0
EOF
# cloak: the alt mode button (L) pressed and let go switches the RC-P120's
# cloak (CONTROLMODE_PC: bgunConsiderToggleGunFunction's own toggle): on,
# off a second later, on until the magazine runs dry (the host switches it
# off), and on once more
cat > "$OUT/cloak.script" <<'EOF'
500 505 0020 0 0 0 0 0 0
600 605 0020 0 0 0 0 0 0
800 805 0020 0 0 0 0 0 0
1300 1305 0020 0 0 0 0 0 0
EOF
# held: the client stands, turned a little, while the host hands it gun
# after gun, and fires each (the Mauler charged first: the alt mode button)
cat > "$OUT/held.script" <<'EOF'
60 90 0 0 0 0 0 0.3 0
500 501 2000 0 0 0 0 0 0
560 561 2000 0 0 0 0 0 0
900 901 2000 0 0 0 0 0 0
960 961 2000 0 0 0 0 0 0
1300 1301 2000 0 0 0 0 0 0
1360 1361 2000 0 0 0 0 0 0
1600 1605 0020 0 0 0 0 0 0
1800 1801 2000 0 0 0 0 0 0
EOF
# mines: from tick 600 every 400: throw (fire), turn away, the alt mode
# button (the detonator), fire 150 ticks after the throw, alt mode back
for k in 0 1 2 3 4; do
	t=$((600 + 400 * k)); d=1.0; [ $((k % 2)) = 1 ] && d=-1.0
	printf '%d %d 2000 0 0 0 0 0 0\n%d %d 0 0 0 0 0 %s 0\n%d %d 0020 0 0 0 0 0 0\n%d %d 2000 0 0 0 0 0 0\n%d %d 0020 0 0 0 0 0 0\n' \
		$t $((t + 1)) $((t + 60)) $((t + 100)) $d $((t + 120)) $((t + 121)) $((t + 150)) $((t + 151)) $((t + 200)) $((t + 201))
done > "$OUT/mines.script"
# slayer: the alt mode button (the fly-by-wire rocket), fire, then the
# mouse right and up while it flies
cat > "$OUT/slayer.script" <<'EOF'
500 501 0020 0 0 0 0 0 0
540 541 2000 0 0 0 0 0 0
560 620 0 0 0 0 0 0.6 0
640 700 0 0 0 0 0 0 -0.4
EOF
cat > "$OUT/shots.script" <<'EOF'
60 300 0008 0 0 0 0 0 0
EOF
cat > "$OUT/host.script" <<'EOF'
60 400 0008 0 0 0 0 0 0
300 360 0 0 0 0 0 -0.5 0
700 701 2000 0 0 0 0 0 0
EOF

INI="[Mod]\nStartArmed=1\n"

game() {
	local label=$1 t=$2; shift 2
	local save=$OUT/save-$label
	rm -rf "$save"; mkdir -p "$save"
	printf '%b' "$INI" > "$save/pd.ini"
	case $label in alarm-*) printf 'GuardsAlerted=1\nAlertedGuards=4\nGuardSpawnSpeed=16\n' >> "$save/pd.ini" ;; esac
	case $label in held-client) printf 'QuickWeaponSwap=1\n' >> "$save/pd.ini" ;; esac
	cd "$BUILD" || exit 2
	exec timeout -k 5 "$t" stdbuf -oL -eL "$BIN" --savedir "$save" --skip-intro --no-sound "$@" > "$OUT/$label.log" 2>&1
}

waitfor() {
	local log=$1 pattern=$2 n=$3
	while [ "$n" -gt 0 ]; do
		grep -q -- "$pattern" "$log" 2>/dev/null && return 0
		sleep 1; n=$((n - 1))
	done
	return 1
}

# the game's pid for a run label (pgrep -x on the binary's name, then its
# own --savedir: pgrep -f would match this script)
gamepid() {
	local label=$1 p
	for p in $(pgrep -x "$(basename "$BIN" | cut -c1-15)"); do
		tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null | grep -q -- "--savedir $OUT/save-$label " && { echo "$p"; return; }
	done
}

# shots LABEL: on the host (the authority), its own player is made
# invincible with the client's; at host tick 900 the client's player's
# place and facing are read (one short stop), the host's own player is put
# there looking the same way, and a sim is moved 220 units in front of it.
# A quarter second later both machines screenshot (host first, then client): the
# two views are from the same spot, the host's sims and the client's
# puppets of them in the frame. Nothing on the client is written by a
# debugger: its shot shows the snapshots as they came.
cat > "$OUT/look.py" <<'PY'
import gdb, math
def f(e): return float(gdb.parse_and_eval(e))
def invincible():
    for i in range(4):
        if int(gdb.parse_and_eval("(long)g_Vars.players[%d]" % i)):
            gdb.execute("set var g_Vars.players[%d]->invincible = 1" % i)
def sims():
    for i in range(int(gdb.parse_and_eval("g_BotCount"))):
        c = "g_MpBotChrPtrs[%d]" % i
        print("SIM %d pos %.0f %.0f %.0f room %d act %d chrflags %#x propflags %#x anim %d" % (i, f(c + "->prop->pos.x"), f(c + "->prop->pos.y"), f(c + "->prop->pos.z"),
              int(gdb.parse_and_eval(c + "->prop->rooms[0]")), int(gdb.parse_and_eval(c + "->actiontype")),
              int(gdb.parse_and_eval(c + "->chrflags")), int(gdb.parse_and_eval(c + "->prop->flags")),
              int(gdb.parse_and_eval(c + "->model->anim->animnum"))))
def where():
    """the client: where its own player stands and looks"""
    pn = int(gdb.parse_and_eval("g_NetLocalSlot"))
    p = "g_Vars.players[%d]" % pn
    rooms = [int(gdb.parse_and_eval("%s->prop->rooms[%d]" % (p, i))) for i in range(8)]
    print("WHERE %f %f %f %f %s" % (f(p + "->prop->pos.x"), f(p + "->prop->pos.y"), f(p + "->prop->pos.z"),
                                     f(p + "->vv_theta"), " ".join(str(r) for r in rooms)))
def stage(x, y, z, th, rooms, ahead):
    """the host: its own player 0 where the client's stands, looking the same
    way, and a sim moved ahead units in front of that spot, facing it"""
    p0 = "g_Vars.players[0]"
    a = math.radians(th)
    fx, fz = -math.sin(a), math.cos(a)
    gdb.execute("call (void)propDeregisterRooms(%s->prop)" % p0)
    for i, r in enumerate(rooms):
        gdb.execute("set var %s->prop->rooms[%d] = %d" % (p0, i, r))
    for fld in ("prop->pos", "bond2.unk10", "bondprevpos"):
        gdb.execute("set var %s->%s.x = %f" % (p0, fld, x)); gdb.execute("set var %s->%s.y = %f" % (p0, fld, y)); gdb.execute("set var %s->%s.z = %f" % (p0, fld, z))
    gdb.execute("call (void)propRegisterRooms(%s->prop)" % p0)
    gdb.execute("set var %s->vv_theta = %f" % (p0, th))
    gdb.execute("set var %s->vv_verta = 0" % p0)
    k = 0
    for i in range(int(gdb.parse_and_eval("g_BotCount"))):
        if int(gdb.parse_and_eval("g_MpBotChrPtrs[%d]->actiontype" % i)) not in (4, 5):
            k = i; break
    gdb.execute("set $c = (struct coord *)malloc(16)")
    gdb.execute("set var $c->x = %f" % (x + fx * ahead)); gdb.execute("set var $c->y = %f" % (y - 30)); gdb.execute("set var $c->z = %f" % (z + fz * ahead))
    ok = int(gdb.parse_and_eval("(int)chrMoveToPos(g_MpBotChrPtrs[%d], $c, %s->prop->rooms, %f, 1)" % (k, p0, (a + math.pi) % (2 * math.pi))))
    print("STAGED host player 0 where the client's player stands (%.0f %.0f %.0f, theta %.1f); sim %d moved %d units in front (%s)"
          % (x, y, z, th, k, ahead, "ok" if ok else "refused"))
PY

shots() {
	local label=$1 hp cp slot
	hp=$(gamepid "$label-host"); cp=$(gamepid "$label-client")
	[ -n "$hp" ] && [ -n "$cp" ] || { echo "     shots: no game pids ('$hp' '$cp')"; return; }
	mkdir -p "$SHOTDIR" "$BUILD/screenshots"
	gdb -p "$hp" -batch -ex "source $OUT/look.py" -ex "python invincible()" >/dev/null 2>&1
	waitfor "$OUT/$label-host.log" "snap slot 1 so far (tick 900)" 120 || return
	local w
	w=$(gdb -p "$cp" -batch -ex "source $OUT/look.py" -ex "python where()" 2>/dev/null | sed -n 's/^WHERE //p')
	[ -n "$w" ] || { echo "     shots: the client's place not read"; return; }
	set -- $w
	gdb -p "$hp" -batch -ex "source $OUT/look.py" -ex "python stage($1, $2, $3, $4, [$5, $6, $7, $8, $9, ${10}, ${11}, ${12}], 220)" 2>/dev/null | grep STAGED | sed "s/^/     $label host: /"
	sleep 0.25
	shot1 "$hp" "$SHOTDIR/$label-host.png"
	shot1 "$cp" "$SHOTDIR/$label-client.png"
	gdb -p "$hp" -batch -ex "source $OUT/look.py" -ex "python sims()" 2>/dev/null | grep "^SIM" > "$OUT/$label-host.sims"
	gdb -p "$cp" -batch -ex "source $OUT/look.py" -ex "python sims()" 2>/dev/null | grep "^SIM" > "$OUT/$label-client.sims"
}

# PROBE_PIDS is set by the sentrylaser/laptop probes to the host and
# client pids: while gdb pauses one side, the other must not run
# ahead in ticks, or its scripted throws land before the host has
# seen the probe's aims. Stop the other process for the attach only.
stop_other() {
	local p
	for p in ${PROBE_PIDS:-}; do [ "$p" != "$1" ] && kill -STOP "$p" 2>/dev/null; done
}
cont_other() {
	local p
	for p in ${PROBE_PIDS:-}; do [ "$p" != "$1" ] && kill -CONT "$p" 2>/dev/null; done
}

# shot1 PID FILE: one screenshot from that game, the new file in
# screenshots/ copied to FILE
shot1() {
	local pid=$1 dest=$2 before f i
	rm -f "$dest"
	before=$(ls "$BUILD/screenshots" 2>/dev/null | sort)
	stop_other "$pid"
	gdb -p "$pid" -batch -ex 'call (void)screenshotRequest()' >/dev/null 2>&1
	# Keep the other process stopped until the screenshot file
	# actually appears: resuming it first let net prediction snap
	# a gdb-staged player back to the scripted position before
	# the staged frame was ever rendered.
	for i in $(seq 50); do
		f=$(comm -13 <(echo "$before") <(ls "$BUILD/screenshots" 2>/dev/null | sort) | head -1)
		if [ -n "$f" ]; then
			sleep 0.3; cp "$BUILD/screenshots/$f" "$dest"
			cont_other "$pid"
			echo "     shot: $dest"; return 0
		fi
		sleep 0.1
	done
	cont_other "$pid"
	echo "     shot: none from $pid"
	return 1
}

# sentrylaser.py: gdb helpers for the sentrylaser probe. The deployed
# sentry is g_ThrownLaptops[i] (the client makes its own copy in the same
# table); its stored laser is g_SentryDeployments[i].laser. aim() freezes
# the turret (ammo 0, no target, goal == current rotation) so the next
# sentryTickLaser() recomputes the beam for exactly that ray, on the host;
# the client then recomputes its own from the replicated xrot/yrot.
cat > "$OUT/sentrylaser.py" <<'PY'
import gdb, math
def invincible():
    for i in range(4):
        if int(gdb.parse_and_eval("(long)g_Vars.players[%d]" % i)):
            gdb.execute("set var g_Vars.players[%d]->invincible = 1" % i)
def f(e): return float(gdb.parse_and_eval(e))
def iv(e): return int(gdb.parse_and_eval(e))
def deployed():
    for i in range(iv("g_MaxThrownLaptops")):
        if iv("(long)g_ThrownLaptops[%d].base.prop" % i):
            return i
    return -1
def aimdir(xrot, yrot):
    return (math.cos(xrot) * math.sin(yrot), math.sin(xrot), math.cos(xrot) * math.cos(yrot))
def sentry_state():
    i = deployed()
    if i < 0:
        print("SENTRY none"); return
    a = "g_ThrownLaptops[%d]" % i
    d = "g_SentryDeployments[%d]" % i
    p = a + ".base.prop"
    print("SENTRY idx %d weapon 0x%x pos %.1f %.1f %.1f xrot %.4f yrot %.4f ammo %d firing %d laser_age %d laser_maxdist %.1f laser_from %.1f %.1f %.1f laser_dir %.4f %.4f %.4f laser_weapon 0x%x hidden 0x%x model 0x%x propflags 0x%x"
          % (i, iv(d + ".weaponnum"), f(p + ".pos.x"), f(p + ".pos.y"), f(p + ".pos.z"),
             f(a + ".xrot"), f(a + ".yrot"), iv(a + ".ammoquantity"), iv(a + ".firing"),
             iv(d + ".laser.age"), f(d + ".laser.maxdist"),
             f(d + ".laser.from.x"), f(d + ".laser.from.y"), f(d + ".laser.from.z"),
             f(d + ".laser.dir.x"), f(d + ".laser.dir.y"), f(d + ".laser.dir.z"),
             iv(d + ".laser.weaponnum"), iv(a + ".base.hidden"), iv("(long)" + a + ".base.model"),
             iv(p + ".flags")))
def aim(yawdeg, pitchdeg):
    i = deployed()
    if i < 0:
        print("AIM none"); return
    a = "g_ThrownLaptops[%d]" % i
    yaw, pitch = math.radians(yawdeg), math.radians(pitchdeg)
    gdb.execute("set var %s.ammoquantity = 0" % a)
    gdb.execute("set var %s.target = (struct prop *)0" % a)
    gdb.execute("set var %s.lastseebond60 = -1" % a)
    gdb.execute("set var %s.lastaimbond60 = -1" % a)
    gdb.execute("set var %s.yzero = %f" % (a, yaw))
    gdb.execute("set var %s.xzero = %f" % (a, pitch))
    gdb.execute("set var %s.yrot = %f" % (a, yaw))
    gdb.execute("set var %s.xrot = %f" % (a, pitch))
    # Freeze the barrel and rotation speeds: the muzzle moves with
    # the barrel spin, and a state read one frame before the shot
    # would otherwise project the beam a dozen pixels off the
    # rendered frame's.
    for fld in ("yspeed", "xspeed", "barrelspeed", "barrelrot"):
        gdb.execute("set var %s.%s = 0" % (a, fld))
    print("AIM idx %d yaw %f pitch %f" % (i, yaw, pitch))
def rearm():
    # Give the firing attempt a known magazine: the turret may have
    # drained its own ammo firing at sims while the probe was
    # attaching, and an empty turret can never show a firing flag.
    i = deployed()
    if i < 0:
        print("REARM none"); return
    gdb.execute("set var g_ThrownLaptops[%d].ammoquantity = 50" % i)
    print("REARM idx %d ammo 50" % i)
def aim_fire(yawdeg):
    # Like aim(), but for firing attempts: set the turret's goal and
    # current rotation without touching ammo or its target, so a
    # sim placed along the new aim can be acquired and shot.
    i = deployed()
    if i < 0:
        print("AIM none"); return
    a = "g_ThrownLaptops[%d]" % i
    yaw = math.radians(yawdeg)
    gdb.execute("set var %s.yzero = %f" % (a, yaw))
    gdb.execute("set var %s.yrot = %f" % (a, yaw))
    print("AIMFIRE idx %d yaw %f" % (i, yaw))
def stage_player(p0):
    i = deployed()
    if i < 0:
        print("STAGED none"); return
    a = "g_ThrownLaptops[%d]" % i
    p = a + ".base.prop"
    x, y, z = f(p + ".pos.x"), f(p + ".pos.y"), f(p + ".pos.z")
    dx, dy, dz = aimdir(f(a + ".xrot"), f(a + ".yrot"))
    px, py, pz = x - dx * 250, y, z - dz * 250
    th = math.degrees(math.atan2(-dx, dz))  # vv_theta is in degrees
    rooms = [iv("%s.rooms[%d]" % (p, k)) for k in range(8)]
    gdb.execute("call (void)propDeregisterRooms(%s->prop)" % p0)
    for k, r in enumerate(rooms):
        gdb.execute("set var %s->prop->rooms[%d] = %d" % (p0, k, r))
    for fld in ("prop->pos", "bond2.unk10", "bondprevpos"):
        gdb.execute("set var %s->%s.x = %f" % (p0, fld, px))
        gdb.execute("set var %s->%s.y = %f" % (p0, fld, py))
        gdb.execute("set var %s->%s.z = %f" % (p0, fld, pz))
    gdb.execute("call (void)propRegisterRooms(%s->prop)" % p0)
    gdb.execute("set var %s->vv_theta = %f" % (p0, th))
    gdb.execute("set var %s->vv_verta = 0" % p0)
    print("STAGED %s at %.0f %.0f %.0f theta %.3f" % (p0, px, py, pz, th))
def stage_host():
    stage_player("g_Vars.players[0]")
def stage_local():
    stage_player("g_Vars.players[%d]" % iv("g_NetLocalSlot"))
def stage_view(p0, p1):
    # p0 where p1 stands, facing as p1 faces: the thrower's spawn area
    # is open floor with the turret in view, where staging behind the
    # turret can put p0 inside the wall it was thrown against.
    rooms = [iv("%s->prop->rooms[%d]" % (p1, k)) for k in range(8)]
    gdb.execute("call (void)propDeregisterRooms(%s->prop)" % p0)
    for k, r in enumerate(rooms):
        gdb.execute("set var %s->prop->rooms[%d] = %d" % (p0, k, r))
    for fld in ("prop->pos", "bond2.unk10", "bondprevpos"):
        for ax in ("x", "y", "z"):
            gdb.execute("set var %s->%s.%s = %f" % (p0, fld, ax, f("%s->%s.%s" % (p1, fld, ax))))
    gdb.execute("call (void)propRegisterRooms(%s->prop)" % p0)
    gdb.execute("set var %s->vv_theta = %f" % (p0, f(p1 + "->vv_theta")))
    gdb.execute("set var %s->vv_verta = %f" % (p0, f(p1 + "->vv_verta")))
    print("VIEW %s at %s theta %.3f" % (p0, p1, f(p1 + "->vv_theta")))
def stage_side(p0, sign, dist=150):
    # Beside the turret, looking at it, sign picks which side. Behind
    # the turret puts the camera in the wall it was thrown against;
    # one of the two sides is open floor. The camera is offset
    # perpendicular to the beam in the xz plane, so the beam runs
    # across the frame instead of along the view: a beam seen along
    # its own line fills the frame and hides its dot, and a camera
    # on the beam line foreshortens it to a point.
    i = deployed()
    if i < 0:
        print("STAGED none"); return
    a = "g_ThrownLaptops[%d]" % i
    p = a + ".base.prop"
    x, y, z = f(p + ".pos.x"), f(p + ".pos.y"), f(p + ".pos.z")
    dx, dy, dz = aimdir(f(a + ".xrot"), f(a + ".yrot"))
    px, py, pz = x - dz * dist * sign, y, z + dx * dist * sign
    th = math.degrees(math.atan2(-(x - px), z - pz))
    rooms = [iv("%s.rooms[%d]" % (p, k)) for k in range(8)]
    gdb.execute("call (void)propDeregisterRooms(%s->prop)" % p0)
    for k, r in enumerate(rooms):
        gdb.execute("set var %s->prop->rooms[%d] = %d" % (p0, k, r))
    for fld in ("prop->pos", "bond2.unk10", "bondprevpos"):
        gdb.execute("set var %s->%s.x = %f" % (p0, fld, px))
        gdb.execute("set var %s->%s.y = %f" % (p0, fld, py))
        gdb.execute("set var %s->%s.z = %f" % (p0, fld, pz))
    gdb.execute("call (void)propRegisterRooms(%s->prop)" % p0)
    gdb.execute("set var %s->vv_theta = %f" % (p0, th))
    gdb.execute("set var %s->vv_verta = 0" % p0)
    print("STAGED %s at %.0f %.0f %.0f theta %.3f" % (p0, px, py, pz, th))
def stage_local_side(sign):
    stage_side("g_Vars.players[%d]" % iv("g_NetLocalSlot"), sign)
def stage_host_side(sign):
    stage_side("g_Vars.players[0]", sign)
def stage_local_side_dist(sign, dist):
    stage_side("g_Vars.players[%d]" % iv("g_NetLocalSlot"), sign, dist)
def stage_host_side_dist(sign, dist):
    stage_side("g_Vars.players[0]", sign, dist)
def stage_side_reaim(p0):
    # Turn the player to face the turret from wherever they have
    # settled since stage_side() put them at turret height: a
    # staging above the floor falls, and the camera must look at
    # the turret from the floor, not from the teleported height.
    i = deployed()
    if i < 0:
        print("STAGED none"); return
    tx, ty, tz = f("g_ThrownLaptops[%d].base.prop.pos.x" % i), f("g_ThrownLaptops[%d].base.prop.pos.y" % i), f("g_ThrownLaptops[%d].base.prop.pos.z" % i)
    px, py, pz = f(p0 + "->prop->pos.x"), f(p0 + "->prop->pos.y"), f(p0 + "->prop->pos.z")
    gdb.execute("set var %s->vv_theta = %f" % (p0, math.degrees(math.atan2(-(tx - px), tz - pz))))
    gdb.execute("set var %s->vv_verta = 0" % p0)
    print("STAGED reaim %s at %.0f %.0f %.0f toward %.0f %.0f %.0f" % (p0, px, py, pz, tx, ty, tz))
def stage_host_side_reaim():
    stage_side_reaim("g_Vars.players[0]")
def stage_local_side_reaim():
    stage_side_reaim("g_Vars.players[%d]" % iv("g_NetLocalSlot"))
def beam_midpoint():
    # The stored beam's midpoint and direction, from the deployment's
    # laser: the camera is placed relative to the beam itself, so both
    # ends frame together whatever the trace length is. The stored
    # beam is used even when age is -1: staging is what makes the
    # laser live again, so requiring age >= 0 here would be circular,
    # and the aim is frozen, so the last stored trace is the new aim's.
    i = deployed()
    if i < 0:
        return None
    d = "g_SentryDeployments[%d]" % i
    md = f(d + ".laser.maxdist")
    if md <= 0.0:
        return None
    fx, fy, fz = f(d + ".laser.from.x"), f(d + ".laser.from.y"), f(d + ".laser.from.z")
    dx, dy, dz = f(d + ".laser.dir.x"), f(d + ".laser.dir.y"), f(d + ".laser.dir.z")
    return ((fx + dx * md / 2.0, fy + dy * md / 2.0, fz + dz * md / 2.0), (dx, dy, dz))
def stage_beam(p0, sign, dist):
    # Beside the beam's midpoint, offset perpendicular to the beam in
    # the xz plane, looking at the midpoint. Staging beside the muzzle
    # instead puts the endpoint of a long beam outside the frame: the
    # endpoint sits atan(maxdist / dist) off the view axis, past the
    # horizontal half-field once maxdist exceeds the camera distance.
    bm = beam_midpoint()
    if not bm:
        print("STAGED none"); return
    mid, dirv = bm
    px, pz = -dirv[2], dirv[0]
    n = math.hypot(px, pz)
    if n < 1e-6:
        px, pz = 1.0, 0.0
    else:
        px, pz = px / n, pz / n
    camx, camy, camz = mid[0] + px * sign * dist, mid[1], mid[2] + pz * sign * dist
    th = math.degrees(math.atan2(-(mid[0] - camx), mid[2] - camz))
    i = deployed()
    rooms = [iv("g_ThrownLaptops[%d].base.prop.rooms[%d]" % (i, k)) for k in range(8)]
    gdb.execute("call (void)propDeregisterRooms(%s->prop)" % p0)
    for k, r in enumerate(rooms):
        gdb.execute("set var %s->prop->rooms[%d] = %d" % (p0, k, r))
    for fld in ("prop->pos", "bond2.unk10", "bondprevpos"):
        gdb.execute("set var %s->%s.x = %f" % (p0, fld, camx))
        gdb.execute("set var %s->%s.y = %f" % (p0, fld, camy))
        gdb.execute("set var %s->%s.z = %f" % (p0, fld, camz))
    gdb.execute("call (void)propRegisterRooms(%s->prop)" % p0)
    gdb.execute("set var %s->vv_theta = %f" % (p0, th))
    gdb.execute("set var %s->vv_verta = 0" % p0)
    print("STAGED %s at %.0f %.0f %.0f theta %.3f" % (p0, camx, camy, camz, th))
def stage_beam_reaim(p0):
    # Turn the player to face the beam's midpoint from wherever they
    # have settled since stage_beam() put them at beam height: a
    # staging above the floor falls, and the camera must look at the
    # beam from the floor, not from the teleported height.
    bm = beam_midpoint()
    if not bm:
        print("STAGED none"); return
    mid = bm[0]
    px, py, pz = f(p0 + "->prop->pos.x"), f(p0 + "->prop->pos.y"), f(p0 + "->prop->pos.z")
    gdb.execute("set var %s->vv_theta = %f" % (p0, math.degrees(math.atan2(-(mid[0] - px), mid[2] - pz))))
    gdb.execute("set var %s->vv_verta = 0" % p0)
    print("STAGED reaim %s at %.0f %.0f %.0f toward %.0f %.0f %.0f" % (p0, px, py, pz, mid[0], mid[1], mid[2]))
def stage_beam_above(p0, sign, dist):
    # Above the beam's midpoint, looking down at it: a side view
    # from beside the beam is usually occluded by the pillars
    # around the platform, and the dot at the endpoint is
    # depth-tested against them. From above, the line to the
    # endpoint is clear, and the camera-facing dot still faces
    # the camera. Shot at once, before the player falls.
    bm = beam_midpoint()
    if not bm:
        print("STAGED none"); return
    mid, dirv = bm
    px, pz = -dirv[2], dirv[0]
    n = math.hypot(px, pz)
    if n < 1e-6:
        px, pz = 1.0, 0.0
    else:
        px, pz = px / n, pz / n
    camx, camy, camz = mid[0] + px * sign * dist, mid[1] + 150.0, mid[2] + pz * sign * dist
    th = math.degrees(math.atan2(-(mid[0] - camx), mid[2] - camz))
    verta = -math.degrees(math.atan2(150.0, dist))
    i = deployed()
    rooms = [iv("g_ThrownLaptops[%d].base.prop.rooms[%d]" % (i, k)) for k in range(8)]
    gdb.execute("call (void)propDeregisterRooms(%s->prop)" % p0)
    for k, r in enumerate(rooms):
        gdb.execute("set var %s->prop->rooms[%d] = %d" % (p0, k, r))
    for fld in ("prop->pos", "bond2.unk10", "bondprevpos"):
        gdb.execute("set var %s->%s.x = %f" % (p0, fld, camx))
        gdb.execute("set var %s->%s.y = %f" % (p0, fld, camy))
        gdb.execute("set var %s->%s.z = %f" % (p0, fld, camz))
    gdb.execute("call (void)propRegisterRooms(%s->prop)" % p0)
    gdb.execute("set var %s->vv_theta = %f" % (p0, th))
    gdb.execute("set var %s->vv_verta = %f" % (p0, verta))
    print("STAGED %s above at %.0f %.0f %.0f theta %.3f verta %.1f" % (p0, camx, camy, camz, th, verta))
def throw_view():
    # Unit xz direction from the throw spot (player 1, whose position
    # the host replicates from the client) to the deployed turret.
    # Sampling picks aims whose beam is roughly perpendicular to it,
    # so the beam crosses the throw-spot camera instead of running
    # along the view and foreshortening to a point.
    i = deployed()
    if i < 0:
        print("VIEWDIR none"); return
    p = "g_ThrownLaptops[%d].base.prop" % i
    dx = f(p + ".pos.x") - f("g_Vars.players[1]->prop->pos.x")
    dz = f(p + ".pos.z") - f("g_Vars.players[1]->prop->pos.z")
    n = math.hypot(dx, dz)
    if n < 1e-6:
        print("VIEWDIR none"); return
    print("VIEWDIR %.4f %.4f" % (dx / n, dz / n))
def throw_cam():
    # Player 1 (the throw spot) and the deployed turret, for the
    # sampling angle test: both beam endpoints must be within
    # 30 degrees of the throw-spot-to-midpoint view.
    i = deployed()
    if i < 0:
        print("THROWCAM none"); return
    p = "g_ThrownLaptops[%d].base.prop" % i
    print("THROWCAM %.1f %.1f %.1f %.1f" % (f("g_Vars.players[1]->prop->pos.x"), f("g_Vars.players[1]->prop->pos.z"),
                                            f(p + ".pos.x"), f(p + ".pos.z")))
def stage_remote_beam(sign, dist):
    # Player 1 on the host: its position is authoritative, so the
    # client follows it through prediction, unlike a local teleport.
    stage_beam("g_Vars.players[1]", sign, dist)
def stage_remote_beam_reaim():
    stage_beam_reaim("g_Vars.players[1]")
def anchor_save():
    # Player 1's spawn, captured once before any staging moves
    # it: remote-beam staging teleports player 1 beside beams
    # (into pits and voids), so its live position is not a
    # stable anchor for later variants. Only a spawned player
    # on a sane floor counts.
    if not iv("(long)g_Vars.players[1]") or not iv("(long)g_Vars.players[1]->prop"):
        print("ANCHOR none"); return
    x, y, z = (f("g_Vars.players[1]->prop->pos.%s" % a) for a in "xyz")
    if y < 0.0:
        print("ANCHOR none"); return
    rooms = ",".join(str(iv("g_Vars.players[1]->prop->rooms[%d]" % k)) for k in range(8))
    print("ANCHOR %.1f %.1f %.1f %s" % (x, y, z, rooms))
def restore_player1(ax, ay, az, rooms_csv):
    # Put player 1 back on its spawn floor: staging for the
    # previous variant left it wherever the last beam staging
    # put it, and the throw-spot camera copies it.
    if not iv("(long)g_Vars.players[1]") or not iv("(long)g_Vars.players[1]->prop"):
        print("RESTORED none"); return
    rooms = [int(r) for r in rooms_csv.split(",")]
    gdb.execute("call (void)propDeregisterRooms(g_Vars.players[1]->prop)")
    for k, r in enumerate(rooms):
        gdb.execute("set var g_Vars.players[1]->prop->rooms[%d] = %d" % (k, r))
    for fld in ("prop->pos", "bond2.unk10", "bondprevpos"):
        gdb.execute("set var g_Vars.players[1]->%s.x = %f" % (fld, ax))
        gdb.execute("set var g_Vars.players[1]->%s.y = %f" % (fld, ay))
        gdb.execute("set var g_Vars.players[1]->%s.z = %f" % (fld, az))
    gdb.execute("call (void)propRegisterRooms(g_Vars.players[1]->prop)")
    print("RESTORED player1 to %.1f %.1f %.1f" % (ax, ay, az))
def turret_bad(ax, ay, az):
    # A throw that lands in a pit or void comes to rest stably
    # there, so a settle wait accepts it: it is bad when the
    # turret rests well below the spawn anchor or far from it.
    i = deployed()
    if i < 0:
        print("BAD 0"); return
    p = "g_ThrownLaptops[%d].base.prop" % i
    tx, ty, tz = f(p + ".pos.x"), f(p + ".pos.y"), f(p + ".pos.z")
    bad = ty < ay - 80.0 or (tx - ax) ** 2 + (tz - az) ** 2 > 700.0 ** 2
    print("BAD %d turret %.1f %.1f %.1f anchor %.1f %.1f %.1f" % (1 if bad else 0, tx, ty, tz, ax, ay, az))
def relocate_to_anchor(ax, ay, az, rooms_csv, offset=0.0, zoffset=0.0):
    # Move the deployed turret onto the spawn anchor's floor,
    # offset by (offset, zoffset): throws land anywhere,
    # including pits and against walls, where no camera can
    # frame the beam and no target can be acquired. Offset 0
    # is always a valid landing.
    i = deployed()
    if i < 0:
        print("RELOCATED none"); return
    a = "g_ThrownLaptops[%d]" % i
    p = a + ".base.prop"
    px, py, pz = ax + offset, ay, az + zoffset
    rooms = [int(r) for r in rooms_csv.split(",")]
    gdb.execute("call (void)propDeregisterRooms(%s)" % p)
    for k, r in enumerate(rooms):
        gdb.execute("set var %s->rooms[%d] = %d" % (p, k, r))
    gdb.execute("set var %s->pos.x = %f" % (p, px))
    gdb.execute("set var %s->pos.y = %f" % (p, py))
    gdb.execute("set var %s->pos.z = %f" % (p, pz))
    gdb.execute("call (void)propRegisterRooms(%s)" % p)
    print("RELOCATED idx %d to %.1f %.1f %.1f (anchor %+g %+g)" % (i, px, py, pz, offset, zoffset))
def stage_host_beam_above(sign, dist):
    stage_beam_above("g_Vars.players[0]", sign, dist)
def stage_host_beam(sign, dist):
    stage_beam("g_Vars.players[0]", sign, dist)
def stage_local_beam(sign, dist):
    stage_beam("g_Vars.players[%d]" % iv("g_NetLocalSlot"), sign, dist)
def stage_host_beam_reaim():
    stage_beam_reaim("g_Vars.players[0]")
def stage_local_beam_reaim():
    stage_beam_reaim("g_Vars.players[%d]" % iv("g_NetLocalSlot"))
def stage_open(p0, dist=250):
    # East of the turret, looking west at it: every throw lands west
    # of the thrower's open floor, so east is the one direction that
    # is never a wall, whatever the beam points at.
    i = deployed()
    if i < 0:
        print("STAGED none"); return
    p = "g_ThrownLaptops[%d].base.prop" % i
    x, y, z = f(p + ".pos.x"), f(p + ".pos.y"), f(p + ".pos.z")
    # The turret sits on a raised platform; east of it the floor is
    # lower, so stand 60 below the turret's base (eye level with it)
    # instead of falling out of view.
    px, py, pz = x + dist, y - 60, z
    th = 90.0  # degrees, like every vv_theta below
    rooms = [iv("%s.rooms[%d]" % (p, k)) for k in range(8)]
    gdb.execute("call (void)propDeregisterRooms(%s->prop)" % p0)
    for k, r in enumerate(rooms):
        gdb.execute("set var %s->prop->rooms[%d] = %d" % (p0, k, r))
    for fld in ("prop->pos", "bond2.unk10", "bondprevpos"):
        gdb.execute("set var %s->%s.x = %f" % (p0, fld, px))
        gdb.execute("set var %s->%s.y = %f" % (p0, fld, py))
        gdb.execute("set var %s->%s.z = %f" % (p0, fld, pz))
    gdb.execute("call (void)propRegisterRooms(%s->prop)" % p0)
    gdb.execute("set var %s->vv_theta = %f" % (p0, th))
    gdb.execute("set var %s->vv_verta = 0" % p0)
    print("STAGED %s at %.0f %.0f %.0f theta %.3f" % (p0, px, py, pz, th))
def stage_host_open(dist=250):
    stage_open("g_Vars.players[0]", dist)
def stage_local_open(dist=250):
    stage_open("g_Vars.players[%d]" % iv("g_NetLocalSlot"), dist)
def stage_remote_open(dist=250):
    # Player 1, on the host: the client's local staging is discarded
    # by net prediction, but a host-side move replicates.
    stage_open("g_Vars.players[1]", dist)
def stage_host_view():
    stage_view("g_Vars.players[0]", "g_Vars.players[1]")
def stage_toward(p0, p1):
    # p0 where p1 stands, but turned to face the turret: the
    # throw-spot copy keeps p1's facing, which turns away from
    # the turret after the throw's turn-back, so the turret is
    # behind a pillar or out of frame even though it is live.
    i = deployed()
    if i < 0:
        print("STAGED none"); return
    p = "g_ThrownLaptops[%d].base.prop" % i
    tx, ty, tz = f(p + ".pos.x"), f(p + ".pos.y"), f(p + ".pos.z")
    rooms = [iv("%s->prop->rooms[%d]" % (p1, k)) for k in range(8)]
    px, py, pz = f(p1 + "->prop->pos.x"), f(p1 + "->prop->pos.y"), f(p1 + "->prop->pos.z")
    th = math.degrees(math.atan2(-(tx - px), tz - pz))
    gdb.execute("call (void)propDeregisterRooms(%s->prop)" % p0)
    for k, r in enumerate(rooms):
        gdb.execute("set var %s->prop->rooms[%d] = %d" % (p0, k, r))
    for fld in ("prop->pos", "bond2.unk10", "bondprevpos"):
        for ax, v in (("x", px), ("y", py), ("z", pz)):
            gdb.execute("set var %s->%s.%s = %f" % (p0, fld, ax, v))
    gdb.execute("call (void)propRegisterRooms(%s->prop)" % p0)
    gdb.execute("set var %s->vv_theta = %f" % (p0, th))
    gdb.execute("set var %s->vv_verta = 0" % p0)
    print("STAGED %s at %.0f %.0f %.0f theta %.3f toward turret" % (p0, px, py, pz, th))
def stage_host_toward():
    stage_toward("g_Vars.players[0]", "g_Vars.players[1]")
def stage_host_toward_self():
    # Turn the host player to face the turret from where it
    # already stands: teleporting it to a staging spot falls
    # (and kills) it, but rotating in place keeps it on safe
    # floor and still puts the turret on screen.
    stage_toward("g_Vars.players[0]", "g_Vars.players[0]")
def stage_local_toward():
    # On the client, the local player's own position is the
    # throw spot: turn it to face the turret instead of
    # teleporting it, which prediction snaps back.
    stage_toward("g_Vars.players[%d]" % iv("g_NetLocalSlot"), "g_Vars.players[%d]" % iv("g_NetLocalSlot"))
def stage_above(p0, height=120):
    # Directly above the turret: for a throw that landed in a pit,
    # every horizontal staging position is inside a pit wall, but
    # the turret is in the lower field of view from above it.
    i = deployed()
    if i < 0:
        print("STAGED none"); return
    p = "g_ThrownLaptops[%d].base.prop" % i
    x, y, z = f(p + ".pos.x"), f(p + ".pos.y"), f(p + ".pos.z")
    rooms = [iv("%s.rooms[%d]" % (p, k)) for k in range(8)]
    gdb.execute("call (void)propDeregisterRooms(%s->prop)" % p0)
    for k, r in enumerate(rooms):
        gdb.execute("set var %s->prop->rooms[%d] = %d" % (p0, k, r))
    for fld in ("prop->pos", "bond2.unk10", "bondprevpos"):
        gdb.execute("set var %s->%s.x = %f" % (p0, fld, x))
        gdb.execute("set var %s->%s.y = %f" % (p0, fld, y + height))
        gdb.execute("set var %s->%s.z = %f" % (p0, fld, z))
    gdb.execute("call (void)propRegisterRooms(%s->prop)" % p0)
    gdb.execute("set var %s->vv_theta = 0" % p0)
    # Look down at the turret below: a horizontal camera 120 units
    # above it sees only sky, so the turret never goes on screen.
    gdb.execute("set var %s->vv_verta = -80.0" % p0)
    print("STAGED %s above %.0f %.0f %.0f" % (p0, x, y + height, z))
def stage_host_above():
    stage_above("g_Vars.players[0]")
def stage_local_above():
    stage_above("g_Vars.players[%d]" % iv("g_NetLocalSlot"))
def cam_pose(slot):
    # The camera state the next frame will render with, for the
    # local player on this machine: the view matrix, the camera
    # position and the perspective the frame is built with. The
    # checker projects the stored beam (from, dir, maxdist) through
    # exactly this matrix, so a screenshot's beam and dot can be
    # compared with the endpoint the tick stored, not just counted.
    p = "g_Vars.players[%d]" % slot
    m = "%s->worldtoscreenmtx" % p
    if not iv("(long)" + m):
        print("CAMPO none"); return
    vals = []
    for i in range(4):
        for j in range(4):
            vals.append("%.6f" % f("%s->m[%d][%d]" % (m, i, j)))
    print("CAMPO pos %.2f %.2f %.2f fovy %.4f aspect %.6f view %d %d %d %d mtx %s"
          % (f(p + "->cam_pos.x"), f(p + "->cam_pos.y"), f(p + "->cam_pos.z"),
             f(p + "->c_perspfovy"), f(p + "->c_perspaspect"),
             iv(p + "->viewwidth"), iv(p + "->viewheight"), iv(p + "->viewleft"), iv(p + "->viewtop"),
             " ".join(vals)))
def cam_pose_host():
    cam_pose(0)
def cam_pose_local():
    cam_pose(iv("g_NetLocalSlot"))
def safety_tick_test():
    # sentryTickLaser() called directly while paused, one condition
    # at a time, each restored before the process resumes. Offscreen
    # is not a hiding condition any more: the tick poses the model
    # itself and must come back age 0. Deactivated, missing node and
    # missing matrix (while onscreen) must go to age -1 and come
    # back to age 0 after restoration. objTickPlayer() cannot be
    # used here: it reallocates model->matrices on every call, so a
    # missing matrix would never reach the laser's own guard.
    i = deployed()
    if i < 0:
        print("SAFETY none"); return
    a = "g_ThrownLaptops[%d]" % i
    p = a + ".base.prop"
    def laser(onscreen=True):
        # A render tick between attaches can clear the onscreen
        # flag; set it (except for the offscreen case itself) so
        # only the condition under test hides the laser.
        if onscreen:
            gdb.execute("set var %s.flags = (%s.flags | 0x02)" % (p, p))
        gdb.execute("call (void)sentryTickLaser(%s)" % p)
        return iv("g_SentryDeployments[%d].laser.age" % i)
    # offscreen
    gdb.execute("set var %s.flags = (%s.flags & ~0x02)" % (p, p))
    print("SAFETY offscreen age %d" % laser(onscreen=False))
    print("SAFETY-RESUME offscreen age %d" % laser())
    # deactivated
    gdb.execute("set var %s.base.flags = (%s.base.flags | 0x10000000)" % (a, a))
    print("SAFETY deactivated age %d" % laser())
    gdb.execute("set var %s.base.flags = (%s.base.flags & ~0x10000000)" % (a, a))
    print("SAFETY-RESUME deactivated age %d" % laser())
    # missing matrix
    saved = iv("(long)%s.base.model->matrices" % a)
    gdb.execute("set var %s.base.model->matrices = (Mtxf *)0" % a)
    print("SAFETY missing-matrix age %d" % laser())
    gdb.execute("set var %s.base.model->matrices = (Mtxf *)%d" % (a, saved))
    print("SAFETY-RESUME missing-matrix age %d" % laser())
    # missing node: hide the three autogun muzzle parts by part
    # number (5, 7, 3) in the definition's partnum table, so
    # modelGetPart() finds none of them; restored before resume.
    defp = iv("(long)%s.base.model->definition" % a)
    parts = iv("(long)%s.base.model->definition->parts" % a)
    nparts = iv("%s.base.model->definition->numparts" % a)
    def partnum(idx):
        return iv("(short)(*(short *)((long)%d + %d * 8 + %d * 2))" % (parts, nparts, idx))
    def set_partnum(idx, val):
        gdb.execute("set *(short *)((long)%d + %d * 8 + %d * 2) = %d" % (parts, nparts, idx, val))
    hidden = []
    for idx in range(nparts):
        v = partnum(idx)
        if v in (5, 7, 3):
            hidden.append((idx, v)); set_partnum(idx, 9999)
    print("SAFETY missing-node age %d (hid %d parts)" % (laser(), len(hidden)))
    for idx, v in hidden:
        set_partnum(idx, v)
    print("SAFETY-RESUME missing-node age %d" % laser())
def relocate_turret(dist):
    # Move the deployed turret dist units back along the opposite of
    # its current aim: it was thrown into a wall, so the wall is
    # behind its current aim and backing up gives the trace a real
    # near wall instead of a muzzle-inside-a-wall ray.
    i = deployed()
    if i < 0:
        print("RELOCATED none"); return
    a = "g_ThrownLaptops[%d]" % i
    p = a + ".base.prop"
    dx, dy, dz = aimdir(f(a + ".xrot"), f(a + ".yrot"))
    for fld in ("pos",):
        gdb.execute("set var %s.%s.x = %f" % (p, fld, f(p + ".pos.x") - dx * dist))
        gdb.execute("set var %s.%s.z = %f" % (p, fld, f(p + ".pos.z") - dz * dist))
    print("RELOCATED idx %d by %.0f to %.1f %.1f %.1f" % (i, dist, f(p + ".pos.x"), f(p + ".pos.y"), f(p + ".pos.z")))
def place_sim(dist):
    i = deployed()
    if i < 0:
        print("PLACEDSIM none"); return
    a = "g_ThrownLaptops[%d]" % i
    p = a + ".base.prop"
    x, y, z = f(p + ".pos.x"), f(p + ".pos.y"), f(p + ".pos.z")
    dx, dy, dz = aimdir(f(a + ".xrot"), f(a + ".yrot"))
    for k in range(iv("g_BotCount")):
        c = "g_MpBotChrPtrs[%d]" % k
        if not iv("(long)" + c + "->prop"):
            continue
        if iv(c + "->actiontype") in (4, 5):
            continue
        gdb.execute("set $c = (struct coord *)malloc(16)")
        gdb.execute("set var $c->x = %f" % (x + dx * dist))
        gdb.execute("set var $c->y = %f" % (y - 30))
        gdb.execute("set var $c->z = %f" % (z + dz * dist))
        ok = iv("(int)chrMoveToPos(%s, $c, %s->prop->rooms, %f, 1)"
                % (c, p, (math.atan2(-dx, dz) + math.pi) % (2 * math.pi)))
        print("PLACEDSIM %d dist %f ok %s" % (k, dist, ok))
        if ok:
            return
    print("PLACEDSIM none")
def place_host_player(dist):
    # Put the host's own player (the autogun's bond target) in
    # front of the turret along its current aim. Placing a sim
    # there does not acquire: a thrown autogun without a team
    # mask targets g_Vars.bond, not the sims.
    i = deployed()
    if i < 0:
        print("PLACEDPLAYER none"); return
    a = "g_ThrownLaptops[%d]" % i
    p = a + ".base.prop"
    x, y, z = f(p + ".pos.x"), f(p + ".pos.y"), f(p + ".pos.z")
    dx, dy, dz = aimdir(f(a + ".xrot"), f(a + ".yrot"))
    p0 = "g_Vars.players[0]"
    px, py, pz = x + dx * dist, y - 30, z + dz * dist
    rooms = [iv("%s.rooms[%d]" % (p, k)) for k in range(8)]
    gdb.execute("call (void)propDeregisterRooms(%s->prop)" % p0)
    for k, r in enumerate(rooms):
        gdb.execute("set var %s->prop->rooms[%d] = %d" % (p0, k, r))
    for fld in ("prop->pos", "bond2.unk10", "bondprevpos"):
        gdb.execute("set var %s->%s.x = %f" % (p0, fld, px))
        gdb.execute("set var %s->%s.y = %f" % (p0, fld, py))
        gdb.execute("set var %s->%s.z = %f" % (p0, fld, pz))
    gdb.execute("call (void)propRegisterRooms(%s->prop)" % p0)
    gdb.execute("set var %s->vv_theta = %f" % (p0, (math.degrees(math.atan2(-dx, dz)) + 180.0) % 360.0))
    gdb.execute("set var %s->vv_verta = 0" % p0)
    print("PLACEDPLAYER dist %f at %.0f %.0f %.0f" % (dist, px, py, pz))
def perim_set():
    i = deployed()
    if i < 0:
        print("PERIM none"); return
    a = "g_ThrownLaptops[%d]" % i
    gdb.execute("set var %s.base.hidden = %d" % (a, iv(a + ".base.hidden") | 0x400000))
    print("PERIM hidden 0x%x" % iv(a + ".base.hidden"))
def perim_clear():
    i = deployed()
    if i < 0:
        return
    a = "g_ThrownLaptops[%d]" % i
    gdb.execute("set var %s.base.hidden = %d" % (a, iv(a + ".base.hidden") & ~0x400000))
def null_model_test():
    # Null the model and tick the prop synchronously, paused: the
    # objTickPlayer guard must set laser age to -1 without ever
    # dereferencing the model, and the model is restored before the
    # process resumes, so no render frame ever sees it null.
    i = deployed()
    if i < 0:
        print("NULLMODEL none"); return
    a = "g_ThrownLaptops[%d]" % i
    saved = iv("(long)" + a + ".base.model")
    gdb.execute("set var %s.base.model = (struct model *)0" % a)
    gdb.execute("call (s32)objTickPlayer(%s.base.prop)" % a)
    print("NULLMODEL saved 0x%x age %d" % (saved, iv("g_SentryDeployments[%d].laser.age" % i)))
    gdb.execute("set var %s.base.model = (struct model *)%d" % (a, saved))
    print("RESTORE 0x%x age %d" % (iv("(long)" + a + ".base.model"), iv("g_SentryDeployments[%d].laser.age" % i)))
PY

sentry_gdb() { # PID python-call sed-expression : filtered stdout
	stop_other "$1"
	gdb -p "$1" -batch -ex "source $OUT/sentrylaser.py" -ex "python $2" 2>/dev/null | sed -n "$3"
	cont_other "$1"
}
sentry_state() { sentry_gdb "$1" 'sentry_state()' 's/^SENTRY //p'; }
sentry_invincible() { stop_other "$1"; gdb -p "$1" -batch -ex "source $OUT/sentrylaser.py" -ex 'python invincible()' >/dev/null 2>&1; cont_other "$1"; }
# sentry_wait_live PID WEAPON: poll until the deployed sentry's stored
# laser is live (laser_age 0) for WEAPON, or give up and print the last
# state seen. A single read after an aim races sentryTickLaser(): the
# laser only recomputes on a full, on-screen tick.
sentry_wait_live() {
	local pid=$1 want=$2 st= tries=0
	# Poll generously: each gdb read pauses the other side, so the
	# first read after staging often still shows the previous tick's
	# age -1. The caller records a failure if no poll comes back live.
	while [ $tries -lt 2 ]; do
		st=$(sentry_state "$pid")
		if printf '%s' "$st" | grep -q "weapon $want " && printf '%s' "$st" | grep -q ' laser_age 0 '; then
			printf '%s' "$st"; return 0
		fi
		sleep 0.1; tries=$((tries + 1))
	done
	printf '%s' "$st"
}
# sentry_wait_aim PID YAWDEG PITCHDEG: poll until the sentry's stored
# xrot/yrot are within 0.15 rad of the aim and its laser is live, so the
# client's replicated aim has actually caught up before a screenshot.
sentry_wait_aim() {
	local pid=$1 yawdeg=$2 pitchdeg=$3 st= tries=0 xrot yrot ok
	while [ $tries -lt 4 ]; do
		st=$(sentry_state "$pid")
		xrot=$(printf '%s' "$st" | sed -n 's/.*xrot \([-0-9.]*\).*/\1/p')
		yrot=$(printf '%s' "$st" | sed -n 's/.*yrot \([-0-9.]*\).*/\1/p')
		if [ -n "$xrot" ] && [ -n "$yrot" ]; then
			ok=$(awk -v x="$xrot" -v y="$yrot" -v yw="$yawdeg" -v pw="$pitchdeg" 'BEGIN{ yw=yw*3.141592653589793/180; pw=pw*3.141592653589793/180; dx=x-pw; while(dx>3.141592653589793) dx-=2*3.141592653589793; while(dx<-3.141592653589793) dx+=2*3.141592653589793; dy=y-yw; while(dy>3.141592653589793) dy-=2*3.141592653589793; while(dy<-3.141592653589793) dy+=2*3.141592653589793; print (dx*dx+dy*dy < 0.15*0.15) ? 1 : 0 }')
			[ "$ok" = 1 ] && case "$st" in *" laser_age 0 "*) printf '%s' "$st"; return 0;; esac
		fi
		sleep 0.1; tries=$((tries + 1))
	done
	printf '%s' "$st"
}
# sentry_wait_trace PID WANT YAWDEG PITCHDEG: poll until the stored
# laser is live for WANT, aimed at YAW/PITCH, with a dir that
# follows the aim (a muzzle embedded in geometry can store a
# flipped, 24-unit trace at age 0) and a wall in range.
sentry_wait_trace() {
	local pid=$1 want=$2 yawdeg=$3 pitchdeg=$4 st= tries=0 d ok
	while [ $tries -lt 2 ]; do
		st=$(sentry_state "$pid")
		d=$(printf '%s' "$st" | sed -n 's/.*laser_dir \([-0-9.]*\) \([-0-9.]*\) \([-0-9.]*\).*/\1 \2 \3/p')
		if [ -n "$d" ]; then ok=$(awk -v d="$d" -v yw="$yawdeg" -v pw="$pitchdeg" 'BEGIN{ n=split(d, a, " "); ry=yw*3.141592653589793/180; rx=pw*3.141592653589793/180; dot=a[1]*cos(rx)*sin(ry)+a[2]*sin(rx)+a[3]*cos(rx)*cos(ry); print (dot > 0.9) ? 1 : 0 }'); else ok=0; fi
		if printf '%s' "$st" | grep -q "weapon $want " && printf '%s' "$st" | grep -q ' laser_age 0 ' && [ "$ok" = 1 ]; then
			printf '%s' "$st"; return 0
		fi
		sleep 0.1; tries=$((tries + 1))
	done
	printf '%s' "$st"
}
sentry_aim() { stop_other "$1"; gdb -p "$1" -batch -ex "source $OUT/sentrylaser.py" -ex "python aim($2, $3)" >/dev/null 2>&1; cont_other "$1"; }
sentry_aim_fire() { stop_other "$1"; gdb -p "$1" -batch -ex "source $OUT/sentrylaser.py" -ex "python aim_fire($2)" >/dev/null 2>&1; cont_other "$1"; }
sentry_stage_host() { sentry_gdb "$1" 'stage_host()' 's/^STAGED //p' >/dev/null; }
sentry_stage_local() { sentry_gdb "$1" 'stage_local()' 's/^STAGED //p' >/dev/null; }
sentry_stage_local_side() { sentry_gdb "$1" "stage_local_side($2)" 's/^STAGED //p' >/dev/null; }
sentry_stage_host_side() { sentry_gdb "$1" "stage_host_side($2)" 's/^STAGED //p' >/dev/null; }
sentry_stage_host_open() { sentry_gdb "$1" "stage_host_open(${2:-250})" 's/^STAGED //p' >/dev/null; }
sentry_stage_local_open() { sentry_gdb "$1" "stage_local_open(${2:-250})" 's/^STAGED //p' >/dev/null; }
sentry_stage_remote_open() { sentry_gdb "$1" "stage_remote_open(${2:-250})" 's/^STAGED //p' >/dev/null; }
sentry_stage_host_view() { sentry_gdb "$1" 'stage_host_view()' 's/^VIEW //p' >/dev/null; }
sentry_stage_host_above() { sentry_gdb "$1" 'stage_host_above()' 's/^STAGED //p' >/dev/null; }
sentry_stage_local_above() { sentry_gdb "$1" 'stage_local_above()' 's/^STAGED //p' >/dev/null; }
sentry_stage_host_toward() { sentry_gdb "$1" 'stage_host_toward()' 's/^STAGED //p' >/dev/null; }
sentry_stage_host_toward_self() { sentry_gdb "$1" 'stage_host_toward_self()' 's/^STAGED //p' >/dev/null; }
sentry_stage_local_toward() { sentry_gdb "$1" 'stage_local_toward()' 's/^STAGED //p' >/dev/null; }
sentry_place_sim() { sentry_gdb "$1" "place_sim($2)" 's/^PLACEDSIM //p' >/dev/null; }
sentry_place_host_player() { sentry_gdb "$1" "place_host_player($2)" 's/^PLACEDPLAYER //p' >/dev/null; }
sentry_relocate() { sentry_gdb "$1" "relocate_turret($2)" 's/^RELOCATED //p' >/dev/null; }
sentry_perim_set() { sentry_gdb "$1" 'perim_set()' 's/^PERIM //p' >/dev/null; }
sentry_perim_clear() { stop_other "$1"; gdb -p "$1" -batch -ex "source $OUT/sentrylaser.py" -ex 'python perim_clear()' >/dev/null 2>&1; cont_other "$1"; }
sentry_null_model_test() { stop_other "$1"; gdb -p "$1" -batch -ex "source $OUT/sentrylaser.py" -ex 'python null_model_test()' 2>/dev/null | grep -E '^(NULLMODEL|RESTORE) '; cont_other "$1"; }
sentry_side_host_dist() { sentry_gdb "$1" "stage_host_side_dist($2, $3)" 's/^STAGED //p' >/dev/null; }
sentry_side_local_dist() { sentry_gdb "$1" "stage_local_side_dist($2, $3)" 's/^STAGED //p' >/dev/null; }
# sentry_stage_settled PID HOST|LOCAL SIGN DIST: side staging, then
# let the player fall to the floor between gdb attaches and re-aim
# at the turret from the settled position, twice.
sentry_stage_settled() {
	local pid=$1 side=$2 sign=$3 dist=$4
	if [ "$side" = host ]; then sentry_side_host_dist "$pid" "$sign" "$dist"; else sentry_side_local_dist "$pid" "$sign" "$dist"; fi
	sleep 0.15
	if [ "$side" = host ]; then sentry_gdb "$pid" 'stage_host_side_reaim()' 's/^STAGED //p' >/dev/null; else sentry_gdb "$pid" 'stage_local_side_reaim()' 's/^STAGED //p' >/dev/null; fi
	sleep 0.15
	if [ "$side" = host ]; then sentry_gdb "$pid" 'stage_host_side_reaim()' 's/^STAGED //p' >/dev/null; else sentry_gdb "$pid" 'stage_local_side_reaim()' 's/^STAGED //p' >/dev/null; fi
}
sentry_stage_host_beam() { sentry_gdb "$1" "stage_host_beam($2, $3)" 's/^STAGED //p'; }
sentry_throw_view() { sentry_gdb "$1" 'throw_view()' 's/^VIEWDIR //p'; }
sentry_throw_cam() { sentry_gdb "$1" 'throw_cam()' 's/^THROWCAM //p'; }
sentry_stage_host_beam_above() { sentry_gdb "$1" "stage_host_beam_above($2, $3)" 's/^STAGED //p'; }
sentry_anchor_save() { sentry_gdb "$1" 'anchor_save()' 's/^ANCHOR //p'; }
sentry_restore_player1() { sentry_gdb "$1" "restore_player1($2, $3, $4, '$5')" 's/^RESTORED //p'; }
sentry_relocate_anchor() { sentry_gdb "$1" "relocate_to_anchor($2, $3, $4, '$5', ${6:-0.0}, ${7:-0.0})" 's/^RELOCATED //p'; }
sentry_turret_bad() { sentry_gdb "$1" "turret_bad($2, $3, $4)" 's/^BAD //p'; }
sentry_stage_local_beam() { sentry_gdb "$1" "stage_local_beam($2, $3)" 's/^STAGED //p'; }
sentry_stage_remote_beam() { sentry_gdb "$1" "stage_remote_beam($2, $3)" 's/^STAGED //p' >/dev/null; }
# sentry_stage_remote_beam_settled HOSTPID SIGN DIST: beam-midpoint
# staging of player 1 on the host, settled as for the host player.
sentry_stage_remote_beam_settled() {
	local pid=$1 sign=$2 dist=$3
	sentry_stage_remote_beam "$pid" "$sign" "$dist"
	# One short settle so the camera pose recorded with the shot
	# is the staged one; re-aim attaches only repeated the same
	# theta from the same spot and cost a probe pause each.
	sleep 0.1
}
# sentry_stage_beam_settled PID HOST|LOCAL SIGN DIST: beam-midpoint
# staging, then let the player fall to the floor between gdb attaches
# and re-aim at the beam's midpoint from the settled position, twice.
sentry_stage_beam_settled() {
	local pid=$1 side=$2 sign=$3 dist=$4
	if [ "$side" = host ]; then sentry_stage_host_beam "$pid" "$sign" "$dist"; else sentry_stage_local_beam "$pid" "$sign" "$dist"; fi
	# One short settle so the camera pose recorded with the shot
	# is the staged one; the player falls only a few units in
	# it, and re-aim attaches only repeated the same theta.
	sleep 0.1
}
# sentry_shot PID FILE WANT AIM SIDE: camera pose and screenshot
# requested in one gdb pause, so the recorded pose is the camera
# the screenshot's frame renders with; the pose is appended as a
# RESULT CAM line for the checker to project the stored beam with.
sentry_shot() {
	local pid=$1 dest=$2 want=$3 aim=$4 side=$5 before f i out
	rm -f "$dest"
	before=$(ls "$BUILD/screenshots" 2>/dev/null | sort)
	stop_other "$pid"
	if [ "$side" = host ]; then pose=cam_pose_host; else pose=cam_pose_local; fi
	out=$(gdb -p "$pid" -batch -ex "source $OUT/sentrylaser.py" -ex "python $pose()" -ex 'call (void)screenshotRequest()' 2>/dev/null)
	case "$out" in
	*CAMPO\ *) printf '%s\n' "$out" | sed -n 's/^CAMPO //p' | sed "1s/^/RESULT CAM $want $aim $side /" >> "$OUT/sentrylaser-results" ;;
	*) echo "     sentry shot: no camera pose from $pid" ;;
	esac
	for i in $(seq 50); do
		f=$(comm -13 <(echo "$before") <(ls "$BUILD/screenshots" 2>/dev/null | sort) | head -1)
		if [ -n "$f" ]; then
			sleep 0.3; cp "$BUILD/screenshots/$f" "$dest"
			cont_other "$pid"
			echo "     shot: $dest"; return 0
		fi
		sleep 0.1
	done
	cont_other "$pid"
	echo "     shot: none from $pid"
	return 1
}
# png_gate FILE STATE WANT AIM SIDE: the probe's own pixel gate,
# before the checker ever sees the image. It projects the stored
# beam (from, dir, maxdist) through the camera pose sentry_shot()
# recorded with this screenshot and requires the projected muzzle
# and endpoint inside the frame, strong red on the centreline and
# at the endpoint, and a dot cap past the endpoint. A staging that
# only made the stored laser live but left the beam out of frame,
# or left the player dead, fails here and the probe restages.
png_gate() {
	python3 - "$OUT/pngred.py" "$OUT/sentrylaser-results" "$1" "$2" "$3" "$4" "$5" <<'PY'
import sys, importlib.util, math, re
_spec = importlib.util.spec_from_file_location("pngred", sys.argv[1]); pngred = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(pngred)
results, path, state, want, aim, side = sys.argv[2:8]
camline = None
for l in open(results).read().splitlines():
    if l.startswith(f"RESULT CAM {want} {aim} {side} "): camline = l
if not camline: sys.exit("gate: no-cam")
m = re.match(r"RESULT CAM \S+ \S+ \S+ pos (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) fovy (-?[\d.]+) aspect (-?[\d.]+) view (-?\d+) (-?\d+) (-?\d+) (-?\d+) mtx (.*)", camline)
if not m: sys.exit("gate: no-cam")
mtx = [float(x) for x in m.group(10).split()]
if len(mtx) != 16: sys.exit("gate: no-state")
sm = re.search(r"laser_maxdist ([\d.]+) laser_from (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) laser_dir (-?[\d.]+) (-?[\d.]+) (-?[\d.]+)", state)
if not sm: sys.exit("gate: decode")
maxdist = float(sm.group(1)); frm = tuple(float(x) for x in sm.group(2, 3, 4)); d = tuple(float(x) for x in sm.group(5, 6, 7))
far = tuple(f + dd * maxdist for f, dd in zip(frm, d))
dec = pngred.decode_png(path)
if not dec: sys.exit("gate: variance")
w, hh, rgb = dec
if pngred.scene_variance(rgb, w, hh) < 5.0: sys.exit("gate: behind")
mask = pngred.strong_mask(w, hh, rgb)
def view_of(pnt):
    return tuple(sum(mtx[i * 4 + k] * pnt[i] for i in range(3)) + mtx[12 + k] for k in range(3))
cot = math.cos(math.radians(float(m.group(4))) / 2) / math.sin(math.radians(float(m.group(4))) / 2)
def project(pnt):
    # View space is right-handed with forward at -z (mtx00016874
    # negates the look vector), so depth is -vz.
    vx, vy, vz = view_of(pnt)
    if vz >= -20.0: return None
    return ((1 + cot * vx / (-vz * float(m.group(5)))) / 2 * w, (1 - cot * vy / -vz) / 2 * hh)
fp, xp = project(frm), project(far)
if not fp or not xp: sys.exit("gate: outside")
if not (20 <= fp[0] < w - 20 and 20 <= fp[1] < hh - 20 and 20 <= xp[0] < w - 20 and 20 <= xp[1] < hh - 20): sys.exit("gate: short")
if math.dist(fp, xp) < 80.0: sys.exit("gate: centreline")
def is_red(px, py):
    ix, iy = int(round(px)), int(round(py))
    return 0 <= ix < w and 0 <= iy < hh and bool(mask[iy][ix])
def near_red(px, py, r=16):
    # The state read and the pose recorded are one frame apart, and
    # the muzzle moves with the turret's animation, so the projected
    # endpoint can sit a few pixels off the rendered beam's end.
    return any(is_red(px + dx, py + dy) for dx in range(-r, r + 1) for dy in range(-r, r + 1))
for frac in (0.2, 0.4, 0.6, 0.8):
    ap = project(tuple(f + dd * maxdist * frac for f, dd in zip(frm, d)))
    if not ap or not near_red(*ap): sys.exit("gate: endpoint")
if not near_red(*xp): sys.exit("gate: dot-radius")
seg = math.dist(fp, xp); bx, by = (xp[0] - fp[0]) / seg, (xp[1] - fp[1]) / seg
right = tuple(mtx[i * 4] for i in range(3)); n = math.sqrt(sum(x * x for x in right)) or 1.0
right = tuple(x / n for x in right)
rp = project(tuple(a + b * 3.0 for a, b in zip(far, right)))
if not rp: sys.exit("gate: dot-cap")
dot_r = math.dist(xp, rp)
# The dot past the beam's end is a translucent halo over the wall,
# not strong red: a loose red tint, not the strong mask, is what
# extends past the endpoint. Allow a 16px gap at the projected
# endpoint (the muzzle animation above), then count the run.
def loose_red(px, py):
    ix, iy = int(round(px)), int(round(py))
    if not (0 <= ix < w and 0 <= iy < hh): return False
    r, g, b = rgb[iy][ix * 3], rgb[iy][ix * 3 + 1], rgb[iy][ix * 3 + 2]
    return r > 80 and r - g > 40 and r - b > 40
past = 0
for t in range(1, 17):
    if loose_red(xp[0] + bx * t, xp[1] + by * t): past = t - 1; break
else:
    sys.exit(1)
while past <= int(dot_r) + 20 and loose_red(xp[0] + bx * (past + 1), xp[1] + by * (past + 1)): past += 1
if not (past >= max(1.0, 0.25 * dot_r) and past <= 1.5 * dot_r + 10): sys.exit(f"gate: past {past} dot_r {dot_r:.1f}")
sys.exit(0)
PY
}

sentry_safety_tick_test() { stop_other "$1"; gdb -p "$1" -batch -ex "source $OUT/sentrylaser.py" -ex 'python safety_tick_test()' 2>/dev/null | grep -E '^SAFETY'; cont_other "$1"; }
# sentry_try_fire PID: the deployed sentry must actually fire.
# The firing flag is transient (one tick of a burst), so a poll
# can miss it while the ammo drains: success is firing==1 or any
# drop in ammoquantity from the first read. Poll its natural
# aim first (sims wander into range on their own), then aim it
# at yaw offsets and place a sim along each aim: one
# destination can land inside a pillar and break the turret's
# sightline, so several offsets are tried.
sentry_try_fire() {
	local pid=$1 st tries base yaw firstammo ammo
	sentry_gdb "$pid" 'rearm()' 's/^REARM //p' >/dev/null
	firstammo=
	fired() {
		case "$1" in *' firing 1 '*) return 0;; esac
		ammo=$(printf '%s' "$1" | sed -n 's/.*ammo \([0-9]*\).*/\1/p')
		[ -n "$firstammo" ] && [ -n "$ammo" ] && [ "$ammo" -lt "$firstammo" ]
	}
	tries=0
	while [ $tries -lt 6 ]; do
		st=$(sentry_state "$pid")
		[ -z "$firstammo" ] && firstammo=$(printf '%s' "$st" | sed -n 's/.*ammo \([0-9]*\).*/\1/p')
		if fired "$st"; then record "firing natural host: ${st:-none}"; return 0; fi
		sleep 0.5; tries=$((tries + 1))
	done
	base=$(printf '%s' "$st" | sed -n 's/.*yrot \([-0-9.]*\).*/\1/p')
	[ -n "$base" ] || base=0.7853
	for off in 0 45 -45; do
		yaw=$(awk -v b="$base" -v o="$off" 'BEGIN{ y = b + o * 3.141592653589793 / 180; printf "%.4f", y * 180 / 3.141592653589793 }')
		sentry_gdb "$pid" 'rearm()' 's/^REARM //p' >/dev/null
		firstammo=50
		sentry_aim_fire "$pid" "$yaw"
		sentry_place_host_player "$pid" 220
		tries=0
		while [ $tries -lt 4 ]; do
			st=$(sentry_state "$pid")
			if fired "$st"; then record "firing yaw $yaw host: ${st:-none}"; return 0; fi
			sleep 0.5; tries=$((tries + 1))
		done
		record "firing yaw $yaw host: not firing (${st:-none})"
	done
	return 1
}
# sentrylaser_probe: runs in the background while the sentrylaser case is
# live. Records RESULT lines in $OUT/sentrylaser-results for the check
# phase; the run itself (host/client exits, logs) is gated by check_run.
# sentry_sample_aims PID WANT: sample traces at 8 yaws from the
# turret's current spot; on success sets minyaw/maxyaw/minmax/maxmax
# (and the throw-framed pair when one spans) and returns 0.
sentry_sample_aims() {
	local hp=$1 want=$2 st yaw sign d dir frm frames perp
	# Sample the host's trace at every 30 degrees, staged
	# side-on: only a live (age 0) read whose dir follows
	# the aim and whose maxdist is a real wall (not the
	# muzzle-inside-a-wall 8 units, not the 10000 cap of
	# an open ray) is a candidate for near/far.
	minyaw=; maxyaw=; minmax=; maxmax=
	# Throw-spot camera, for picking aims whose beam
	# endpoints both fall within 30 degrees of the
	# throw-spot-to-midpoint view (see throw_cam()).
	throwcam=$(sentry_throw_cam "$1")
	pnyaw=; pnmax=; pfyaw=; pfmax=
	for yaw in 0 45 90 135 180 225 270 315; do
		sentry_aim "$1" "$yaw" 0
		sentry_stage_host_toward_self "$1"
		st=$(sentry_wait_live "$1" "$2")
		case "$st" in *"weapon $want "*\ *" laser_age 0 "*) ;; *)
			for sign in 1 -1; do
				sentry_side_host_dist "$1" $sign 250
				st=$(sentry_wait_live "$1" "$2")
				case "$st" in *"weapon $want "*\ *" laser_age 0 "*) break;; esac
			done
			;; esac
		record "sample $want yaw $yaw host: ${st:-none}"
		case "$st" in *"weapon $want "*\ *" laser_age 0 "*) ;; *) continue;; esac
		d=$(printf '%s' "$st" | sed -n 's/.*laser_maxdist \([0-9.]*\).*/\1/p')
		[ -n "$d" ] || continue
		if ! awk -v a="$d" 'BEGIN{exit !(a >= 60 && a <= 700)}'; then continue; fi
		dir=$(printf '%s' "$st" | sed -n 's/.*laser_dir \([-0-9.]*\) \([-0-9.]*\) \([-0-9.]*\).*/\1 \2 \3/p')
		if [ -z "$dir" ] || ! awk -v d="$dir" -v yw="$yaw" 'BEGIN{ n=split(d, a, " "); r=yw*3.141592653589793/180; exit !((a[1]*sin(r) + a[3]*cos(r)) > 0.9) }'; then continue; fi
		if [ -z "$minmax" ] || awk -v a="$d" -v b="$minmax" 'BEGIN{exit !(a < b)}'; then minyaw=$yaw; minmax=$d; fi
		if [ -z "$maxmax" ] || awk -v a="$d" -v b="$maxmax" 'BEGIN{exit !(a > b)}'; then maxyaw=$yaw; maxmax=$d; fi
		# Both endpoints within 30 degrees of the
		# throw-spot-to-midpoint view, so the beam is
		# framed from the throw spot without teleporting.
		if [ -n "$throwcam" ]; then
			frm=$(printf '%s' "$st" | sed -n 's/.*laser_from \([-0-9.]*\) \([-0-9.]*\) \([-0-9.]*\).*/\1 \2 \3/p')
			frames=$(awk -v c="$throwcam" -v f="$frm" -v d="$dir" -v dd="$d" 'BEGIN{
				m=split(c, cam, " "); n=split(f, fr, " "); k=split(d, di, " ");
				mx=(fr[1]+di[1]*dd)/2; mz=(fr[3]+di[3]*dd)/2;
				vx=mx-cam[1]; vz=mz-cam[2]; vl=sqrt(vx*vx+vz*vz);
				c1=((fr[1]-cam[1])*vx+(fr[3]-cam[2])*vz)/(sqrt((fr[1]-cam[1])^2+(fr[3]-cam[2])^2)*vl);
				fx=fr[1]+di[1]*dd; fz=fr[3]+di[3]*dd;
				c2=((fx-cam[1])*vx+(fz-cam[2])*vz)/(sqrt((fx-cam[1])^2+(fz-cam[2])^2)*vl);
				print (c1 > 0.866 && c2 > 0.866) ? 1 : 0 }')
			if [ "$frames" = 1 ] && awk -v dd="$d" 'BEGIN{exit !(dd >= 60 && dd <= 700)}'; then
				if awk -v dd="$d" 'BEGIN{exit !(dd <= 340)}' && { [ -z "$pnmax" ] || awk -v a="$d" -v b="$pnmax" 'BEGIN{exit !(a < b)}'; }; then pnyaw=$yaw; pnmax=$d; fi
				if awk -v dd="$d" 'BEGIN{exit !(dd >= 300)}' && { [ -z "$pfmax" ] || awk -v a="$d" -v b="$pfmax" 'BEGIN{exit !(a > b)}'; }; then pfyaw=$yaw; pfmax=$d; fi
			fi
		fi
	done
	# Prefer the perpendicular pair when it spans near and far;
	# it frames from the throw spot, where no staging can fall.
	if [ -n "$pnyaw" ] && [ -n "$pfyaw" ] && awk -v a="$pfmax" -v b="$pnmax" 'BEGIN{exit !(a >= b + 60 && a >= 1.5 * b)}'; then
		minyaw=$pnyaw; minmax=$pnmax; maxyaw=$pfyaw; maxmax=$pfmax
		record "aims $want throw-framed near yaw $pnyaw maxdist $pnmax far yaw $pfyaw maxdist $pfmax (cam $throwcam)"
	fi
	[ -n "$minyaw" ] && [ -n "$maxyaw" ] || { record "FAIL $want: no usable sampled ray"; return 1; }
	if ! awk -v a="$maxmax" -v b="$minmax" 'BEGIN{exit !(a >= b + 60 && a >= 1.5 * b && b <= 340 && a <= 700)}'; then
		record "FAIL $want: sampled rays do not span near and far (near $minmax far $maxmax)"; return 1
	fi
	record "aims $want near yaw $minyaw maxdist $minmax far yaw $maxyaw maxdist $maxmax"
	return 0
}
sentrylaser_probe() {
	local hp cp tries=0
	# The probe starts as soon as the client is launched, before its
	# process may have exec'd: wait for both pids instead of giving
	# up on a client that is a moment from starting.
	while [ $tries -lt 60 ]; do
		hp=$(gamepid sentrylaser-host); cp=$(gamepid sentrylaser-client)
		[ -n "$hp" ] && [ -n "$cp" ] && break
		sleep 0.5; tries=$((tries + 1))
	done
	[ -n "$hp" ] && [ -n "$cp" ] || { echo "     sentrylaser probe: no game pids ('$hp' '$cp')"; return 1; }
	PROBE_PIDS="$hp $cp"
	: > "$OUT/sentrylaser-results"
	record() { echo "RESULT $*" >> "$OUT/sentrylaser-results"; echo "     sentrylaser probe: $*"; }
	# Staged players must not die under the probe: a dead host player's
	# camera is the death screen and the sentry is off its screen, so its
	# laser never recomputes.
	sentry_invincible "$hp"; sentry_invincible "$cp"
	# Capture player 1's spawn once, before any staging moves
	# it: remote-beam staging teleports player 1 beside beams,
	# so its live position is a pit or void by the next variant.
	ANCHOR=; tries=0
	while [ $tries -lt 60 ]; do
		ANCHOR=$(sentry_anchor_save "$hp")
		case "$ANCHOR" in none|"") ;; *) break;; esac
		sleep 0.5; tries=$((tries + 1))
	done
	[ -n "$ANCHOR" ] && [ "$ANCHOR" != none ] || { record "FAIL anchor: player 1 never spawned on a sane floor"; return 1; }
	ANCHOR_X=$(printf '%s' "$ANCHOR" | cut -d' ' -f1)
	ANCHOR_Y=$(printf '%s' "$ANCHOR" | cut -d' ' -f2)
	ANCHOR_Z=$(printf '%s' "$ANCHOR" | cut -d' ' -f3)
	ANCHOR_ROOMS=$(printf '%s' "$ANCHOR" | cut -d' ' -f4)
	record "anchor player1 spawn $ANCHOR_X $ANCHOR_Y $ANCHOR_Z"
	local want st yaw pitch d cst sign dist camd
	local minyaw maxyaw minmax maxmax nearfar
	for want in 0x95 0x96 0x97; do
		# Poll for the deployment directly: every gdb read freezes
		# both processes, so polling keeps the probe in step with
		# the game's ticks. A waitfor on the host log would let
		# the unthrottled game run past the throw (and past the
		# next variant) before the first poll, and the deployment
		# loop then waits for a weapon that is already gone.
		st=; tries=0
		# 900 tries: each gdb attach freezes both games, so the
		# game advances only a few ticks per try and the next
		# variant's throw is 3600 ticks away.
		while [ $tries -lt 900 ]; do
			st=$(sentry_state "$hp")
			case "$st" in *"weapon $want "*) break;; esac
			# A later variant already deployed: this one was
			# replaced while the probe was working, stop
			# polling and fail it instead of waiting out
			# the limit on a deployment that is gone.
			case "$st" in *"weapon 0x96 "*|*"weapon 0x97 "*) break;; esac
			sleep 0.15; tries=$((tries + 1))
		done
		case "$st" in *"weapon $want "*) ;; *) record "FAIL $want: no $want deployment (last: ${st:-none})"; continue;; esac
		# Players may not have spawned when the probe first made
		# them invincible: staged players die (and their shots
		# are the death screen) if it never landed.
		sentry_invincible "$hp"; sentry_invincible "$cp"
		# The previous variant's staging left player 1 wherever
		# its last beam staging put it; put it back on spawn so
		# the throw-spot camera and badness checks start sane.
		sentry_restore_player1 "$hp" "$ANCHOR_X" "$ANCHOR_Y" "$ANCHOR_Z" "$ANCHOR_ROOMS"
		# Wait for the throw to land: the deployment poll breaks
		# as soon as the weapon is set, which is while the
		# turret is still in flight, and a relocate then is
		# overwritten by the flight.
		prevpos=; settles=0
		while [ $settles -lt 10 ]; do
			st=$(sentry_state "$hp")
			pos=$(printf '%s' "$st" | sed -n 's/.*pos \([-0-9.]*\) \([-0-9.]*\) \([-0-9.]*\) .*/\1 \2 \3/p')
			[ -n "$pos" ] && [ "$pos" = "$prevpos" ] && break
			prevpos=$pos; sleep 0.4; settles=$((settles + 1))
		done
		# A pit or void landing is stable too: relocate a bad
		# landing onto the anchor floor before firing.
		case "$(sentry_turret_bad "$hp" "$ANCHOR_X" "$ANCHOR_Y" "$ANCHOR_Z")" in 1*) sentry_relocate_anchor "$hp" "$ANCHOR_X" "$ANCHOR_Y" "$ANCHOR_Z" "$ANCHOR_ROOMS" 0.0 0.0;; esac
		# Every variant must actually fire before aim() zeroes
		# its ammo: a sim in front of its natural aim, polled
		# until the stored firing flag is seen.
		firedok=
		if sentry_try_fire "$hp"; then
			record "firing $want: host fired"; firedok=1
		fi
		# Sample from the thrown spot first; only if no
		# usable near/far pair is found there, relocate to
		# open floor beside the throw spot and resample.
		# Throws land in pits and against walls, where no
		# camera can frame the beam and no target can be
		# acquired, and the throw is not deterministic
		# under the probe's gdb pauses.
		# Try the landing, then the anchor floor and east
		# and west of it: an east offset can be through a
		# wall when the anchor stands in a corridor, so
		# the anchor itself goes first.
		spotok=
		for reloc in "current" "0.0 0.0" "100.0 0.0" "-100.0 0.0"; do
			if [ "$reloc" != current ]; then
				sentry_relocate_anchor "$hp" "$ANCHOR_X" "$ANCHOR_Y" "$ANCHOR_Z" "$ANCHOR_ROOMS" $reloc
				[ -z "$firedok" ] && { if sentry_try_fire "$hp"; then record "firing $want: host fired"; firedok=1; fi; }
			fi
			if sentry_sample_aims "$hp" "$want"; then spotok=1; break; fi
		done
		[ -n "$spotok" ] || { [ -z "$firedok" ] && record "FAIL $want: never fired at a sim in front of it"; record "FAIL $want: no usable sampled ray from any spot"; continue; }
		[ -z "$firedok" ] && record "FAIL $want: never fired at a sim in front of it"
		for aimname in near far open; do
			case $aimname in
			near) yaw=$minyaw; pitch=0; nearfar=$minmax ;;
			far) yaw=$maxyaw; pitch=0; nearfar=$maxmax ;;
			# Upward: a negative pitch is stored as xrot near
			# 2*pi, which the autogun record clamps to +127
			# half degrees, so the client would aim up instead.
			# Steepen until the ray meets a wall in range.
			open) yaw=$maxyaw; pitch=15; nearfar=$maxmax ;;
			esac
			# Host and client: frame the whole stored beam from
			# beside its midpoint, shot only when the stored
			# laser is live AND the PNG itself carries the beam
			# at the projected endpoint, so a live-but-occluded
			# staging cannot pass. A pitch is tried only until
			# one yields a live trace in range (60-900 units):
			# an open ray that hits nothing stores the 10000
			# cap, whose midpoint is not a camera position.
			shotok=; cshotok=; host_pitch=$pitch; st=; cst=
			# Open tries pitched rays first, then the horizontal
			# ray: pitching up can miss every wall in this stage
			# and store the 10000 cap.
			if [ "$aimname" = open ]; then pitches="15 30 0"; else pitches="$pitch"; fi
			for pitch in $pitches; do
				host_pitch=$pitch
				sentry_aim "$hp" "$yaw" "$pitch"
				# First, the throw spot: player 0 copied onto
				# player 1's safe floor, turned toward the
				# turret. No fall, no prediction snap, and
				# the pose is fresh after the settle sleep.
				sentry_stage_host_view "$hp"
				sentry_stage_host_toward_self "$hp"
				sleep 0.3
				st=$(sentry_wait_trace "$hp" "$want" "$yaw" "$pitch")
				if [ -n "$st" ] && sentry_shot "$hp" "$SHOTDIR/sentrylaser-$want-$aimname-host.png" "$want" "$aimname" host && png_gate "$SHOTDIR/sentrylaser-$want-$aimname-host.png" "$st" "$want" "$aimname" host; then
					shotok=1; break
				fi
				sentry_stage_host_toward_self "$hp"
				st=$(sentry_wait_trace "$hp" "$want" "$yaw" "$pitch")
				case "$st" in *" laser_age 0 "*) ;; *)
					sentry_stage_host_view "$hp"
					st=$(sentry_wait_trace "$hp" "$want" "$yaw" "$pitch")
					case "$st" in *" laser_age 0 "*) ;; *) sentry_stage_host_above "$hp"; st=$(sentry_wait_trace "$hp" "$want" "$yaw" "$pitch");; esac
				esac
				# Beam staging runs even when no staging above made
				# the laser live: beam_midpoint() frames the last
				# stored trace, and the turret goes live once the
				# camera is beside the beam. Fall back to the
				# sampled trace length for the camera distance.
				d=$(printf '%s' "$st" | sed -n 's/.*laser_maxdist \([0-9.]*\).*/\1/p')
				case "$st" in *" laser_age 0 "*) ;; *) d=${d:-$nearfar};; esac
				awk -v d="$d" 'BEGIN{exit !(d >= 60 && d <= 900)}' || continue
				camd=$(awk -v d="$d" 'BEGIN{ c = int(2.2 * d + 200); if (c < 200) c = 200; if (c > 900) c = 900; print c }')
				for sign in 1 -1; do
					for dist in "$camd" $((camd > 600 ? 900 : camd * 3 / 2)) $((camd * 2 / 3)); do
						sentry_stage_beam_settled "$hp" host $sign "$dist"
						if sentry_shot "$hp" "$SHOTDIR/sentrylaser-$want-$aimname-host.png" "$want" "$aimname" host && png_gate "$SHOTDIR/sentrylaser-$want-$aimname-host.png" "$st" "$want" "$aimname" host; then
							shotok=1; break 2
						fi
						echo "     sentrylaser probe: $want $aimname host staging sign $sign dist $dist live but no beam in PNG, restaging"
					done
				done
				[ -n "$shotok" ] && break
			done
			[ -n "$shotok" ] || record "FAIL $want $aimname: no host staging produced a beam PNG"
			# Client: the same midpoint framing for its own
			# local player (a host-side move is corrected by
			# net prediction before the client ticks the
			# turret on screen), polling for a live laser
			# whose aim caught up with the host's.
			pitch=$host_pitch
			cst=$(sentry_wait_aim "$cp" "$yaw" "$pitch")
			d=$(printf '%s' "$cst" | sed -n 's/.*laser_maxdist \([0-9.]*\).*/\1/p')
			if [ -n "$d" ] && awk -v d="$d" 'BEGIN{exit !(d >= 60 && d <= 900)}'; then
				camd=$(awk -v d="$d" 'BEGIN{ c = int(2.2 * d + 200); if (c < 200) c = 200; if (c > 900) c = 900; print c }')
				for sign in 1 -1; do
					for dist in "$camd" $((camd > 600 ? 900 : camd * 3 / 2)) $((camd * 2 / 3)); do
						sentry_stage_beam_settled "$cp" client $sign "$dist"
						cst=$(sentry_wait_aim "$cp" "$yaw" "$pitch")
						case "$cst" in *" laser_age 0 "*) ;; *) continue;; esac
						if sentry_shot "$cp" "$SHOTDIR/sentrylaser-$want-$aimname-client.png" "$want" "$aimname" client && png_gate "$SHOTDIR/sentrylaser-$want-$aimname-client.png" "$cst" "$want" "$aimname" client; then
							cshotok=1; break 2
						fi
						echo "     sentrylaser probe: $want $aimname client staging sign $sign dist $dist live but no beam in PNG, restaging"
					done
				done
			fi
			# Remote framing: stage player 1 on the host, whose
			# position is authoritative, so the client's
			# prediction follows it instead of snapping a local
			# teleport back to the throw spot.
			if [ -z "$cshotok" ]; then
				d=$(printf '%s' "$cst" | sed -n 's/.*laser_maxdist \([0-9.]*\).*/\1/p')
				if [ -n "$d" ] && awk -v d="$d" 'BEGIN{exit !(d >= 60 && d <= 900)}'; then
					camd=$(awk -v d="$d" 'BEGIN{ c = int(2.2 * d + 200); if (c < 200) c = 200; if (c > 900) c = 900; print c }')
					for sign in 1 -1; do
						for dist in "$camd" $((camd * 2 / 3)); do
							sentry_stage_remote_beam_settled "$hp" $sign "$dist"
							cst=$(sentry_wait_aim "$cp" "$yaw" "$pitch")
							case "$cst" in *" laser_age 0 "*) ;; *) continue;; esac
							if sentry_shot "$cp" "$SHOTDIR/sentrylaser-$want-$aimname-client.png" "$want" "$aimname" client && png_gate "$SHOTDIR/sentrylaser-$want-$aimname-client.png" "$cst" "$want" "$aimname" client; then
								cshotok=1; break 2
							fi
							echo "     sentrylaser probe: $want $aimname client remote staging sign $sign dist $dist live but no beam in PNG, restaging"
						done
					done
				fi
			fi
			if [ -z "$cshotok" ]; then
				sentry_stage_local_toward "$cp"
				cst=$(sentry_wait_aim "$cp" "$yaw" "$pitch")
				case "$cst" in *" laser_age 0 "*) if sentry_shot "$cp" "$SHOTDIR/sentrylaser-$want-$aimname-client.png" "$want" "$aimname" client && png_gate "$SHOTDIR/sentrylaser-$want-$aimname-client.png" "$cst" "$want" "$aimname" client; then cshotok=1; fi;; esac
			fi
			[ -n "$cshotok" ] || record "FAIL $want $aimname: no client staging produced a beam PNG"
			case "$cst" in *" laser_age 0 "*) ;; *) record "FAIL $want $aimname: client aim did not catch up live";; esac
			if ! printf '%s' "${st:-}" | grep -q "weapon $want " || ! printf '%s' "${cst:-}" | grep -q "weapon $want "; then
				record "FAIL $want $aimname: host/client weapons out of step (host ${st:-none} client ${cst:-none})"
			fi
			record "$want $aimname yaw $yaw pitch $pitch host: ${st:-none}"
			record "$want $aimname yaw $yaw pitch $pitch client: ${cst:-none}"
		done
	done
	# Last deployment, whichever variant it is: running the safety
	# tests on a previous variant would pass them for the wrong
	# sentry, and the final variant is the one still deployed here.
	st=$(sentry_state "$hp")
	case "$st" in *"weapon 0x95 "*|*"weapon 0x96 "*|*"weapon 0x97 "*) ;; *) record "FAIL: safety tests skipped, no sentry deployment (last: ${st:-none})"; return 1;; esac
	safetywant=$(printf '%s' "$st" | sed -n 's/.*weapon \(0x[0-9a-f]*\) .*/\1/p')
	for sign in 1 -1; do sentry_stage_settled "$hp" host $sign 250; st=$(sentry_wait_live "$hp" "$safetywant"); case "$st" in *" laser_age 0 "*) break;; esac; done
	case "$st" in *" laser_age 0 "*) ;; *) sentry_stage_host_view "$hp"; st=$(sentry_wait_live "$hp" "$safetywant");; esac
	sentry_perim_set "$hp"
	st=$(sentry_wait_live "$hp" "$safetywant")
	case "$st" in *" laser_age 0 "*) ;; *) record "FAIL $safetywant: perimeter test laser not live (last: ${st:-none})";; esac
	record "perim host: ${st:-none}"
	sentry_perim_clear "$hp"
	# The null-model guard, ticked synchronously while paused (see
	# null_model_test()): no render frame ever sees a null model.
	local nullout
	nullout=$(sentry_null_model_test "$hp")
	[ -n "$nullout" ] || record "FAIL $safetywant: null-model probe produced no output"
	while IFS= read -r line; do
		[ -n "$line" ] && record "$line"
	done <<EOF
$nullout
EOF
	# Offscreen, deactivated, missing-node and missing-matrix, each
	# ticked synchronously while paused and restored before resume.
	local safetyout
	safetyout=$(sentry_safety_tick_test "$hp")
	[ -n "$safetyout" ] || record "FAIL $safetywant: safety tick probe produced no output"
	while IFS= read -r line; do
		[ -n "$line" ] && record "$line"
	done <<EOF
$safetyout
EOF
	sentry_stage_settled "$hp" host 1 250
	for sign in 1 -1; do sentry_stage_settled "$hp" host $sign 250; st=$(sentry_wait_live "$hp" "$safetywant"); case "$st" in *" laser_age 0 "*) break;; esac; done
	case "$st" in *" laser_age 0 "*) ;; *) sentry_stage_host_view "$hp"; st=$(sentry_wait_live "$hp" "$safetywant");; esac
	record "restored host: ${st:-none}"
	case "$st" in *" laser_age 0 "*) ;; *) record "FAIL $safetywant: laser did not resume after safety tests (last: ${st:-none})";; esac
	# Any FAIL recorded above fails the probe, and run() records that
	# exit code for the check phase instead of ignoring it.
	if grep -q '^RESULT FAIL' "$OUT/sentrylaser-results"; then return 1; fi
	return 0
}

# laptop_probe: the original Laptop Gun is a stock autogun (variant
# laser == 0), so its deployment must never get a laser, and it must
# actually fire. Places a sim in front of it until firing is seen.
laptop_probe() {
	local hp cp
	hp=$(gamepid laptop-host); cp=$(gamepid laptop-client)
	[ -n "$hp" ] && [ -n "$cp" ] || { echo "     laptop probe: no game pids ('$hp' '$cp')"; return 1; }
	PROBE_PIDS="$hp $cp"
	: > "$OUT/laptop-results"
	record() { echo "RESULT $*" >> "$OUT/laptop-results"; echo "     laptop probe: $*"; }
	sentry_invincible "$hp"; sentry_invincible "$cp"
	local st tries
	# Poll for the deployment directly, as in sentrylaser_probe: a
	# log waitfor lets the unthrottled game run past the throw.
	st=; tries=0
	while [ $tries -lt 60 ]; do
		st=$(sentry_state "$hp")
		case "$st" in *"weapon 0xe "*) break;; esac
		sleep 0.2; tries=$((tries + 1))
	done
	case "$st" in *"weapon 0xe "*) ;; *) record "FAIL laptop: no 0x0e deployment (last: ${st:-none})"; return 1;; esac
	record "laptop weapon: ${st:-none}"
	case "$st" in *" laser_age -1 "*) ;; *) record "FAIL laptop: stock deployment has a laser";; esac
	for dist in 300 200; do
		placed=$(sentry_gdb "$hp" "place_sim($dist)" 's/^PLACEDSIM //p')
		record "laptop place_sim dist $dist: ${placed:-none}"
		# Poll, do not take one read: the turret has to notice the sim,
		# turn to it and reach its first shot.
		tries=0
		while [ $tries -lt 20 ]; do
			st=$(sentry_state "$hp")
			case "$st" in *' firing 1 '*) record "laptop firing dist $dist host: ${st:-none}"; break;; esac
			sleep 0.5; tries=$((tries + 1))
		done
		case "$st" in *' firing 1 '*) break;; esac
	done
	case "$st" in *' firing 1 '*) ;; *) record "FAIL laptop: deployed Laptop Gun never fired";; esac
	if grep -q '^RESULT FAIL' "$OUT/laptop-results"; then return 1; fi
	return 0
}

# falcon.py / falcon_probe: the client's player holds the Falcon 2,
# whose lasersight draws from the held gun. Wait for the weapon in a
# hand, then screenshot the client.
cat > "$OUT/falcon.py" <<'PY'
import gdb
def iv(e): return int(gdb.parse_and_eval(e))
def falcon_state():
    if not int(gdb.parse_and_eval("(long)g_Vars.currentplayer")):
        print("FALCON none"); return
    h = [iv("g_Vars.currentplayer->hands[%d].gset.weaponnum" % k) for k in range(2)]
    print("FALCON hand0 0x%x hand1 0x%x" % (h[0], h[1]))
PY
falcon_probe() {
	local hp cp
	hp=$(gamepid falcon-host); cp=$(gamepid falcon-client)
	[ -n "$hp" ] && [ -n "$cp" ] || { echo "     falcon probe: no game pids ('$hp' '$cp')"; return 1; }
	PROBE_PIDS="$hp $cp"
	: > "$OUT/falcon-results"
	record() { echo "RESULT $*" >> "$OUT/falcon-results"; echo "     falcon probe: $*"; }
	# Poll for the weapon directly: a log waitfor lets the
	# unthrottled game run past the give before the first poll.
	local st tries=0
	while [ $tries -lt 60 ]; do
		st=$(gdb -p "$cp" -batch -ex "source $OUT/falcon.py" -ex 'python falcon_state()' 2>/dev/null | sed -n 's/^FALCON //p')
		if printf '%s' "$st" | grep -qE 'hand[01] 0x2( |$)' ; then break; fi
		sleep 0.2; tries=$((tries + 1))
	done
	record "falcon weapon: ${st:-none}"
	if ! printf '%s' "$st" | grep -qE 'hand[01] 0x2( |$)'; then
		record "FAIL falcon: client never held the Falcon 2"
	fi
	# Let the equip animation finish: the lasersight only updates
	# from a settled hand, so a shot at the first hand read shows
	# no gun and no sight.
	sleep 2
	shot1 "$cp" "$SHOTDIR/falcon-client.png" || record "FAIL falcon: client screenshot failed"
	[ -s "$SHOTDIR/falcon-client.png" ] || record "FAIL falcon: no falcon-client.png"
	if grep -q '^RESULT FAIL' "$OUT/falcon-results"; then return 1; fi
	return 0
}

# turret.py / run_turret: a stock mission turret is a setup autogun,
# never a thrown laptop. Maian SOS (0x09) has one.
run_turret() {
	cat > "$OUT/turret.py" <<'PY'
import gdb
def iv(e): return int(gdb.parse_and_eval(e))
def f(e): return float(gdb.parse_and_eval(e))
def count_autoguns():
    base = iv("(long)&g_ThrownLaptops[0]") if iv("(long)g_ThrownLaptops") else 0
    sz = iv("sizeof(struct autogunobj)"); maxn = iv("g_MaxThrownLaptops")
    found = 0
    for i in range(iv("g_Vars.maxprops")):
        p = "g_Vars.props[%d]" % i
        if not iv("(long)" + p) or iv(p + ".type") != 1:
            continue
        if iv(p + ".obj.type") != 13:
            continue
        objptr = iv("(long)" + p + ".obj")
        inarray = 1 if base and base <= objptr < base + maxn * sz else 0
        found += 1
        print("AUTOGUN %d pos %.1f %.1f %.1f flags 0x%x thrown %d inthrownarray %d" % (i, f(p+".pos.x"), f(p+".pos.y"), f(p+".pos.z"), iv(p+".flags"), 1 if iv(p+".flags") & 0x80000 else 0, inarray))
    print("AUTOGUN COUNT %d" % found)
def stage_stock():
    import math
    base = iv("(long)&g_ThrownLaptops[0]") if iv("(long)g_ThrownLaptops") else 0
    sz = iv("sizeof(struct autogunobj)"); maxn = iv("g_MaxThrownLaptops")
    for i in range(iv("g_Vars.maxprops")):
        p = "g_Vars.props[%d]" % i
        if not iv("(long)" + p) or iv(p + ".type") != 1 or iv(p + ".obj.type") != 13:
            continue
        objptr = iv("(long)" + p + ".obj")
        if base and base <= objptr < base + maxn * sz:
            continue
        if iv(p + ".flags") & 0x80000:
            continue
        x, y, z = f(p + ".pos.x"), f(p + ".pos.y"), f(p + ".pos.z")
        xr, yr = f("((struct autogunobj *)%s.obj)->xrot" % p), f("((struct autogunobj *)%s.obj)->yrot" % p)
        dx, dy, dz = math.cos(xr) * math.sin(yr), math.sin(xr), math.cos(xr) * math.cos(yr)
        px, pz = x - dx * 60, z - dz * 60
        th = math.atan2(-dx, dz)
        rooms = [iv("%s.rooms[%d]" % (p, k)) for k in range(8)]
        q = "g_Vars.currentplayer"
        gdb.execute("call (void)propDeregisterRooms(%s->prop)" % q)
        for k, r in enumerate(rooms):
            gdb.execute("set var %s->prop->rooms[%d] = %d" % (q, k, r))
        for fld in ("prop->pos", "bond2.unk10", "bondprevpos"):
            gdb.execute("set var %s->%s.x = %f" % (q, fld, px))
            gdb.execute("set var %s->%s.y = %f" % (q, fld, y - 30))
            gdb.execute("set var %s->%s.z = %f" % (q, fld, pz))
        gdb.execute("call (void)propRegisterRooms(%s->prop)" % q)
        gdb.execute("set var %s->vv_theta = %f" % (q, th))
        gdb.execute("set var %s->vv_verta = 0" % q)
        print("TURRETSTAGED idx %d autogun %.1f %.1f %.1f player %.1f %.1f %.1f theta %.4f readback %.1f %.1f %.1f theta %.4f" % (i, x, y, z, px, y - 30, pz, th, f(q + "->prop->pos.x"), f(q + "->prop->pos.y"), f(q + "->prop->pos.z"), f(q + "->vv_theta")))
        return
    print("TURRETSTAGED none")
PY
	game turret 120 --boot-stage 0x09 --exit-frame 6000 &
	local gp=$!
	waitfor "$OUT/turret.log" "chrs with a prop at frame 300" 60 \
		|| { echo "FAIL turret: stage 0x09 did not load"; kill -TERM $gp 2>/dev/null; wait $gp 2>/dev/null; return 1; }
	local realpid
	realpid=$(gamepid turret)
	[ -n "$realpid" ] || { echo "FAIL turret: no game pid"; kill -TERM $gp 2>/dev/null; wait $gp 2>/dev/null; return 1; }
	gdb -p "$realpid" -batch -ex "source $OUT/turret.py" -ex "python count_autoguns()" 2>/dev/null | grep '^AUTOGUN' > "$OUT/turret-autoguns.txt"
	mkdir -p "$SHOTDIR"; rm -f "$SHOTDIR/turret.png"
	# Stage and screenshot in one gdb session: staging then
	# screenshoting separately lets the staged player fall or
	# drift out of the frame before the shot.
	before=$(ls "$BUILD/screenshots" 2>/dev/null | sort)
	gdb -p "$realpid" -batch -ex "source $OUT/turret.py" -ex "python stage_stock()" -ex 'call (void)screenshotRequest()' 2>/dev/null | grep '^TURRETSTAGED' > "$OUT/turret-staged.txt"
	for i in $(seq 50); do
		f=$(comm -13 <(echo "$before") <(ls "$BUILD/screenshots" 2>/dev/null | sort) | head -1)
		[ -n "$f" ] && { sleep 0.3; cp "$BUILD/screenshots/$f" "$SHOTDIR/turret.png"; echo "     shot: $SHOTDIR/turret.png"; break; }
		sleep 0.1
		[ "$i" = 50 ] && echo "FAIL turret: screenshot failed"
	done
	kill -TERM $gp 2>/dev/null; wait $gp 2>/dev/null
	[ -s "$OUT/turret-autoguns.txt" ] || echo "FAIL turret: no autogun probe output"
	[ -s "$OUT/turret-staged.txt" ] || echo "FAIL turret: no staging output"
	grep -q '^TURRETSTAGED idx ' "$OUT/turret-staged.txt" 2>/dev/null || echo "FAIL turret: no stock turret staged"
	[ -s "$SHOTDIR/turret.png" ] || echo "FAIL turret: no turret.png"
}

# run LABEL PORT STAGE SIMS NCLIENTS FRAMES [ARGS...]
run() {
	local label=$1 port=$2 stage=$3 sims=$4 nclients=$5 frames=$6; shift 6
	# the host runs on past the clients' end (the shots run stops the client
	# under gdb now and then, and it must not find the host gone)
	local extra=100 cscript=client.script
	[ "$label" = shots ] && { extra=1500; cscript=shots.script; }
	# The probe pauses one side at a time, so the client can lag the
	# host by hundreds of ticks by the end of the case. The host
	# quitting first makes the client exit 3 ("host has quit"), so
	# give it far more than the lag the probe can create.
	[ "$label" = sentrylaser ] && extra=2400
	local hostt=240 clientt=230
	# The sentrylaser probe pauses both games on every gdb attach,
	# so wall time runs well past the 9000-frame run; the stock
	# timeouts killed the games mid-probe.
	[ "$label" = sentrylaser ] && { hostt=1200; clientt=1180; }
	[ "$label" = falcon ] && extra=600
	[ "$label" = laptop ] && extra=600 && cscript=laptop.script
	[ "$label" = cloak ] && cscript=cloak.script
	[ "$label" = held ] && cscript=held.script
	[ "$label" = mines ] && cscript=mines.script
	[ "$label" = slayer ] && cscript=slayer.script
	[ "$label" = sentrylaser ] && cscript=sentrylaser.script
	[ "$label" = falcon ] && cscript=falcon.script
	# Stale screenshots from an earlier run must never stand in for this
	# run's shots: the check phase requires the probe to have recorded
	# every aim, and these deletions keep a skipped shot a missing file.
	if [ "$label" = sentrylaser ]; then mkdir -p "$SHOTDIR"; rm -f "$SHOTDIR"/sentrylaser-*.png; fi
	if [ "$label" = falcon ]; then mkdir -p "$SHOTDIR"; rm -f "$SHOTDIR/falcon-client.png"; fi
	local probe_pid= pe=
	game "$label-host" "$hostt" --moddir "$MODDIR" --host "$port" --net-test-host "$nclients" --net-test-stage "$stage" \
		--net-test-sims "$sims" --endless --rng-seed 1 --mp-weapons 1,4,7,9,10,1 \
		--net-test-input "$OUT/host.script" --net-snap-dump "$OUT/$label-host.dump" \
		--net-snap-dump-ticks "200,$frames" --exit-frame $((frames + extra)) "$@" &
	local host=$!
	waitfor "$OUT/$label-host.log" "net: hosting on UDP port" 60 || { echo "FAIL: $label host did not start"; kill -TERM $host; exit 2; }
	game "$label-client" "$clientt" --moddir "$MODDIR" --connect "127.0.0.1:$port" --net-test-join \
		--net-test-input "$OUT/$cscript" --net-puppet-trace "$OUT/$label-client.trace,5" --net-event-log "$OUT/$label-client.events" \
		--exit-frame "$frames" "$@" &
	local client=$!
	local client2=
	if [ "$nclients" -ge 2 ]; then
		waitfor "$OUT/$label-client.log" "net: accepted by" 60
		game "$label-client2" 230 --moddir "$MODDIR" --connect "127.0.0.1:$port" --net-test-join \
			--net-test-input "$OUT/client2.script" --net-puppet-trace "$OUT/$label-client2.trace,5" --net-event-log "$OUT/$label-client2.events" \
			--exit-frame "$frames" "$@" &
		client2=$!
	fi
	if [ "$label" = shots ]; then
		waitfor "$OUT/$label-host.log" "snap slot 1 so far (tick 300)" 150 && shots "$label"
	fi
	if [ "$label" = sentrylaser ]; then
		sentrylaser_probe & probe_pid=$!
	fi
	if [ "$label" = laptop ]; then
		laptop_probe & probe_pid=$!
	fi
	if [ "$label" = falcon ]; then
		falcon_probe & probe_pid=$!
	fi
	wait "$client"; echo "$label: client exit $?"
	[ -n "$client2" ] && { wait "$client2"; echo "$label: client2 exit $?"; }
	wait "$host"; echo "$label: host exit $?"
	if [ -n "$probe_pid" ]; then
		wait "$probe_pid"; pe=$?
		echo "$label: probe exit $pe"
		echo "$pe" > "$OUT/$label-probe-exit"
	else
		echo 0 > "$OUT/$label-probe-exit"
	fi
}

# compare LABEL CLIENTLABEL SLOT POSBOUND: the trace against the host's dump
compare() {
	python3 - "$OUT/$1-host.dump" "$OUT/$2.trace" "$1/$2" "$3" "$4" "$5" <<'PY'
import math, sys, bisect
hpath, tpath, label, slot, posbound, mode = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), float(sys.argv[5]), sys.argv[6]
TAU = 2 * math.pi
# the host: per id, its state at each snapshot it built for this slot
H = {}
for line in open(hpath):
    p = line.split()
    if p[0] != 'H' or int(p[2]) != slot: continue
    tick, eid = int(p[1]), int(p[4])
    H.setdefault(eid, []).append((tick, int(p[5]), int(p[6]), int(p[7]), [float(x) for x in p[8:11]], float(p[11]),
                                   int(p[12]), float(p[14]), int(p[19]), int(p[20]), int(p[21])))
for v in H.values(): v.sort()
HT = {e: [s[0] for s in v] for e, v in H.items()}
hostticks = sorted({s[0] for v in H.values() for s in v})
def at(eid, rt):
    """the host's two states around rt for eid (None if it was not offered on both)"""
    rt -= 0.00006   # the trace's rounding: a tick printed whole may be just short of it
    v = H.get(eid)
    if not v: return None
    i = bisect.bisect_right(HT[eid], rt) - 1
    if i < 0: return None
    a = v[i]
    if a[0] == rt or i + 1 >= len(v): return (a, a, 0.0)
    b = v[i + 1]
    # a gap in what was offered (out of scope, or a new generation)
    j = bisect.bisect_right(hostticks, a[0])
    if j < len(hostticks) and hostticks[j] != b[0] or a[1] != b[1]: return None
    return (a, b, (rt - a[0]) / (b[0] - a[0]))
def angd(x, y):
    d = math.fmod(x - y, TAU)
    if d > math.pi: d -= TAU
    if d < -math.pi: d += TAU
    return abs(d)
P = []; O = []; D = []; T = []; R = []; L = []
for line in open(tpath):
    p = line.split()
    if p[0] == 'P':
        P.append((int(p[1]), float(p[2]), int(p[3]), int(p[4]), [float(x) for x in p[5:8]], float(p[8]), int(p[9]), int(p[11]), int(p[12])))
        R.append((int(p[12]), int(p[13])))
    elif p[0] == 'O':
        O.append((int(p[1]), float(p[2]), int(p[3]), int(p[4])))
        if int(p[4]) == 6 and int(p[9]) == 13: L.append((int(p[1]), float(p[2]), int(p[3]), [float(x) for x in p[5:8]]))
        R.append((int(p[8]), int(p[10])))
    elif p[0] == 'D': D.append((int(p[1]), float(p[2]), int(p[3]), float(p[4])))
    elif p[0] == 'T': T.append((int(p[1]), float(p[2])))
if not T or not H:
    print(f"FAIL {label}: nothing to compare (trace ticks {len(T)}, host ids {len(H)})"); sys.exit(1)
lo, hi = hostticks[0], hostticks[-1]
bad = []; poserr = []; yawerr = []; animok = animn = 0; byk = {}
for (ct, rt, eid, kind, pos, yaw, anim, act, hidden) in P:
    if rt < lo or rt > hi: continue
    r = at(eid, rt)
    if not r: continue
    a, b, t = r
    if a[3] not in (1, 2) or b[3] not in (1, 2): continue   # deferred or excluded: stale by design
    if a[8] != b[8]: continue                                 # a teleport between: a step
    if a[9] & 0x40 or b[9] & 0x40: continue                   # hidden on the host
    hp = [a[4][k] + (b[4][k] - a[4][k]) * t for k in range(3)]
    e = math.dist(hp, pos)
    d = math.fmod(b[5] - a[5], TAU)
    if d > math.pi: d -= TAU
    if d < -math.pi: d += TAU
    ye = angd(a[5] + d * t, yaw)
    poserr.append(e); yawerr.append(ye)
    byk[kind] = byk.get(kind, 0) + 1
    animn += 1
    if anim in (a[6], b[6]): animok += 1
    elif len(bad) < 400: bad.append(f"client tick {ct} rt {rt:.2f} id {eid}: anim {anim}, host {a[6]}/{b[6]}")
    if e > posbound * 4 and len(bad) < 400: bad.append(f"client tick {ct} rt {rt:.2f} id {eid} kind {kind}: pos {pos} host {['%.2f' % x for x in hp]} err {e:.2f}")
if animn < 200:
    print(f"FAIL {label}: only {animn} puppet poses compared"); sys.exit(1)
poserr.sort(); yawerr.sort()
q = lambda xs, f: xs[min(len(xs) - 1, int(len(xs) * f))]
p95, pmax, y95 = q(poserr, 0.95), poserr[-1], q(yawerr, 0.95)
ok = p95 <= posbound and y95 <= 0.05 and animok >= 0.98 * animn
print(f"     {label}: {animn} puppet poses compared on {len(T)} traced ticks ({', '.join(f'{v} kind {k}' for k, v in sorted(byk.items()))}): "
      f"position error median {q(poserr, .5):.3f} p95 {p95:.3f} max {pmax:.2f} units; yaw p95 {y95:.4f} rad; anim the host's {animok}/{animn}")
if not ok:
    for x in bad[:10]: print("     " + x)
    print(f"FAIL {label}: puppet poses off the host's (bound p95 {posbound} units, yaw 0.05 rad, anim 98%)"); sys.exit(1)
print(f"ok   {label}: puppets posed as the host had them at the client's render tick")
# rooms: a puppet with none is never drawn (the bg room flood starts from the rooms a prop has)
shown = [r for h, r in R if not h]
noroom = sum(1 for r in shown if r <= 0)
if not shown or noroom > 0.01 * len(shown):
    print(f"FAIL {label}: {noroom} of {len(shown)} shown puppet poses in no room"); sys.exit(1)
print(f"ok   {label}: {len(shown) - noroom} of {len(shown)} shown puppet poses (chrs and objects) in a room")
status = 0
# setup objects the host never moved stand where the host has them, to the
# trace's print: the record's place is the wire's (eighths of a unit), and
# put there a table's collision moved, and a client's walk along it stopped
# where the host's slid on (F3 20261012-123411)
still = {}
for eid, v in H.items():
    if v and v[0][10] == 1 and v[0][2] == 2 and all(s[4] == v[0][4] and s[1] == v[0][1] for s in v):
        still[eid] = v[0][4]
OP = [line.split() for line in open(tpath) if line.startswith('O ')]
offs = []
for p in OP:
    eid = int(p[3])
    if eid in still and int(p[4]) == 1 and p[8] == '0':
        offs.append((max(abs(float(p[5 + k]) - still[eid][k]) for k in range(3)), eid))
if offs:
    worst = max(offs)
    nbad = len({e for d, e in offs if d > 0.002})
    if nbad:
        print(f"FAIL {label}: {nbad} of {len({e for d, e in offs})} setup objects the host never moved stand elsewhere here (worst {worst[0]:.4f} units, id {worst[1]})"); status = 1
    else:
        print(f"ok   {label}: {len({e for d, e in offs})} setup objects the host never moved stand where the host has them ({len(offs)} poses, worst {worst[0]:.4f} units)")
if mode in ('full', 'lossy'):
    # sims' deaths and respawns: the host's life bits against the client's actions
    hdeath = []; hresp = []
    for eid, v in H.items():
        if not v or v[0][10] != 2: continue
        for x, y in zip(v, v[1:]):
            if y[1] != x[1]: continue
            if (x[9] & 3) == 0 and (y[9] & 3): hdeath.append((eid, y[0]))
            if (x[9] & 3) and (y[9] & 3) == 0: hresp.append((eid, y[0]))
    C = {}
    for (ct, rt, eid, kind, pos, yaw, anim, act, hidden) in P:
        if kind == 2: C.setdefault(eid, []).append((rt, act))
    def seen(eid, tick, want):
        return any(abs(rt - tick) < 40 and want(act) for rt, act in C.get(eid, []))
    cut = T[-1][1] - 60
    hd = [x for x in hdeath if lo + 20 < x[1] < cut]; hr = [x for x in hresp if lo + 20 < x[1] < cut]
    md = sum(1 for e, t in hd if seen(e, t, lambda a: a in (4, 5)))
    mr = sum(1 for e, t in hr if seen(e, t, lambda a: a == 25))
    if hd and hr and md >= 0.9 * len(hd) and mr >= 0.9 * len(hr):
        print(f"ok   {label}: sim deaths {md}/{len(hd)} and respawns {mr}/{len(hr)} on the host shown on the client")
    else:
        print(f"FAIL {label}: sim deaths {md}/{len(hd)}, respawns {mr}/{len(hr)} shown"); status = 1
    # dropped weapons: offered by the host (kind 5) <-> made on the client
    life = {}
    for eid, v in H.items():
        for s in v:
            if s[10] == 5 and s[3] in (1, 2): life.setdefault((eid, s[1]), []).append(s[0])
    CO = {}
    for (ct, rt, eid, kind) in O:
        if kind == 5: CO.setdefault(eid, []).append(rt)
    shown = gone = considered = 0
    for (eid, gen), ticks in life.items():
        a, b = min(ticks), max(ticks)
        if b - a < 30 or a < lo + 20 or b > cut: continue
        considered += 1
        rts = CO.get(eid, [])
        if any(a + 10 <= rt <= b - 10 for rt in rts): shown += 1
        nxt = [t for (e, g), tk in life.items() if e == eid and min(tk) > b for t in tk]
        after = [rt for rt in rts if b + 15 <= rt <= min(nxt + [b + 60]) - 5]
        if not after: gone += 1
    if considered and shown >= 0.9 * considered and gone >= 0.9 * considered:
        print(f"ok   {label}: {considered} dropped weapons the host offered: {shown} shown on the client while offered, {gone} gone after")
    else:
        print(f"FAIL {label}: dropped weapons: {considered} offered, {shown} shown, {gone} gone after"); status = 1
if mode == 'laptop':
    # the thrown laptop: an autogun DYNOBJ (kind 6) on the host, made here
    # and posed where the host had it, in flight and once it stood
    hl = sorted({eid for eid, v in H.items() if any(s[10] == 6 for s in v)})
    errs = []; far = []
    for (ct, rt, eid, pos) in L:
        r = at(eid, rt)
        if not r: continue
        a, b, t = r
        if a[10] != 6 or a[3] not in (1, 2) or b[3] not in (1, 2): continue
        hp = [a[4][k] + (b[4][k] - a[4][k]) * t for k in range(3)]
        e = math.dist(hp, pos); errs.append(e)
        if e > 8 and len(far) < 5: far.append(f"client tick {ct} rt {rt:.2f} id {eid}: {['%.1f' % x for x in pos]} host {['%.1f' % x for x in hp]}")
    errs.sort()
    moved = max((math.dist(L[0][3], x[3]) for x in L), default=0)
    if hl and len(errs) >= 20 and q(errs, 0.95) <= 4 and moved > 20:
        print(f"ok   {label}: the host's thrown laptop (id {', '.join(map(str, hl))}) made here: {len(L)} traced poses, {len(errs)} compared, error median {q(errs, .5):.2f} p95 {q(errs, .95):.2f} max {errs[-1]:.2f} units, flew {moved:.0f} units")
    else:
        for x in far: print("     " + x)
        print(f"FAIL {label}: thrown laptop: host ids {hl or 'none'}, client poses {len(L)}, compared {len(errs)}, p95 {q(errs, .95) if errs else -1:.2f}, flew {moved:.0f}"); status = 1
if mode == 'doors':
    errs = []; moved = set()
    for (ct, rt, eid, frac) in D:
        r = at(eid, rt)
        if not r: continue
        a, b, t = r
        if a[3] not in (1, 2) or b[3] not in (1, 2): continue
        hf = a[7] + (b[7] - a[7]) * t
        errs.append(abs(hf - frac))
        if 0.01 < frac < 0.99: moved.add(eid)
    errs.sort()
    if len(errs) >= 100 and moved and q(errs, 0.99) < 0.02:
        print(f"ok   {label}: {len(errs)} door states compared, {len(moved)} doors seen moving, frac error p99 {q(errs, .99):.4f} max {errs[-1]:.4f}")
    else:
        print(f"FAIL {label}: doors: {len(errs)} compared, {len(moved)} moving, p99 {q(errs, .99) if errs else -1:.4f}"); status = 1
if mode == 'player':
    # every other machine's player (the host's and the other client's) is a
    # puppet here, and each walked
    pl = {}
    for (ct, rt, eid, kind, pos, yaw, anim, act, hidden) in P:
        if kind == 3: pl.setdefault(eid, []).append(pos)
    spans = {e: max(math.dist(v[0], x) for x in v) for e, v in pl.items()}
    if len(pl) >= 2 and all(len(v) > 100 for v in pl.values()) and all(s > 300 for s in spans.values()):
        print(f"ok   {label}: {len(pl)} other machines' players are puppets here, each walked: " + ", ".join(f"id {e} {len(pl[e])} poses, {spans[e]:.0f} units" for e in pl))
    else:
        print(f"FAIL {label}: player puppets {', '.join(f'id {e} poses {len(v)} span {spans[e]:.0f}' for e, v in pl.items()) or 'none'}"); status = 1
sys.exit(status)
PY
}

check_run() {
	local label=$1; shift
	local H=$OUT/$label-host.log c
	grep -q "renderD128: Permission denied" "$OUT/$label"-*.log && fail "$label: a run fell back to llvmpipe"
	for c in "$@"; do
		local C=$OUT/$label-$c.log x
		x=$(grep -o "$label: $c exit [0-9]*" "$OUT/run.log" | awk '{print $4}')
		if grep -qE "FATAL|Segmentation|Aborted" "$C"; then
			fail "$label: $c crashed"; grep -A12 "FATAL" "$C" | head -14 | sed 's/^/     /'
		elif [ "$x" = 0 ]; then
			pass "$label: $c ran to the end (exit 0)"
		else
			fail "$label: $c exit '$x'"
		fi
		grep "net: puppets " "$C" | tail -1 | sed "s/^.*net: /     $label $c: /"
		grep "net: local block .*; deaths" "$C" | tail -1 | sed "s/^.*net: /     $label $c: /"
		# this machine's own player: every respawn the host counted was made
		# here too (the last may still be in flight at the end)
		local hr lr ld
		hr=$(grep "net: snap client " "$C" | tail -1 | sed -n 's/.*; respawns \([0-9]*\), teleports.*/\1/p')
		ld=$(grep "net: local block .*; deaths" "$C" | tail -1 | sed -n 's/.*; deaths \([0-9]*\),.*/\1/p')
		lr=$(grep "net: local block .*; deaths" "$C" | tail -1 | sed -n 's/.*, respawns \([0-9]*\), inventory.*/\1/p')
		if [ -n "$hr" ] && [ -n "$lr" ] && [ "$lr" -ge $((hr > 0 ? hr - 1 : 0)) ] && [ "$lr" -le "$hr" ]; then
			pass "$label: $c's own player: $ld death(s) from the host's block, $lr of the host's $hr respawn(s) made here"
		else
			fail "$label: $c's own player: deaths '${ld:-?}', respawns here '${lr:-?}', the host's '${hr:-?}'"
		fi
	done
	grep -qE "FATAL|Segmentation" "$H" && fail "$label: the host crashed"
}

{
	i=0
	for c in $CASES; do
		case $c in
		skedar) run skedar $((PORT + i)) 0x32 8 1 3400 ;;
		lossy)  run lossy $((PORT + i)) 0x32 8 1 2400 --net-sim 5,60 ;;
		doors)  run doors $((PORT + i)) 0x3b 8 1 2400 ;;
		two)    run two $((PORT + i)) 0x32 4 2 2000 ;;
		shots)  run shots $((PORT + i)) 0x32 8 1 1300 ;;
		alarm)  run alarm $((PORT + i)) 0x17 0 1 2400 --chr-trace ;;
		laptop) run laptop $((PORT + i)) 0x32 2 1 2400 --net-test-give 300,0x0e --net-test-invincible-pad 1 ;;
		cloak)  run cloak $((PORT + i)) 0x32 0 2 1800 --net-test-give 300,0x0d --net-test-trace 30 ;;
		mines)  run mines $((PORT + i)) 0x32 0 2 2500 --net-test-give 300,0x22 --net-test-invincible-pad 1 ;;
		slayer) run slayer $((PORT + i)) 0x32 0 1 1300 --net-test-give 300,0x19 --net-test-trace 20 ;;
		held)   run held $((PORT + i)) 0x47 0 2 2000 --net-test-give 300,0x0d/700,0x24/1100,0x07/1500,0x06 --net-test-trace 30 ;;
		sentrylaser) run sentrylaser $((PORT + i)) 0x32 2 1 11500 --net-test-give 300,0x95/5100,0x96/9900,0x97 --net-test-invincible --net-test-trace 30 --fixed-fps 30 ;;
		turret) run_turret ;;
		falcon) run falcon $((PORT + i)) 0x32 0 1 1200 --net-test-give 300,0x02 --net-test-trace 30 ;;
		esac
		i=$((i + 1))
	done
} 2>&1 | tee "$OUT/run.log"

for c in $CASES; do
	case $c in
	skedar) check_run skedar client; compare skedar skedar-client 1 0.5 full || status=1 ;;
	lossy)  check_run lossy client; compare lossy lossy-client 1 6 lossy || status=1 ;;
	doors)  check_run doors client; compare doors doors-client 1 0.5 doors || status=1 ;;
	two)    check_run two client client2
	        s1=$(sed -n 's/.*into slot \([0-9]*\).*/\1/p' "$OUT/two-client.log" | head -1)
	        s2=$(sed -n 's/.*into slot \([0-9]*\).*/\1/p' "$OUT/two-client2.log" | head -1)
	        compare two two-client "${s1:-1}" 0.5 player || status=1
	        compare two two-client2 "${s2:-2}" 0.5 player || status=1 ;;
	alarm)  check_run alarm client
	        hs=$(grep -c "alarm: guard body" "$OUT/alarm-host.log")
	        cs=$(grep -c "alarm: guard body" "$OUT/alarm-client.log")
	        cb=$(grep "net: puppets " "$OUT/alarm-client.log" | tail -1 | sed -n 's/.*Guards Alerted! guards \([0-9]*\)).*/\1/p')
	        if [ "$hs" -ge 2 ] && [ "$cs" = 0 ] && [ "${cb:-0}" -ge 2 ]; then
	        	pass "alarm: the host spawned $hs guard(s), the client none of its own, and made $cb of the host's"
	        else
	        	fail "alarm: host spawns $hs, client's own spawns $cs (want 0), host's guards made on the client '${cb:-?}' (want 2 or more)"
	        fi ;;
	cloak)  check_run cloak client client2
	        python3 - "$OUT/cloak-host.log" "$OUT/cloak-client.log" "$OUT/cloak-client2.log" <<'PY' || status=1
import re, sys
def trace(path):
    t = {}
    for l in open(path):
        m = re.search(r"net: trace tick (\d+) player 1 .* ammo (\d+) .* devices (\S+) cloaked (-?\d+)", l)
        if m: t[int(m.group(1))] = (int(m.group(2)), int(m.group(3), 16) & 0x80 != 0, int(m.group(4)))
    return t
H, C, C2 = (trace(x) for x in sys.argv[1:4])
ticks = sorted(k for k in H if k >= 450 and k in C and k in C2)
bad = []
def near(d, k, f, want):
    # the same as the host's at this sample, or at the one before or after
    # (the client's ticks lead the host's commands; the third machine draws
    # the host's a render delay late)
    return any(f(d[j]) == want for j in (k - 30, k, k + 30) if j in d)
ons = sum(1 for a, b in zip(ticks, ticks[1:]) if not H[a][1] and H[b][1])
offs = sum(1 for a, b in zip(ticks, ticks[1:]) if H[a][1] and not H[b][1])
dry = any(H[a][1] and not H[b][1] and H[b][0] == 0 for a, b in zip(ticks, ticks[1:]))
for k in ticks:
    if not near(C, k, lambda x: x[1], H[k][1]): bad.append(f"tick {k}: the client's cloak switch {C[k][1]}, the host's {H[k][1]}")
    if not near(C, k, lambda x: x[2], H[k][2]): bad.append(f"tick {k}: the client's own player cloaked {C[k][2]}, the host's {H[k][2]}")
    if not near(C2, k, lambda x: x[2], H[k][2]): bad.append(f"tick {k}: the third machine's puppet cloaked {C2[k][2]}, the host's {H[k][2]}")
    if H[k][2] and not any(j in C and abs(C[j][0] - H[k][0]) <= 12 for j in (k - 30, k, k + 30)):
        bad.append(f"tick {k}: cloaked, the client's magazine {C[k][0]}, the host's {H[k][0]}")
print(f"     cloak: {len(ticks)} samples; on the host the cloak came on {ons} times and went off {offs} ({'once at an empty magazine' if dry else 'never at an empty magazine'})")
if ons >= 3 and offs >= 2 and dry and not bad:
    print("ok   cloak: the client's switch, its own player's cloak and its magazine, and the third machine's puppet, as the host's")
else:
    for b in bad[:12]: print("     " + b)
    print(f"FAIL cloak: {len(bad)} samples off the host's (on {ons}, off {offs}, dry {dry})"); sys.exit(1)
PY
	        grep "net: local block .*cloaks set" "$OUT/cloak-client.log" | tail -1 | sed "s/^.*net: /     cloak client: /" ;;
	held)   check_run held client client2
	        python3 - "$OUT/held-host.log" <<'PY' || status=1
import re, sys
T = {}
heard = None
for l in open(sys.argv[1]):
    m = re.search(r"net: trace tick (\d+) player 1 .* weapon (\d+) .* held (-?\d+)/(-?\d+)", l)
    if m: T[int(m.group(1))] = (int(m.group(2)), int(m.group(3)))
    m = re.search(r"clients' shots heard here (\d+) of (\d+)", l)
    if m: heard = (int(m.group(1)), int(m.group(2)))
bad = []
guns = set()
for k in sorted(T):
    w, h = T[k]
    # in the hand for 60 ticks: the body holds it (a sample's gap for the swap)
    if k >= 150 and k < 1980 and w > 1 and all(T.get(k - d, (None,))[0] == w for d in (30, 60)):
        guns.add(w)
        if h != w: bad.append(f"tick {k}: the client's player holds 0x{w:02x} on the host, its body 0x{h & 0xff:02x}" if h >= 0 else f"tick {k}: the client's player holds 0x{w:02x} on the host, its body nothing")
print(f"     held: {len(guns)} guns held in turn ({' '.join('0x%02x' % g for g in sorted(guns))}); the host heard {heard[0] if heard else '?'} of the client's {heard[1] if heard else '?'} shots")
if len(guns) >= 5 and not bad and heard and heard[1] >= 4 and heard[0] >= 4:
    print("ok   held: every gun the client's player held was in its body's hand on the host (Quick Weapon Swap on), and the host heard its shots")
else:
    for b in bad[:10]: print("     " + b)
    print(f"FAIL held: {len(bad)} samples empty handed or holding another gun, {len(guns)} guns (want 5), shots heard {heard}"); sys.exit(1)
PY
	        ;;
	laptop) check_run laptop client
	        [ "$(cat "$OUT/laptop-probe-exit" 2>/dev/null)" = 0 ] || fail "laptop: probe exited nonzero (see $OUT/laptop-results)"
	        grep -q '^RESULT FAIL' "$OUT/laptop-results" 2>/dev/null && fail "laptop: probe recorded a FAIL (see $OUT/laptop-results)"
	        grep -q "net: --net-test-give: slot 1 given guns 0x0e" "$OUT/laptop-host.log" || fail "laptop: the host never gave the client's player the Laptop Gun"
	        [ -s "$OUT/laptop-results" ] || fail "laptop: the probe recorded no results"
	        grep -qE 'RESULT laptop weapon: idx [0-9]+ weapon 0xe .*laser_age -1 ' "$OUT/laptop-results" \
		|| fail "laptop: the deployed Laptop Gun is not a stock, non-laser deployment (see $OUT/laptop-results)"
	        grep -qE 'RESULT laptop firing dist [0-9]+ host: idx [0-9]+ weapon 0xe .* firing 1 ' "$OUT/laptop-results" \
		|| fail "laptop: the probe never saw the deployed Laptop Gun fire (see $OUT/laptop-results)"
	        lp=$(grep "net: puppets " "$OUT/laptop-client.log" | tail -1 | sed -n 's/.*thrown laptops made \([0-9]*\), autogun shots drawn \([0-9]*\).*/\1 \2/p')
	        hf=$(grep -o "autogun records firing [0-9]*" "$OUT/laptop-host.log" | tail -1 | awk '{print $4}')
	        set -- $lp
	        if [ "${1:-0}" -lt 1 ]; then
		fail "laptop: the client made '${1:-?}' thrown laptops (want 1 or more)"
	        elif [ "${hf:-0}" -le 0 ]; then
		fail "laptop: the host's Laptop Gun sentry never fired (records firing: ${hf:-?})"
	        elif [ "${2:-0}" -lt 1 ]; then
		fail "laptop: the host's sentry fired ($hf records firing) and the client drew none of its shots"
	        else
		pass "laptop: the client made $1 thrown laptop(s), the host's stock sentry fired ($hf records) and the client drew $2 of its shots"
	        fi
	        compare laptop laptop-client 1 0.5 laptop || status=1 ;;
	mines)  check_run mines client client2
	        python3 - "$OUT/mines-client.events" <<'PY' || status=1
import sys
ex = [int(l.split()[1]) for l in open(sys.argv[1]) if l.startswith("A ") and " explosion " in l]
want = [600 + 400 * k + 150 for k in range(5)]
went = [d for d in want if any(d <= t <= d + 40 for t in ex)]
print(f"     mines: explosions at {ex}; detonator pressed at {want}")
if len(went) == len(want):
    print(f"ok   mines: every one of the {len(want)} presses of the client's detonator set its mine off")
else:
    print(f"FAIL mines: {len(want) - len(went)} of {len(want)} presses of the client's detonator set nothing off (went at {went})"); sys.exit(1)
PY
	        ;;
	slayer) check_run slayer client
	        n=$(grep "net: local block " "$OUT/slayer-client.log" | tail -1 | sed -n 's/.*Slayer rockets ridden \([0-9]*\).*/\1/p')
	        th=$(grep "net: trace tick" "$OUT/slayer-client.log" | grep "player 1 " | awk '$4 >= 580 && $4 <= 700 {for (i = 1; i < NF; i++) if ($i == "theta") print $(i + 1)}' | sort -u | wc -l)
	        if [ "${n:-0}" -ge 1 ] && [ "$th" -le 1 ]; then
	        	pass "slayer: the client's camera rode $n Slayer rocket(s) and the mouse steered the rocket, not the player"
	        else
	        	fail "slayer: rockets ridden '${n:-?}' (want 1 or more), the player's facings while it flew $th (want 1)"
	        fi ;;
	sentrylaser) check_run sentrylaser client
	        [ "$(cat "$OUT/sentrylaser-probe-exit" 2>/dev/null)" = 0 ] || fail "sentrylaser: probe exited nonzero (see $OUT/sentrylaser-results)"
	        grep -q '^RESULT FAIL' "$OUT/sentrylaser-results" 2>/dev/null && fail "sentrylaser: probe recorded a FAIL (see $OUT/sentrylaser-results)"
	        python3 - "$OUT/pngred.py" "$OUT/sentrylaser-results" "$OUT/sentrylaser-host.log" "$OUT/sentrylaser-client.log" "$SHOTDIR" <<'PYEOF' || status=1
import os, re, sys, importlib.util, math
_spec = importlib.util.spec_from_file_location("pngred", sys.argv[1]); pngred = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(pngred)
results, hlog, clog, shotdir = sys.argv[2:6]
def bad(msg):
    print(f"FAIL sentrylaser: {msg}"); sys.exit(1)
try:
    lines = open(results).read().splitlines()
except OSError:
    bad("no probe results")
if not lines or any(l.startswith("RESULT FAIL") for l in lines):
    bad("probe recorded a FAIL")
st = re.compile(r"(?:SENTRY )?idx \d+ weapon (0x[0-9a-f]+) .*xrot (-?[\d.]+) yrot (-?[\d.]+) ammo \d+ firing (\d+) laser_age (-?\d+) laser_maxdist ([\d.]+) laser_from (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) laser_dir (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) laser_weapon (0x[0-9a-f]+) hidden (0x[0-9a-f]+) model (0x[0-9a-f]+)")
def parse(line):
    m = st.search(line)
    return None if not m else dict(weapon=m.group(1), xrot=float(m.group(2)), yrot=float(m.group(3)),
        firing=int(m.group(4)), age=int(m.group(5)), maxdist=float(m.group(6)),
        frm=tuple(float(x) for x in m.group(7, 8, 9)), dir=tuple(float(x) for x in m.group(10, 11, 12)),
        laser_weapon=m.group(13), hidden=int(m.group(14), 16), model=int(m.group(15), 16))
aims = {}
cams = {}
for l in lines:
    m = re.match(r"RESULT (0x[0-9a-f]+) (near|far|open) yaw (-?[\d.]+) pitch (-?[\d.]+) (host|client): (.*)", l)
    if m:
        s = parse(l)
        if not s: bad(f"unparseable beam state: {l}")
        aims.setdefault((m.group(1), m.group(2)), {})[m.group(5)] = s
        aims[(m.group(1), m.group(2))]["yaw"] = float(m.group(3))
        aims[(m.group(1), m.group(2))]["pitch"] = float(m.group(4))
    m = re.match(r"RESULT CAM (0x[0-9a-f]+) (near|far|open) (host|client) pos (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) fovy (-?[\d.]+) aspect (-?[\d.]+) view (-?\d+) (-?\d+) (-?\d+) (-?\d+) mtx (.*)", l)
    if m:
        vals = [float(x) for x in m.group(13).split()]
        if len(vals) != 16: bad(f"camera pose for {m.group(1)} {m.group(2)} {m.group(3)} has {len(vals)} matrix values, want 16")
        cams[(m.group(1), m.group(2), m.group(3))] = dict(pos=tuple(float(x) for x in m.group(4, 5, 6)),
            fovy=float(m.group(7)), aspect=float(m.group(8)), view=tuple(int(x) for x in m.group(9, 10, 11, 12)), mtx=vals)
def angdiff(a, b):
    d = a - b
    while d > math.pi: d -= 2 * math.pi
    while d < -math.pi: d += 2 * math.pi
    return abs(d)
def norm(v):
    n = math.sqrt(sum(x * x for x in v)) or 1.0
    return tuple(x / n for x in v)
def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def check_image(want, aim, side, s):
    p = f"{shotdir}/sentrylaser-{want}-{aim}-{side}.png"
    if not os.path.isfile(p) or os.path.getsize(p) == 0:
        bad(f"missing or empty screenshot {p}")
    dec = pngred.decode_png(p)
    if not dec:
        bad(f"undecodable screenshot {p}")
    w, hh, rgb = dec
    if pngred.scene_variance(rgb, w, hh) < 5.0:
        bad(f"{want} {aim} {side}: screenshot is a blank/flat frame")
    mask = pngred.strong_mask(w, hh, rgb)
    cam = cams.get((want, aim, side))
    if not cam:
        bad(f"{want} {aim} {side}: no recorded camera pose for the screenshot")
    mtx = cam["mtx"]
    def view_of(pnt):
        return tuple(sum(mtx[i * 4 + k] * pnt[i] for i in range(3)) + mtx[12 + k] for k in range(3))
    cot = math.cos(math.radians(cam["fovy"]) / 2) / math.sin(math.radians(cam["fovy"]) / 2)
    def project(pnt):
        # View space is right-handed with forward at -z
        # (mtx00016874 negates the look vector), so depth is -vz.
        vx, vy, vz = view_of(pnt)
        if vz >= -20.0:
            return None
        return ((1 + cot * vx / (-vz * cam["aspect"])) / 2 * w, (1 - cot * vy / -vz) / 2 * hh, -vz)
    far = tuple(f + d * s["maxdist"] for f, d in zip(s["frm"], s["dir"]))
    fp = project(s["frm"]); xp = project(far)
    if not fp or not xp:
        bad(f"{want} {aim} {side}: muzzle or endpoint behind the camera (muzzle {fp} endpoint {xp})")
    if not (20 <= fp[0] < w - 20 and 20 <= fp[1] < hh - 20 and 20 <= xp[0] < w - 20 and 20 <= xp[1] < hh - 20):
        bad(f"{want} {aim} {side}: projected muzzle {fp[:2]} or endpoint {xp[:2]} outside the frame")
    seg = math.dist(fp[:2], xp[:2])
    if seg < 80.0:
        bad(f"{want} {aim} {side}: projected beam only {seg:.0f}px long (muzzle and endpoint not separated in the frame)")
    def is_red(px, py):
        ix, iy = int(round(px)), int(round(py))
        return 0 <= ix < w and 0 <= iy < hh and bool(mask[iy][ix])
    def near_red(px, py, r=16):
        # The state read and the pose recorded are one frame apart,
        # and the muzzle moves with the turret's animation, so the
        # projected endpoint can sit a few pixels off the rendered
        # beam's end. Width counting below keeps the exact test.
        return any(is_red(px + dx, py + dy) for dx in range(-r, r + 1) for dy in range(-r, r + 1))
    # Beam width in pixels at a point: the screen-space direction
    # perpendicular to the centreline, and the 3-unit world
    # halfwidth projected at that point.
    bx, by = (xp[0] - fp[0]) / seg, (xp[1] - fp[1]) / seg
    nx, ny = -by, bx
    perp = norm(cross(s["dir"], tuple(c - f for c, f in zip(cam["pos"], s["frm"]))))
    def halfwidth_px(at):
        q = project(tuple(a + b * 3.0 for a, b in zip(at, perp)))
        return math.dist(at and project(at)[:2], q[:2]) if q else 0.0
    widths = []
    for frac in (0.2, 0.4, 0.6, 0.8):
        at = tuple(f + d * s["maxdist"] * frac for f, d in zip(s["frm"], s["dir"]))
        ap = project(at)
        if not ap or not near_red(*ap[:2]):
            bad(f"{want} {aim} {side}: beam centreline at {frac} of the projected segment is not strong-red ({ap})")
        hw = halfwidth_px(at)
        if hw < 1.0:
            bad(f"{want} {aim} {side}: projected beam halfwidth at {frac} is only {hw:.1f}px")
        # Measure the strong-red run through the centreline point
        # along the screen perpendicular.
        cnt = 0
        for t in range(-int(2 * hw) - 4, int(2 * hw) + 5):
            if is_red(ap[0] + nx * t, ap[1] + ny * t): cnt += 1
        widths.append(cnt / 2.0)
    med = sorted(widths)[len(widths) // 2]
    predicted = [halfwidth_px(tuple(f + d * s["maxdist"] * fr for f, d in zip(s["frm"], s["dir"]))) for fr in (0.2, 0.4, 0.6, 0.8)]
    if any(not (0.6 * med <= x <= 1.4 * med) for x in widths) or any(abs(x - hw) > max(0.45 * hw, 1.5) for x, hw in zip(widths, predicted)):
        bad(f"{want} {aim} {side}: beam halfwidths {['%.0f' % x for x in widths]}px are not constant at the projected 3-unit halfwidth {['%.0f' % x for x in predicted]}px")
    # Dot: the camera-right offset of the rim points in
    # sentryLaserRender, projected at the endpoint.
    right = norm((mtx[0], mtx[4], mtx[8]))
    rp = project(tuple(a + b * 3.0 for a, b in zip(far, right)))
    dot_r = math.dist(xp[:2], rp[:2]) if rp else 0.0
    if dot_r < 1.0:
        bad(f"{want} {aim} {side}: projected dot radius only {dot_r:.1f}px")
    if not near_red(*xp[:2]):
        bad(f"{want} {aim} {side}: projected endpoint {xp[:2]} is not strong-red (dot not centred on from + dir * maxdist)")
    # Red along the centreline past the endpoint is the dot's cap
    # beyond the beam's end: present (dot reaches past far) but
    # ending at the dot radius, not running on as a beam. Allow
    # the same 16px muzzle-animation gap at the endpoint first.
    # The dot past the beam's end is a translucent halo over the
    # wall, not strong red: a loose red tint, not the strong mask,
    # is what extends past the endpoint.
    def loose_red(px, py):
        ix, iy = int(round(px)), int(round(py))
        if not (0 <= ix < w and 0 <= iy < hh): return False
        r, g, b = rgb[iy][ix * 3], rgb[iy][ix * 3 + 1], rgb[iy][ix * 3 + 2]
        return r > 80 and r - g > 40 and r - b > 40
    past = 0
    for t in range(1, 17):
        if loose_red(xp[0] + bx * t, xp[1] + by * t): past = t - 1; break
    else:
        bad(f"{want} {aim} {side}: no red tint within 16px past the projected endpoint {xp[:2]}")
    while past <= int(dot_r) + 20 and loose_red(xp[0] + bx * (past + 1), xp[1] + by * (past + 1)):
        past += 1
    if past < max(1.0, 0.25 * dot_r):
        bad(f"{want} {aim} {side}: red extends only {past}px past the projected endpoint (dot radius {dot_r:.0f}px): dot not centred on the endpoint")
    if past > 1.5 * dot_r + 10:
        bad(f"{want} {aim} {side}: red runs {past}px past the projected endpoint, beyond the dot radius {dot_r:.0f}px")
    print(f"ok   sentrylaser {want} {aim} {side}: endpoint {xp[:2]} on the beam, dot cap {past}px, halfwidths {['%.0f' % x for x in widths]}px")
for want in ("0x95", "0x96", "0x97"):
    for aim in ("near", "far", "open"):
        both = aims.get((want, aim), {})
        if set(both) - {"host", "client", "yaw", "pitch"} or "host" not in both or "client" not in both:
            bad(f"{want} {aim}: host/client beam states {sorted(both)}")
        h, c = both["host"], both["client"]
        if h["weapon"] != want or c["weapon"] != want:
            bad(f"{want} {aim}: weapons host {h['weapon']} client {c['weapon']}")
        for side, s in (("host", h), ("client", c)):
            if s["age"] != 0:
                bad(f"{want} {aim}: {side} laser not live (age {s['age']})")
            if s["model"] == 0:
                bad(f"{want} {aim}: {side} laser with no model")
            if s["maxdist"] <= 0:
                bad(f"{want} {aim}: {side} non-positive maxdist {s['maxdist']}")
            if abs(sum(x * x for x in s["dir"]) ** .5 - 1) > 0.02:
                bad(f"{want} {aim}: {side} beam dir not unit {s['dir']}")
            if angdiff(s["yrot"], math.radians(both["yaw"])) > 0.15 or angdiff(s["xrot"], math.radians(both["pitch"])) > 0.15:
                bad(f"{want} {aim}: {side} aim xrot {s['xrot']} yrot {s['yrot']}, want yaw {both['yaw']} pitch {both['pitch']}")
        if angdiff(h["yrot"], c["yrot"]) > 0.15 or angdiff(h["xrot"], c["xrot"]) > 0.15:
            bad(f"{want} {aim}: host/client aims differ (host {h['xrot']},{h['yrot']} client {c['xrot']},{c['yrot']})")
        if not (0.5 <= c["maxdist"] / h["maxdist"] <= 2.0):
            bad(f"{want} {aim}: client endpoint {c['maxdist']} not the host's {h['maxdist']}")
        if sum(a * b for a, b in zip(h["dir"], c["dir"])) < 0.85:
            bad(f"{want} {aim}: client dir {c['dir']} off the host's {h['dir']}")
        if math.dist(h["frm"], c["frm"]) > 25.0:
            bad(f"{want} {aim}: muzzle from differs host {h['frm']} client {c['frm']}")
        for side, s in (("host", h), ("client", c)):
            check_image(want, aim, side, s)
spreads = {}
for l in lines:
    m = re.match(r"RESULT aims (0x[0-9a-f]+) near yaw (-?[\d.]+) maxdist ([\d.]+) far yaw (-?[\d.]+) maxdist ([\d.]+)", l)
    if m: spreads[m.group(1)] = (float(m.group(3)), float(m.group(5)))
if set(spreads) != {"0x95", "0x96", "0x97"} or any(far < near + 60 or far < 1.5 * near or near > 340 or far > 700 for near, far in spreads.values()):
    bad(f"sampled rays do not span near and far walls: {spreads}")
print(f"ok   sentrylaser: sampled rays span near/far walls: {spreads}")
# Firing, per variant: the probe must have seen the stored firing
# flag for each variant, and the cumulative host/client counters
# must rise across each variant's window (snaps every 300 ticks;
# throws at 500, 5600, 10400, frames 11500).
for want in ("0x95", "0x96", "0x97"):
    if not any(re.match(rf"RESULT firing {want}: host fired", l) for l in lines):
        bad(f"{want}: probe never saw it fire")
def series(path, pat, tickpat):
    out = []
    for l in open(path):
        m = re.search(pat, l); t = re.search(tickpat, l)
        if m and t: out.append((int(t.group(1)), int(m.group(1))))
    return out
def at_or_before(seq, tick):
    vals = [v for t, v in seq if t <= tick]
    return vals[-1] if vals else None
def at_or_after(seq, tick):
    vals = [v for t, v in seq if t >= tick]
    return vals[0] if vals else None
hostfire = series(hlog, r"autogun records firing (\d+)", r"\(tick (\d+)\)")
drawn = series(clog, r"autogun shots drawn (\d+)", r"\(tick (\d+)\)")
for want, lo, hi in (("0x95", 600, 5100), ("0x96", 5700, 9900), ("0x97", 10400, 11500)):
    a, b = at_or_before(hostfire, lo - 1), at_or_after(hostfire, hi)
    if a is None or b is None or b <= a:
        bad(f"{want}: host autogun records firing did not rise across {lo}..{hi} ({a} -> {b})")
    a, b = at_or_before(drawn, lo - 1), at_or_after(drawn, hi)
    if a is None or b is None or b <= a:
        bad(f"{want}: client autogun shots drawn did not rise across {lo}..{hi} ({a} -> {b})")
print(f"ok   sentrylaser: every variant fired on the host and the client drew its shots (host firing {hostfire[-1][1] if hostfire else '?'}, client drawn {drawn[-1][1] if drawn else '?'})")
perim = [parse(l) for l in lines if l.startswith("RESULT perim host:")]
if not perim or perim[0] is None or perim[0]["hidden"] & 0x400000 == 0 or perim[0]["age"] < 0:
    bad(f"perimeter-disabled state not preserved through the laser query: {perim}")
print("ok   sentrylaser: pre-set OBJHFLAG_PERIMDISABLED survived sentryTickLaser")
nulls = [re.search(r"RESULT NULLMODEL saved 0x[0-9a-f]+ age (-?\d+)", l) for l in lines if l.startswith("RESULT NULLMODEL")]
if not nulls or nulls[0] is None or int(nulls[0].group(1)) != -1:
    bad(f"null-model tick did not invalidate the laser: {nulls}")
for name in ("offscreen", "deactivated", "missing-matrix", "missing-node"):
    hid = [re.search(rf"RESULT SAFETY {name} age (-?\d+)", l) for l in lines if l.startswith(f"RESULT SAFETY {name} ")]
    res = [re.search(rf"RESULT SAFETY-RESUME {name} age (-?\d+)", l) for l in lines if l.startswith(f"RESULT SAFETY-RESUME {name} ")]
    want_age = 0 if name == "offscreen" else -1
    if not hid or hid[0] is None or int(hid[0].group(1)) != want_age:
        bad(f"{name}: synchronous tick age {hid[0].group(1) if hid and hid[0] else 'missing'} (want {want_age})")
    if not res or res[0] is None or int(res[0].group(1)) != 0:
        bad(f"{name}: laser did not resume after restoration (age {res[0].group(1) if res and res[0] else 'missing'})")
    if name == "offscreen":
        print("ok   sentrylaser: offscreen tick kept the laser live (age 0) and it resumed (age 0)")
    else:
        print(f"ok   sentrylaser: {name} hid the laser (age -1) and it resumed (age 0)")
restored = [parse(l) for l in lines if l.startswith("RESULT restored host:")]
if not restored or restored[0] is None or restored[0]["age"] < 0:
    bad(f"laser did not resume after the safety tests: {restored}")
print("ok   sentrylaser: null model returned safely with laser->age == -1, laser resumed after safety tests")
PYEOF
	        ;;
	shots)  check_run shots client
	        for f in host client; do [ -s "$SHOTDIR/shots-$f.png" ] || fail "shots: no $f screenshot"; done ;;
	turret) grep -q "chrs with a prop at frame 300" "$OUT/turret.log" || fail "turret: stage 0x09 did not load"
	        [ -s "$OUT/turret-autoguns.txt" ] || fail "turret: the gdb autogun probe produced no output"
	        grep -qE '^AUTOGUN COUNT [1-9]' "$OUT/turret-autoguns.txt" || fail "turret: no stock autogun in stage 0x09 (see $OUT/turret-autoguns.txt)"
	        grep -qE '^AUTOGUN .* thrown 0 inthrownarray 0$' "$OUT/turret-autoguns.txt" \
		|| fail "turret: every autogun found is a thrown laptop, not a stock mission turret (see $OUT/turret-autoguns.txt)"
	        [ -s "$SHOTDIR/turret.png" ] || fail "turret: no staged screenshot"
	        grep -q '^TURRETSTAGED idx ' "$OUT/turret-staged.txt" 2>/dev/null || fail "turret: no stock turret was staged for the screenshot"
	        python3 - "$OUT/pngred.py" "$OUT/turret-staged.txt" "$SHOTDIR/turret.png" <<'PYEOF' || status=1
import math, os, sys, importlib.util
_spec = importlib.util.spec_from_file_location("pngred", sys.argv[1]); pngred = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(pngred)
def bad(msg):
    print(f"FAIL turret: {msg}"); sys.exit(1)
line = open(sys.argv[2]).read().strip()
import re
m = re.match(r"TURRETSTAGED idx (\d+) autogun (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) player (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) theta (-?[\d.]+)", line)
if not m:
    bad(f"unparseable staging line: {line}")
ax, ay, az, px, py, pz, th = (float(m.group(i)) for i in range(2, 9))
dist = math.dist((ax, ay, az), (px, py, pz))
if not (40 <= dist <= 100):
    bad(f"staged player {dist:.0f} units from the turret (want 40-100)")
# facing: theta is the game's yaw, forward (-sin th, cos th) in xz
fx, fz = -math.sin(th), math.cos(th)
dx, dz = ax - px, az - pz
if (dx * fx + dz * fz) / (math.hypot(dx, dz) or 1) < math.cos(0.35):
    bad(f"staged player is not facing the turret (theta {th}, offset {dx},{dz})")
dec = pngred.decode_png(sys.argv[3])
if not dec:
    bad("undecodable turret.png")
w, h, rgb = dec
if pngred.scene_variance(rgb, w, h) < 5.0:
    bad("turret.png is a blank/flat frame")
mask = pngred.strong_mask(w, h, rgb)
if pngred.thick_beam(w, h, mask):
    bad("turret.png has a thick solid-red beam: a stock mission turret drew the sentry laser")
print(f"ok   turret: stock autogun idx {m.group(1)} staged {dist:.0f} units away and faced, screenshot is a real scene with no sentry beam")
PYEOF
	        ;;
	falcon) check_run falcon client
	        [ "$(cat "$OUT/falcon-probe-exit" 2>/dev/null)" = 0 ] || fail "falcon: probe exited nonzero (see $OUT/falcon-results)"
	        grep -q '^RESULT FAIL' "$OUT/falcon-results" 2>/dev/null && fail "falcon: probe recorded a FAIL (see $OUT/falcon-results)"
	        grep -qE 'RESULT falcon weapon: hand[01] 0x2( |$)' "$OUT/falcon-results" || fail "falcon: client never held the Falcon 2 (see $OUT/falcon-results)"
	        [ -s "$SHOTDIR/falcon-client.png" ] || fail "falcon: no client screenshot"
	        python3 - "$OUT/pngred.py" "$SHOTDIR/falcon-client.png" <<'PYEOF' || status=1
import sys, importlib.util
_spec = importlib.util.spec_from_file_location("pngred", sys.argv[1]); pngred = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(pngred)
def bad(msg):
    print(f"FAIL falcon: {msg}"); sys.exit(1)
dec = pngred.decode_png(sys.argv[2])
if not dec:
    bad("undecodable falcon-client.png")
w, h, rgb = dec
if pngred.scene_variance(rgb, w, h) < 5.0:
    bad("falcon-client.png is a blank/flat frame")
mask = pngred.strong_mask(w, h, rgb)
# The held sight is a thin, alpha-blended textured beam: its
# pixels are dark red (r ~110, g ~17), not the strong red of the
# sentry beam, so use a sight-specific mask. It must appear in
# the central frame along the sight lines, but there must be no
# thick sentry-style beam. The dot lands where the aim ray meets
# geometry, which need not be the crosshair pixel.
sight = []
for y in range(h):
    row = bytearray(w)
    for x in range(w):
        cr, cg, cb = rgb[y][x * 3], rgb[y][x * 3 + 1], rgb[y][x * 3 + 2]
        if cr > 90 and cg < 70 and cb < 70 and cr - cg > 60:
            row[x] = 1
    sight.append(row)
centre = pngred.mask_stats(w, h, sight, w // 5, h // 5, w * 4 // 5, int(h * 0.85))
if centre < 20:
    bad(f"only {centre} dark-red sight pixels in the central frame (want the lasersight beam)")
if pngred.thick_beam(w, h, mask):
    bad("falcon-client.png has a thick solid-red beam (the sentry renderer leaked into the held sight)")
print(f"ok   falcon: held Falcon 2 sight draws thin ({centre} central sight pixels), no sentry beam")
PYEOF
	        ;;
	esac
done
exit $status
