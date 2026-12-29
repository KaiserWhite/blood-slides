// The photo data of HEIC, RAW and TIFF files, for an edited copy that is a JPEG.
// Windows knows where each kind of file keeps the camera, the time, the exposure and the place.
// This file copies the data into a very small JPEG in memory. src/exif.blood then takes the parts out of it.
// The color profile of the photo goes the same way.
// Related: win/native.h describes the function. win/wic.c opens the file.
//
// The code uses COM, the Windows object system. Each object must get one `Release` call.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <wincodec.h>

#include <wchar.h>

#include "native.h"
#include "wic.h"

// ---------------------------------------------------------------- copy the tags

// The largest value to copy, in bytes. One EXIF block has room for 64 KB. The private data of a camera can be larger.
#define MOST_BYTES 32768

// The main table of a RAW or TIFF file also describes its pixels. So only these tags go to the copy:
// description, camera, resolution, program, time, artist and copyright.
static const wchar_t *const MAIN_TAGS[] = {
    L"/{ushort=270}", L"/{ushort=271}", L"/{ushort=272}", L"/{ushort=282}", L"/{ushort=283}",
    L"/{ushort=296}", L"/{ushort=305}", L"/{ushort=306}", L"/{ushort=315}", L"/{ushort=33432}",
};

// Report whether the program can copy a value. A table inside a table has the type VT_UNKNOWN.
static BOOL is_plain(const PROPVARIANT *value) {
    if (value->vt == VT_UNKNOWN || value->vt == VT_EMPTY) return FALSE;
    return value->vt != VT_BLOB || value->blob.cbSize <= MOST_BYTES;
}

// Copy one tag. `table` is the place of its table in the new JPEG. A tag that does not work is skipped.
static void copy_tag(IWICMetadataQueryReader *from, const wchar_t *tag, IWICMetadataQueryWriter *to, const wchar_t *table) {
    wchar_t name[128];
    PROPVARIANT value;
    PropVariantInit(&value);
    HRESULT hr = IWICMetadataQueryReader_GetMetadataByName(from, tag, &value);
    if (SUCCEEDED(hr) && is_plain(&value) && swprintf(name, ARRAYSIZE(name), L"%ls%ls", table, tag) > 0) {
        IWICMetadataQueryWriter_SetMetadataByName(to, name, &value);
    }
    PropVariantClear(&value);
}

// Copy each tag of one table. Windows lists the names of the tags.
static void copy_all_tags(IWICMetadataQueryReader *from, IWICMetadataQueryWriter *to, const wchar_t *table) {
    IEnumString *names = NULL;
    LPOLESTR tag = NULL;
    if (FAILED(IWICMetadataQueryReader_GetEnumerator(from, &names))) return;
    while (IEnumString_Next(names, 1, &tag, NULL) == S_OK) {
        copy_tag(from, tag, to, table);
        CoTaskMemFree(tag);
    }
    IEnumString_Release(names);
}

// Open a table inside the photo. The result is NULL when the photo does not have it.
static IWICMetadataQueryReader *open_table(IWICMetadataQueryReader *root, const wchar_t *place) {
    IWICMetadataQueryReader *table = NULL;
    PROPVARIANT value;
    PropVariantInit(&value);
    if (SUCCEEDED(IWICMetadataQueryReader_GetMetadataByName(root, place, &value)) && value.vt == VT_UNKNOWN) {
        IUnknown_QueryInterface(value.punkVal, &IID_IWICMetadataQueryReader, (void **)&table);
    }
    PropVariantClear(&value);
    return table;
}

// Copy a whole table: the exposure data, or the GPS place.
static void copy_table(IWICMetadataQueryReader *root, const wchar_t *place, IWICMetadataQueryWriter *to, const wchar_t *table) {
    IWICMetadataQueryReader *from = open_table(root, place);
    if (!from) return;
    copy_all_tags(from, to, table);
    IWICMetadataQueryReader_Release(from);
}

// Copy all photo data. A photo without data gives a JPEG without data.
static void copy_photo_data(const Picture *p, IWICBitmapFrameEncode *frame) {
    IWICMetadataQueryReader *root = NULL;
    IWICMetadataQueryWriter *to = NULL;
    if (SUCCEEDED(IWICBitmapFrameDecode_GetMetadataQueryReader(p->frame, &root)) &&
        SUCCEEDED(IWICBitmapFrameEncode_GetMetadataQueryWriter(frame, &to))) {
        IWICMetadataQueryReader *main_table = open_table(root, L"/ifd");
        for (size_t i = 0; main_table && i < ARRAYSIZE(MAIN_TAGS); i++) copy_tag(main_table, MAIN_TAGS[i], to, L"/app1/ifd");
        if (main_table) IWICMetadataQueryReader_Release(main_table);
        copy_table(root, L"/ifd/exif", to, L"/app1/ifd/exif");
        copy_table(root, L"/ifd/gps", to, L"/app1/ifd/gps");
    }
    if (to) IWICMetadataQueryWriter_Release(to);
    if (root) IWICMetadataQueryReader_Release(root);
}

// Copy the first color profile of the photo.
static void copy_profile(const Picture *p, IWICBitmapFrameEncode *frame) {
    IWICColorContext *profile = NULL;
    UINT count = 0;
    if (FAILED(IWICImagingFactory_CreateColorContext(p->factory, &profile))) return;
    HRESULT hr = IWICBitmapFrameDecode_GetColorContexts(p->frame, 1, &profile, &count);
    if (SUCCEEDED(hr) && count > 0) IWICBitmapFrameEncode_SetColorContexts(frame, 1, &profile);
    IWICColorContext_Release(profile);
}

// ---------------------------------------------------------------- the small JPEG

#define SIDE 8

// Fill the frame: photo data, color profile, and 8 x 8 black pixels.
static HRESULT write_frame(const Picture *p, IWICBitmapFrameEncode *frame) {
    static BYTE pixels[SIDE * SIDE * 3];
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    HRESULT hr = IWICBitmapFrameEncode_Initialize(frame, NULL);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_SetSize(frame, SIDE, SIDE);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_SetPixelFormat(frame, &format);
    if (FAILED(hr)) return hr;
    copy_profile(p, frame);
    copy_photo_data(p, frame);
    hr = IWICBitmapFrameEncode_WritePixels(frame, SIDE, SIDE * 3, sizeof(pixels), pixels);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_Commit(frame);
    return hr;
}

// Write the JPEG to a stream in memory.
static HRESULT write_jpeg(const Picture *p, IStream *stream) {
    IWICBitmapEncoder *encoder = NULL;
    IWICBitmapFrameEncode *frame = NULL;
    HRESULT hr = IWICImagingFactory_CreateEncoder(p->factory, &GUID_ContainerFormatJpeg, NULL, &encoder);
    if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_Initialize(encoder, stream, WICBitmapEncoderNoCache);
    if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_CreateNewFrame(encoder, &frame, NULL);
    if (SUCCEEDED(hr)) hr = write_frame(p, frame);
    if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_Commit(encoder);
    if (frame) IWICBitmapFrameEncode_Release(frame);
    if (encoder) IWICBitmapEncoder_Release(encoder);
    return hr;
}

// Copy the stream to `out`. A stream that does not fit is an error.
static HRESULT read_back(IStream *stream, uint8_t *out, size_t out_len, uint32_t *used) {
    const LARGE_INTEGER start = {0};
    STATSTG about;
    ULONG got = 0;
    HRESULT hr = IStream_Stat(stream, &about, STATFLAG_NONAME);
    if (FAILED(hr)) return hr;
    if (about.cbSize.QuadPart > out_len || about.cbSize.QuadPart > UINT32_MAX) return E_OUTOFMEMORY;
    hr = IStream_Seek(stream, start, STREAM_SEEK_SET, NULL);
    if (SUCCEEDED(hr)) hr = IStream_Read(stream, out, about.cbSize.LowPart, &got);
    *used = got;
    return hr;
}

int32_t slides_wic_photo_data(const uint8_t *path, size_t len, uint8_t *out, size_t out_len, uint32_t *used, size_t used_len) {
    if (used_len < 1) return E_INVALIDARG;
    used[0] = 0;
    Picture p;
    IStream *stream = NULL;
    HRESULT hr = slides_open_picture(path, len, &p);
    if (SUCCEEDED(hr)) hr = CreateStreamOnHGlobal(NULL, TRUE, &stream);
    if (SUCCEEDED(hr)) hr = write_jpeg(&p, stream);
    if (SUCCEEDED(hr)) hr = read_back(stream, out, out_len, &used[0]);
    if (stream) IStream_Release(stream);
    slides_close_picture(&p);
    return hr;
}
