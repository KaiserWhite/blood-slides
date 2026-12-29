// File actions: Recycle Bin, copy, move, clipboard, and the dialog that picks a folder or a file.
// The Windows shell does the work, as in File Explorer. It shows its own questions, progress and errors.
// Related: win/native.h describes each function. src/native.blood calls them. src/actions.blood has the keys.
//
// All functions run on the thread of the window. Windows loads the code for the dialogs at the first use.
// The code uses COM, the Windows object system. Each object must get one `Release` call.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <stdlib.h>

#include "native.h"

// The results of a file action. A negative number is a Windows result code.
#define UNCHANGED 0
#define DONE 1

// The shell gives this code when the user stops an action (COPYENGINE_E_USER_CANCELLED).
#define SHELL_CANCELLED ((HRESULT)0x80270000L)

// ---------------------------------------------------------------- results

static BOOL is_cancel(HRESULT hr) {
    return hr == HRESULT_FROM_WIN32(ERROR_CANCELLED) || hr == SHELL_CANCELLED || hr == E_ABORT;
}

// Report whether the file is not there any more. A lost network drive gives a different error, so it does not count.
static BOOL is_gone(const wchar_t *path) {
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) return FALSE;
    DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

// ---------------------------------------------------------------- one shell operation

// Make the shell object for one action. The questions of Windows belong to our window.
// The user can undo the action in File Explorer. No flag here hides a question.
// `FOF_WANTNUKEWARNING` makes Windows warn when it cannot use the Recycle Bin.
static HRESULT new_operation(DWORD more, IFileOperation **op) {
    HRESULT hr = CoCreateInstance(&CLSID_FileOperation, NULL, CLSCTX_ALL, &IID_IFileOperation, (void **)op);
    if (SUCCEEDED(hr)) hr = IFileOperation_SetOperationFlags(*op, FOF_ALLOWUNDO | FOF_WANTNUKEWARNING | FOFX_ADDUNDORECORD | more);
    if (SUCCEEDED(hr)) hr = IFileOperation_SetOwnerWindow(*op, (HWND)slides_window());
    return hr;
}

// Do the prepared action. S_FALSE means that the user stopped it or skipped the file.
static HRESULT perform(IFileOperation *op) {
    BOOL stopped = FALSE;
    slides_set_busy(SLIDES_SHELL);
    HRESULT hr = IFileOperation_PerformOperations(op);
    slides_set_busy(SLIDES_FREE);
    IFileOperation_GetAnyOperationsAborted(op, &stopped);
    return stopped || is_cancel(hr) ? S_FALSE : hr;
}

// Delete `file`, or send it to `folder`. `folder` is NULL for a delete.
static HRESULT act(IShellItem *file, IShellItem *folder, BOOL move) {
    IFileOperation *op = NULL;
    HRESULT hr = new_operation(folder ? 0 : FOFX_RECYCLEONDELETE, &op);
    if (SUCCEEDED(hr)) {
        if (!folder) hr = IFileOperation_DeleteItem(op, file, NULL);
        else if (move) hr = IFileOperation_MoveItem(op, file, folder, NULL, NULL);
        else hr = IFileOperation_CopyItem(op, file, folder, NULL, NULL);
    }
    if (SUCCEEDED(hr)) hr = perform(op);
    if (op) IFileOperation_Release(op);
    return hr;
}

// Find the shell objects for both paths, then act. `folder` is NULL for a delete.
static HRESULT act_on_paths(const wchar_t *file, const wchar_t *folder, BOOL move) {
    IShellItem *from = NULL, *to = NULL;
    HRESULT hr = SHCreateItemFromParsingName(file, NULL, &IID_IShellItem, (void **)&from);
    if (SUCCEEDED(hr) && folder) hr = SHCreateItemFromParsingName(folder, NULL, &IID_IShellItem, (void **)&to);
    if (SUCCEEDED(hr)) hr = act(from, to, move);
    if (to) IShellItem_Release(to);
    if (from) IShellItem_Release(from);
    return hr;
}

// ---------------------------------------------------------------- delete, copy, move

// The disk decides the result: the program must drop the file from its list only when the file is gone.
int32_t slides_file_delete(const uint8_t *path, size_t len) {
    wchar_t *file = slides_full_path(path, len);
    if (!file) return E_INVALIDARG;
    HRESULT hr = act_on_paths(file, NULL, FALSE);
    int32_t result = FAILED(hr) ? hr : is_gone(file) ? DONE : UNCHANGED;
    free(file);
    return result;
}

int32_t slides_file_send(const uint8_t *path, size_t len, const uint8_t *folder, size_t folder_len, uint32_t move) {
    wchar_t *file = slides_full_path(path, len), *to = slides_full_path(folder, folder_len);
    HRESULT hr = file && to ? act_on_paths(file, to, move != 0) : E_INVALIDARG;
    int32_t result = hr;
    if (SUCCEEDED(hr)) result = (move ? is_gone(file) : hr == S_OK) ? DONE : UNCHANGED;
    free(file);
    free(to);
    return result;
}

// ---------------------------------------------------------------- pick a folder or a file

// Choose what the dialog shows. Without `types` it shows folders only. With `types` it shows files:
// the pictures, or all files. `NOCHANGEDIR` keeps the working folder, because the open file can have a short path.
static HRESULT set_kind(IFileOpenDialog *dialog, const wchar_t *types) {
    DWORD both = FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR;
    if (!types) return IFileOpenDialog_SetOptions(dialog, both | FOS_PICKFOLDERS);
    COMDLG_FILTERSPEC list[] = {{L"Pictures", types}, {L"All files", L"*.*"}};
    HRESULT hr = IFileOpenDialog_SetOptions(dialog, both | FOS_FILEMUSTEXIST);
    if (SUCCEEDED(hr)) hr = IFileOpenDialog_SetFileTypes(dialog, ARRAYSIZE(list), list);
    return hr;
}

// Set up the dialog. Without a title, Windows uses its own title in the language of the user.
// A start folder that does not exist any more is not an error. Windows then chooses the start.
static HRESULT prepare_dialog(IFileOpenDialog *dialog, const wchar_t *title, const wchar_t *types, const wchar_t *start) {
    IShellItem *folder = NULL;
    HRESULT hr = set_kind(dialog, types);
    if (SUCCEEDED(hr) && title) hr = IFileOpenDialog_SetTitle(dialog, title);
    if (start && SUCCEEDED(SHCreateItemFromParsingName(start, NULL, &IID_IShellItem, (void **)&folder))) {
        IFileOpenDialog_SetFolder(dialog, folder);
        IShellItem_Release(folder);
    }
    return hr;
}

// Copy the path of the chosen folder or file to `out` as UTF-8, and its length to `used`.
static HRESULT read_choice(IFileOpenDialog *dialog, uint8_t *out, size_t out_len, uint32_t *used) {
    IShellItem *item = NULL;
    wchar_t *path = NULL;
    HRESULT hr = IFileOpenDialog_GetResult(dialog, &item);
    if (SUCCEEDED(hr)) hr = IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &path);
    if (SUCCEEDED(hr)) {
        int room = out_len > INT_MAX ? INT_MAX : (int)out_len;
        int count = WideCharToMultiByte(CP_UTF8, 0, path, (int)wcslen(path), (char *)out, room, NULL, NULL);
        *used = (uint32_t)count;
        if (count == 0) hr = HRESULT_FROM_WIN32(GetLastError());
    }
    CoTaskMemFree(path);
    if (item) IShellItem_Release(item);
    return hr;
}

// Show the dialog and wait for the user. The window ignores all keys and clicks during this time (win/drop.c).
static HRESULT show_dialog(IFileOpenDialog *dialog) {
    slides_set_busy(SLIDES_DIALOG);
    HRESULT hr = IFileOpenDialog_Show(dialog, (HWND)slides_window());
    slides_set_busy(SLIDES_FREE);
    return hr;
}

int32_t slides_pick(const uint8_t *title, size_t title_len, const uint8_t *types, size_t types_len, const uint8_t *start, size_t start_len, uint8_t *out, size_t out_len, uint32_t *used, size_t used_len) {
    if (used_len < 1) return E_INVALIDARG;
    IFileOpenDialog *dialog = NULL;
    wchar_t *name = slides_wide(title, title_len), *kinds = slides_wide(types, types_len);
    wchar_t *from = slides_full_path(start, start_len);
    HRESULT hr = CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&dialog);
    if (SUCCEEDED(hr)) hr = prepare_dialog(dialog, name, kinds, from);
    if (SUCCEEDED(hr)) hr = show_dialog(dialog);
    if (SUCCEEDED(hr)) hr = read_choice(dialog, out, out_len, used);
    if (dialog) IFileOpenDialog_Release(dialog);
    free(name);
    free(kinds);
    free(from);
    if (is_cancel(hr)) return UNCHANGED;
    return FAILED(hr) ? hr : DONE;
}

// ---------------------------------------------------------------- clipboard

// Make the memory block that File Explorer uses for files: a header, the path, and two zeros at the end.
static HGLOBAL file_list(const wchar_t *path) {
    size_t bytes = (wcslen(path) + 2) * sizeof(wchar_t);
    HGLOBAL block = GlobalAlloc(GHND, sizeof(DROPFILES) + bytes);
    DROPFILES *list = block ? GlobalLock(block) : NULL;
    if (!list) return block;
    list->pFiles = sizeof(DROPFILES);
    list->fWide = TRUE;
    CopyMemory((uint8_t *)list + sizeof(DROPFILES), path, bytes - sizeof(wchar_t));
    GlobalUnlock(block);
    return block;
}

// Open the clipboard. Another program can hold it for a short time, so try again.
static BOOL open_clipboard(void) {
    for (int i = 0; i < 10; i++) {
        if (OpenClipboard((HWND)slides_window())) return TRUE;
        Sleep(10);
    }
    return FALSE;
}

// Give the block to Windows. After a success, Windows owns the block and releases it.
static BOOL put_on_clipboard(HGLOBAL block) {
    if (!open_clipboard()) return FALSE;
    BOOL good = EmptyClipboard() && SetClipboardData(CF_HDROP, block) != NULL;
    CloseClipboard();
    return good;
}

int32_t slides_file_clip(const uint8_t *path, size_t len) {
    wchar_t *file = slides_full_path(path, len);
    if (!file) return E_INVALIDARG;
    HGLOBAL block = file_list(file);
    free(file);
    if (!block) return E_OUTOFMEMORY;
    if (put_on_clipboard(block)) return DONE;
    DWORD error = GetLastError();
    GlobalFree(block);
    return error ? HRESULT_FROM_WIN32(error) : E_FAIL;
}

// ---------------------------------------------------------------- message

void slides_tell(const uint8_t *text, size_t len) {
    wchar_t *wide = slides_wide(text, len);
    if (wide) MessageBoxW((HWND)slides_window(), wide, L"Blood-slides", MB_OK | MB_ICONWARNING);
    free(wide);
}
