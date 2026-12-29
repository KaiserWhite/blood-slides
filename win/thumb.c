// Thumbnails from Windows, for the film strip.
// File Explorer uses the same service. It knows HEIC and RAW, it turns photos upright, and it keeps
// its results in a cache on the disk.
// Related: win/native.h describes the function. src/strip.blood calls it on a thread of its own.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <stdlib.h>

#include "native.h"

// Start COM, the Windows object system, once for each thread. `started` belongs to one thread only.
// There is no matching stop. A stop after each thumbnail also unloads the codecs, and the next one is then slow.
static HRESULT start_com(void) {
    static __declspec(thread) BOOL started;
    if (started) return S_OK;
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    started = SUCCEEDED(hr);
    return hr;
}

// Make a full path. The Windows shell accepts neither a short path nor the `/` sign. The caller must `free` it.
static wchar_t *full_path(const uint8_t *path, size_t len) {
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

// Ask Windows for the thumbnail. `THUMBNAILONLY` refuses the icon of the file type.
static HRESULT get_bitmap(const wchar_t *path, UINT w, UINT h, HBITMAP *bitmap) {
    IShellItemImageFactory *maker = NULL;
    SIZE most = {(LONG)w, (LONG)h};
    HRESULT hr = SHCreateItemFromParsingName(path, NULL, &IID_IShellItemImageFactory, (void **)&maker);
    if (FAILED(hr)) return hr;
    hr = IShellItemImageFactory_GetImage(maker, most, SIIGBF_RESIZETOFIT | SIIGBF_THUMBNAILONLY, bitmap);
    IShellItemImageFactory_Release(maker);
    return hr;
}

// Find the size of a bitmap inside `w` x `h` pixels. The shape stays the same, and a small bitmap does not grow.
static SIZE fitted(const BITMAP *about, UINT w, UINT h) {
    double across = (double)w / about->bmWidth, down = (double)h / about->bmHeight;
    double zoom = min(min(across, down), 1.0);
    SIZE size = {max((LONG)(about->bmWidth * zoom), 1), max((LONG)(about->bmHeight * zoom), 1)};
    return size;
}

// Windows gives blue, green, red. The window needs red, green, blue. The slide is dark behind a transparent part.
static void to_rgba(const uint8_t *bgr, uint8_t *out, size_t len) {
    for (size_t i = 0; i + 3 < len; i += 4) {
        out[i] = bgr[i + 2];
        out[i + 1] = bgr[i + 1];
        out[i + 2] = bgr[i];
        out[i + 3] = 255;
    }
}

// Draw the bitmap in a second bitmap of `size` pixels, then copy the pixels to `out`, top row first.
// `from` and `to` are drawing surfaces in memory.
static HRESULT draw_small(HDC from, HDC to, HBITMAP bitmap, const BITMAP *about, SIZE size, uint8_t *out) {
    BITMAPINFO info = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER), .biWidth = size.cx, .biHeight = -size.cy,
                                     .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB}};
    void *pixels = NULL;
    HBITMAP small_one = CreateDIBSection(to, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
    if (!small_one) return E_OUTOFMEMORY;
    HGDIOBJ old_from = SelectObject(from, bitmap);
    HGDIOBJ old_to = SelectObject(to, small_one);
    // HALFTONE calculates the mean of the pixels. The other modes drop pixels.
    SetStretchBltMode(to, HALFTONE);
    BOOL good = StretchBlt(to, 0, 0, size.cx, size.cy, from, 0, 0, about->bmWidth, about->bmHeight, SRCCOPY);
    GdiFlush();
    if (good) to_rgba(pixels, out, (size_t)size.cx * (size_t)size.cy * 4);
    SelectObject(from, old_from);
    SelectObject(to, old_to);
    DeleteObject(small_one);
    return good ? S_OK : E_FAIL;
}

// Copy the bitmap to `out` with at most `w` x `h` pixels. Windows can give a bitmap that is larger than the request.
static HRESULT copy_bitmap(HBITMAP bitmap, UINT w, UINT h, uint8_t *out, uint32_t *size) {
    BITMAP about;
    if (!GetObjectW(bitmap, sizeof(about), &about) || about.bmWidth < 1 || about.bmHeight < 1) return E_FAIL;
    SIZE fit = fitted(&about, w, h);
    HDC from = CreateCompatibleDC(NULL), to = CreateCompatibleDC(NULL);
    HRESULT hr = from && to ? draw_small(from, to, bitmap, &about, fit, out) : E_OUTOFMEMORY;
    if (from) DeleteDC(from);
    if (to) DeleteDC(to);
    if (SUCCEEDED(hr)) {
        size[0] = (uint32_t)fit.cx;
        size[1] = (uint32_t)fit.cy;
    }
    return hr;
}

int32_t slides_thumb(const uint8_t *path, size_t len, uint32_t w, uint32_t h, uint8_t *out, size_t out_len, uint32_t *size, size_t size_len) {
    uint64_t need = (uint64_t)w * h * 4;
    if (need == 0 || need > out_len || need > INT32_MAX || size_len < 2) return E_INVALIDARG;
    HRESULT hr = start_com();
    if (FAILED(hr)) return hr;
    wchar_t *full = full_path(path, len);
    if (!full) return E_INVALIDARG;
    HBITMAP bitmap = NULL;
    hr = get_bitmap(full, w, h, &bitmap);
    if (SUCCEEDED(hr)) hr = copy_bitmap(bitmap, w, h, out, size);
    if (bitmap) DeleteObject(bitmap);
    free(full);
    return hr;
}
