#include "olvi/olvi.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static void usage(const char *argv0) {
    fprintf(stderr,
        "OLVI (Old Files Viewer) - CLI %s\n\n"
        "Usage:\n"
        "  %s detect <file>                 Detect format from contents\n"
        "  %s info <file>                   Detect and show image info\n"
        "  %s export <in> <out.png>         Decode and export to PNG\n"
        "  %s formats                       List enabled formats\n"
        "  %s version                       Show version\n"
        "  %s help                          Show this help\n\n"
        "Safety: all inputs are treated as untrusted; invalid files fail with a clear error.\n",
        OLVI_VERSION_STRING, argv0, argv0, argv0, argv0, argv0, argv0);
}

static const char *pixel_format_name(OlviPixelFormat fmt) {
    switch (fmt) {
        case OLVI_PIX_RGBA8: return "RGBA8";
        case OLVI_PIX_RGB8:  return "RGB8";
        case OLVI_PIX_GRAY8: return "GRAY8";
        case OLVI_PIX_INDEX8:return "INDEX8";
        default: return "unknown";
    }
}

static int cmd_formats(void) {
    size_t i, n = olvi_format_count();
    printf("Enabled formats (%u):\n", (unsigned)n);
    for (i = 0; i < n; i++) {
        const OlviFormat *f = olvi_format_at(i);
        printf("  - %s (%s) [.%s]\n", f->id, f->name, f->extensions);
    }
    if (n == 0) printf("  (none)\n");
    printf("Enabled exporters (%u):\n", (unsigned)olvi_exporter_count());
    for (i = 0; i < olvi_exporter_count(); i++) {
        const OlviExporter *ex = olvi_exporter_at(i);
        printf("  - %s (%s) [.%s]\n", ex->id, ex->name, ex->extension);
    }
    return 0;
}

static int cmd_detect(const char *path) {
    OlviContext ctx;
    OlviErrorInfo err;
    FILE *fp;
    OlviReader r;
    OlviError e;
    int conf = 0;
    const OlviFormat *fmt;
    olvi_context_init(&ctx);
    olvi_error_clear(&err);
    fp = fopen(path, "rb");
    if (!fp) { fprintf(stderr, "Error: could not open '%s'\n", path); return 2; }
    e = olvi_reader_from_file(&r, fp, ctx.limits.max_file_bytes, NULL);
    fclose(fp);
    if (e != OLVI_OK) { olvi_error_set(&err, e, "could not read file"); fprintf(stderr, "Error: %s\n", olvi_error_message(&err)); return 2; }
    fmt = olvi_detect(&ctx, &r, &conf, &err);
    if (!fmt) { fprintf(stderr, "Error: %s\n", olvi_error_message(&err)); olvi_reader_free(&r); return 1; }
    printf("format: %s\n", fmt->id);
    printf("name: %s\n", fmt->name);
    printf("confidence: %d\n", conf);
    olvi_reader_free(&r);
    return 0;
}

static int cmd_info(const char *path) {
    OlviContext ctx;
    OlviErrorInfo err;
    OlviImage img;
    const OlviFormat *fmt = NULL;
    OlviError e;
    olvi_context_init(&ctx);
    olvi_error_clear(&err);
    olvi_image_init(&img);
    e = olvi_decode_file(&ctx, path, &img, &fmt, &err);
    if (e != OLVI_OK) {
        fprintf(stderr, "Error: %s\n", olvi_error_message(&err));
        return 1;
    }
    printf("file: %s\n", path);
    printf("format: %s\n", fmt ? fmt->id : "(unknown)");
    printf("name: %s\n", fmt ? fmt->name : "");
    printf("width: %u\n", (unsigned)img.width);
    printf("height: %u\n", (unsigned)img.height);
    printf("pixel_format: %s\n", pixel_format_name(img.format));
    printf("bytes: %lu\n", (unsigned long)img.pixels_size);
    olvi_image_free(&img);
    return 0;
}

static int cmd_export(const char *in_path, const char *out_path) {
    OlviContext ctx;
    OlviErrorInfo err;
    const OlviFormat *fmt = NULL;
    OlviError e;
    olvi_context_init(&ctx);
    olvi_error_clear(&err);
    e = olvi_convert_file(&ctx, in_path, out_path, "png", &fmt, &err);
    if (e != OLVI_OK) {
        fprintf(stderr, "Error: %s\n", olvi_error_message(&err));
        return 1;
    }
    printf("ok: %s (%s) -> %s\n", in_path, fmt ? fmt->id : "?", out_path);
    return 0;
}

int main(int argc, char **argv) {
    const char *cmd;
    if (argc < 2) { usage(argv[0]); return 2; }
    cmd = argv[1];
    if (strcmp(cmd, "help") == 0 || strcmp(cmd, "--help") == 0 || strcmp(cmd, "-h") == 0) {
        usage(argv[0]); return 0;
    }
    if (strcmp(cmd, "formats") == 0) return cmd_formats();
    if (strcmp(cmd, "version") == 0 || strcmp(cmd, "--version") == 0 || strcmp(cmd, "-v") == 0) {
        printf("olvi %s\n", OLVI_VERSION_STRING);
        return 0;
    }
    if (strcmp(cmd, "detect") == 0) {
        if (argc != 3) { usage(argv[0]); return 2; }
        return cmd_detect(argv[2]);
    }
    if (strcmp(cmd, "info") == 0) {
        if (argc != 3) { usage(argv[0]); return 2; }
        return cmd_info(argv[2]);
    }
    if (strcmp(cmd, "export") == 0) {
        if (argc != 4) { usage(argv[0]); return 2; }
        return cmd_export(argv[2], argv[3]);
    }
    fprintf(stderr, "Unknown command: %s\n\n", cmd);
    usage(argv[0]);
    return 2;
}
