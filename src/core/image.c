#include "olvi/image.h"
#include <stdlib.h>
#include <string.h>

void olvi_image_init(OlviImage *img) {
    if (!img) return;
    img->width = 0;
    img->height = 0;
    img->format = OLVI_PIX_RGBA8;
    img->stride = 0;
    img->pixels = NULL;
    img->pixels_size = 0;
    img->palette = NULL;
    img->palette_size = 0;
}

void olvi_image_free(OlviImage *img) {
    if (!img) return;
    free(img->pixels);
    free(img->palette);
    olvi_image_init(img);
}

size_t olvi_pixel_format_bpp(OlviPixelFormat format) {
    switch (format) {
        case OLVI_PIX_RGBA8: return 4;
        case OLVI_PIX_RGB8:  return 3;
        case OLVI_PIX_GRAY8: return 1;
        case OLVI_PIX_INDEX8:return 1;
        default: return 0;
    }
}

OlviError olvi_image_alloc(OlviImage *img, uint32_t width, uint32_t height,
                           OlviPixelFormat format, const OlviLimits *limits) {
    size_t bpp;
    size_t size;
    uint8_t *pixels;
    uint8_t *palette = NULL;
    size_t palette_size = 0;
    if (!img) return OLVI_ERR_INVALID_ARG;
    bpp = olvi_pixel_format_bpp(format);
    if (bpp == 0) return OLVI_ERR_INVALID_ARG;
    if (olvi_limits_check_image(limits, width, height, bpp) != 0) return OLVI_ERR_LIMIT;
    size = (size_t)width * (size_t)height * bpp;
    pixels = (uint8_t *)malloc(size ? size : 1);
    if (!pixels) return OLVI_ERR_NOMEM;
    memset(pixels, 0, size);
    if (format == OLVI_PIX_INDEX8) {
        palette_size = 256u * 4u;
        palette = (uint8_t *)malloc(palette_size);
        if (!palette) {
            free(pixels);
            return OLVI_ERR_NOMEM;
        }
        memset(palette, 0, palette_size);
    }
    /* free previous contents if any (caller should have init'd, but be safe) */
    free(img->pixels);
    free(img->palette);
    img->width = width;
    img->height = height;
    img->format = format;
    img->stride = (size_t)width * bpp;
    img->pixels = pixels;
    img->pixels_size = size;
    img->palette = palette;
    img->palette_size = palette_size;
    return OLVI_OK;
}

OlviError olvi_image_to_rgba8(const OlviImage *src, OlviImage *out,
                              const OlviLimits *limits) {
    size_t i, n;
    OlviError err;
    if (!src || !out || !src->pixels) return OLVI_ERR_INVALID_ARG;
    err = olvi_image_alloc(out, src->width, src->height, OLVI_PIX_RGBA8, limits);
    if (err != OLVI_OK) return err;
    n = (size_t)src->width * (size_t)src->height;
    for (i = 0; i < n; i++) {
        uint8_t r=0,g=0,b=0,a=255;
        switch (src->format) {
            case OLVI_PIX_RGBA8:
                r = src->pixels[i*4+0]; g = src->pixels[i*4+1]; b = src->pixels[i*4+2]; a = src->pixels[i*4+3];
                break;
            case OLVI_PIX_RGB8:
                r = src->pixels[i*3+0]; g = src->pixels[i*3+1]; b = src->pixels[i*3+2]; a = 255;
                break;
            case OLVI_PIX_GRAY8:
                r = g = b = src->pixels[i]; a = 255;
                break;
            case OLVI_PIX_INDEX8: {
                uint8_t idx = src->pixels[i];
                if (src->palette && src->palette_size >= 1024) {
                    r = src->palette[(size_t)idx*4+0];
                    g = src->palette[(size_t)idx*4+1];
                    b = src->palette[(size_t)idx*4+2];
                    a = src->palette[(size_t)idx*4+3];
                } else {
                    r = g = b = idx; a = 255;
                }
                break;
            }
            default:
                olvi_image_free(out);
                return OLVI_ERR_UNSUPPORTED;
        }
        out->pixels[i*4+0] = r;
        out->pixels[i*4+1] = g;
        out->pixels[i*4+2] = b;
        out->pixels[i*4+3] = a;
    }
    return OLVI_OK;
}
