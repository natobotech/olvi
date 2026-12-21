#ifndef OLVI_FORMAT_H
#define OLVI_FORMAT_H

#include <stddef.h>
#include <stdint.h>
#include "olvi/error.h"
#include "olvi/image.h"
#include "olvi/io.h"
#include "olvi/limits.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * A format module. Each format is small and optional.
 *
 * probe(): quick content-based detection. Must not allocate large buffers.
 *          Returns OLVI_OK and sets *confidence (0..100) if recognized,
 *          OLVI_ERR_UNKNOWN_FORMAT if not this format, or another error on
 *          malformed input that is clearly this format.
 *
 * decode(): decodes into a canonical image (allocated by callee on success).
 *           img must be init'd by caller. On error, img is left empty.
 */
typedef struct OlviFormat {
    const char *id;          /* stable id, e.g. "pcx" */
    const char *name;        /* human name, e.g. "ZSoft PCX" */
    const char *extensions;  /* informational, e.g. "pcx" (not used for detection) */

    OlviError (*probe)(OlviReader *r, int *confidence, OlviErrorInfo *err);
    OlviError (*decode)(OlviReader *r, OlviImage *img,
                        const OlviLimits *limits, OlviErrorInfo *err);
} OlviFormat;

#ifdef __cplusplus
}
#endif
#endif
