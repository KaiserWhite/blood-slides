// The Windows part of an update: one thread for the network, the check of the file, the dialogs and the start of the setup.
// Related: win/native.h describes each function. src/native.blood calls them. src/updater.blood decides what happens.
// win/https.c gets the files.
//
// The thread of the window calls all functions here. One second thread exists only while a request runs.
// The two threads share `job`. The window thread does not touch `job` until `result` is not 0.
#include "https.h"

#include <bcrypt.h>
#include <objbase.h>

#include <stdlib.h>
#include <string.h>

#include "native.h"

#define SHA256_BYTES 32
#define KEY L"Software\\Blood-slides"
#define VALUE L"LastUpdateCheck"
// installer/blood-slides.iss reads RELAUNCH and starts the new version.
#define SETUP_OPTIONS L"/SILENT /SUPPRESSMSGBOXES /NORESTART /RELAUNCH=1"

// The one request that runs. `digest` is the expected SHA-256 of a setup file.
// `text` is the answer of a request for text. `folder` and `file` are the places of a setup file.
// `setup` holds the checked file open, so no other program can change it before it starts.
static struct {
    wchar_t *url;
    uint64_t limit;
    HWND window;
    uint8_t digest[SHA256_BYTES];
    uint8_t *text;
    size_t used;
    wchar_t folder[MAX_PATH + 64], file[MAX_PATH + 96];
    HANDLE setup;
} job = {.setup = INVALID_HANDLE_VALUE};

static HANDLE thread;
static volatile LONG result;

static HRESULT last_error(void) {
    DWORD error = GetLastError();
    return error ? HRESULT_FROM_WIN32(error) : E_FAIL;
}

// ---------------------------------------------------------------- request for text

// Add bytes to `job.text`. `start_job` made it with room for `limit` bytes, and win/https.c obeys this limit.
static HRESULT keep_text(void *to, const uint8_t *bytes, DWORD count) {
    (void)to;
    CopyMemory(job.text + job.used, bytes, count);
    job.used += count;
    return S_OK;
}

static int32_t fetch_text(void) { return slides_https_get(job.url, job.limit, keep_text, NULL); }

// ---------------------------------------------------------------- SHA-256

// Add the bytes of an open file to the hash.
static HRESULT hash_file(BCRYPT_HASH_HANDLE hash, HANDLE file) {
    uint8_t block[16384];
    for (;;) {
        DWORD count = 0;
        if (!ReadFile(file, block, sizeof(block), &count, NULL)) return last_error();
        if (count == 0) return S_OK;
        if (BCryptHashData(hash, block, count, 0) != 0) return E_FAIL;
    }
}

// Calculate the SHA-256 of an open file.
static HRESULT digest_of(HANDLE file, uint8_t *digest) {
    BCRYPT_HASH_HANDLE hash = NULL;
    if (!LoadLibraryExW(L"bcrypt.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32)) return last_error();
    if (BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &hash, NULL, 0, NULL, 0, 0) != 0) return E_FAIL;
    HRESULT hr = hash_file(hash, file);
    if (SUCCEEDED(hr) && BCryptFinishHash(hash, digest, SHA256_BYTES, 0) != 0) hr = E_FAIL;
    BCryptDestroyHash(hash);
    return hr;
}

// ---------------------------------------------------------------- request for a setup file

// Make a new folder below the folder for temporary files. The random name prevents a folder that already exists.
static HRESULT make_folder(void) {
    wchar_t temp[MAX_PATH + 1], name[40];
    GUID id;
    DWORD length = GetTempPathW(ARRAYSIZE(temp), temp);
    if (length == 0 || length >= ARRAYSIZE(temp)) return E_FAIL;
    HRESULT hr = CoCreateGuid(&id);
    if (FAILED(hr)) return hr;
    StringFromGUID2(&id, name, ARRAYSIZE(name));
    _snwprintf_s(job.folder, ARRAYSIZE(job.folder), _TRUNCATE, L"%lsblood-slides-update-%.36ls", temp, name + 1);
    _snwprintf_s(job.file, ARRAYSIZE(job.file), _TRUNCATE, L"%ls\\blood-slides-setup.exe", job.folder);
    return CreateDirectoryW(job.folder, NULL) ? S_OK : last_error();
}

// Remove the setup file and its folder.
static void remove_file(void) {
    if (job.setup != INVALID_HANDLE_VALUE) CloseHandle(job.setup);
    job.setup = INVALID_HANDLE_VALUE;
    DeleteFileW(job.file);
    RemoveDirectoryW(job.folder);
}

static HRESULT keep_in_file(void *to, const uint8_t *bytes, DWORD count) {
    DWORD written = 0;
    return WriteFile((HANDLE)to, bytes, count, &written, NULL) && written == count ? S_OK : last_error();
}

// Tell Windows whether it must delete the file when the program closes it.
static BOOL set_delete(HANDLE file, BOOL on) {
    FILE_DISPOSITION_INFO info = {.DeleteFile = (BOOLEAN)(on != FALSE)};
    return SetFileInformationByHandle(file, FileDispositionInfo, &info, sizeof(info));
}

// Download the setup file. Windows deletes an incomplete file, also when the user closes the program now.
static int32_t download(void) {
    HANDLE out = CreateFileW(job.file, GENERIC_WRITE | DELETE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (out == INVALID_HANDLE_VALUE) return last_error();
    set_delete(out, TRUE);
    int32_t code = slides_https_get(job.url, job.limit, keep_in_file, out);
    if (code == HTTP_GOOD && !set_delete(out, FALSE)) code = last_error();
    CloseHandle(out);
    return code;
}

// Open the file again and compare its SHA-256 with the expected one. From now on, no program can write to it.
static int32_t check_file(void) {
    uint8_t digest[SHA256_BYTES];
    job.setup = CreateFileW(job.file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (job.setup == INVALID_HANDLE_VALUE) return last_error();
    HRESULT hr = digest_of(job.setup, digest);
    if (FAILED(hr)) return hr;
    return memcmp(digest, job.digest, SHA256_BYTES) == 0 ? HTTP_GOOD : TRUST_E_BAD_DIGEST;
}

static int32_t fetch_setup(void) {
    HRESULT hr = make_folder();
    if (FAILED(hr)) return hr;
    int32_t code = download();
    if (code == HTTP_GOOD) code = check_file();
    if (code != HTTP_GOOD) remove_file();
    return code;
}

// ---------------------------------------------------------------- the thread

// Do the request, store its result and wake the main loop. An empty message is enough to end its wait.
static DWORD WINAPI work(LPVOID text) {
    int32_t code = text ? fetch_text() : fetch_setup();
    InterlockedExchange(&result, code ? code : E_FAIL);
    PostMessageW(job.window, WM_NULL, 0, 0);
    return 0;
}

// Release the data of the last request. The setup file stays, because it can still run.
static void clear_job(void) {
    free(job.url);
    free(job.text);
    job.url = NULL;
    job.text = NULL;
    job.used = 0;
}

// Start the thread. Only one request runs at a time.
static int32_t start_job(const uint8_t *url, size_t len, uint64_t limit, BOOL text) {
    clear_job();
    job.url = slides_wide(url, len);
    job.limit = limit;
    job.window = (HWND)slides_window();
    if (text) job.text = malloc((size_t)limit);
    if (!job.url || (text && !job.text)) return E_OUTOFMEMORY;
    result = 0;
    thread = CreateThread(NULL, 0, work, (LPVOID)(INT_PTR)text, 0, NULL);
    return thread ? S_OK : last_error();
}

int32_t slides_update_fetch(const uint8_t *url, size_t len, uint64_t limit) {
    return thread ? E_PENDING : start_job(url, len, limit, TRUE);
}

int32_t slides_update_load(const uint8_t *url, size_t len, uint64_t limit, const uint8_t *digest, size_t digest_len) {
    if (thread) return E_PENDING;
    if (digest_len != SHA256_BYTES) return E_INVALIDARG;
    CopyMemory(job.digest, digest, SHA256_BYTES);
    return start_job(url, len, limit, FALSE);
}

int32_t slides_update_poll(void) {
    if (!thread || InterlockedCompareExchange(&result, 0, 0) == 0) return 0;
    // The thread has stored its result, so it ends at once.
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    thread = NULL;
    return result;
}

uint64_t slides_update_text(uint8_t *out, size_t out_len) {
    if (thread || !job.text) return 0;
    if (out_len >= job.used) CopyMemory(out, job.text, job.used);
    size_t used = job.used;
    if (out_len >= used) clear_job();
    return used;
}

// ---------------------------------------------------------------- run or remove the setup

int32_t slides_update_run(void) {
    wchar_t line[MAX_PATH + 256];
    STARTUPINFOW start = {.cb = sizeof(start)};
    PROCESS_INFORMATION child;
    if (thread || job.setup == INVALID_HANDLE_VALUE) return E_UNEXPECTED;
    _snwprintf_s(line, ARRAYSIZE(line), _TRUNCATE, L"\"%ls\" " SETUP_OPTIONS, job.file);
    if (!CreateProcessW(job.file, line, NULL, NULL, FALSE, 0, NULL, job.folder, &start, &child)) return last_error();
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    CloseHandle(job.setup);
    job.setup = INVALID_HANDLE_VALUE;
    return S_OK;
}

void slides_update_drop(void) {
    // A thread that still runs ends with the program. Windows then deletes its incomplete file.
    if (thread && InterlockedCompareExchange(&result, 0, 0) == 0) return;
    if (job.setup != INVALID_HANDLE_VALUE) remove_file();
}

// ---------------------------------------------------------------- the time of the last check

int32_t slides_update_installed(void) {
    wchar_t path[MAX_PATH + 32];
    DWORD length = GetModuleFileNameW(NULL, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return 0;
    wchar_t *name = wcsrchr(path, L'\\');
    if (!name) return 0;
    wcscpy_s(name + 1, ARRAYSIZE(path) - (size_t)(name + 1 - path), L"unins000.exe");
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

// Windows counts steps of 100 ns since the year 1601. This function gives seconds since 1970.
uint64_t slides_update_clock(void) {
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    uint64_t steps = ((uint64_t)now.dwHighDateTime << 32) | now.dwLowDateTime;
    return steps / 10000000u - 11644473600u;
}

uint64_t slides_update_last(void) {
    uint64_t last = 0;
    DWORD size = sizeof(last);
    LSTATUS found = RegGetValueW(HKEY_CURRENT_USER, KEY, VALUE, RRF_RT_REG_QWORD, NULL, &last, &size);
    return found == ERROR_SUCCESS ? last : 0;
}

void slides_update_mark(void) {
    uint64_t now = slides_update_clock();
    RegSetKeyValueW(HKEY_CURRENT_USER, KEY, VALUE, REG_QWORD, &now, sizeof(now));
}

// ---------------------------------------------------------------- dialogs

// Windows calls this function before the message box shows. It puts our words on the two buttons.
static HHOOK hook;
static LRESULT CALLBACK name_buttons(int code, WPARAM wp, LPARAM lp) {
    if (code == HCBT_ACTIVATE && GetDlgItem((HWND)wp, IDCANCEL)) {
        SetDlgItemTextW((HWND)wp, IDOK, L"Update now");
        SetDlgItemTextW((HWND)wp, IDCANCEL, L"Later");
    }
    return CallNextHookEx(hook, code, wp, lp);
}

// Show a message box. The window ignores all keys and clicks during this time (win/drop.c).
static int show_box(const uint8_t *text, size_t len, UINT kind) {
    wchar_t *wide = slides_wide(text, len);
    if (!wide) return 0;
    slides_set_busy(SLIDES_DIALOG);
    int answer = MessageBoxW((HWND)slides_window(), wide, L"Blood-slides", kind);
    slides_set_busy(SLIDES_FREE);
    free(wide);
    return answer;
}

// "Later" is the first choice. The question can come while the user presses keys, and a key must not start an update.
int32_t slides_update_ask(const uint8_t *text, size_t len) {
    hook = SetWindowsHookExW(WH_CBT, name_buttons, NULL, GetCurrentThreadId());
    int answer = show_box(text, len, MB_OKCANCEL | MB_DEFBUTTON2 | MB_ICONQUESTION);
    if (hook) UnhookWindowsHookEx(hook);
    hook = NULL;
    return answer == IDOK;
}

void slides_update_say(const uint8_t *text, size_t len) { show_box(text, len, MB_OK | MB_ICONINFORMATION); }
