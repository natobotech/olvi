#ifndef OLVI_IMAGE_H
#define OLVI_IMAGE_H

#include <stddef.h>
#include <stdint.h>
#include "olvi/error.h"
#include "olvi/limits.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Canonical decoded pixel formats. */
typedef enum OlviPixelFormat {
    OLVI_PIX_RGBA8 = 0, /* 4 bytes/pixel: R,G,B,A */
    OLVI_PIX_RGB8  = 1, /* 3 bytes/pixel: R,G,B */
    OLVI_PIX_GRAY8 = 2, /* 1 byte/pixel */
    OLVI_PIX_INDEX8 = 3 /* 1 byte/pixel index + palette */
} OlviPixelFormat;

typedef struct OlviImage {
    uint32_t width;
    uint32_t height;
    OlviPixelFormat format;
    size_t stride;          /* bytes per row */
    uint8_t *pixels;        /* width*height*bpp (or stride*height) */
    size_t pixels_size;
    /* Palette for INDEX8: 256 entries, RGBA (4*256 bytes). NULL otherwise. */
    uint8_t *palette;
    size_t palette_size;    /* 0 or 1024 */
} OlviImage;

void olvi_image_init(OlviImage *img);
void olvi_image_free(OlviImage *img);

/* Allocate pixel buffer (and palette if INDEX8) with limit checks. */
OlviError olvi_image_alloc(OlviImage *img, uint32_t width, uint32_t height,
                           OlviPixelFormat format, const OlviLimits *limits);

/* Bytes per pixel for a format (0 for invalid). */
size_t olvi_pixel_format_bpp(OlviPixelFormat format);

/* Convert any image to RGBA8 (allocates out). out must be init'd. */
OlviError olvi_image_to_rgba8(const OlviImage *src, OlviImage *out,
                              const OlviLimits *limits);

#ifdef __cplusplus
}
#endif
#endif
