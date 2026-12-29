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

// Make a full path. The Windows shell accepts neither a short path nor the `/` sign.
// The caller must `free` the result. It is NULL after a failure.
wchar_t *slides_full_path(const uint8_t *path, size_t len);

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

// ---------------------------------------------------------------- exif.c (photo data of HEIC, RAW and TIFF)
// The thread that saves a copy calls this function. It must not use shared data.

// Write a very small JPEG file to `out`. It has the EXIF data and the color profile of the photo.
// Write its length in bytes to `used`. Return an HRESULT.
int32_t slides_wic_photo_data(const uint8_t *path, size_t len, uint8_t *out, size_t out_len, uint32_t *used, size_t used_len);

// ---------------------------------------------------------------- thumb.c (Windows thumbnails)
// Only the thread of the film strip calls this function.

// Get the thumbnail of a picture as RGBA pixels. It has at most `w` x `h` pixels.
// `out` needs `w` * `h` * 4 bytes. Write the real width and height to `size`. Return an HRESULT.
int32_t slides_thumb(const uint8_t *path, size_t len, uint32_t w, uint32_t h, uint8_t *out, size_t out_len, uint32_t *size, size_t size_len);

// ---------------------------------------------------------------- drop.c (drag and drop)

// Give the window of this thread (an HWND), or NULL. Only C code calls this function.
void *slides_window(void);

// Tell the window what Windows does for the program at this moment. Only C code calls this function.
// SLIDES_SHELL: the shell works on a file. The window ignores new file actions and clicks.
// SLIDES_DIALOG: a dialog asks for a folder or a file. The window ignores all keys and clicks.
#define SLIDES_FREE 0
#define SLIDES_SHELL 1
#define SLIDES_DIALOG 2
void slides_set_busy(int32_t state);

// Make the window of this thread accept dropped files. Return 1 after a success.
int32_t slides_drop_accept(void);

// Copy the path of the last dropped file to `out` as UTF-8, and forget it.
// Return the length in bytes. 0 means that no file was dropped.
uint64_t slides_drop_take(uint8_t *out, size_t out_len);

// ---------------------------------------------------------------- files.c (file actions)
// Only the thread of the window calls these functions. They wait until the user closes all dialogs.
// Result: 1 = done, 0 = nothing changed (the user stopped the action), negative = HRESULT of a failure.

// Move a file to the Recycle Bin. Windows warns when the drive has no Recycle Bin.
int32_t slides_file_delete(const uint8_t *path, size_t len);

// Copy a file to a folder, or move it when `move` is not 0. Windows asks before it replaces a file.
int32_t slides_file_send(const uint8_t *path, size_t len, const uint8_t *folder, size_t folder_len, uint32_t move);

// Let the user pick a folder or a file. The dialog opens at the folder `start`, which can be empty.
// `types` is a list of name patterns, for example "*.jpg;*.png". With an empty list, the user picks a folder.
// An empty `title` gives the title of Windows. Write the path to `out` as UTF-8, and its length to `used`.
int32_t slides_pick(const uint8_t *title, size_t title_len, const uint8_t *types, size_t types_len, const uint8_t *start, size_t start_len, uint8_t *out, size_t out_len, uint32_t *used, size_t used_len);

// Put a file on the clipboard, so File Explorer can paste it.
int32_t slides_file_clip(const uint8_t *path, size_t len);

// Show a message with an OK button.
void slides_tell(const uint8_t *text, size_t len);

// ---------------------------------------------------------------- show.c (slideshow)

// Prepare the window for the show: remember its place, and hide the pointer after 1 second without movement.
// Return 1 when the window is already in full screen. Call this before the change to full screen.
int32_t slides_show_begin(void);

// Keep the PC and the screen awake (1), or let them sleep (0).
void slides_show_awake(int32_t awake);

// End the show: the PC can sleep, the pointer shows, and the window gets its old place.
// Call this after the change back from full screen.
void slides_show_end(void);

// Look at a message of the window during the show. Return 1 when `pkg/ui` must not get it.
// Only win/drop.c calls this function.
int32_t slides_show_message(void *window, uint32_t message, uintptr_t wp, intptr_t lp);

#endif
