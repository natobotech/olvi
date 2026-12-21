#include "olvi/error.h"
#include <stdio.h>
#include <string.h>

const char *olvi_error_string(OlviError err) {
    switch (err) {
        case OLVI_OK:               return "ok";
        case OLVI_ERR_INVALID_ARG:  return "invalid argument";
        case OLVI_ERR_IO:           return "I/O error";
        case OLVI_ERR_TRUNCATED:    return "file is truncated or incomplete";
        case OLVI_ERR_BAD_HEADER:   return "invalid or malformed header";
        case OLVI_ERR_BAD_DATA:     return "invalid or malformed data";
        case OLVI_ERR_UNSUPPORTED:  return "unsupported format variant";
        case OLVI_ERR_UNKNOWN_FORMAT:return "unknown or unsupported file format";
        case OLVI_ERR_LIMIT:        return "file exceeds safety limits";
        case OLVI_ERR_NOMEM:        return "out of memory";
        case OLVI_ERR_INTERNAL:     return "internal error";
        default:                    return "unknown error";
    }
}

void olvi_error_clear(OlviErrorInfo *err) {
    if (!err) return;
    err->code = OLVI_OK;
    err->message[0] = '\0';
}

void olvi_error_set(OlviErrorInfo *err, OlviError code, const char *detail) {
    if (!err) return;
    err->code = code;
    if (detail && detail[0]) {
        snprintf(err->message, sizeof(err->message), "%s: %s", olvi_error_string(code), detail);
    } else {
        snprintf(err->message, sizeof(err->message), "%s", olvi_error_string(code));
    }
}

const char *olvi_error_message(const OlviErrorInfo *err) {
    if (!err) return olvi_error_string(OLVI_ERR_INTERNAL);
    if (err->message[0]) return err->message;
    return olvi_error_string(err->code);
}
