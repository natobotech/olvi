#ifndef OLVI_H
#define OLVI_H

#include <stddef.h>
#include "olvi/catalog.h"
#include "olvi/error.h"
#include "olvi/exporter.h"
#include "olvi/format.h"
#include "olvi/image.h"
#include "olvi/io.h"
#include "olvi/limits.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Library version. */
#define OLVI_VERSION_STRING "0.1.0-dev"

typedef struct OlviContext {
    OlviLimits limits;
} OlviContext;

void olvi_context_init(OlviContext *ctx);

/* Registry (compile-time enabled modules). */
size_t olvi_format_count(void);
const OlviFormat *olvi_format_at(size_t index);
const OlviFormat *olvi_format_find(const char *id);

size_t olvi_exporter_count(void);
const OlviExporter *olvi_exporter_at(size_t index);
const OlviExporter *olvi_exporter_find(const char *id);

/* Detect format from contents. Returns format or NULL if unknown. */
const OlviFormat *olvi_detect(const OlviContext *ctx, OlviReader *r,
                              int *out_confidence, OlviErrorInfo *err);

/* Decode using detected format (or forced_format_id if non-NULL). */
OlviError olvi_decode(OlviContext *ctx, OlviReader *r, OlviImage *out,
                      const OlviFormat **out_format,
                      const char *forced_format_id,
                      OlviErrorInfo *err);

/* Convenience: read file, decode, return image. */
OlviError olvi_decode_file(OlviContext *ctx, const char *path, OlviImage *out,
                           const OlviFormat **out_format, OlviErrorInfo *err);

/* Convenience: decode file and export to PNG (or named exporter). */
OlviError olvi_convert_file(OlviContext *ctx, const char *in_path,
                            const char *out_path, const char *exporter_id,
                            const OlviFormat **out_format, OlviErrorInfo *err);

#ifdef __cplusplus
}
#endif
#endif
