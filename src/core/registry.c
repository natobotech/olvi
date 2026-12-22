#include "olvi/olvi.h"
#include <string.h>

/* Format modules (optional at compile time). */
#if defined(OLVI_FMT_PCX)
extern const OlviFormat olvi_format_pcx;
#endif
#if defined(OLVI_FMT_TGA)
extern const OlviFormat olvi_format_tga;
#endif
#if defined(OLVI_FMT_ILBM)
extern const OlviFormat olvi_format_ilbm;
#endif
#if defined(OLVI_FMT_MACPAINT)
extern const OlviFormat olvi_format_macpaint;
#endif
#if defined(OLVI_FMT_PICT)
extern const OlviFormat olvi_format_pict;
#endif

/* Exporters */
#if defined(OLVI_EXPORTER_PNG)
extern const OlviExporter olvi_exporter_png;
#endif

static const OlviFormat *const g_formats[] = {
#if defined(OLVI_FMT_PCX)
    &olvi_format_pcx,
#endif
#if defined(OLVI_FMT_TGA)
    &olvi_format_tga,
#endif
#if defined(OLVI_FMT_ILBM)
    &olvi_format_ilbm,
#endif
#if defined(OLVI_FMT_MACPAINT)
    &olvi_format_macpaint,
#endif
#if defined(OLVI_FMT_PICT)
    &olvi_format_pict,
#endif
    NULL
};

static const OlviExporter *const g_exporters[] = {
#if defined(OLVI_EXPORTER_PNG)
    &olvi_exporter_png,
#endif
    NULL
};

size_t olvi_format_count(void) {
    size_t n = 0;
    while (g_formats[n]) n++;
    return n;
}

const OlviFormat *olvi_format_at(size_t index) {
    if (index >= olvi_format_count()) return NULL;
    return g_formats[index];
}

const OlviFormat *olvi_format_find(const char *id) {
    size_t i;
    if (!id) return NULL;
    for (i = 0; g_formats[i]; i++) {
        if (strcmp(g_formats[i]->id, id) == 0) return g_formats[i];
    }
    return NULL;
}

size_t olvi_exporter_count(void) {
    size_t n = 0;
    while (g_exporters[n]) n++;
    return n;
}

const OlviExporter *olvi_exporter_at(size_t index) {
    if (index >= olvi_exporter_count()) return NULL;
    return g_exporters[index];
}

const OlviExporter *olvi_exporter_find(const char *id) {
    size_t i;
    if (!id) return NULL;
    for (i = 0; g_exporters[i]; i++) {
        if (strcmp(g_exporters[i]->id, id) == 0) return g_exporters[i];
    }
    return NULL;
}
