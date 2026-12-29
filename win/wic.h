// The open picture file that win/wic.c and win/exif.c share. Blood does not call these functions.
// Include <windows.h> and <wincodec.h> before this file.
#ifndef SLIDES_WIC_H
#define SLIDES_WIC_H

#include <stddef.h>
#include <stdint.h>

// The objects for one open file. `com` is the result of the COM start.
typedef struct Picture {
    HRESULT com;
    IWICImagingFactory *factory;
    IWICBitmapDecoder *decoder;
    IWICBitmapFrameDecode *frame;
} Picture;

// Open the file and get its first picture. The caller must call `slides_close_picture`, also after an error.
HRESULT slides_open_picture(const uint8_t *path, size_t len, Picture *p);

// Release all objects of the file, and balance the COM start.
void slides_close_picture(Picture *p);

#endif
