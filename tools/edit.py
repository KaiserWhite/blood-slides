# Check the edit panel in the real window. This script makes test files, runs tests/edit_check.blood,
# and compares each copy with the result of Pillow, a different picture library. It needs a screen.
# Use:  uvx --with pillow python tools/edit.py
# Do not use the mouse or the keyboard during the check. It needs about one minute.
#
# All files are in _local/edit. The script makes this folder new at each start.
# The first lines of tests/edit_check.blood explain the lines that this script reads.

import ctypes
import hashlib
import io
import shutil
import subprocess
import sys
import threading
import time
from ctypes import wintypes
from pathlib import Path

from PIL import Image, ImageChops, ImageCms, ImageDraw, ImageStat, TiffImagePlugin, TiffTags

sys.path.insert(0, str(Path(__file__).resolve().parent))
from open import ROOT, find_window, user32  # noqa: E402

CHECK = ROOT / "_local" / "edit_check.exe"
FILES = ROOT / "_local" / "edit"
ASSETS = ROOT / "_local" / "assets"

# EXIF tags: camera maker, orientation, program, and the tables for the exposure and the place.
MAKER, ORIENTATION, PROGRAM, DETAILS, PLACE = 0x010F, 0x0112, 0x0131, 0x8769, 0x8825
EXPOSURE, PIXELS_WIDE, PIXELS_HIGH = 0x829A, 0xA002, 0xA003
WM_COMMAND = 0x0111

# ---------------------------------------------------------------- test files


def photo_data(width, height, orientation):
    """Make EXIF data as a camera writes it."""
    exif = Image.Exif()
    exif[MAKER] = "Blood Camera"
    exif[ORIENTATION] = orientation
    exif[PROGRAM] = "check"
    exif.get_ifd(DETAILS).update({EXPOSURE: 0.01, PIXELS_WIDE: width, PIXELS_HIGH: height})
    exif.get_ifd(PLACE).update({1: "N", 2: (47.0, 30.0, 0.0)})
    return exif


def tiff_tables(width, height):
    """Make the same photo data for a TIFF. Pillow writes the two inner tables only in this form."""
    tags = TiffImagePlugin.ImageFileDirectory_v2()
    data = photo_data(width, height, 1)
    for tag, value in data.items():
        tags[tag] = value
    for place in (DETAILS, PLACE):
        tags.tagtype[place] = TiffTags.LONG
        tags[place] = dict(data.get_ifd(place))
    return tags


def scene(size):
    """Draw a picture with many colors, fine detail, and a different color in each corner."""
    w, h = size
    across = Image.linear_gradient("L").rotate(90).resize(size)
    down = Image.linear_gradient("L").resize(size)
    noise = Image.effect_noise((w // 4, h // 4), 60).resize(size)
    img = Image.merge("RGB", (across, down, noise))
    draw = ImageDraw.Draw(img)
    draw.rectangle((0, 0, w // 6, h // 6), fill=(220, 30, 30))
    draw.rectangle((w - w // 6, 0, w, h // 6), fill=(30, 220, 30))
    draw.ellipse((w // 3, h // 3, w // 2, h // 2), fill=(250, 250, 40))
    return img


def make_files():
    """Make the folder with the test files."""
    shutil.rmtree(FILES, ignore_errors=True)
    # The pictures of the window go in their own folder, so they do not change the file list of the program.
    (FILES / "shots").mkdir(parents=True)
    profile = ImageCms.ImageCmsProfile(ImageCms.createProfile("sRGB")).tobytes()
    size = (6000, 4000)
    scene(size).save(FILES / "photo.jpg", quality=92, exif=photo_data(*size, 6), icc_profile=profile)
    clear = scene((600, 400)).convert("RGBA")
    clear.putalpha(Image.radial_gradient("L").resize((600, 400)))
    clear.save(FILES / "clear.png", icc_profile=profile)
    clear.save(FILES / "lost.png")
    scene((1200, 800)).save(FILES / "camera.tif", tiffinfo=tiff_tables(1200, 800), icc_profile=profile)
    shutil.copy(ASSETS / "sample.heic", FILES / "camera.heic")
    shutil.copy(ASSETS / "anim.gif", FILES / "moving.gif")
    shutil.copy(ROOT / "_local" / "rotate" / "raw6.dng", FILES / "raw.dng")


def digests():
    """Give a check number for each test file, so a change of an original shows."""
    return {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in FILES.iterdir() if p.is_file() and "(edited" not in p.name}


# ---------------------------------------------------------------- memory


class Counters(ctypes.Structure):
    """PROCESS_MEMORY_COUNTERS_EX of Windows. Only the last value counts here: the private bytes."""
    _fields_ = [("cb", wintypes.DWORD), ("faults", wintypes.DWORD)] + [(f"n{i}", ctypes.c_size_t) for i in range(9)]


psapi = ctypes.WinDLL("psapi")
psapi.GetProcessMemoryInfo.argtypes = [wintypes.HANDLE, ctypes.POINTER(Counters), wintypes.DWORD]


class Meter:
    """Measure the private bytes of the check program. A thread looks for the peak every 2 milliseconds."""

    def __init__(self, child):
        self.child, self.top, self.name = child, 0.0, ""
        threading.Thread(target=self.watch, daemon=True).start()

    def now(self):
        c = Counters()
        c.cb = ctypes.sizeof(c)
        psapi.GetProcessMemoryInfo(int(self.child._handle), ctypes.byref(c), c.cb)
        return c.n8 / 2**20

    def watch(self):
        while self.child.poll() is None:
            self.top = max(self.top, self.now())
            time.sleep(0.002)

    def peak(self, name):
        if name == "end":
            print(f"{self.top:7.1f} MB at most: {self.name}")
        self.name, self.top = name, 0.0


# ---------------------------------------------------------------- compare the copies


def expected(original, turns, mirror, x, y, cw, ch, w, h, flat):
    """Do the same steps with Pillow: upright, mirror, turn, crop, resize, white paper."""
    img = Image.open(FILES / original)
    if img.getexif().get(ORIENTATION) == 6:
        img = img.transpose(Image.Transpose.ROTATE_270)
    if mirror:
        img = img.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    # Pillow counts turns to the left.
    img = [img, *(img.transpose(t) for t in (Image.Transpose.ROTATE_270, Image.Transpose.ROTATE_180, Image.Transpose.ROTATE_90))][turns]
    img = img.crop((x, y, x + cw, y + ch))
    if img.size != (w, h):
        img = img.resize((w, h), Image.LANCZOS)
    if flat and img.mode == "RGBA":
        img = Image.alpha_composite(Image.new("RGBA", img.size, "white"), img).convert("RGB")
    return img


def difference(a, b):
    """Give the mean and the largest difference of the color values."""
    stat = ImageStat.Stat(ImageChops.difference(a, b))
    return max(stat.mean), max(high for _, high in stat.extrema)


def as_jpeg(img, quality):
    """Store a picture as a JPEG in memory with Pillow and read it again. This shows the normal loss of a JPEG."""
    data = io.BytesIO()
    img.save(data, "JPEG", quality=quality, subsampling=0)
    return Image.open(data)


def data_problems(path, size):
    """Check the photo data of a JPEG copy."""
    with Image.open(path) as img:
        exif, profile = img.getexif(), img.info.get("icc_profile")
    details, bad = exif.get_ifd(DETAILS), []
    if exif.get(ORIENTATION, 1) != 1:
        bad.append(f"orientation {exif.get(ORIENTATION)}")
    if exif.get(MAKER) != "Blood Camera" or abs(float(details.get(EXPOSURE, 0)) - 0.01) > 1e-6:
        bad.append(f"camera data {dict(exif)} {details}")
    if exif.get_ifd(PLACE).get(1) != "N":
        bad.append("no GPS place")
    if (details.get(PIXELS_WIDE), details.get(PIXELS_HIGH)) != size:
        bad.append(f"size in EXIF {details.get(PIXELS_WIDE)} x {details.get(PIXELS_HIGH)}")
    return bad + ([] if profile else ["no color profile"])


def profile_problems(copy, original):
    """Check that a PNG or WebP copy has the same color profile as its original."""
    with Image.open(FILES / original) as img:
        want = img.info.get("icc_profile")
    return [] if want and copy.info.get("icc_profile") == want else ["different color profile"]


def compare(line):
    """Compare one copy with the result of Pillow. Return the number of problems."""
    original, name, numbers = line.split("|")
    turns, mirror, x, y, cw, ch, w, h, quality = map(int, numbers.split())
    copy = Image.open(FILES / name)
    bad = [] if copy.size == (w, h) else [f"size {copy.size}, not {(w, h)}"]
    text = "size only"
    flat = copy.format in ("JPEG", "BMP")
    if not original.endswith((".heic", ".dng")) and not bad:
        mode = "RGB" if flat or original == "photo.jpg" else "RGBA"
        want = expected(original, turns, mirror, x, y, cw, ch, w, h, flat).convert(mode)
        mean, most = difference(copy.convert(mode), want)
        text = f"mean difference {mean:.2f}, largest {most}"
        # A JPEG loses detail. The loss must not be much larger than the loss of Pillow at the same quality.
        # The other formats keep each pixel. Only the filter for a new size and the JPEG reader differ a little.
        limit = 0.5
        if copy.format == "JPEG":
            limit = difference(as_jpeg(want, quality), want)[0] * 1.2 + 0.5
            text += f", limit {limit:.2f}"
        if mean > limit:
            bad.append("different content")
    if copy.format in ("PNG", "WEBP"):
        bad += profile_problems(copy, original)
        text += f", profile of {len(copy.info.get('icc_profile') or b'')} bytes"
    if copy.format == "JPEG" and original in ("photo.jpg", "camera.tif"):
        bad += data_problems(FILES / name, (w, h))
    if copy.format == "JPEG" and original in ("camera.heic", "raw.dng"):
        print(f"     photo data of the copy of {original}:", {k: str(v)[:40] for k, v in copy.getexif().items()})
    print(f"{'BAD ' if bad else 'ok  '} {copy.format} {name} from {original}, {w} x {h}, {text} {bad or ''}", flush=True)
    return len(bad)


# ---------------------------------------------------------------- run


def answer(child, text):
    """Read the message that comes, compare its text, and close it with OK."""
    dialog = find_window(child.pid, "#32770")
    if not dialog:
        print("BAD  no message came")
        return 1
    parts = []
    collect = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

    def look(window, _):
        words = ctypes.create_unicode_buffer(512)
        user32.GetWindowTextW(window, words, 512)
        parts.append(words.value)
        return True

    user32.EnumChildWindows(dialog, collect(look), 0)
    user32.PostMessageW(dialog, WM_COMMAND, 1, 0)
    good = text in parts
    print(f"{'ok  ' if good else 'BAD '} message {parts}")
    return int(not good)


def run():
    """Run the check program and handle its lines. Return the number of problems."""
    build = ["node", str(ROOT / "tools" / "blood.mjs"), "build", "slides.edit_check.main", "--release", "-o", str(CHECK)]
    subprocess.run(build, cwd=ROOT, check=True)
    child = subprocess.Popen([CHECK, FILES], cwd=ROOT, stderr=subprocess.PIPE, encoding="utf-8")
    guard = threading.Timer(180, child.kill)
    guard.start()
    meter, bad, copies = Meter(child), 0, []
    for line in map(str.rstrip, child.stderr):
        word, _, rest = line.partition(" ")
        if word == "memory":
            print(f"{meter.now():7.1f} MB: {rest}", flush=True)
        elif word == "peak":
            meter.peak(rest)
        elif word == "answer":
            bad += answer(child, rest)
        elif word == "copy":
            copies.append(rest)
        else:
            print(line, flush=True)
            bad += line.startswith("BAD")
    code = child.wait()
    guard.cancel()
    print(f"exit code {code}")
    # Compare after the run, so the work of Pillow does not disturb the measured times.
    return bad + sum(compare(line) for line in copies) + (code != 0)


def main():
    make_files()
    before = digests()
    problems = run()
    same = digests() == before
    print(f"{'ok  ' if same else 'BAD '} all original files have the same bytes")
    problems += not same
    print(f"problems: {problems}")
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()
