// Video with sound through Windows Media Foundation.
// Windows reads the file, decodes it, plays the sound and keeps sound and picture together.
// This file asks for the current frame and copies its pixels. This is the "frame-server" mode.
// Related: win/native.h describes each function. src/main.blood (`refresh_video`) calls them.
//
// Threads: Windows reports events on its own threads, so `ready` and `error` use interlocked access.
// All other fields belong to the window thread.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfmediaengine.h>
#include <wincodec.h>

#include <stdlib.h>
#include <string.h>

#include "native.h"

// One open video. `events` must stay the first field: Windows uses its address as the COM object.
// `refs` counts the users of this memory. The last `Release` call frees it.
typedef struct Video {
    IMFMediaEngineNotify events;
    volatile LONG refs;
    volatile LONG ready;
    volatile LONG error;
    HRESULT com;
    IMFMediaEngineEx *engine;
    IWICImagingFactory *factory;
    IWICBitmap *canvas;
    UINT canvas_w, canvas_h;
} Video;

// ---------------------------------------------------------------- events from Windows

static HRESULT STDMETHODCALLTYPE events_query(IMFMediaEngineNotify *self, REFIID iid, void **out) {
    if (!IsEqualIID(iid, &IID_IUnknown) && !IsEqualIID(iid, &IID_IMFMediaEngineNotify)) {
        *out = NULL;
        return E_NOINTERFACE;
    }
    *out = self;
    IMFMediaEngineNotify_AddRef(self);
    return S_OK;
}

static ULONG STDMETHODCALLTYPE events_add_ref(IMFMediaEngineNotify *self) {
    return (ULONG)InterlockedIncrement(&((Video *)self)->refs);
}

static ULONG STDMETHODCALLTYPE events_release(IMFMediaEngineNotify *self) {
    LONG left = InterlockedDecrement(&((Video *)self)->refs);
    if (left == 0) free(self);
    return (ULONG)left;
}

// Windows calls this for each event. Only two events matter here: the size is known, or an error.
// For an error, `detail` holds the HRESULT. Some errors have none, so a general code replaces it.
static HRESULT STDMETHODCALLTYPE events_notify(IMFMediaEngineNotify *self, DWORD event, DWORD_PTR code, DWORD detail) {
    Video *v = (Video *)self;
    (void)code;
    if (event == MF_MEDIA_ENGINE_EVENT_LOADEDMETADATA) InterlockedExchange(&v->ready, 1);
    if (event == MF_MEDIA_ENGINE_EVENT_ERROR) {
        InterlockedExchange(&v->error, (LONG)detail < 0 ? (LONG)detail : MF_E_INVALIDMEDIATYPE);
    }
    return S_OK;
}

static IMFMediaEngineNotifyVtbl events_table = {
    events_query, events_add_ref, events_release, events_notify,
};

// ---------------------------------------------------------------- open

// Fill the settings of the engine: where events go, and the pixel format of the frames.
static HRESULT make_settings(Video *v, IMFAttributes **out) {
    HRESULT hr = MFCreateAttributes(out, 2);
    if (SUCCEEDED(hr)) hr = IMFAttributes_SetUnknown(*out, &MF_MEDIA_ENGINE_CALLBACK, (IUnknown *)&v->events);
    if (SUCCEEDED(hr)) hr = IMFAttributes_SetUINT32(*out, &MF_MEDIA_ENGINE_VIDEO_OUTPUT_FORMAT, DXGI_FORMAT_B8G8R8A8_UNORM);
    return hr;
}

// Make the engine. The engine is the Windows object that plays the file.
static HRESULT make_engine(Video *v) {
    IMFMediaEngineClassFactory *maker = NULL;
    IMFAttributes *settings = NULL;
    IMFMediaEngine *engine = NULL;
    HRESULT hr = CoCreateInstance(&CLSID_MFMediaEngineClassFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IMFMediaEngineClassFactory, (void **)&maker);
    if (SUCCEEDED(hr)) hr = make_settings(v, &settings);
    if (SUCCEEDED(hr)) hr = IMFMediaEngineClassFactory_CreateInstance(maker, 0, settings, &engine);
    if (SUCCEEDED(hr)) hr = IMFMediaEngine_QueryInterface(engine, &IID_IMFMediaEngineEx, (void **)&v->engine);
    if (engine) IMFMediaEngine_Release(engine);
    if (settings) IMFAttributes_Release(settings);
    if (maker) IMFMediaEngineClassFactory_Release(maker);
    return hr;
}

// Give the file to the engine and start it. The engine reads through a byte stream, because
// a path with a `#` or a `%` is not a legal web address. The name only tells the kind of file.
static HRESULT start_file(Video *v, const wchar_t *path) {
    IMFByteStream *stream = NULL;
    BSTR name = SysAllocString(path);
    HRESULT hr = name ? MFCreateFile(MF_ACCESSMODE_READ, MF_OPENMODE_FAIL_IF_NOT_EXIST, MF_FILEFLAGS_NONE, path, &stream) : E_OUTOFMEMORY;
    if (SUCCEEDED(hr)) hr = IMFMediaEngineEx_SetSourceFromByteStream(v->engine, stream, name);
    if (SUCCEEDED(hr)) hr = IMFMediaEngineEx_Play(v->engine);
    if (stream) IMFByteStream_Release(stream);
    SysFreeString(name);
    return hr;
}

// Start the Windows services, then the engine, then the file.
static HRESULT start_video(Video *v, const uint8_t *path, size_t len) {
    wchar_t *wide = slides_wide(path, len);
    if (!wide) return E_INVALIDARG;
    HRESULT hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&v->factory);
    if (SUCCEEDED(hr)) hr = make_engine(v);
    if (SUCCEEDED(hr)) hr = start_file(v, wide);
    free(wide);
    return hr;
}

// Load Media Foundation at the first video and keep it until the program ends.
// A stop and a new start for each video takes 0.2 seconds, and the user waits for it at each step
// from a video to the next file. Windows releases everything at the end of the program.
static BOOL start_media_foundation(void) {
    static BOOL started;
    if (!started) started = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_FULL));
    return started;
}

uint64_t slides_video_open(const uint8_t *path, size_t len) {
    if (!start_media_foundation()) return 0;
    Video *v = calloc(1, sizeof(Video));
    if (!v) return 0;
    v->events.lpVtbl = &events_table;
    v->refs = 1;
    v->com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(start_video(v, path, len))) {
        slides_video_close((uint64_t)(uintptr_t)v);
        return 0;
    }
    return (uint64_t)(uintptr_t)v;
}

// ---------------------------------------------------------------- state

int32_t slides_video_poll(uint64_t video, uint32_t *info, size_t info_len) {
    Video *v = (Video *)(uintptr_t)video;
    if (!v || info_len < 3) return E_INVALIDARG;
    LONG error = InterlockedCompareExchange(&v->error, 0, 0);
    if (error < 0) return error;
    if (InterlockedCompareExchange(&v->ready, 0, 0) == 0) return 0;
    // A sound file has no picture to show.
    if (!IMFMediaEngineEx_HasVideo(v->engine)) return MF_E_INVALIDMEDIATYPE;
    DWORD w = 0, h = 0;
    HRESULT hr = IMFMediaEngineEx_GetNativeVideoSize(v->engine, &w, &h);
    if (FAILED(hr)) return hr;
    info[0] = w;
    info[1] = h;
    info[2] = !IMFMediaEngineEx_IsPaused(v->engine) && !IMFMediaEngineEx_IsEnded(v->engine);
    return 1;
}

void slides_video_toggle(uint64_t video) {
    Video *v = (Video *)(uintptr_t)video;
    if (!v) return;
    // `Play` at the end of the file starts the video again from the beginning.
    if (IMFMediaEngineEx_IsPaused(v->engine) || IMFMediaEngineEx_IsEnded(v->engine)) {
        IMFMediaEngineEx_Play(v->engine);
    } else {
        IMFMediaEngineEx_Pause(v->engine);
    }
}

// ---------------------------------------------------------------- frames

// Make the canvas: one bitmap that receives each frame. It stays until the size changes.
static HRESULT fit_canvas(Video *v, UINT w, UINT h) {
    if (v->canvas && v->canvas_w == w && v->canvas_h == h) return S_OK;
    if (v->canvas) IWICBitmap_Release(v->canvas);
    v->canvas = NULL;
    v->canvas_w = w;
    v->canvas_h = h;
    return IWICImagingFactory_CreateBitmap(v->factory, w, h, &GUID_WICPixelFormat32bppBGRA, WICBitmapCacheOnLoad, &v->canvas);
}

// A video pixel has no transparency. Set the fourth byte of each pixel to "solid".
static void make_solid(uint8_t *pixels, size_t len) {
    for (size_t i = 3; i < len; i += 4) pixels[i] = 255;
}

// Draw the current frame on the canvas and copy the canvas to `out`.
static HRESULT copy_frame(Video *v, UINT w, UINT h, uint8_t *out, UINT out_len) {
    RECT whole = {0, 0, (LONG)w, (LONG)h};
    MFARGB black = {0, 0, 0, 255};
    HRESULT hr = fit_canvas(v, w, h);
    if (SUCCEEDED(hr)) hr = IMFMediaEngineEx_TransferVideoFrame(v->engine, (IUnknown *)v->canvas, NULL, &whole, &black);
    if (SUCCEEDED(hr)) hr = IWICBitmap_CopyPixels(v->canvas, NULL, w * 4, out_len, out);
    if (SUCCEEDED(hr)) make_solid(out, out_len);
    return hr;
}

int32_t slides_video_frame(uint64_t video, uint32_t w, uint32_t h, uint32_t force, uint8_t *out, size_t out_len) {
    Video *v = (Video *)(uintptr_t)video;
    uint64_t need = (uint64_t)w * h * 4;
    if (!v || need == 0 || need > UINT32_MAX || need > out_len) return E_INVALIDARG;
    // S_OK means that a new frame is due. S_FALSE means that the last frame is still correct.
    LONGLONG when = 0;
    HRESULT tick = IMFMediaEngineEx_OnVideoStreamTick(v->engine, &when);
    if (tick != S_OK && !force) return 0;
    HRESULT hr = copy_frame(v, w, h, out, (UINT)need);
    return FAILED(hr) ? hr : 1;
}

// ---------------------------------------------------------------- close

void slides_video_close(uint64_t video) {
    Video *v = (Video *)(uintptr_t)video;
    if (!v) return;
    HRESULT com = v->com;
    // After `Shutdown`, the engine sends no more events.
    if (v->engine) {
        IMFMediaEngineEx_Shutdown(v->engine);
        IMFMediaEngineEx_Release(v->engine);
    }
    if (v->canvas) IWICBitmap_Release(v->canvas);
    if (v->factory) IWICImagingFactory_Release(v->factory);
    IMFMediaEngineNotify_Release(&v->events);
    if (SUCCEEDED(com)) CoUninitialize();
}
