// What win/update.c and win/https.c share. Blood does not call these functions.
#ifndef SLIDES_HTTPS_H
#define SLIDES_HTTPS_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdint.h>

// The answer of a web server for "here is the file".
#define HTTP_GOOD 200

// A sink takes the next bytes of an answer. It returns a negative HRESULT to stop the request.
typedef HRESULT (*slides_sink)(void *to, const uint8_t *bytes, DWORD count);

// Get the file at `url` and give its bytes to `sink`. Stop when the file has more than `limit` bytes.
// Return the HTTP status (200 = good), or a negative HRESULT when there is no complete answer.
// This function waits for the network, so only the update thread calls it.
int32_t slides_https_get(const wchar_t *url, uint64_t limit, slides_sink sink, void *to);

#endif
