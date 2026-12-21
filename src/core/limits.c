#include "olvi/limits.h"

OlviLimits olvi_limits_default(void) {
    OlviLimits l;
    l.max_width = 65536u;
    l.max_height = 65536u;
    l.max_pixels = (size_t)64 * 1024 * 1024;       /* 64 MP */
    l.max_image_bytes = (size_t)256 * 1024 * 1024; /* 256 MB decoded */
    l.max_file_bytes = (size_t)256 * 1024 * 1024;  /* 256 MB input */
    return l;
}

int olvi_limits_check_image(const OlviLimits *limits,
                            uint32_t width, uint32_t height,
                            size_t bytes_per_pixel) {
    size_t pixels;
    size_t bytes;
    if (!limits) return -1;
    if (width == 0 || height == 0 || bytes_per_pixel == 0) return -1;
    if (width > limits->max_width || height > limits->max_height) return -1;
    if ((size_t)width > SIZE_MAX / (size_t)height) return -1;
    pixels = (size_t)width * (size_t)height;
    if (pixels > limits->max_pixels) return -1;
    if (pixels > SIZE_MAX / bytes_per_pixel) return -1;
    bytes = pixels * bytes_per_pixel;
    if (bytes > limits->max_image_bytes) return -1;
    return 0;
}
