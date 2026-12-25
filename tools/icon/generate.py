#!/usr/bin/env python3
"""The program's icons from the model of tools/icon/aircraft.js (.claude/docs/build.md "The icon").

    python tools/icon/generate.py [--preview FOLDER]

Writes src/app/windows/reborn.ico, src/app/macos/reborn.icns and the pictures of
src/app/ios/Assets.xcassets/AppIcon.appiconset. The model is drawn once and scaled to every size by a browser without a window
(Edge or Chrome; REBORN_BROWSER names another), so nothing else is needed. --preview also writes the single PNGs.
Run it by hand after a change of the drawing; the icons are committed, a build only copies them.
"""
import base64, json, os, re, struct, subprocess, sys, tempfile, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
APP = os.path.join(HERE, "..", "..", "src", "app")

# The shapes: the iPad's fills the square (the system rounds it); the Mac's stands on Apple's grid with a shadow;
# Windows' fills the square with its corners rounded.
WINDOWS = [16, 20, 24, 32, 40, 48, 64, 256]
# The kinds of an ICNS file's pictures and their sizes in pixels: 16 to 512 points, once and twice as fine.
MAC = {b"icp4": 16, b"ic11": 32, b"icp5": 32, b"ic12": 64, b"ic07": 128, b"ic13": 256, b"ic08": 256, b"ic14": 512,
       b"ic09": 512, b"ic10": 1024}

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
function draw(kind, size) {
  if (kind === 'ios' || kind === 'iosdark') return picture(size, kind === 'ios' ? SKY.day : SKY.night);
  const canvas = document.createElement('canvas'); canvas.width = canvas.height = size;
  const c = canvas.getContext('2d'), u = size / 1024;
  const edge = kind === 'mac' ? 100 * u : 0, side = size - 2 * edge, round = (kind === 'mac' ? 185 : 150) * u;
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


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)
    print(f"{os.path.relpath(path, os.path.join(HERE, '..', '..'))}: {len(data)} bytes")


def main():
    jobs = [["windows", s] for s in WINDOWS] + [["mac", s] for s in sorted(set(MAC.values()))] \
        + [["ios", 1024], ["iosdark", 1024]]
    pictures = render(jobs)
    write(os.path.join(APP, "windows", "reborn.ico"), ico(pictures))
    write(os.path.join(APP, "macos", "reborn.icns"), icns(pictures))
    for kind, name in (("ios", "icon-1024.png"), ("iosdark", "icon-1024-dark.png")):
        write(os.path.join(APP, "ios", "Assets.xcassets", "AppIcon.appiconset", name),
              opaque_png(pictures[f"{kind}1024raw"], 1024))
    if len(sys.argv) == 3 and sys.argv[1] == "--preview":
        for name, data in pictures.items():
            if not name.endswith("raw"):
                write(os.path.join(sys.argv[2], name + ".png"), data)


main()
