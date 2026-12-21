#ifndef OLVI_ERROR_H
#define OLVI_ERROR_H

#ifdef __cplusplus
extern "C" {
#endif

/* Error codes returned by OLVI functions. Zero means success. */
typedef enum OlviError {
    OLVI_OK = 0,
    OLVI_ERR_INVALID_ARG,      /* null/invalid argument */
    OLVI_ERR_IO,               /* file read/write failure */
    OLVI_ERR_TRUNCATED,        /* input ended unexpectedly */
    OLVI_ERR_BAD_HEADER,       /* malformed/invalid header */
    OLVI_ERR_BAD_DATA,         /* malformed/invalid pixel or structure data */
    OLVI_ERR_UNSUPPORTED,      /* recognized but unsupported variant/feature */
    OLVI_ERR_UNKNOWN_FORMAT,   /* no enabled format recognized the input */
    OLVI_ERR_LIMIT,            /* dimension/size exceeds safety limits */
    OLVI_ERR_NOMEM,            /* allocation failed */
    OLVI_ERR_INTERNAL          /* bug / unreachable state */
} OlviError;

/* Human-readable message for an error code (never NULL). */
const char *olvi_error_string(OlviError err);

/* A detailed error with context. Safe to copy by value. */
typedef struct OlviErrorInfo {
    OlviError code;
    char message[256];
} OlviErrorInfo;

void olvi_error_clear(OlviErrorInfo *err);
void olvi_error_set(OlviErrorInfo *err, OlviError code, const char *detail);
const char *olvi_error_message(const OlviErrorInfo *err);

#ifdef __cplusplus
}
#endif
#endif
