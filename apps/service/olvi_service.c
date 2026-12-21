/*
 * OLVI optional UI service.
 *
 * A tiny, zero-dependency HTTP server that wraps the C core and serves a
 * local web UI. It is optional: the CLI works without it. Intended for
 * localhost only (binds 127.0.0.1).
 *
 * Run:  build/olvi-service.exe [port]
 * Then open http://127.0.0.1:8787/
 */

#include "olvi/olvi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <direct.h>
typedef SOCKET olvi_socket;
#define OLVI_BAD_SOCKET INVALID_SOCKET
#define olvi_socket_close(s) closesocket(s)
#define olvi_mkdir(p) _mkdir(p)
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/stat.h>
typedef int olvi_socket;
#define OLVI_BAD_SOCKET (-1)
#define olvi_socket_close(s) close(s)
#define olvi_mkdir(p) mkdir((p), 0755)
#endif

#if defined(__linux__)
#define OLVI_SEND_FLAGS MSG_NOSIGNAL
#else
#define OLVI_SEND_FLAGS 0
#endif

#define OLVI_MAX_REQUEST (64u * 1024u * 1024u)
#define OLVI_MAX_STATIC  (16u * 1024u * 1024u)

static OlviContext g_ctx;
static const char *g_ui_dir = "apps/ui";
static const char *g_assets_dir = "assets";
static const char *g_modules_dir = "build/modules";
static const char *g_packages_dir = "packaging/modules";

/* ------------------------------------------------------------------ */
/* Small growing byte buffer                                           */
/* ------------------------------------------------------------------ */

typedef struct OlviBuf {
    char *data;
    size_t len;
    size_t cap;
} OlviBuf;

static void buf_free(OlviBuf *b) {
    if (!b) return;
    free(b->data);
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
}

static int buf_reserve(OlviBuf *b, size_t need) {
    size_t cap;
    char *p;
    if (b->cap >= need) return 1;
    cap = b->cap ? b->cap : 1024;
    while (cap < need) {
        if (cap > (size_t)-1 / 2) return 0;
        cap *= 2;
    }
    p = (char *)realloc(b->data, cap);
    if (!p) return 0;
    b->data = p;
    b->cap = cap;
    return 1;
}

static int buf_append(OlviBuf *b, const void *p, size_t n) {
    if (!buf_reserve(b, b->len + n + 1)) return 0;
    if (n) memcpy(b->data + b->len, p, n);
    b->len += n;
    b->data[b->len] = '\0';
    return 1;
}

static int buf_puts(OlviBuf *b, const char *s) {
    return buf_append(b, s, strlen(s));
}

static int buf_printf(OlviBuf *b, const char *fmt, ...) {
    va_list ap;
    int n;
    char tmp[512];
    va_start(ap, fmt);
    n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) return 0;
    if ((size_t)n < sizeof(tmp)) return buf_append(b, tmp, (size_t)n);
    {
        char *big = (char *)malloc((size_t)n + 1);
        int m;
        if (!big) return 0;
        va_start(ap, fmt);
        m = vsnprintf(big, (size_t)n + 1, fmt, ap);
        va_end(ap);
        if (m < 0) { free(big); return 0; }
        m = buf_append(b, big, (size_t)m);
        free(big);
        return m;
    }
}

static void buf_clear(OlviBuf *b) {
    b->len = 0;
    if (b->data) b->data[0] = '\0';
}

static void json_string(OlviBuf *b, const char *s) {
    const unsigned char *p = (const unsigned char *)(s ? s : "");
    buf_puts(b, "\"");
    for (; *p; ++p) {
        switch (*p) {
        case '"':  buf_puts(b, "\\\""); break;
        case '\\': buf_puts(b, "\\\\"); break;
        case '\n': buf_puts(b, "\\n"); break;
        case '\r': buf_puts(b, "\\r"); break;
        case '\t': buf_puts(b, "\\t"); break;
        default:
            if (*p < 0x20) buf_printf(b, "\\u%04x", (unsigned)*p);
            else buf_append(b, p, 1);
            break;
        }
    }
    buf_puts(b, "\"");
}

/* ------------------------------------------------------------------ */
/* Path / file helpers                                                 */
/* ------------------------------------------------------------------ */

static int path_join(const char *root, const char *rel, char *out, size_t cap) {
    size_t a, b;
    if (!root || !rel || !out || cap == 0) return 0;
    a = strlen(root);
    b = strlen(rel);
    if (a + b + 2 > cap) return 0;
    memcpy(out, root, a);
    out[a] = '/';
    memcpy(out + a + 1, rel, b);
    out[a + 1 + b] = '\0';
    return 1;
}

static int safe_relative(const char *rel) {
    const char *p;
    if (!rel || !*rel) return 0;
    if (rel[0] == '/' || rel[0] == '\\') return 0;
    for (p = rel; *p; ++p) {
        if (*p == '\\') return 0;
        if (*p == '.' && p[1] == '.' && (p[2] == '/' || p[2] == '\0')) return 0;
    }
    return 1;
}

static int file_exists(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return 0;
    fclose(fp);
    return 1;
}

static int read_whole_file(const char *path, OlviBuf *out, size_t max_bytes) {
    FILE *fp;
    long sz;
    size_t n;
    fp = fopen(path, "rb");
    if (!fp) return 0;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return 0; }
    sz = ftell(fp);
    if (sz < 0 || (size_t)sz > max_bytes) { fclose(fp); return 0; }
    rewind(fp);
    buf_clear(out);
    if (!buf_reserve(out, (size_t)sz + 1)) { fclose(fp); return 0; }
    n = fread(out->data, 1, (size_t)sz, fp);
    fclose(fp);
    out->len = n;
    out->data[n] = '\0';
    return 1;
}

static int write_whole_file(const char *path, const void *data, size_t len) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return 0;
    if (len && fwrite(data, 1, len, fp) != len) { fclose(fp); return 0; }
    fclose(fp);
    return 1;
}

static const char *content_type(const char *path) {
    const char *dot = strrchr(path, '.');
    if (!dot) return "application/octet-stream";
    dot++;
    if (strcmp(dot, "html") == 0) return "text/html; charset=utf-8";
    if (strcmp(dot, "css") == 0)   return "text/css; charset=utf-8";
    if (strcmp(dot, "js") == 0)    return "application/javascript; charset=utf-8";
    if (strcmp(dot, "svg") == 0)   return "image/svg+xml";
    if (strcmp(dot, "png") == 0)   return "image/png";
    if (strcmp(dot, "ico") == 0)   return "image/x-icon";
    if (strcmp(dot, "json") == 0)  return "application/json; charset=utf-8";
    if (strcmp(dot, "olvimod") == 0) return "application/json; charset=utf-8";
    return "application/octet-stream";
}

static void url_decode(const char *src, char *dst, size_t cap) {
    size_t i = 0, j = 0;
    if (!src || !dst || cap == 0) return;
    while (src[i] && j + 1 < cap) {
        if (src[i] == '%' && isxdigit((unsigned char)src[i + 1]) &&
            isxdigit((unsigned char)src[i + 2])) {
            char hex[3] = { src[i + 1], src[i + 2], 0 };
            dst[j++] = (char)strtol(hex, NULL, 16);
            i += 3;
        } else if (src[i] == '+') {
            dst[j++] = ' ';
            i++;
        } else {
            dst[j++] = src[i++];
        }
    }
    dst[j] = '\0';
}

static void query_value(const char *query, const char *key, char *out, size_t cap) {
    const char *p;
    size_t klen;
    if (!query || !key || !out || cap == 0) return;
    out[0] = '\0';
    klen = strlen(key);
    p = query;
    while (p && *p) {
        const char *end = strchr(p, '&');
        size_t len = end ? (size_t)(end - p) : strlen(p);
        if (len > klen && p[klen] == '=' && strncmp(p, key, klen) == 0) {
            char tmp[512];
            size_t n = len - klen - 1;
            if (n >= sizeof(tmp)) n = sizeof(tmp) - 1;
            memcpy(tmp, p + klen + 1, n);
            tmp[n] = '\0';
            url_decode(tmp, out, cap);
            return;
        }
        if (!end) break;
        p = end + 1;
    }
}

/* ------------------------------------------------------------------ */
/* HTTP send                                                           */
/* ------------------------------------------------------------------ */

static void send_all(olvi_socket s, const char *data, size_t len) {
    size_t off = 0;
    while (off < len) {
        int n = send(s, data + off, (int)(len - off), OLVI_SEND_FLAGS);
        if (n <= 0) return;
        off += (size_t)n;
    }
}

static void send_response(olvi_socket s, int code, const char *ctype,
                          const char *extra, const char *body, size_t len) {
    OlviBuf h;
    const char *reason = code == 200 ? "OK" : code == 400 ? "Bad Request" :
                         code == 404 ? "Not Found" : code == 405 ? "Method Not Allowed" :
                         code == 500 ? "Internal Server Error" : "Error";
    memset(&h, 0, sizeof(h));
    buf_printf(&h,
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %lu\r\n"
        "Cache-Control: no-store\r\n"
        "%s"
        "Connection: close\r\n"
        "\r\n",
        code, reason, ctype ? ctype : "application/octet-stream",
        (unsigned long)len, extra ? extra : "");
    if (h.data) send_all(s, h.data, h.len);
    buf_free(&h);
    if (body && len) send_all(s, body, len);
}

static void send_json(olvi_socket s, int code, const OlviBuf *body) {
    send_response(s, code, "application/json; charset=utf-8", NULL,
                  body->data ? body->data : "", body->len);
}

static void send_error(olvi_socket s, int code, const char *message) {
    OlviBuf b;
    memset(&b, 0, sizeof(b));
    buf_puts(&b, "{\"ok\":false,\"error\":");
    json_string(&b, message);
    buf_puts(&b, "}");
    send_json(s, code, &b);
    buf_free(&b);
}

/* ------------------------------------------------------------------ */
/* API handlers                                                        */
/* ------------------------------------------------------------------ */

static const char *pixel_format_name(OlviPixelFormat f) {
    switch (f) {
    case OLVI_PIX_RGBA8:  return "RGBA8";
    case OLVI_PIX_RGB8:   return "RGB8";
    case OLVI_PIX_GRAY8:  return "GRAY8";
    case OLVI_PIX_INDEX8: return "INDEX8";
    default:              return "unknown";
    }
}

static void api_status(olvi_socket s) {
    OlviBuf b;
    memset(&b, 0, sizeof(b));
    buf_printf(&b,
        "{\"ok\":true,\"version\":\"%s\",\"app\":\"OLVI optional UI\","
        "\"formats\":%lu,\"exporters\":%lu}",
        OLVI_VERSION_STRING,
        (unsigned long)olvi_format_count(),
        (unsigned long)olvi_exporter_count());
    send_json(s, 200, &b);
    buf_free(&b);
}

static void api_formats(olvi_socket s) {
    OlviBuf b;
    size_t i;
    memset(&b, 0, sizeof(b));
    buf_puts(&b, "{\"ok\":true,\"formats\":[");
    for (i = 0; i < olvi_format_count(); i++) {
        const OlviFormat *f = olvi_format_at(i);
        if (i) buf_puts(&b, ",");
        buf_puts(&b, "{\"id\":"); json_string(&b, f->id);
        buf_puts(&b, ",\"name\":"); json_string(&b, f->name);
        buf_puts(&b, ",\"extensions\":"); json_string(&b, f->extensions);
        buf_puts(&b, "}");
    }
    buf_puts(&b, "],\"exporters\":[");
    for (i = 0; i < olvi_exporter_count(); i++) {
        const OlviExporter *e = olvi_exporter_at(i);
        if (i) buf_puts(&b, ",");
        buf_puts(&b, "{\"id\":"); json_string(&b, e->id);
        buf_puts(&b, ",\"name\":"); json_string(&b, e->name);
        buf_puts(&b, ",\"extension\":"); json_string(&b, e->extension);
        buf_puts(&b, "}");
    }
    buf_puts(&b, "]}");
    send_json(s, 200, &b);
    buf_free(&b);
}

static void api_modules(olvi_socket s) {
    OlviBuf b;
    size_t i;
    memset(&b, 0, sizeof(b));
    buf_puts(&b, "{\"ok\":true,\"modules\":[");
    for (i = 0; i < olvi_module_count(); i++) {
        const OlviModuleInfo *m = olvi_module_at(i);
        char dest[1024];
        int builtin = olvi_module_is_builtin(m->id);
        int installed = builtin || (m->package &&
            path_join(g_modules_dir, m->package, dest, sizeof(dest)) &&
            file_exists(dest));
        if (i) buf_puts(&b, ",");
        buf_puts(&b, "{\"id\":"); json_string(&b, m->id);
        buf_puts(&b, ",\"name\":"); json_string(&b, m->name);
        buf_puts(&b, ",\"description\":"); json_string(&b, m->description);
        buf_puts(&b, ",\"extensions\":"); json_string(&b, m->extensions);
        buf_puts(&b, ",\"status\":");
        json_string(&b, olvi_module_status_name(builtin ? OLVI_MODULE_BUILTIN : m->status));
        buf_puts(&b, ",\"build_flag\":"); json_string(&b, m->build_flag ? m->build_flag : "");
        buf_puts(&b, ",\"builtin\":"); buf_puts(&b, builtin ? "true" : "false");
        buf_puts(&b, ",\"installed\":"); buf_puts(&b, installed ? "true" : "false");
        buf_printf(&b, ",\"has_package\":%s}", (m->package && *m->package) ? "true" : "false");
    }
    buf_puts(&b, "]}");
    send_json(s, 200, &b);
    buf_free(&b);
}

static void api_module_action(olvi_socket s, const char *query, int install) {
    char id[128], src[1024], dest[1024];
    const OlviModuleInfo *m;
    OlviBuf b;
    memset(&b, 0, sizeof(b));
    query_value(query, "id", id, sizeof(id));
    m = olvi_module_find(id);
    if (!m) { send_error(s, 404, "Unknown module id"); return; }

    if (!install) {
        if (!m->package) { send_error(s, 400, "This module has no package to remove"); return; }
        if (!path_join(g_modules_dir, m->package, dest, sizeof(dest)) ||
            remove(dest) != 0) {
            send_error(s, 400, "Module is not installed locally");
            return;
        }
        buf_puts(&b, "{\"ok\":true,\"action\":\"removed\",\"id\":");
        json_string(&b, m->id);
        buf_puts(&b, ",\"installed\":false}");
        send_json(s, 200, &b);
        buf_free(&b);
        return;
    }

    if (olvi_module_is_builtin(m->id)) {
        send_error(s, 400, "This format is already built in");
        return;
    }
    if (!m->package || !*m->package) {
        send_error(s, 400, "This module is planned and has no package yet");
        return;
    }
    if (!path_join(g_packages_dir, m->package, src, sizeof(src)) ||
        !path_join(g_modules_dir, m->package, dest, sizeof(dest))) {
        send_error(s, 500, "Path too long");
        return;
    }
    olvi_mkdir(g_modules_dir);
    if (!file_exists(src)) {
        send_error(s, 404, "Package not found in this installation");
        return;
    }
    {
        OlviBuf pkg;
        memset(&pkg, 0, sizeof(pkg));
        if (!read_whole_file(src, &pkg, OLVI_MAX_STATIC) ||
            !write_whole_file(dest, pkg.data, pkg.len)) {
            buf_free(&pkg);
            send_error(s, 500, "Could not install module package");
            return;
        }
        buf_free(&pkg);
    }
    buf_puts(&b, "{\"ok\":true,\"action\":\"installed\",\"id\":");
    json_string(&b, m->id);
    buf_puts(&b, ",\"name\":"); json_string(&b, m->name);
    buf_puts(&b, ",\"path\":"); json_string(&b, dest);
    buf_puts(&b, ",\"installed\":true,\"note\":");
    json_string(&b, "Package saved locally. Enable the decoder at build time with the flag in the package descriptor.");
    buf_puts(&b, "}");
    send_json(s, 200, &b);
    buf_free(&b);
}

static void api_detect(olvi_socket s, const OlviBuf *req) {
    OlviReader r;
    OlviErrorInfo err;
    const OlviFormat *fmt;
    int conf = 0;
    OlviBuf b;
    olvi_error_clear(&err);
    memset(&b, 0, sizeof(b));
    if (!req->data || req->len == 0) { send_error(s, 400, "Empty file"); return; }
    if (olvi_reader_from_memory(&r, (const uint8_t *)req->data, req->len) != OLVI_OK) {
        send_error(s, 400, "Invalid input buffer");
        return;
    }
    fmt = olvi_detect(&g_ctx, &r, &conf, &err);
    if (!fmt) {
        buf_puts(&b, "{\"ok\":false,\"detected\":false,\"error\":");
        json_string(&b, olvi_error_message(&err));
        buf_puts(&b, "}");
        send_json(s, 200, &b);
    } else {
        buf_puts(&b, "{\"ok\":true,\"detected\":true,\"id\":");
        json_string(&b, fmt->id);
        buf_puts(&b, ",\"name\":"); json_string(&b, fmt->name);
        buf_printf(&b, ",\"confidence\":%d}", conf);
        send_json(s, 200, &b);
    }
    olvi_reader_free(&r);
    buf_free(&b);
}

static void api_info(olvi_socket s, const OlviBuf *req) {
    OlviReader r;
    OlviImage img;
    OlviErrorInfo err;
    const OlviFormat *fmt = NULL;
    OlviError ec;
    OlviBuf b;
    olvi_error_clear(&err);
    olvi_image_init(&img);
    memset(&b, 0, sizeof(b));
    if (!req->data || req->len == 0) { send_error(s, 400, "Empty file"); return; }
    if (olvi_reader_from_memory(&r, (const uint8_t *)req->data, req->len) != OLVI_OK) {
        send_error(s, 400, "Invalid input buffer");
        return;
    }
    ec = olvi_decode(&g_ctx, &r, &img, &fmt, NULL, &err);
    if (ec != OLVI_OK) {
        buf_puts(&b, "{\"ok\":false,\"error\":");
        json_string(&b, olvi_error_message(&err));
        buf_puts(&b, "}");
        send_json(s, 200, &b);
    } else {
        buf_puts(&b, "{\"ok\":true,\"id\":");
        json_string(&b, fmt ? fmt->id : "unknown");
        buf_puts(&b, ",\"name\":"); json_string(&b, fmt ? fmt->name : "Unknown");
        buf_printf(&b, ",\"width\":%lu,\"height\":%lu,\"bytes\":%lu,\"format\":",
                   (unsigned long)img.width, (unsigned long)img.height,
                   (unsigned long)img.pixels_size);
        json_string(&b, pixel_format_name(img.format));
        buf_puts(&b, "}");
        send_json(s, 200, &b);
    }
    olvi_image_free(&img);
    olvi_reader_free(&r);
    buf_free(&b);
}

static void api_export_or_preview(olvi_socket s, const OlviBuf *req, int download) {
    OlviReader r;
    OlviImage img;
    OlviErrorInfo err;
    const OlviFormat *fmt = NULL;
    OlviError ec;
    const OlviExporter *png;
    char dir[1024], tmp[1100];
    OlviBuf out;
    static unsigned long counter = 0;
    olvi_error_clear(&err);
    olvi_image_init(&img);
    memset(&out, 0, sizeof(out));
    if (!req->data || req->len == 0) { send_error(s, 400, "Empty file"); return; }
    if (!path_join(g_modules_dir, "exports", dir, sizeof(dir))) {
        send_error(s, 500, "Path too long");
        return;
    }
    olvi_mkdir(g_modules_dir);
    olvi_mkdir(dir);
    png = olvi_exporter_find("png");
    if (!png) { send_error(s, 500, "PNG exporter not compiled in"); return; }
    if (olvi_reader_from_memory(&r, (const uint8_t *)req->data, req->len) != OLVI_OK) {
        send_error(s, 400, "Invalid input buffer");
        return;
    }
    ec = olvi_decode(&g_ctx, &r, &img, &fmt, NULL, &err);
    if (ec != OLVI_OK) {
        buf_puts(&out, "{\"ok\":false,\"error\":");
        json_string(&out, olvi_error_message(&err));
        buf_puts(&out, "}");
        send_json(s, 200, &out);
        olvi_reader_free(&r);
        buf_free(&out);
        return;
    }
    counter++;
    {
        int wn = snprintf(tmp, sizeof(tmp), "%s/olvi-%lu.png", dir, counter);
        if (wn < 0 || (size_t)wn >= sizeof(tmp)) {
            send_error(s, 500, "Temporary path too long");
            goto export_done;
        }
    }
    ec = png->export_path(&img, tmp, &err);
    if (ec != OLVI_OK || !read_whole_file(tmp, &out, OLVI_MAX_STATIC)) {
        send_error(s, 500, "PNG export failed");
    } else {
        const char *disp = download
            ? "Content-Disposition: attachment; filename=\"olvi-export.png\"\r\n"
            : "Content-Disposition: inline; filename=\"olvi-preview.png\"\r\n";
        send_response(s, 200, "image/png", disp, out.data, out.len);
    }
    remove(tmp);
export_done:
    olvi_image_free(&img);
    olvi_reader_free(&r);
    buf_free(&out);
}

/* ------------------------------------------------------------------ */
/* Request handling                                                    */
/* ------------------------------------------------------------------ */

typedef struct OlviRequest {
    char method[16];
    char path[2048];
    char query[1024];
    OlviBuf body;
} OlviRequest;

static void handle_client(olvi_socket s) {
    OlviBuf raw;
    OlviRequest req;
    char *hend;
    size_t hlen = 0, clen = 0;
    char *p;

    memset(&raw, 0, sizeof(raw));
    memset(&req, 0, sizeof(req));

    for (;;) {
        char chunk[8192];
        int n = recv(s, chunk, sizeof(chunk), 0);
        if (n > 0) {
            if (!buf_append(&raw, chunk, (size_t)n)) {
                send_error(s, 500, "Out of memory");
                goto done;
            }
        }
        hend = raw.data ? strstr(raw.data, "\r\n\r\n") : NULL;
        if (hend) {
            hlen = (size_t)(hend + 4 - raw.data);
            p = raw.data;
            while (p < hend) {
                char *eol = strchr(p, '\r');
                size_t llen = eol ? (size_t)(eol - p) : (size_t)(hend - p);
                if (llen >= 15 && strncmp(p, "Content-Length:", 15) == 0) {
                    clen = strtoul(p + 15, NULL, 10);
                    break;
                }
                if (!eol) break;
                p = eol + 2;
            }
            if (clen > OLVI_MAX_REQUEST) {
                send_error(s, 400, "Request too large");
                goto done;
            }
            if (raw.len >= hlen + clen) break;
        }
        if (n <= 0 || raw.len > OLVI_MAX_REQUEST + 65536) {
            if (!hend) {
                send_error(s, 400, "Malformed request");
                goto done;
            }
            break;
        }
    }

    if (!raw.data || sscanf(raw.data, "%15s %2047s %*s", req.method, req.path) != 2) {
        send_error(s, 400, "Malformed request line");
        goto done;
    }
    {
        char *q = strchr(req.path, '?');
        if (q) {
            size_t n = strlen(q + 1);
            if (n >= sizeof(req.query)) n = sizeof(req.query) - 1;
            memcpy(req.query, q + 1, n);
            req.query[n] = '\0';
            *q = '\0';
        }
    }
    if (clen && raw.len >= hlen + clen) {
        buf_append(&req.body, raw.data + hlen, clen);
    }

    /* Static files */
    if (strcmp(req.method, "GET") == 0 &&
        (strcmp(req.path, "/") == 0 || strcmp(req.path, "/index.html") == 0 ||
         strcmp(req.path, "/style.css") == 0 || strcmp(req.path, "/app.js") == 0)) {
        char full[1024];
        const char *rel = strcmp(req.path, "/") == 0 ? "index.html" : req.path + 1;
        if (!path_join(g_ui_dir, rel, full, sizeof(full)) ||
            !read_whole_file(full, &raw, OLVI_MAX_STATIC)) {
            send_error(s, 404, "UI file not found");
        } else {
            send_response(s, 200, content_type(full), NULL, raw.data, raw.len);
        }
        goto done;
    }
    if (strcmp(req.method, "GET") == 0 && strncmp(req.path, "/assets/", 8) == 0) {
        char full[1024];
        const char *rel = req.path + 8;
        if (!safe_relative(rel) || !path_join(g_assets_dir, rel, full, sizeof(full)) ||
            !read_whole_file(full, &raw, OLVI_MAX_STATIC)) {
            send_error(s, 404, "Asset not found");
        } else {
            send_response(s, 200, content_type(full), NULL, raw.data, raw.len);
        }
        goto done;
    }

    /* JSON API */
    if (strcmp(req.path, "/api/status") == 0 && strcmp(req.method, "GET") == 0) {
        api_status(s);
    } else if (strcmp(req.path, "/api/formats") == 0 && strcmp(req.method, "GET") == 0) {
        api_formats(s);
    } else if (strcmp(req.path, "/api/modules") == 0 && strcmp(req.method, "GET") == 0) {
        api_modules(s);
    } else if (strcmp(req.path, "/api/module/install") == 0 && strcmp(req.method, "GET") == 0) {
        api_module_action(s, req.query, 1);
    } else if (strcmp(req.path, "/api/module/remove") == 0 && strcmp(req.method, "GET") == 0) {
        api_module_action(s, req.query, 0);
    } else if (strcmp(req.path, "/api/detect") == 0 && strcmp(req.method, "POST") == 0) {
        api_detect(s, &req.body);
    } else if (strcmp(req.path, "/api/info") == 0 && strcmp(req.method, "POST") == 0) {
        api_info(s, &req.body);
    } else if (strcmp(req.path, "/api/preview") == 0 && strcmp(req.method, "POST") == 0) {
        api_export_or_preview(s, &req.body, 0);
    } else if (strcmp(req.path, "/api/export") == 0 && strcmp(req.method, "POST") == 0) {
        api_export_or_preview(s, &req.body, 1);
    } else if (strncmp(req.path, "/api/", 5) == 0) {
        send_error(s, 404, "Unknown API endpoint");
    } else {
        send_error(s, 404, "Not found");
    }

done:
    buf_free(&req.body);
    buf_free(&raw);
}

int main(int argc, char **argv) {
    int port = 8787;
    olvi_socket serv, client;
    struct sockaddr_in addr;
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "olvi-service: WSAStartup failed\n");
        return 1;
    }
#endif
    if (argc > 1) port = atoi(argv[1]);
    if (port < 1 || port > 65535) port = 8787;
    if (getenv("OLVI_UI_DIR")) g_ui_dir = getenv("OLVI_UI_DIR");
    if (getenv("OLVI_ASSETS_DIR")) g_assets_dir = getenv("OLVI_ASSETS_DIR");
    if (getenv("OLVI_MODULES_DIR")) g_modules_dir = getenv("OLVI_MODULES_DIR");
    if (getenv("OLVI_PACKAGES_DIR")) g_packages_dir = getenv("OLVI_PACKAGES_DIR");

    olvi_context_init(&g_ctx);
    olvi_mkdir(g_modules_dir);

    serv = socket(AF_INET, SOCK_STREAM, 0);
    if (serv == OLVI_BAD_SOCKET) {
        fprintf(stderr, "olvi-service: socket failed\n");
        return 1;
    }
    {
        int yes = 1;
        setsockopt(serv, SOL_SOCKET, SO_REUSEADDR, (const char *)&yes, sizeof(yes));
    }
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((unsigned short)port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(serv, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        fprintf(stderr, "olvi-service: bind failed (port %d in use?)\n", port);
        olvi_socket_close(serv);
        return 1;
    }
    if (listen(serv, 16) != 0) {
        fprintf(stderr, "olvi-service: listen failed\n");
        olvi_socket_close(serv);
        return 1;
    }
    printf("OLVI optional UI: http://127.0.0.1:%d/\n", port);
    printf("Press Ctrl+C to stop.\n");
    fflush(stdout);

    for (;;) {
        client = accept(serv, NULL, NULL);
        if (client == OLVI_BAD_SOCKET) continue;
        handle_client(client);
        olvi_socket_close(client);
    }
    return 0;
}
