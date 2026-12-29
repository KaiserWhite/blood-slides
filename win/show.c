// The window during a slideshow: the place of the window, the mouse pointer, some keys, and the sleep of the PC.
// `pkg/ui` switches full screen. It has no question "is the window in full screen", so this file looks at the window.
// Related: win/native.h describes each function. src/slideshow.blood calls them. win/drop.c gives this file
// each message of the window before `pkg/ui` gets it.
//
// All functions run on the thread of the window, so the shared data needs no lock.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "native.h"

// The pointer hides after this time without movement. The number of the timer must be different from other timers.
#define REST_MS 1000
#define REST_TIMER 0x51D5

// `on` is TRUE during the show. `hidden` tells that the pointer does not show. `last` is its last place.
// `awake` is TRUE while the PC must not sleep. `place` is the window before the show, and `normal` tells
// that this place counts: the window was not maximized and not in full screen.
static struct {
    BOOL on, hidden, awake, normal;
    POINT last;
    RECT place;
} show;

// ---------------------------------------------------------------- pointer

// Show the arrow. `IDC_ARROW` has the old text type here, so the cast is necessary.
static void show_arrow(void) { SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_ARROW)); }

// Hide the pointer. `SetCursor` changes the pointer only while it is over our window.
static void hide_pointer(HWND window) {
    KillTimer(window, REST_TIMER);
    show.hidden = TRUE;
    POINT now;
    if (GetCursorPos(&now) && WindowFromPoint(now) == window) SetCursor(NULL);
}

// Handle a mouse message. Windows also sends it when the pointer stands still, so compare the place.
// The pointer shows again with the next WM_SETCURSOR message. It comes with each movement.
static void follow_pointer(HWND window) {
    POINT now;
    if (!GetCursorPos(&now) || (now.x == show.last.x && now.y == show.last.y)) return;
    show.last = now;
    if (show.hidden) show_arrow();
    show.hidden = FALSE;
    SetTimer(window, REST_TIMER, REST_MS, NULL);
}

// ---------------------------------------------------------------- messages

// F11 would leave full screen in the middle of the show. Bit 30 marks a repeat of a held key.
// A held Space must not pause and continue again and again.
static BOOL is_quiet_key(WPARAM wp, LPARAM lp) {
    return wp == VK_F11 || (wp == VK_SPACE && (lp & (1 << 30)) != 0);
}

// Windows asks the window before it starts the screen saver or switches off the screen.
static BOOL is_sleep(WPARAM wp) {
    WPARAM command = wp & 0xFFF0;
    return show.awake && (command == SC_SCREENSAVE || command == SC_MONITORPOWER);
}

int32_t slides_show_message(void *window, uint32_t message, uintptr_t wp, intptr_t lp) {
    if (!show.on) return FALSE;
    switch (message) {
    case WM_MOUSEMOVE:
        follow_pointer(window);
        return FALSE;
    case WM_SETCURSOR:
        if (!show.hidden || LOWORD(lp) != HTCLIENT) return FALSE;
        SetCursor(NULL);
        return TRUE;
    case WM_TIMER:
        if (wp != REST_TIMER) return FALSE;
        hide_pointer(window);
        return TRUE;
    case WM_KEYDOWN:
        return is_quiet_key(wp, lp);
    case WM_SYSCOMMAND:
        return is_sleep(wp);
    }
    return FALSE;
}

// ---------------------------------------------------------------- start and end

// `pkg/ui` removes the frame of the window in full screen.
static BOOL is_full(HWND window) { return (GetWindowLongPtrW(window, GWL_STYLE) & WS_THICKFRAME) == 0; }

int32_t slides_show_begin(void) {
    HWND window = slides_window();
    if (!window) return 0;
    BOOL full = is_full(window);
    show.normal = !full && !IsZoomed(window) && GetWindowRect(window, &show.place);
    show.on = TRUE;
    show.hidden = FALSE;
    GetCursorPos(&show.last);
    SetTimer(window, REST_TIMER, REST_MS, NULL);
    return full;
}

void slides_show_awake(int32_t awake) {
    show.awake = awake != 0;
    SetThreadExecutionState(show.awake ? ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED : ES_CONTINUOUS);
}

// A window at the side of the screen (Windows calls this "snap") does not get this place back from `pkg/ui`.
// So move the window to its old place when the place is different.
static void restore_place(HWND window) {
    RECT now;
    if (!show.normal || !GetWindowRect(window, &now) || EqualRect(&now, &show.place)) return;
    const RECT *r = &show.place;
    SetWindowPos(window, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
}

void slides_show_end(void) {
    HWND window = slides_window();
    slides_show_awake(FALSE);
    show.on = FALSE;
    if (!window) return;
    KillTimer(window, REST_TIMER);
    restore_place(window);
    if (show.hidden) show_arrow();
    show.hidden = FALSE;
}
