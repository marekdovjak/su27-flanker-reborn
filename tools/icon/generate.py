#!/usr/bin/env python3
"""The program's icons from the model of tools/icon/aircraft.js (.claude/docs/build.md "The icon").

    python tools/icon/generate.py [--preview FOLDER]

Writes src/app/windows/reborn.ico, src/app/linux/icon.png, src/app/macos/reborn.icns, the pictures of
src/app/ios/Assets.xcassets/AppIcon.appiconset, src/app/android/res and tools/symbian/player/icon.svg. The model is
drawn once and scaled to every size by a browser without a window (Edge or Chrome; REBORN_BROWSER names another), so
nothing else is needed. --preview also writes the single PNGs.
Run it by hand after a change of the drawing; the icons are committed, a build only copies them.
"""
import base64, json, os, re, struct, subprocess, sys, tempfile, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
APP = os.path.join(HERE, "..", "..", "src", "app")
SYMBIAN = os.path.join(HERE, "..", "symbian", "player", "icon.svg")

# The shapes: the iPad's fills the square (the system rounds it); the Mac's stands on Apple's grid with a shadow;
# Windows' fills the square with its corners rounded. Android's is two layers, the sky and the aircraft, which the
# launcher cuts by its own mask and moves a little against each other; a third is the aircraft's shape alone, for the
# launcher's one-coloured icons; Android 7 has a whole picture, its corners rounded.
WINDOWS = [16, 20, 24, 32, 40, 48, 64, 256]
# The kinds of an ICNS file's pictures and their sizes in pixels: 16 to 512 points, once and twice as fine.
MAC = {b"icp4": 16, b"ic11": 32, b"icp5": 32, b"ic12": 64, b"ic07": 128, b"ic13": 256, b"ic08": 256, b"ic14": 512,
       b"ic09": 512, b"ic10": 1024}

# Android's screens by how fine they are, and the pixels of 1 dp there; a layer is 108 dp, of which the middle 72 are
# seen, a whole icon 48.
ANDROID = {"mdpi": 1, "hdpi": 1.5, "xhdpi": 2, "xxhdpi": 3, "xxxhdpi": 4}
LAYER, WHOLE = 108, 48

PAGE = """<!DOCTYPE html><html><body><pre id="out">waiting</pre><script>
%s
const jobs = %s;
const aircraft = drawAircraft(2048, {yaw: -38, pitch: 24, roll: 24, elevation: 24, light: [-0.35, -0.35, 0.85]});
// The sky behind it, from its top down; the iPad has the night's too, for its dark look.
const SKY = {day: ['#1f7fcb', '#a8d4f0'], night: ['#263a63', '#0a1226']};
function picture(size, sky) {
  const canvas = document.createElement('canvas'); canvas.width = canvas.height = size;
  const c = canvas.getContext('2d'), fill = c.createLinearGradient(0, 0, 0, size);
  fill.addColorStop(0, sky[0]); fill.addColorStop(1, sky[1]);
  c.fillStyle = fill; c.fillRect(0, 0, size, size); c.imageSmoothingQuality = 'high';
  // Small enough that the rounded corner the system cuts leaves the nose whole, with room around it.
  const k = 0.72 * size / Math.max(aircraft.width, aircraft.height), w = aircraft.width * k, h = aircraft.height * k;
  c.drawImage(aircraft.canvas, aircraft.x, aircraft.y, aircraft.width, aircraft.height, (size - w) / 2, (size - h) / 2, w, h);
  return canvas;
}
// The smallest circle around the aircraft's pixels, from its picture's corner: its middle and its radius.
let middle = [aircraft.width / 2, aircraft.height / 2], reach = 0;
{
  const all = aircraft.canvas.getContext('2d').getImageData(aircraft.x, aircraft.y, aircraft.width, aircraft.height).data;
  const edge = [];
  for (let y = 0; y < aircraft.height; y++) {
    let first = -1, last = -1;
    for (let x = 0; x < aircraft.width; x++) if (all[4 * (y * aircraft.width + x) + 3] > 8) { if (first < 0) first = x; last = x; }
    if (first >= 0) edge.push([first, y], [last + 1, y + 1]);
  }
  for (let step = 0.5; step > 1e-4; step *= 0.98) { // towards the farthest one, by less and less
    let far = edge[0], most = 0;
    for (const p of edge) { const d = Math.hypot(p[0] - middle[0], p[1] - middle[1]); if (d > most) { most = d; far = p; } }
    reach = most;
    middle = [middle[0] + (far[0] - middle[0]) * step * 0.1, middle[1] + (far[1] - middle[1]) * step * 0.1];
  }
  reach = Math.max(...edge.map(p => Math.hypot(p[0] - middle[0], p[1] - middle[1])));
}
function draw(kind, size) {
  if (kind === 'shape') { // the aircraft alone, every pixel one of the drawing's own (no smoothed edges), to be traced
    const canvas = document.createElement('canvas'); canvas.width = canvas.height = size;
    const c = canvas.getContext('2d'), k = 0.78 * size / Math.max(aircraft.width, aircraft.height);
    const w = aircraft.width * k, h = aircraft.height * k; c.imageSmoothingEnabled = false;
    c.drawImage(aircraft.canvas, aircraft.x, aircraft.y, aircraft.width, aircraft.height, (size - w) / 2, (size - h) / 2, w, h);
    return canvas;
  }
  if (kind === 'layer' || kind === 'mono') {
    // Within the circle of 66 dp no mask cuts: by the aircraft's farthest pixel from the layer's middle.
    const canvas = document.createElement('canvas'); canvas.width = canvas.height = size;
    const c = canvas.getContext('2d'), k = size * 33 / 108 / reach; c.imageSmoothingQuality = 'high';
    c.drawImage(aircraft.canvas, aircraft.x, aircraft.y, aircraft.width, aircraft.height, size / 2 - middle[0] * k,
                size / 2 - middle[1] * k, aircraft.width * k, aircraft.height * k);
    if (kind === 'mono') { c.globalCompositeOperation = 'source-in'; c.fillStyle = '#fff'; c.fillRect(0, 0, size, size); }
    return canvas;
  }
  if (kind === 'ios' || kind === 'iosdark') return picture(size, kind === 'ios' ? SKY.day : SKY.night);
  const canvas = document.createElement('canvas'); canvas.width = canvas.height = size;
  const c = canvas.getContext('2d'), u = size / 1024;
  const edge = {mac: 100, whole: 56}[kind] * u || 0, side = size - 2 * edge, round = (kind === 'mac' ? 185 : 150) * u;
  if (kind === 'mac') {
    c.save(); c.shadowColor = 'rgba(0,0,0,0.35)'; c.shadowBlur = 24 * u; c.shadowOffsetY = 12 * u;
    c.fillStyle = SKY.day[0]; c.beginPath(); c.roundRect(edge, edge, side, side, round); c.fill(); c.restore();
  }
  c.beginPath(); c.roundRect(edge, edge, side, side, round); c.clip(); c.imageSmoothingQuality = 'high';
  c.drawImage(picture(Math.max(1, Math.round(side)), SKY.day), edge, edge, side, side);
  return canvas;
}
const done = {};
for (const [kind, size] of jobs) {
  const canvas = draw(kind, size), name = kind + size;
  done[name] = canvas.toDataURL('image/png').split(',')[1];
  if (kind !== 'mac') {
    const bytes = canvas.getContext('2d').getImageData(0, 0, size, size).data;
    let text = ''; for (const b of bytes) text += String.fromCharCode(b);
    done[name + 'raw'] = btoa(text);
  }
}
document.getElementById('out').textContent = 'BEGIN' + JSON.stringify(done) + 'END';
</script></body></html>"""


def browser():
    places = [os.environ.get("REBORN_BROWSER", ""),
              r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
              r"C:\Program Files\Google\Chrome\Application\chrome.exe",
              "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome", "/usr/bin/chromium"]
    for place in places:
        if place and os.path.isfile(place):
            return place
    sys.exit("generate: no Edge or Chrome found; name one in REBORN_BROWSER")


def render(jobs):
    with open(os.path.join(HERE, "aircraft.js"), encoding="utf-8") as f:
        model = f.read()
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder:
        page = os.path.join(folder, "page.html")
        with open(page, "w", encoding="utf-8") as f:
            f.write(PAGE % (model, json.dumps(jobs)))
        shown = subprocess.run([browser(), "--headless", "--disable-gpu", "--user-data-dir=" + os.path.join(folder, "user"),
                                "--virtual-time-budget=20000", "--dump-dom", "file:///" + page.replace("\\", "/")],
                               capture_output=True, timeout=90).stdout.decode("utf-8", "replace")
    found = re.search(r"BEGIN(\{.*?\})END", shown, re.S)
    if not found:
        sys.exit("generate: the browser drew nothing")
    return {name: base64.b64decode(data) for name, data in json.loads(found.group(1)).items()}


def opaque_png(raw, size):
    """A PNG without transparency, as Apple asks of the iPad's icon; every row as its difference from the one above."""
    rows, before = [], bytes(3 * size)
    for y in range(size):
        line = raw[4 * size * y:4 * size * (y + 1)]
        row = bytearray(3 * size)
        row[0::3], row[1::3], row[2::3] = line[0::4], line[1::4], line[2::4]
        rows.append(b"\2" + bytes((a - b) & 255 for a, b in zip(row, before)))
        before = row

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b""))


def ico(pictures):
    """Windows' icon: small pictures as 32-bit bitmaps, which every part of Windows reads, the largest as PNG."""
    entries, bodies, at = b"", b"", 6 + 16 * len(WINDOWS)
    for size in WINDOWS:
        if size >= 256:
            body = pictures[f"windows{size}"]
        else:
            raw = pictures[f"windows{size}raw"]
            rows = [raw[y * size * 4:(y + 1) * size * 4] for y in range(size)]
            colours = b"".join(bytes(b for x in range(size) for b in (r[4 * x + 2], r[4 * x + 1], r[4 * x], r[4 * x + 3]))
                               for r in reversed(rows))
            mask = b"\0" * ((size + 31) // 32 * 4 * size)
            body = struct.pack("<IiiHHIIiiII", 40, size, 2 * size, 1, 32, 0, len(colours) + len(mask), 0, 0, 0, 0)
            body += colours + mask
        entries += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(body), at + len(bodies))
        bodies += body
    return struct.pack("<HHH", 0, 1, len(WINDOWS)) + entries + bodies


def icns(pictures):
    body = b"".join(kind + struct.pack(">I", 8 + len(pictures[f"mac{size}"])) + pictures[f"mac{size}"]
                    for kind, size in MAC.items())
    return b"icns" + struct.pack(">I", 8 + len(body)) + body


# Symbian's icon: an SVG in the plainest form its phones draw (paths of one colour, no gradients, no pictures).
SHAPE = 1024        # the pixels the aircraft is traced from
VIEW = 128          # the SVG's own units
COLOURS = 22        # the aircraft's shades
BANDS = 32          # the sky's
SKY = ((0x1f, 0x7f, 0xcb), (0xa8, 0xd4, 0xf0))


def shades(colours):
    """The colours of the aircraft's pixels as COLOURS ones: the colours' box halved at its longest side's middle."""
    boxes = [list(colours.items())]
    while len(boxes) < COLOURS:
        def spread(box):
            return max((max(c[k] for c, _ in box) - min(c[k] for c, _ in box), k) for k in range(3))
        box = max(boxes, key=lambda b: spread(b)[0])
        longest, k = spread(box)
        if longest == 0:
            break
        middle = (max(c[k] for c, _ in box) + min(c[k] for c, _ in box)) / 2
        boxes.remove(box)
        boxes += [[e for e in box if e[0][k] <= middle], [e for e in box if e[0][k] > middle]]
    of = {}
    for box in boxes:
        count = sum(n for _, n in box)
        mean = tuple(round(sum(c[k] * n for c, n in box) / count) for k in range(3))
        of.update((c, mean) for c, _ in box)
    return of


def regions(label, least=24):
    """The pixels of one colour that touch, each region smaller than `least` given to the neighbour it touches most, in
    a few rounds (two small ones side by side could swap for ever); what stays small is left to the outline below."""
    for _ in range(5):
        seen, found = {}, []
        for start in label:
            if start in seen:
                continue
            colour, todo, body, edge = label[start], [start], [], {}
            seen[start] = True
            while todo:
                x, y = todo.pop()
                body.append((x, y))
                for q in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                    if q not in label:
                        continue
                    if label[q] != colour:
                        edge[label[q]] = edge.get(label[q], 0) + 1
                    elif q not in seen:
                        seen[q] = True
                        todo.append(q)
            found.append((colour, body, edge))
        for colour, body, edge in found:
            if len(body) < least and edge:
                label.update(dict.fromkeys(body, max(edge, key=edge.get)))
    return [(colour, set(body)) for colour, body, _ in found if len(body) >= least]


def outlines(body):
    """The region's outlines on the pixels' corners, its inside on the right; thinned to within a pixel or so."""
    follow = {}
    for x, y in body:
        for inside, a, b in (((x, y - 1), (x, y), (x + 1, y)), ((x + 1, y), (x + 1, y), (x + 1, y + 1)),
                             ((x, y + 1), (x + 1, y + 1), (x, y + 1)), ((x - 1, y), (x, y + 1), (x, y))):
            if inside not in body:
                follow.setdefault(a, []).append(b)
    loops = []
    while follow:
        start = at = next(iter(follow))
        loop = []
        while True:
            loop.append(at)
            ways = follow[at]
            to = ways.pop()
            if not ways:
                del follow[at]
            at = to
            if at == start:
                break
        far = max(range(len(loop)), key=lambda i: (loop[i][0] - start[0]) ** 2 + (loop[i][1] - start[1]) ** 2)
        thin = thinned(loop[:far + 1])[:-1] + thinned(loop[far:] + [start])[:-1]
        if len(thin) > 2:
            loops.append(thin)
    return loops


def thinned(line, within=1.3):
    keep, todo = {0, len(line) - 1}, [(0, len(line) - 1)]
    while todo:
        a, b = todo.pop()
        (ax, ay), (bx, by) = line[a], line[b]
        length = ((bx - ax) ** 2 + (by - ay) ** 2) ** 0.5 or 1
        most, at = 0, a
        for i in range(a + 1, b):
            away = abs((bx - ax) * (line[i][1] - ay) - (by - ay) * (line[i][0] - ax)) / length
            if away > most:
                most, at = away, i
        if most > within:
            keep.add(at)
            todo += [(a, at), (at, b)]
    return [line[i] for i in sorted(keep)]


def svg(raw):
    label = {}
    count = {}
    for at in range(SHAPE * SHAPE):
        r, g, b, a = raw[4 * at:4 * at + 4]
        if a > 127:
            label[at % SHAPE, at // SHAPE] = (r, g, b)
            count[r, g, b] = count.get((r, g, b), 0) + 1
    of = shades(count)
    label = {p: of[c] for p, c in label.items()}

    def path(loops):
        return "".join("M" + "L".join(f"{x * VIEW / SHAPE:.2f} {y * VIEW / SHAPE:.2f}" for x, y in loop) + "Z"
                       for loop in loops)

    def colour(c):
        return "#%02x%02x%02x" % c
    lines = ['<?xml version="1.0" encoding="UTF-8"?>',
             "<!-- Written by tools/icon/generate.py from the project's own model; not to be edited. -->",
             f'<svg xmlns="http://www.w3.org/2000/svg" version="1.1" viewBox="0 0 {VIEW} {VIEW}">']
    # The sky: each band from its top down to the bottom, over the one before, so no seam shows; the corners round.
    edge, radius = 2, 30
    low, high = edge, VIEW - edge

    def inset(y):
        away = max(low + radius - y, y - (high - radius), 0)
        return radius - max(radius * radius - away * away, 0) ** 0.5
    for band in range(BANDS):
        top = low + (high - low) * band / BANDS
        rows = [top] + [y / 2 for y in range(2 * low, 2 * high + 1)
                        if y / 2 > top and (y / 2 < low + radius or y / 2 > high - radius)]
        if top < high - radius:
            rows = sorted(set(rows + [max(top, low + radius), high - radius]))
        left = [(low + inset(y), y) for y in rows]
        right = [(high - inset(y), y) for y in reversed(rows)]
        k = band / (BANDS - 1)
        shade = tuple(round(a + (b - a) * k) for a, b in zip(*SKY))
        points = "L".join(f"{x:.1f} {y:.1f}" for x, y in left + right)
        lines.append(f'<path fill="{colour(shade)}" d="M{points}Z"/>')
    # The aircraft: its whole outline under its regions, each a little wider than itself, so no seam shows either.
    parts = regions(label)
    common = max(count.items(), key=lambda e: e[1])[0]
    lines.append(f'<path fill="{colour(of[common])}" fill-rule="evenodd" d="{path(outlines(set(label)))}"/>')
    for shade, body in sorted(parts, key=lambda e: -len(e[1])):
        c = colour(shade)
        lines.append(f'<path fill="{c}" stroke="{c}" stroke-width="0.3" fill-rule="evenodd" d="{path(outlines(body))}"/>')
    lines.append("</svg>")
    return ("\n".join(lines) + "\n").encode("ascii")


def android(pictures):
    """Android's resources: the layers' pictures for each screen, the sky's as a drawing, and what names them."""
    note = '<?xml version="1.0" encoding="utf-8"?>\n<!-- Written by tools/icon/generate.py; not to be edited. -->\n'
    files = {}
    for screen, fine in ANDROID.items():
        for name, kind, size in (("ic_launcher", "whole", WHOLE), ("ic_launcher_aircraft", "layer", LAYER),
                                 ("ic_launcher_shape", "mono", LAYER)):
            files[f"mipmap-{screen}/{name}.png"] = pictures[f"{kind}{round(size * fine)}"]
    # The sky's two colours at the edges of what is seen, so farther ones at the layer's own.
    beyond = (LAYER - 72) / 2 / 72
    top, bottom = ("#%02x%02x%02x" % tuple(min(255, max(0, round(a + (a - b) * beyond))) for a, b in zip(*colours))
                   for colours in (SKY, SKY[::-1]))
    files["drawable/ic_launcher_sky.xml"] = (note + f"""<shape xmlns:android="http://schemas.android.com/apk/res/android" android:shape="rectangle">
    <gradient android:angle="270" android:startColor="{top}" android:endColor="{bottom}" />
</shape>
""").encode("ascii")
    files["mipmap-anydpi-v26/ic_launcher.xml"] = (note + """<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@drawable/ic_launcher_sky" />
    <foreground android:drawable="@mipmap/ic_launcher_aircraft" />
    <monochrome android:drawable="@mipmap/ic_launcher_shape" />
</adaptive-icon>
""").encode("ascii")
    return files


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)
    print(f"{os.path.relpath(path, os.path.join(HERE, '..', '..'))}: {len(data)} bytes")


def main():
    jobs = [["windows", s] for s in WINDOWS] + [["mac", s] for s in sorted(set(MAC.values()))] \
        + [["ios", 1024], ["iosdark", 1024], ["shape", SHAPE]] \
        + [[kind, round(size * fine)] for fine in ANDROID.values()
           for kind, size in (("whole", WHOLE), ("layer", LAYER), ("mono", LAYER))]
    pictures = render(jobs)
    write(os.path.join(APP, "windows", "reborn.ico"), ico(pictures))
    write(os.path.join(APP, "linux", "icon.png"), pictures["windows256"])
    write(os.path.join(APP, "macos", "reborn.icns"), icns(pictures))
    for kind, name in (("ios", "icon-1024.png"), ("iosdark", "icon-1024-dark.png")):
        write(os.path.join(APP, "ios", "Assets.xcassets", "AppIcon.appiconset", name),
              opaque_png(pictures[f"{kind}1024raw"], 1024))
    for name, data in android(pictures).items():
        write(os.path.join(APP, "android", "res", *name.split("/")), data)
    write(SYMBIAN, svg(pictures[f"shape{SHAPE}raw"]))
    if len(sys.argv) == 3 and sys.argv[1] == "--preview":
        for name, data in pictures.items():
            if not name.endswith("raw"):
                write(os.path.join(sys.argv[2], name + ".png"), data)


main()
