# Build tests/open_check.blood, run it, and answer its file dialogs. It opens a real window, so it needs a screen.
# Use:  uvx python tools/open.py [dialogs|icon]
# Without a word, it does both parts. The part `icon` needs blood-slides.exe. Run first: npm run build
# Do not use the mouse or the keyboard during the check.
#
# The check program prints "answer cancel" or "answer <path>" before it opens a dialog.
# This script waits for the dialog, sends keys and a click to the window behind it, and then answers the dialog.
# The window must ignore these keys. Escape would close the program, and Right would show the next file.
# The script sends messages only to windows of the check program. It does not move the real mouse.
# At the end it starts blood-slides.exe and checks the icon of the program file and of the window.

import ctypes
import subprocess
import sys
import threading
import time
from ctypes import wintypes
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CHECK = ROOT / "_local" / "open_check.exe"
FILES = ROOT / "_local" / "open"

# ---------------------------------------------------------------- Windows functions

user32 = ctypes.WinDLL("user32", use_last_error=True)
shell32 = ctypes.WinDLL("shell32", use_last_error=True)
user32.SendMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.SendMessageW.restype = ctypes.c_ssize_t
user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.GetDlgItem.argtypes = [wintypes.HWND, ctypes.c_int]
user32.GetDlgItem.restype = wintypes.HWND
user32.IsWindow.argtypes = [wintypes.HWND]
user32.GetClassLongPtrW.argtypes = [wintypes.HWND, ctypes.c_int]
user32.GetClassLongPtrW.restype = ctypes.c_size_t
EACH_WINDOW = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

WM_SETTEXT, WM_GETICON, WM_COMMAND = 0x000C, 0x007F, 0x0111
WM_KEYDOWN, WM_LBUTTONDOWN = 0x0100, 0x0201
VK_ESCAPE, VK_RIGHT = 0x1B, 0x27
# The places of the two icons in the window class.
LARGE_CLASS_ICON, SMALL_CLASS_ICON = -14, -34
# The parts of the file dialog: the box for the file name, and the numbers of its two buttons.
NAME_BOX, OPEN_BUTTON, CANCEL_BUTTON = 1148, 1, 2


def find_window(pid, class_name, wait=10.0):
    """Wait for a visible window of one process. Return None when it does not come."""
    found = []

    def look(window, _):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
        name = ctypes.create_unicode_buffer(64)
        user32.GetClassNameW(window, name, 64)
        if owner.value == pid and name.value == class_name and user32.IsWindowVisible(window):
            found.append(window)
        return True

    end = time.monotonic() + wait
    while not found and time.monotonic() < end:
        user32.EnumWindows(EACH_WINDOW(look), 0)
        time.sleep(0.05)
    return found[0] if found else None


# ---------------------------------------------------------------- answer the dialogs


def answer(pid, text):
    """Answer one dialog. Return True when it closed."""
    dialog = find_window(pid, "#32770")
    if not dialog:
        print("BAD  no dialog came")
        return False
    time.sleep(0.6)
    behind = find_window(pid, "BloodUiWindowClass")
    for key in (VK_RIGHT, VK_ESCAPE):
        user32.PostMessageW(behind, WM_KEYDOWN, key, 1)
    user32.PostMessageW(behind, WM_LBUTTONDOWN, 1, (400 << 16) | 640)
    time.sleep(0.2)
    if text != "cancel":
        words = ctypes.create_unicode_buffer(text)
        user32.SendMessageW(user32.GetDlgItem(dialog, NAME_BOX), WM_SETTEXT, 0, ctypes.addressof(words))
    user32.PostMessageW(dialog, WM_COMMAND, CANCEL_BUTTON if text == "cancel" else OPEN_BUTTON, 0)
    end = time.monotonic() + 5
    while user32.IsWindow(dialog) and time.monotonic() < end:
        time.sleep(0.05)
    if user32.IsWindow(dialog):
        print("BAD  the dialog did not close")
        return False
    return True


def run_check():
    """Build and run the check program. Return the number of problems."""
    build = ["node", str(ROOT / "tools" / "blood.mjs"), "build", "slides.open_check.main", "--release", "-o", str(CHECK)]
    subprocess.run(build, cwd=ROOT, check=True)
    FILES.mkdir(parents=True, exist_ok=True)
    child = subprocess.Popen([CHECK, FILES], cwd=ROOT, stderr=subprocess.PIPE, encoding="utf-8")
    # A dialog without an answer waits without end. So stop the program after 2 minutes.
    guard = threading.Timer(120, child.kill)
    guard.start()
    bad = 0
    for line in child.stderr:
        print(line, end="", flush=True)
        if line.startswith("answer "):
            bad += not answer(child.pid, line[7:].rstrip("\n"))
    code = child.wait()
    guard.cancel()
    print(f"exit code {code}")
    return bad + (code != 0)


# ---------------------------------------------------------------- the icon


def check_icon():
    """Check the icon of blood-slides.exe and of its window. Return the number of problems."""
    program = ROOT / "blood-slides.exe"
    count = shell32.ExtractIconExW(str(program), -1, None, None, 0)
    child = subprocess.Popen([program])
    try:
        window = find_window(child.pid, "BloodUiWindowClass")
        time.sleep(0.5)
        # The title bar uses the small icon (0). The taskbar uses the large icon (1).
        # Windows takes the icon of the window. When it has none, Windows takes the icon of the window class.
        icons = [window and (user32.SendMessageW(window, WM_GETICON, size, 0) or user32.GetClassLongPtrW(window, of_class))
                 for size, of_class in ((0, SMALL_CLASS_ICON), (1, LARGE_CLASS_ICON))]
    finally:
        child.kill()
    print(f"window: {bool(window)}, icons in the program file: {count}, title bar icon: {bool(icons[0])}, taskbar icon: {bool(icons[1])}")
    return int(count < 1) + sum(not icon for icon in icons)


if __name__ == "__main__":
    only = sys.argv[1] if len(sys.argv) > 1 else "all"
    problems = 0
    if only in ("all", "dialogs"):
        problems += run_check()
    if only in ("all", "icon"):
        problems += check_icon()
    print(f"problems: {problems}")
    sys.exit(1 if problems else 0)
