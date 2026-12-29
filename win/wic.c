// Picture decoding through the Windows codecs (WIC, the Windows Imaging Component).
// The program uses this for files that the Blood `image` package cannot read, such as HEIC and RAW.
// Windows needs a codec for each kind of file. The Microsoft Store has the HEIF and RAW codecs.
// Related: win/native.h describes each function. src/native.blood calls them.
//
// The code uses COM, the Windows object system. Each object must get one `Release` call.
// Each step runs only after the step before it succeeded. `hr` holds the first error.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <wincodec.h>

#include <stdlib.h>

#include "native.h"

// ---------------------------------------------------------------- open a file

// The objects for one open file. `com` is the result of the COM start.
typedef struct Picture {
    HRESULT com;
    IWICImagingFactory *factory;
    IWICBitmapDecoder *decoder;
    IWICBitmapFrameDecode *frame;
} Picture;

// Release all objects of the file, and balance the COM start.
static void close_picture(Picture *p) {
    if (p->frame) IWICBitmapFrameDecode_Release(p->frame);
    if (p->decoder) IWICBitmapDecoder_Release(p->decoder);
    if (p->factory) IWICImagingFactory_Release(p->factory);
    if (SUCCEEDED(p->com)) CoUninitialize();
}

// Open the file and get its first picture. The caller must call `close_picture`, also after an error.
// The window already starts COM on its thread. A second start is legal, and `--probe-wic` has no window.
static HRESULT open_picture(const uint8_t *path, size_t len, Picture *p) {
    ZeroMemory(p, sizeof(*p));
    p->com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    wchar_t *wide = slides_wide(path, len);
    if (!wide) return E_INVALIDARG;
    HRESULT hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&p->factory);
    if (SUCCEEDED(hr)) {
        hr = IWICImagingFactory_CreateDecoderFromFilename(p->factory, wide, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &p->decoder);
    }
    if (SUCCEEDED(hr)) hr = IWICBitmapDecoder_GetFrame(p->decoder, 0, &p->frame);
    free(wide);
    return hr;
}

// ---------------------------------------------------------------- size and orientation

// Report whether the codec already turns the picture. The HEIF codec of Windows does this.
// The RAW codec and the TIFF codec of Windows give the pixels as the camera stored them.
static BOOL codec_turns(const Picture *p) {
    GUID kind;
    if (FAILED(IWICBitmapDecoder_GetContainerFormat(p->decoder, &kind))) return FALSE;
    return IsEqualGUID(&kind, &GUID_ContainerFormatHeif);
}

// Read the orientation that the program must still apply: 1 to 8, as in EXIF. 1 means "upright".
// A file without the tag is upright.
static UINT orientation_left(const Picture *p) {
    IWICMetadataQueryReader *reader = NULL;
    PROPVARIANT value;
    UINT found = 1;
    if (codec_turns(p) || FAILED(IWICBitmapFrameDecode_GetMetadataQueryReader(p->frame, &reader))) return 1;
    PropVariantInit(&value);
    HRESULT hr = IWICMetadataQueryReader_GetMetadataByName(reader, L"System.Photo.Orientation", &value);
    if (SUCCEEDED(hr) && value.vt == VT_UI2 && value.uiVal >= 1 && value.uiVal <= 8) found = value.uiVal;
    PropVariantClear(&value);
    IWICMetadataQueryReader_Release(reader);
    return found;
}

int32_t slides_wic_size(const uint8_t *path, size_t len, uint32_t *size, size_t size_len) {
    if (size_len < 3) return E_INVALIDARG;
    Picture p;
    UINT w = 0, h = 0;
    HRESULT hr = open_picture(path, len, &p);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameDecode_GetSize(p.frame, &w, &h);
    size[0] = w;
    size[1] = h;
    size[2] = SUCCEEDED(hr) ? orientation_left(&p) : 1;
    close_picture(&p);
    return hr;
}

// ---------------------------------------------------------------- pixels

// Connect a scaler to the picture and a color converter to the scaler, then copy the pixels.
// WIC decodes in strips, so a large picture does not need its full size in memory at this step.
static HRESULT copy_pixels(const Picture *p, UINT w, UINT h, uint8_t *out, UINT out_len) {
    IWICBitmapScaler *scaler = NULL;
    IWICFormatConverter *converter = NULL;
    HRESULT hr = IWICImagingFactory_CreateBitmapScaler(p->factory, &scaler);
    if (SUCCEEDED(hr)) {
        hr = IWICBitmapScaler_Initialize(scaler, (IWICBitmapSource *)p->frame, w, h, WICBitmapInterpolationModeFant);
    }
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateFormatConverter(p->factory, &converter);
    if (SUCCEEDED(hr)) {
        hr = IWICFormatConverter_Initialize(converter, (IWICBitmapSource *)scaler, &GUID_WICPixelFormat32bppRGBA,
                                            WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom);
    }
    if (SUCCEEDED(hr)) hr = IWICFormatConverter_CopyPixels(converter, NULL, w * 4, out_len, out);
    if (converter) IWICFormatConverter_Release(converter);
    if (scaler) IWICBitmapScaler_Release(scaler);
    return hr;
}

int32_t slides_wic_decode(const uint8_t *path, size_t len, uint32_t w, uint32_t h, uint8_t *out, size_t out_len) {
    // The buffer must hold 4 bytes for each pixel. WIC counts bytes with 32 bits.
    uint64_t need = (uint64_t)w * h * 4;
    if (need == 0 || need > UINT32_MAX || need > out_len) return E_INVALIDARG;
    Picture p;
    HRESULT hr = open_picture(path, len, &p);
    if (SUCCEEDED(hr)) hr = copy_pixels(&p, w, h, out, (UINT)need);
    close_picture(&p);
    return hr;
}
