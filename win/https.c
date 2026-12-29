// Get one file from the web with WinHTTP. This file accepts HTTPS only, also after a redirect.
// Related: win/https.h describes the function. win/update.c calls it on the update thread.
//
// package.blood delays the load of winhttp.dll. So a program that never checks for an update never loads it.
#include "https.h"

#include <winhttp.h>

// GitHub refuses a request without a program name.
#define AGENT L"Blood-slides"

// The longest wait for each step, in milliseconds: find the server, connect, send, receive.
#define FIND_MS 10000
#define CONNECT_MS 10000
#define SEND_MS 15000
#define RECEIVE_MS 30000

// The three WinHTTP objects of one request. Each object needs one `WinHttpCloseHandle` call.
typedef struct {
    HINTERNET session, connection, request;
} Link;

// ---------------------------------------------------------------- helpers

// Give the last Windows error as an HRESULT. The result is always negative.
static HRESULT last_error(void) {
    DWORD error = GetLastError();
    return error ? HRESULT_FROM_WIN32(error) : E_FAIL;
}

static void close_link(Link *link) {
    if (link->request) WinHttpCloseHandle(link->request);
    if (link->connection) WinHttpCloseHandle(link->connection);
    if (link->session) WinHttpCloseHandle(link->session);
}

// ---------------------------------------------------------------- open

// Split the address into the server name and the path. Refuse every address that is not HTTPS.
static HRESULT split(const wchar_t *url, URL_COMPONENTS *parts, wchar_t *host, DWORD host_room) {
    ZeroMemory(parts, sizeof(*parts));
    parts->dwStructSize = sizeof(*parts);
    parts->lpszHostName = host;
    parts->dwHostNameLength = host_room;
    // With a length and no buffer, WinHTTP gives a pointer into `url`. The path then includes the query.
    parts->dwUrlPathLength = (DWORD)-1;
    if (!WinHttpCrackUrl(url, 0, 0, parts)) return last_error();
    return parts->nScheme == INTERNET_SCHEME_HTTPS ? S_OK : E_INVALIDARG;
}

// Set the rules of the session: the wait times, and no redirect from HTTPS to HTTP.
static HRESULT open_session(Link *link) {
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    link->session = WinHttpOpen(AGENT, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!link->session) return last_error();
    if (!WinHttpSetTimeouts(link->session, FIND_MS, CONNECT_MS, SEND_MS, RECEIVE_MS)) return last_error();
    if (!WinHttpSetOption(link->session, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy))) return last_error();
    return S_OK;
}

// Send the request and wait for the first part of the answer. WinHTTP checks the certificate of the server.
static HRESULT send_request(Link *link, const wchar_t *url) {
    wchar_t host[256];
    URL_COMPONENTS parts;
    HRESULT hr = split(url, &parts, host, ARRAYSIZE(host));
    if (SUCCEEDED(hr)) hr = open_session(link);
    if (FAILED(hr)) return hr;
    link->connection = WinHttpConnect(link->session, host, parts.nPort, 0);
    if (!link->connection) return last_error();
    link->request = WinHttpOpenRequest(link->connection, L"GET", parts.lpszUrlPath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!link->request) return last_error();
    if (!WinHttpSendRequest(link->request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) return last_error();
    return WinHttpReceiveResponse(link->request, NULL) ? S_OK : last_error();
}

// ---------------------------------------------------------------- read

// Give the HTTP status, or an HRESULT after a failure.
static int32_t read_status(HINTERNET request) {
    DWORD status = 0, size = sizeof(status);
    DWORD what = WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER;
    if (!WinHttpQueryHeaders(request, what, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX)) return last_error();
    return status ? (int32_t)status : E_FAIL;
}

// Read the answer in small blocks until its end. The count includes the block that is too much.
static HRESULT read_body(HINTERNET request, uint64_t limit, slides_sink sink, void *to) {
    uint8_t block[16384];
    uint64_t total = 0;
    for (;;) {
        DWORD count = 0;
        if (!WinHttpReadData(request, block, sizeof(block), &count)) return last_error();
        if (count == 0) return S_OK;
        total += count;
        if (total > limit) return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
        HRESULT hr = sink(to, block, count);
        if (FAILED(hr)) return hr;
    }
}

int32_t slides_https_get(const wchar_t *url, uint64_t limit, slides_sink sink, void *to) {
    // Load the library from the Windows folder only. A file with the same name in another folder must not run.
    if (!LoadLibraryExW(L"winhttp.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32)) return last_error();
    Link link = {0};
    int32_t result = send_request(&link, url);
    if (SUCCEEDED(result)) result = read_status(link.request);
    if (result == HTTP_GOOD) {
        HRESULT hr = read_body(link.request, limit, sink, to);
        if (FAILED(hr)) result = hr;
    }
    close_link(&link);
    return result;
}
