#ifndef OLVI_CATALOG_H
#define OLVI_CATALOG_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Module catalog used by the optional UI.
 *
 * A module can be built into the binary (BUILTIN), downloadable as a small
 * descriptor package (DOWNLOADABLE), or not released yet (PLANNED).
 * This catalog is metadata only; decoding still goes through the compiled-in
 * OlviFormat registry. Downloading a package records it locally so a future
 * build can pick it up.
 */
typedef enum OlviModuleStatus {
    OLVI_MODULE_BUILTIN = 0,
    OLVI_MODULE_DOWNLOADABLE = 1,
    OLVI_MODULE_PLANNED = 2
} OlviModuleStatus;

typedef struct OlviModuleInfo {
    const char *id;          /* stable id, e.g. "tga" */
    const char *name;        /* human name */
    const char *description; /* short UI description */
    const char *extensions;  /* informational */
    OlviModuleStatus status;
    const char *package;     /* filename under packaging/modules/, or NULL */
    const char *build_flag;  /* compile-time flag, e.g. -DOLVI_FMT_TGA */
} OlviModuleInfo;

size_t olvi_module_count(void);
const OlviModuleInfo *olvi_module_at(size_t index);
const OlviModuleInfo *olvi_module_find(const char *id);

/* 1 if a format with this id is compiled into this binary. */
int olvi_module_is_builtin(const char *id);

const char *olvi_module_status_name(OlviModuleStatus status);

#ifdef __cplusplus
}
#endif
#endif
