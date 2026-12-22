"""Builds Super Matrix's icon and installer artwork from render.html.

    python make_assets.py [version]

Writes (relative to plugins/SuperMatrix):
    Assets/icon.png         512 px  (JUCE ICON_BIG: exe, window and taskbar icon)
    Assets/icon_small.png    64 px  (JUCE ICON_SMALL: simplified small design)
    Assets/icon.ico         16-256 px (installer, uninstaller, shortcuts)
    Assets/icon_1024.png    for docs / store pages
    Installer/wizard_side@{1,2,3}x.png, Installer/wizard_small@{1,2,3}x.png

Needs only Microsoft Edge (headless) and the Python standard library.
"""
import base64, json, os, re, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))          # plugins/SuperMatrix
ASSETS = os.path.join(ROOT, "Assets")
INSTALLER = os.path.join(ROOT, "Installer")
EDGE_PATHS = [r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
              r"C:\Program Files\Microsoft\Edge\Application\msedge.exe"]


def render(version):
    edge = next(p for p in EDGE_PATHS if os.path.exists(p))
    url = "file:///" + os.path.join(HERE, "render.html").replace("\\", "/") + "?v=" + version
    with tempfile.TemporaryDirectory() as profile:
        dom = subprocess.run([edge, "--headless=new", "--disable-gpu", "--no-first-run",
                              "--user-data-dir=" + profile, "--virtual-time-budget=15000",
                              "--dump-dom", url],
                             capture_output=True, text=True, timeout=120).stdout
    m = re.search(r'<pre id="out">(.*?)</pre>', dom, re.S)
    if not m or not m.group(1).startswith("{"):
        sys.exit("render failed: " + (m.group(1)[:200] if m else dom[:400]))
    return json.loads(m.group(1))


def bmp_frame(size, rgba):
    """32-bit BGRA DIB with an all-zero AND mask (alpha carries transparency)."""
    rows = []
    for y in range(size - 1, -1, -1):                   # bottom-up
        row = bytearray()
        for x in range(size):
            i = (y * size + x) * 4
            r, g, b, a = rgba[i:i + 4]
            row += bytes((b, g, r, a))
        rows.append(bytes(row))
    mask_row = ((size + 31) // 32) * 4
    header = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0,
                         size * size * 4 + mask_row * size, 0, 0, 0, 0)
    return header + b"".join(rows) + b"\0" * (mask_row * size)


def write_ico(path, frames):
    """frames: list of (size, bytes). PNG frames for >= 128 px, BMP below."""
    out = struct.pack("<HHH", 0, 1, len(frames))
    offset = 6 + 16 * len(frames)
    blobs = b""
    for size, data in frames:
        dim = 0 if size >= 256 else size
        out += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
        blobs += data
    with open(path, "wb") as f:
        f.write(out + blobs)


def save(path, b64):
    with open(path, "wb") as f:
        f.write(base64.b64decode(b64))


def main():
    version = sys.argv[1] if len(sys.argv) > 1 else ""
    r = render(version)
    os.makedirs(INSTALLER, exist_ok=True)

    save(os.path.join(ASSETS, "icon.png"), r["ico512"]["png"])
    save(os.path.join(ASSETS, "icon_1024.png"), r["ico1024"]["png"])
    save(os.path.join(ASSETS, "icon_small.png"), r["small64"]["png"])

    frames = []
    for s in (16, 20, 24, 32, 40, 48, 64):
        frames.append((s, bmp_frame(s, base64.b64decode(r["ico%d" % s]["rgba"]))))
    for s in (128, 256):
        frames.append((s, base64.b64decode(r["ico%d" % s]["png"])))
    write_ico(os.path.join(ASSETS, "icon.ico"), frames)

    for k, s in ((1, 58), (2, 116), (3, 174)):
        save(os.path.join(INSTALLER, "wizard_small@%dx.png" % k), r["wsmall%d" % s]["png"])
        save(os.path.join(INSTALLER, "wizard_side@%dx.png" % k), r["wside%d" % k]["png"])
    print("ok: icon.png, icon_small.png, icon.ico (%d frames), installer images" % len(frames))


if __name__ == "__main__":
    main()
