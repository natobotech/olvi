#include "olvi/olvi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void olvi_context_init(OlviContext *ctx) {
    if (!ctx) return;
    ctx->limits = olvi_limits_default();
}

static void set_err(OlviErrorInfo *err, OlviError code, const char *detail) {
    if (err) olvi_error_set(err, code, detail);
}

const OlviFormat *olvi_detect(const OlviContext *ctx, OlviReader *r,
                              int *out_confidence, OlviErrorInfo *err) {
    size_t i, n;
    const OlviFormat *best = NULL;
    int best_conf = -1;
    (void)ctx;
    if (out_confidence) *out_confidence = 0;
    if (!r) { set_err(err, OLVI_ERR_INVALID_ARG, "reader is NULL"); return NULL; }
    n = olvi_format_count();
    for (i = 0; i < n; i++) {
        const OlviFormat *fmt = olvi_format_at(i);
        OlviReader probe_r = *r;
        int conf = 0;
        OlviError perr;
        OlviErrorInfo local;
        olvi_error_clear(&local);
        probe_r.pos = 0;
        perr = fmt->probe(&probe_r, &conf, &local);
        if (perr == OLVI_OK) {
            if (conf > best_conf) { best = fmt; best_conf = conf; }
        } else if (perr == OLVI_ERR_UNKNOWN_FORMAT) {
            /* not this format */
        } else {
            /* malformed but looks like it; remember first hard error only if no best */
            if (!best && err && err->code == OLVI_OK) *err = local;
        }
    }
    if (best) {
        if (out_confidence) *out_confidence = best_conf;
        if (err) olvi_error_clear(err);
        return best;
    }
    set_err(err, OLVI_ERR_UNKNOWN_FORMAT, "no enabled format recognized this file");
    return NULL;
}

OlviError olvi_decode(OlviContext *ctx, OlviReader *r, OlviImage *out,
                      const OlviFormat **out_format,
                      const char *forced_format_id,
                      OlviErrorInfo *err) {
    const OlviFormat *fmt = NULL;
    int conf = 0;
    OlviError e;
    if (out_format) *out_format = NULL;
    if (!ctx || !r || !out) { set_err(err, OLVI_ERR_INVALID_ARG, "NULL argument"); return OLVI_ERR_INVALID_ARG; }
    olvi_image_init(out);

    if (forced_format_id && forced_format_id[0]) {
        fmt = olvi_format_find(forced_format_id);
        if (!fmt) { set_err(err, OLVI_ERR_UNSUPPORTED, "requested format is not enabled"); return OLVI_ERR_UNSUPPORTED; }
    } else {
        fmt = olvi_detect(ctx, r, &conf, err);
        if (!fmt) return OLVI_ERR_UNKNOWN_FORMAT;
    }

    r->pos = 0;
    e = fmt->decode(r, out, &ctx->limits, err);
    if (e != OLVI_OK) {
        olvi_image_free(out);
        return e;
    }
    if (out_format) *out_format = fmt;
    if (err) olvi_error_clear(err);
    return OLVI_OK;
}

OlviError olvi_decode_file(OlviContext *ctx, const char *path, OlviImage *out,
                           const OlviFormat **out_format, OlviErrorInfo *err) {
    FILE *fp;
    OlviReader r;
    OlviError e;
    size_t size = 0;
    if (!ctx || !path || !out) { set_err(err, OLVI_ERR_INVALID_ARG, "NULL argument"); return OLVI_ERR_INVALID_ARG; }
    olvi_image_init(out);
    fp = fopen(path, "rb");
    if (!fp) { set_err(err, OLVI_ERR_IO, "could not open file"); return OLVI_ERR_IO; }
    e = olvi_reader_from_file(&r, fp, ctx->limits.max_file_bytes, &size);
    fclose(fp);
    if (e != OLVI_OK) { set_err(err, e, "could not read file"); return e; }
    e = olvi_decode(ctx, &r, out, out_format, NULL, err);
    olvi_reader_free(&r);
    return e;
}

OlviError olvi_convert_file(OlviContext *ctx, const char *in_path,
                            const char *out_path, const char *exporter_id,
                            const OlviFormat **out_format, OlviErrorInfo *err) {
    const OlviExporter *exp;
    OlviImage img;
    OlviError e;
    if (out_format) *out_format = NULL;
    if (!ctx || !in_path || !out_path) { set_err(err, OLVI_ERR_INVALID_ARG, "NULL argument"); return OLVI_ERR_INVALID_ARG; }
    exp = exporter_id ? olvi_exporter_find(exporter_id) : olvi_exporter_find("png");
    if (!exp) { set_err(err, OLVI_ERR_UNSUPPORTED, "requested exporter is not enabled"); return OLVI_ERR_UNSUPPORTED; }
    olvi_image_init(&img);
    e = olvi_decode_file(ctx, in_path, &img, out_format, err);
    if (e != OLVI_OK) return e;
    e = exp->export_path(&img, out_path, err);
    olvi_image_free(&img);
    return e;
}
