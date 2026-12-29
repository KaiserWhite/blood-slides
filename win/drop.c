// Drag and drop: the window accepts one dropped file.
// `pkg/ui` has no drag and drop on Windows. This file puts its own message function in front of
// the function of `pkg/ui`. It handles the drop message, stops some keys and clicks
// that could delete a wrong file, and passes on all other messages.
// Related: win/native.h describes each function. src/main.blood asks for a dropped file after each turn.
//
// All functions run on the thread of the window, so the shared data needs no lock.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include <stdlib.h>

#include "native.h"

// The message function of `pkg/ui`, and the path of the last dropped file (NULL = none).
static WNDPROC next_proc;
static wchar_t *dropped;
// What Windows does for the program at this moment. win/files.c sets one of the SLIDES_ values of win/native.h.
static int32_t busy = SLIDES_FREE;

// ---------------------------------------------------------------- receive a drop

// Keep the path of the first file. When the user drops many files, the program ignores the others.
static void keep_first(HDROP drop) {
    UINT count = DragQueryFileW(drop, 0, NULL, 0);
    wchar_t *path = count > 0 ? calloc((size_t)count + 1, sizeof(wchar_t)) : NULL;
    if (path) {
        DragQueryFileW(drop, 0, path, count + 1);
        free(dropped);
        dropped = path;
    }
    DragFinish(drop);
}

// ---------------------------------------------------------------- protect the files

// The new keys and clicks. The end of a press is not in the list, because a drag must be able to end.
static const UINT INPUTS[] = {
    WM_KEYDOWN, WM_SYSKEYDOWN, WM_CHAR, WM_LBUTTONDOWN, WM_LBUTTONDBLCLK,
    WM_RBUTTONDOWN, WM_MBUTTONDOWN, WM_MOUSEWHEEL, WM_MOUSEHWHEEL,
};

static BOOL is_input(UINT message) {
    for (size_t i = 0; i < ARRAYSIZE(INPUTS); i++) {
        if (INPUTS[i] == message) return TRUE;
    }
    return FALSE;
}

// Ctrl+O opens the file dialog. Ctrl+U checks for an update and then shows a dialog.
static BOOL is_open_key(WPARAM wp) { return (wp == 'O' || wp == 'U') && GetKeyState(VK_CONTROL) < 0; }

// F7 copies the file and F8 moves it.
static BOOL is_send_key(WPARAM wp) { return wp == VK_F7 || wp == VK_F8; }

// Escape and F5 count one time for each press.
static BOOL is_single_key(WPARAM wp) { return wp == VK_ESCAPE || wp == VK_F5; }

// A dialog needs time to appear. A second Ctrl+O from that time must not open a second dialog,
// and Escape must not close the program. So the window ignores all input until the dialog closes.
// Our window stays active while the Windows shell asks a question about a file. After the answer, the next
// file can be on the screen. So a file action from that time must not count: the user did not see its file.
// Bit 30 marks a repeat of a held key. A held Delete key must not delete one file after the other.
// A held Ctrl+O or Ctrl+U must not open one dialog after the other.
// A held Escape closes the edit panel or the slideshow. Its repeat must not close the program.
// A held F5 starts the slideshow. Its repeat must not end the slideshow.
static BOOL is_blocked(UINT message, WPARAM wp, LPARAM lp) {
    if (busy == SLIDES_DIALOG) return is_input(message);
    if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK) return busy;
    if (message != WM_KEYDOWN) return FALSE;
    if (is_single_key(wp)) return (lp & (1 << 30)) != 0;
    if (wp == VK_DELETE || is_open_key(wp)) return busy || (lp & (1 << 30)) != 0;
    return busy && is_send_key(wp);
}

void slides_set_busy(int32_t state) { busy = state; }

// Windows calls this function for each message. A drop message also ends the wait for input,
// so the main loop continues and finds the path.
static LRESULT CALLBACK drop_proc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_DROPFILES) {
        keep_first((HDROP)wp);
        return 0;
    }
    if (is_blocked(message, wp, lp)) return 0;
    // Windows wants a 1 when the program sets the pointer itself, and a 0 for the other messages.
    if (slides_show_message(window, message, wp, lp)) return message == WM_SETCURSOR;
    return CallWindowProcW(next_proc, window, message, wp, lp);
}

// ---------------------------------------------------------------- set up

// `EnumThreadWindows` calls this for each window of the thread. FALSE stops the search.
static BOOL CALLBACK find_window(HWND window, LPARAM result) {
    wchar_t name[64];
    if (GetClassNameW(window, name, 64) == 0 || wcscmp(name, L"BloodUiWindowClass") != 0) return TRUE;
    *(HWND *)result = window;
    return FALSE;
}

// win/files.c also uses this function: its dialogs belong to the window.
void *slides_window(void) {
    HWND window = NULL;
    EnumThreadWindows(GetCurrentThreadId(), find_window, (LPARAM)&window);
    return window;
}

int32_t slides_drop_accept(void) {
    // A second call must not put `drop_proc` in front of itself.
    if (next_proc) return 1;
    HWND window = slides_window();
    if (!window) return 0;
    next_proc = (WNDPROC)GetWindowLongPtrW(window, GWLP_WNDPROC);
    if (!next_proc) return 0;
    SetWindowLongPtrW(window, GWLP_WNDPROC, (LONG_PTR)drop_proc);
    DragAcceptFiles(window, TRUE);
    return 1;
}

// ---------------------------------------------------------------- give the path to Blood

uint64_t slides_drop_take(uint8_t *out, size_t out_len) {
    if (!dropped) return 0;
    int room = out_len > INT_MAX ? INT_MAX : (int)out_len;
    int count = WideCharToMultiByte(CP_UTF8, 0, dropped, (int)wcslen(dropped), (char *)out, room, NULL, NULL);
    free(dropped);
    dropped = NULL;
    return count > 0 ? (uint64_t)count : 0;
}
