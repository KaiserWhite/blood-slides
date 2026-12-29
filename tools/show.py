# Check the slideshow in the real window. It needs a screen and about 2 minutes.
# Use:  uvx --with pillow python tools/show.py [steps|window|cost]
# Without a word, it does all three parts. `window` and `cost` need blood-slides.exe. Run first: npm run build
# Do not use the mouse or the keyboard during the check.
#
# steps:  build and run tests/show_check.blood. It checks the order, the fade, the pause and the bad files.
# window: start blood-slides.exe as a normal, a maximized and a full screen window. Check that the show gives each
#         state back, that a held Escape does not close the program, and that the PC stays awake during the show.
# cost:   measure the memory and the processor time of a show with 24 megapixel photos.
# The script sends messages only to windows of the programs that it starts. All files are in _local/show.

import ctypes
import shutil
import subprocess
import sys
import threading
import time
from ctypes import wintypes
from pathlib import Path

from PIL import Image, ImageDraw

sys.path.insert(0, str(Path(__file__).resolve().parent))
from edit import ORIENTATION, Counters, psapi, scene  # noqa: E402
from open import ROOT, find_window, user32  # noqa: E402

CHECK = ROOT / "_local" / "show_check.exe"
PROGRAM = ROOT / "blood-slides.exe"
FILES = ROOT / "_local" / "show"

# ---------------------------------------------------------------- Windows functions

kernel32 = ctypes.WinDLL("kernel32")
powrprof = ctypes.WinDLL("powrprof")
kernel32.QueryProcessCycleTime.argtypes = [wintypes.HANDLE, ctypes.POINTER(ctypes.c_uint64)]
kernel32.GetCurrentProcess.restype = wintypes.HANDLE
user32.GetWindowLongPtrW.argtypes = [wintypes.HWND, ctypes.c_int]
user32.GetWindowLongPtrW.restype = ctypes.c_ssize_t
user32.GetWindowRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
user32.SendMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.c_void_p]
user32.GetCursor.restype = wintypes.HANDLE
user32.IsZoomed.argtypes = [wintypes.HWND]
user32.ShowWindow.argtypes = [wintypes.HWND, ctypes.c_int]

WM_KEYDOWN, WM_KEYUP, WM_LBUTTONDOWN, WM_LBUTTONUP = 0x0100, 0x0101, 0x0201, 0x0202
VK_ESCAPE, VK_SPACE, VK_F5, VK_F7, VK_F11 = 0x1B, 0x20, 0x74, 0x76, 0x7A
GWL_STYLE, SW_MAXIMIZE, SYSTEM_EXECUTION_STATE = -16, 3, 16
DISPLAY_REQUIRED = 2
WM_SETCURSOR, HTCLIENT = 0x0020, 1
# Bit 30 of a key message marks the repeat of a held key.
REPEAT = 1 | (1 << 30)


def key(window, code, repeats=0):
    """Press a key, hold it for some repeats, and release it."""
    user32.PostMessageW(window, WM_KEYDOWN, code, 1)
    for _ in range(repeats):
        time.sleep(0.03)
        user32.PostMessageW(window, WM_KEYDOWN, code, REPEAT)
    user32.PostMessageW(window, WM_KEYUP, code, REPEAT | (1 << 31) - (1 << 32))


def look(window):
    """Give the place and the state of a window: the rectangle, maximized, and the style."""
    r = wintypes.RECT()
    user32.GetWindowRect(window, ctypes.byref(r))
    return (r.left, r.top, r.right, r.bottom), bool(user32.IsZoomed(window)), user32.GetWindowLongPtrW(window, GWL_STYLE) & 0xCF0000


def is_awake():
    """Report whether a program asks Windows to keep the screen on."""
    state = wintypes.ULONG()
    powrprof.CallNtPowerInformation(SYSTEM_EXECUTION_STATE, None, 0, ctypes.byref(state), 4)
    return bool(state.value & DISPLAY_REQUIRED)


def flag_is_free():
    """Report whether no other program keeps the screen on. The flag is shared by the whole PC."""
    for _ in range(20):
        if is_awake():
            return False
        time.sleep(0.2)
    return True


def judge_sleep(name, free, good):
    """Judge a result of the flag. Skip it when another program holds the flag, because it then proves nothing."""
    if not free:
        print(f"skip {name}: a different program keeps the screen on", flush=True)
        return 0
    return judge(name, good)


def pointer_shows(window):
    """Ask the window for its pointer. This also works while the mouse is on a different screen."""
    user32.SendMessageW(window, WM_SETCURSOR, window, HTCLIENT)
    ours, theirs = kernel32.GetCurrentThreadId(), user32.GetWindowThreadProcessId(window, None)
    if not user32.AttachThreadInput(ours, theirs, True):
        raise OSError("cannot read the pointer of the window")
    pointer = user32.GetCursor()
    user32.AttachThreadInput(ours, theirs, False)
    return bool(pointer)


def private_mb(child):
    c = Counters()
    c.cb = ctypes.sizeof(c)
    psapi.GetProcessMemoryInfo(int(child._handle), ctypes.byref(c), c.cb)
    return c.n8 / 2**20


def cycles(process):
    """Count the processor cycles of a program. The normal processor time has steps of 15 ms, which is too coarse here."""
    count = ctypes.c_uint64()
    kernel32.QueryProcessCycleTime(process, ctypes.byref(count))
    return count.value


def measure_speed():
    """Give the number of cycles in one millisecond. Keep one processor busy for a short time to find it."""
    own, begin = kernel32.GetCurrentProcess(), time.perf_counter()
    first = cycles(own)
    while time.perf_counter() - begin < 0.2:
        pass
    return (cycles(own) - first) / 200


# ---------------------------------------------------------------- test files


def make_small_files():
    """Make the files that tests/show_check.blood describes in its first lines."""
    shutil.rmtree(FILES, ignore_errors=True)
    for name in ("shots", "show", "lone"):
        (FILES / name).mkdir(parents=True)
    show, lone = FILES / "show", FILES / "lone"
    Image.new("RGB", (6000, 2000), (255, 0, 0)).save(show / "1.png")
    Image.new("RGB", (2000, 6000), (0, 255, 0)).save(show / "2.png")
    (show / "3.jpg").write_bytes(b"\xff\xd8 this is not a picture")
    exif = Image.Exif()
    exif[ORIENTATION] = 6
    Image.new("RGB", (6000, 4000), (0, 0, 255)).save(show / "4.jpg", exif=exif)
    frames = []
    for i in range(21):
        frame = Image.new("RGB", (640, 480), (40, 40, 60))
        ImageDraw.Draw(frame).rectangle((i * 28, 200, i * 28 + 60, 280), fill=(250, 200, 40))
        frames.append(frame)
    frames[0].save(show / "5.gif", save_all=True, append_images=frames[1:], duration=100, loop=0)
    Image.new("RGB", (800, 600), (200, 200, 200)).save(lone / "good.png")
    (lone / "a.jpg").write_bytes(b"\xff\xd8 bad")
    (lone / "z.png").write_bytes(b"bad")


def make_photos():
    """Make four photos of 24 megapixels with much detail."""
    folder = FILES / "photos"
    if folder.exists():
        return folder
    folder.mkdir(parents=True)
    first = scene((6000, 4000))
    turns = (None, Image.Transpose.FLIP_LEFT_RIGHT, Image.Transpose.ROTATE_180, Image.Transpose.FLIP_TOP_BOTTOM)
    for i, turn in enumerate(turns):
        (first if turn is None else first.transpose(turn)).save(folder / f"{i + 1}.jpg", quality=92)
    return folder


# ---------------------------------------------------------------- results


def judge(name, good, more=""):
    print(f"{'ok  ' if good else 'BAD '} {name} {more}", flush=True)
    return int(not good)


# ---------------------------------------------------------------- steps


def check_steps():
    """Build and run the check program. Return the number of problems."""
    build = ["node", str(ROOT / "tools" / "blood.mjs"), "build", "slides.show_check.main", "--release", "-o", str(CHECK)]
    subprocess.run(build, cwd=ROOT, check=True)
    child = subprocess.Popen([CHECK, FILES], cwd=ROOT, stderr=subprocess.PIPE, encoding="utf-8")
    guard = threading.Timer(120, child.kill)
    guard.start()
    bad = 0
    for line in map(str.rstrip, child.stderr):
        print(line, flush=True)
        bad += line.startswith("BAD")
    code = child.wait()
    guard.cancel()
    print(f"exit code {code}")
    return bad + (code != 0)


# ---------------------------------------------------------------- window


def start(path):
    """Start blood-slides.exe with a file. Give the program and its window."""
    child = subprocess.Popen([PROGRAM, path], cwd=ROOT)
    window = find_window(child.pid, "BloodUiWindowClass")
    time.sleep(1.0)
    return child, window


def prepare_state(window, state):
    if state == "maximized":
        user32.ShowWindow(window, SW_MAXIMIZE)
    if state == "full screen":
        key(window, VK_F11)
    time.sleep(0.8)


def check_state(child, window, state):
    """Start and end the show in one state of the window. Return the number of problems."""
    prepare_state(window, state)
    before, free, shown = look(window), flag_is_free(), pointer_shows(window)
    key(window, VK_F5, repeats=6)
    time.sleep(1.6)
    now = look(window)
    screen = (user32.GetSystemMetrics(0), user32.GetSystemMetrics(1))
    size = (now[0][2] - now[0][0], now[0][3] - now[0][1])
    bad = judge(f"{state}: the show has the full screen, also with a held F5", size == screen and now[2] == 0, f"{size}")
    bad += judge_sleep(f"{state}: the PC stays awake", free, is_awake())
    bad += judge(f"{state}: the pointer is hidden", shown and not pointer_shows(window))
    key(window, VK_F11)
    key(window, VK_SPACE, repeats=5)
    time.sleep(0.4)
    bad += judge(f"{state}: F11 does nothing", look(window) == now)
    bad += judge_sleep(f"{state}: the PC can sleep in a pause", free, not is_awake())
    if state == "maximized":
        # A double click must end the show and not zoom.
        for _ in range(2):
            user32.PostMessageW(window, WM_LBUTTONDOWN, 1, (300 << 16) | 300)
            user32.PostMessageW(window, WM_LBUTTONUP, 0, (300 << 16) | 300)
    else:
        key(window, VK_ESCAPE, repeats=20)
    time.sleep(0.8)
    after = look(window)
    bad += judge(f"{state}: the window is as before", child.poll() is None and after == before, f"{before} {after}")
    bad += judge(f"{state}: the pointer shows again", pointer_shows(window))
    return bad + judge_sleep(f"{state}: the PC can sleep after the show", free, not is_awake())


def check_window():
    bad = 0
    for state in ("normal", "maximized", "full screen"):
        child, window = start(FILES / "show" / "1.png")
        try:
            bad += check_state(child, window, state)
        finally:
            child.kill()
    return bad


# ---------------------------------------------------------------- cost


def watch(child, seconds):
    """Read the memory and the processor time every 20 milliseconds. Give a list of (time, MB, ms)."""
    speed = measure_speed()
    begin, out = time.monotonic(), []
    while (now := time.monotonic() - begin) < seconds:
        out.append((now, private_mb(child), cycles(int(child._handle)) / speed))
        time.sleep(0.02)
    return out


def used(samples, start_s, end_s):
    """Give the processor time between two times."""
    part = [ms for at, _, ms in samples if start_s <= at <= end_s]
    return part[-1] - part[0]


def measure_cost():
    """Print the numbers of a show with four large photos. The fades start 5 and 11 and 17 seconds after F5."""
    child, window = start(make_photos() / "1.jpg")
    try:
        time.sleep(1)
        print(f"{private_mb(child):7.1f} MB in the window", flush=True)
        # Full screen alone also costs memory, so compare the show with it.
        for _ in range(2):
            key(window, VK_F11)
            time.sleep(1)
        print(f"{private_mb(child):7.1f} MB before the show, after full screen with F11", flush=True)
        key(window, VK_F5)
        samples = watch(child, 24.5)
        print(f"{max(mb for _, mb, _ in samples):7.1f} MB at most during the show")
        for at in (4, 8, 11.6, 15, 21):
            print(f"{next(mb for t, mb, _ in samples if t >= at):7.1f} MB, {at} seconds after the start")
        for from_s, to_s, name in ((2, 4.8, "rest"), (5.2, 6, "fade"), (6.1, 7.5, "decode"), (7.5, 10.8, "rest"),
                                   (11.2, 12, "fade"), (13.6, 16.8, "rest"), (17.2, 18, "fade"), (19.6, 22.8, "rest")):
            print(f"{used(samples, from_s, to_s):7.1f} ms of processor time from {from_s} to {to_s} seconds: {name}")
        key(window, VK_ESCAPE)
        time.sleep(3)
        print(f"{private_mb(child):7.1f} MB after the show")
        # More shows must not make the program larger.
        for _ in range(3):
            key(window, VK_F5)
            time.sleep(6.5)
            key(window, VK_ESCAPE)
            time.sleep(1.5)
            print(f"{private_mb(child):7.1f} MB after one more show")
        return judge("the program still runs", child.poll() is None)
    finally:
        child.kill()


if __name__ == "__main__":
    only = sys.argv[1] if len(sys.argv) > 1 else "all"
    parts = {"steps": check_steps, "window": check_window, "cost": measure_cost}
    if only != "cost":
        make_small_files()
    problems = sum(run() for name, run in parts.items() if only in ("all", name))
    print(f"problems: {problems}")
    sys.exit(1 if problems else 0)
