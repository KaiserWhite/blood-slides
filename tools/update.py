# Check the update parts that need the network or a window: the download, the question, and the check in the real program.
# Use:  uvx python tools/update.py
# Run first:  npm run build
#             node tools/blood.mjs build slides.update_check.main --release -o _local/update_check.exe
#
# All windows open on a hidden desktop, so the check does not disturb the user.
# The script downloads one small file of a public GitHub release (the program `gh`). It never starts a downloaded file.
# The real program stores the time of its last check in the registry. The script puts the old value back.

import ctypes
import json
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.request
import winreg
from ctypes import wintypes
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PROGRAM = ROOT / "blood-slides.exe"
CHECK = ROOT / "_local" / "update_check.exe"
WORK = ROOT / "_local" / "update"
SAMPLE = "https://api.github.com/repos/cli/cli/releases/latest"
GOOD, BAD_DIGEST, NOT_HTTPS = "200", "-2146869232", "-2147024809"
KEY, VALUE = r"Software\Blood-slides", "LastUpdateCheck"

# ---------------------------------------------------------------- Windows functions

user32 = ctypes.WinDLL("user32", use_last_error=True)
kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
psapi = ctypes.WinDLL("psapi", use_last_error=True)
user32.CreateDesktopW.restype = wintypes.HANDLE
user32.SetThreadDesktop.argtypes = [wintypes.HANDLE]
user32.SendMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, ctypes.c_void_p]
user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.GetDlgItem.argtypes = [wintypes.HWND, ctypes.c_int]
user32.GetDlgItem.restype = wintypes.HWND
kernel32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
kernel32.TerminateProcess.argtypes = [wintypes.HANDLE, wintypes.UINT]
psapi.GetProcessMemoryInfo.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.DWORD]
EACH_WINDOW = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

WM_GETTEXT, WM_COMMAND = 0x000D, 0x0111
UPDATE_NOW, LATER, TEXT = 1, 2, 0xFFFF
DESKTOP = "blood-slides-check"


class StartupInfo(ctypes.Structure):
    _fields_ = [("cb", wintypes.DWORD), ("reserved", wintypes.LPWSTR), ("desktop", wintypes.LPWSTR), ("title", wintypes.LPWSTR),
                ("numbers", wintypes.DWORD * 8), ("show", wintypes.WORD), ("reserved2", wintypes.WORD), ("reserved3", ctypes.c_void_p),
                ("stdin", wintypes.HANDLE), ("stdout", wintypes.HANDLE), ("stderr", wintypes.HANDLE)]


class ProcessInfo(ctypes.Structure):
    _fields_ = [("process", wintypes.HANDLE), ("thread", wintypes.HANDLE), ("pid", wintypes.DWORD), ("tid", wintypes.DWORD)]


class Memory(ctypes.Structure):
    _fields_ = [("cb", wintypes.DWORD), ("faults", wintypes.DWORD), ("sizes", ctypes.c_size_t * 9)]


def start(program, words=""):
    """Start a program on the hidden desktop."""
    info, child = StartupInfo(), ProcessInfo()
    info.cb, info.desktop = ctypes.sizeof(info), DESKTOP
    line = ctypes.create_unicode_buffer(f'"{program}" {words}')
    if not kernel32.CreateProcessW(None, line, None, None, False, 0, None, str(ROOT), ctypes.byref(info), ctypes.byref(child)):
        raise ctypes.WinError(ctypes.get_last_error())
    return child


def find_window(pid, class_name, wait=15.0):
    """Wait for a visible window of one process on the hidden desktop."""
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


def text_of(dialog, item):
    words = ctypes.create_unicode_buffer(512)
    user32.SendMessageW(user32.GetDlgItem(dialog, item), WM_GETTEXT, 512, ctypes.addressof(words))
    return words.value


def private_mb(child):
    """Give the private bytes of a program in MB."""
    memory = Memory()
    memory.cb = ctypes.sizeof(memory)
    psapi.GetProcessMemoryInfo(child.process, ctypes.byref(memory), memory.cb)
    # The size at place 6 is PagefileUsage. Windows also calls it private bytes.
    return memory.sizes[6] / 1024 / 1024


# ---------------------------------------------------------------- results

problems = 0


def judge(name, good, more=""):
    global problems
    problems += not good
    print(f"{'ok  ' if good else 'BAD '} {name} {more}", flush=True)


# ---------------------------------------------------------------- the download


def temp_folders():
    return set(Path(tempfile.gettempdir()).glob("blood-slides-update-*"))


def check_download():
    """Download a real file with a right and a wrong SHA-256. No file can stay."""
    request = urllib.request.Request(SAMPLE, headers={"User-Agent": "release-check"})
    with urllib.request.urlopen(request, timeout=30) as answer:
        assets = json.load(answer)["assets"]
    asset = next(a for a in assets if a["name"].endswith("checksums.txt"))
    url, digest = asset["browser_download_url"], asset["digest"].removeprefix("sha256:")
    wrong = ("1" if digest[0] == "0" else "0") + digest[1:]
    before = temp_folders()
    cases = [("a right SHA-256 passes", url, digest, GOOD), ("a wrong SHA-256 fails", url, wrong, BAD_DIGEST),
             ("an address without HTTPS fails", url.replace("https:", "http:"), digest, NOT_HTTPS), ("a missing file fails", url + "x", digest, "404")]
    runs = [subprocess.Popen([CHECK, "load", address, sha], stdout=subprocess.PIPE, text=True) for _, address, sha, _ in cases]
    for (name, _, _, want), run in zip(cases, runs):
        got = run.communicate(timeout=60)[0].strip()
        judge(name, got == want, f"(result {got})")
    judge("no downloaded file stays", temp_folders() == before)


# ---------------------------------------------------------------- the question


def check_question():
    """Look at the two buttons, and answer with "Later"."""
    child = start(CHECK, "ask")
    try:
        dialog = find_window(child.pid, "#32770")
        time.sleep(0.3)
        names = (text_of(dialog, UPDATE_NOW), text_of(dialog, LATER)) if dialog else None
        judge("the question has the two buttons", names == ("Update now", "Later"), str(names))
        if dialog:
            user32.PostMessageW(dialog, WM_COMMAND, LATER, 0)
        judge("the question closes", kernel32.WaitForSingleObject(child.process, 5000) == 0)
    finally:
        kernel32.TerminateProcess(child.process, 1)


# ---------------------------------------------------------------- the real program


def read_message(child, name):
    """Read a message of the program and close it."""
    dialog = find_window(child.pid, "#32770", 40)
    time.sleep(0.3)
    text = text_of(dialog, TEXT) if dialog else ""
    # Without a release, GitHub answers 404, and the program is up to date.
    judge(f"{name} gives a message", "up to date" in text or "is available" in text, repr(text))
    if dialog:
        # The number of a message with one OK button is 2. In the question, 2 is "Later".
        user32.PostMessageW(dialog, WM_COMMAND, LATER, 0)


def check_manual():
    """Check with Ctrl+U and with the button in an empty window. Show the memory before and after."""
    child = start(CHECK, "window")
    try:
        find_window(child.pid, "BloodUiWindowClass")
        time.sleep(3)
        before = private_mb(child)
        read_message(child, "Ctrl+U")
        time.sleep(2)
        after = private_mb(child)
        read_message(child, "the button")
        judge("the window closes", kernel32.WaitForSingleObject(child.process, 10000) == 0)
        print(f"     private bytes with Ctrl+U: {before:.1f} MB before, {after:.1f} MB after the message")
    finally:
        kernel32.TerminateProcess(child.process, 1)


def read_value():
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, KEY) as key:
            return winreg.QueryValueEx(key, VALUE)
    except FileNotFoundError:
        return None


def write_value(old):
    """Store a value, or remove it when `old` is None."""
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, KEY, 0, winreg.KEY_SET_VALUE) as key:
        if old:
            winreg.SetValueEx(key, VALUE, 0, old[1], old[0])
        else:
            winreg.DeleteValue(key, VALUE)


def has_key():
    try:
        winreg.OpenKey(winreg.HKEY_CURRENT_USER, KEY).Close()
        return True
    except FileNotFoundError:
        return False


def restore_value(old, had_key):
    if read_value() != old:
        write_value(old)
    if not had_key and has_key():
        winreg.DeleteKey(winreg.HKEY_CURRENT_USER, KEY)


def make_copy(name, installed):
    """Copy the program. An installed copy has the uninstaller next to it. Here it is an empty file."""
    folder = WORK / name
    folder.mkdir(parents=True, exist_ok=True)
    shutil.copy2(PROGRAM, folder / "blood-slides.exe")
    if installed:
        (folder / "unins000.exe").touch()
    return folder / "blood-slides.exe"


def run_copy(program, step):
    """Open one empty window, wait 4 seconds and do a step. Always stop the program."""
    child = start(program)
    try:
        window = find_window(child.pid, "BloodUiWindowClass")
        time.sleep(4)
        return step(window, child)
    finally:
        kernel32.TerminateProcess(child.process, 1)


def silent(window, child):
    return private_mb(child), find_window(child.pid, "#32770", 1)


def check_program():
    """Compare a copy that is not installed, an installed copy, and a check with the button."""
    old, had_key = read_value(), has_key()
    try:
        if old:
            write_value(None)
        plain, installed = make_copy("plain", False), make_copy("installed", True)
        idle, _ = run_copy(plain, silent)
        judge("a copy that is not installed does not check", read_value() is None)
        checked, dialog = run_copy(installed, silent)
        first = read_value()
        judge("an installed copy checks and stays silent", bool(first) and not dialog, f"(value {first})")
        again, _ = run_copy(installed, silent)
        judge("a second start on the same day does not check", read_value() == first)
        print(f"     private bytes after 4 seconds: {idle:.1f} MB without a check, {checked:.1f} MB with a silent check, {again:.1f} MB on the same day")
        check_manual()
    finally:
        restore_value(old, had_key)
    judge("the registry has its old value", read_value() == old and has_key() == had_key)


if __name__ == "__main__":
    desktop = user32.CreateDesktopW(DESKTOP, None, None, 0, 0x10000000, None)
    if not desktop or not user32.SetThreadDesktop(desktop):
        raise ctypes.WinError(ctypes.get_last_error())
    check_download()
    check_question()
    check_program()
    print(f"problems: {problems}")
    sys.exit(1 if problems else 0)
