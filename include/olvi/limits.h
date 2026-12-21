#ifndef OLVI_LIMITS_H
#define OLVI_LIMITS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Safety limits. Inputs are untrusted: dimensions/byte counts read from files
 * are checked against these before allocation or arithmetic.
 */
typedef struct OlviLimits {
    uint32_t max_width;
    uint32_t max_height;
    size_t   max_pixels;      /* max width*height */
    size_t   max_image_bytes; /* max decoded bytes (pixels * bpp) */
    size_t   max_file_bytes;  /* max input file size to read */
} OlviLimits;

/* Default conservative limits. */
OlviLimits olvi_limits_default(void);

/* Validate width/height/bytes_per_pixel against limits. Returns 0 on ok. */
int olvi_limits_check_image(const OlviLimits *limits,
                            uint32_t width, uint32_t height,
                            size_t bytes_per_pixel);

#ifdef __cplusplus
}
#endif
#endif
