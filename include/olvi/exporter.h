#ifndef OLVI_EXPORTER_H
#define OLVI_EXPORTER_H

#include "olvi/error.h"
#include "olvi/image.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OlviExporter {
    const char *id;    /* "png" */
    const char *name;  /* "PNG image" */
    const char *extension; /* "png" */

    /* Write image to a file path. */
    OlviError (*export_path)(const OlviImage *img, const char *path, OlviErrorInfo *err);
} OlviExporter;

#ifdef __cplusplus
}
#endif
#endif
