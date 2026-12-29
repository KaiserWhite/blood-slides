// The C functions that Blood calls. src/native.blood declares the same functions for Blood.
// Change both files together.
//
// Rules for all functions:
// - A path is UTF-8 text with a length. It has no zero at the end.
// - An HRESULT is a Windows result code. A negative value is an error.
#ifndef SLIDES_NATIVE_H
#define SLIDES_NATIVE_H

#include <stddef.h>
#include <stdint.h>
#include <wchar.h>

// ---------------------------------------------------------------- text.c

// Change a UTF-8 path to the UTF-16 text that Windows uses. The caller must `free` the result.
// The result is NULL when the text is not legal or the memory is full.
wchar_t *slides_wide(const uint8_t *text, size_t len);

// Print text to the console, a pipe or a file. A window program has no console of its own,
// so this function uses the console of the program that started it.
void slides_print(const uint8_t *text, size_t len);

// ---------------------------------------------------------------- wic.c (Windows picture codecs)
// Two threads can call these functions at the same time. They must not use shared data.

// Write 3 values to `size`: the stored width, the stored height, and the EXIF orientation (1 to 8)
// that the program must still apply. It is 1 when the codec already turns the picture. Return an HRESULT.
int32_t slides_wic_size(const uint8_t *path, size_t len, uint32_t *size, size_t size_len);

// Decode a picture file to `w` x `h` RGBA pixels in `out`. Return an HRESULT.
int32_t slides_wic_decode(const uint8_t *path, size_t len, uint32_t w, uint32_t h, uint8_t *out, size_t out_len);

// ---------------------------------------------------------------- thumb.c (Windows thumbnails)
// Only the thread of the film strip calls this function.

// Get the thumbnail of a picture as RGBA pixels. It has at most `w` x `h` pixels.
// `out` needs `w` * `h` * 4 bytes. Write the real width and height to `size`. Return an HRESULT.
int32_t slides_thumb(const uint8_t *path, size_t len, uint32_t w, uint32_t h, uint8_t *out, size_t out_len, uint32_t *size, size_t size_len);

// ---------------------------------------------------------------- drop.c (drag and drop)

// Make the window of this thread accept dropped files. Return 1 after a success.
int32_t slides_drop_accept(void);

// Copy the path of the last dropped file to `out` as UTF-8, and forget it.
// Return the length in bytes. 0 means that no file was dropped.
uint64_t slides_drop_take(uint8_t *out, size_t out_len);

#endif
