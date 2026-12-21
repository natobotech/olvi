#include "olvi/catalog.h"
#include "olvi/olvi.h"
#include <string.h>

/*
 * Keep this table small and boring: it is the single source of truth for
 * the optional UI's "Get Formats" panel. Adding a format means adding a
 * row here plus (later) an OlviFormat module with the same id.
 */
static const OlviModuleInfo g_modules[] = {
    {
        "pcx", "ZSoft PCX",
        "Classic PC Paintbrush images. Built in and ready to use.",
        "pcx", OLVI_MODULE_BUILTIN, "pcx.olvimod", "-DOLVI_FMT_PCX"
    },
    {
        "tga", "Truevision TGA",
        "Targa images from games, scanners and 3D tools. Package available.",
        "tga, targa", OLVI_MODULE_DOWNLOADABLE, "tga.olvimod", "-DOLVI_FMT_TGA"
    },
    {
        "ilbm", "IFF / ILBM",
        "Amiga interleaved bitmap images. Package available.",
        "iff, ilbm, lbm", OLVI_MODULE_DOWNLOADABLE, "ilbm.olvimod", "-DOLVI_FMT_ILBM"
    },
    {
        "macpaint", "MacPaint",
        "Classic Macintosh MacPaint documents. Package available.",
        "pnt", OLVI_MODULE_DOWNLOADABLE, "macpaint.olvimod", "-DOLVI_FMT_MACPAINT"
    },
    {
        "pict", "Apple PICT",
        "QuickDraw PICT pictures. Complex; not released yet.",
        "pict, pct", OLVI_MODULE_PLANNED, NULL, "-DOLVI_FMT_PICT"
    }
};

size_t olvi_module_count(void) {
    return sizeof(g_modules) / sizeof(g_modules[0]);
}

const OlviModuleInfo *olvi_module_at(size_t index) {
    if (index >= olvi_module_count()) return NULL;
    return &g_modules[index];
}

const OlviModuleInfo *olvi_module_find(const char *id) {
    size_t i;
    if (!id) return NULL;
    for (i = 0; i < olvi_module_count(); i++) {
        if (strcmp(g_modules[i].id, id) == 0) return &g_modules[i];
    }
    return NULL;
}

int olvi_module_is_builtin(const char *id) {
    return olvi_format_find(id) != NULL ? 1 : 0;
}

const char *olvi_module_status_name(OlviModuleStatus status) {
    switch (status) {
    case OLVI_MODULE_BUILTIN:      return "built-in";
    case OLVI_MODULE_DOWNLOADABLE: return "available";
    case OLVI_MODULE_PLANNED:      return "planned";
    default:                       return "unknown";
    }
}
