// Small text helpers for the other C files, and console output for `--probe-wic`.
// Related: win/native.h describes each function.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdlib.h>

#include "native.h"

// Windows accepts paths of at most 32767 characters. UTF-8 uses at most 4 bytes for each one.
#define MAX_PATH_BYTES (32767u * 4u)

// ---------------------------------------------------------------- UTF-8 to UTF-16

wchar_t *slides_wide(const uint8_t *text, size_t len) {
    if (!text || len == 0 || len > MAX_PATH_BYTES) return NULL;
    // The first call only counts the characters. The second call converts them.
    int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)text, (int)len, NULL, 0);
    if (count <= 0) return NULL;
    // `calloc` fills the memory with zeros, so the text ends with a zero.
    wchar_t *wide = calloc((size_t)count + 1, sizeof(wchar_t));
    if (!wide) return NULL;
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)text, (int)len, wide, count);
    return wide;
}

wchar_t *slides_full_path(const uint8_t *path, size_t len) {
    wchar_t *wide = slides_wide(path, len);
    if (!wide) return NULL;
    DWORD room = GetFullPathNameW(wide, 0, NULL, NULL);
    wchar_t *full = room ? malloc(room * sizeof(wchar_t)) : NULL;
    if (full && GetFullPathNameW(wide, room, full, NULL) == 0) {
        free(full);
        full = NULL;
    }
    free(wide);
    return full;
}

// ---------------------------------------------------------------- console output

void slides_print(const uint8_t *text, size_t len) {
    DWORD written = 0;
    // A pipe or a file is already connected. Use it.
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (out && out != INVALID_HANDLE_VALUE && WriteFile(out, text, (DWORD)len, &written, NULL)) return;
    // Without one, connect to the console of the parent program.
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
    HANDLE console = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (console == INVALID_HANDLE_VALUE) return;
    WriteFile(console, text, (DWORD)len, &written, NULL);
    CloseHandle(console);
}
