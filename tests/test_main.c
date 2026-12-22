#include "olvi/olvi.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int g_fail = 0;
static int g_pass = 0;

#define T_ASSERT(msg, cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); \
        g_fail++; \
    } else { g_pass++; } \
} while(0)

#define T_EQ_INT(msg, got, want) do { long long _g=(long long)(got), _w=(long long)(want); \
    if (_g != _w) { fprintf(stderr, "FAIL: %s: got %lld want %lld (%s:%d)\n", msg, _g, _w, __FILE__, __LINE__); g_fail++; } \
    else { g_pass++; } } while(0)

static void test_error_strings(void) {
    T_ASSERT("ok string", strcmp(olvi_error_string(OLVI_OK), "ok") == 0);
    T_ASSERT("unknown format string", strstr(olvi_error_string(OLVI_ERR_UNKNOWN_FORMAT), "unknown") != NULL);
}

static void test_limits(void) {
    OlviLimits l = olvi_limits_default();
    T_ASSERT("default limits sane", l.max_width > 0 && l.max_height > 0);
    T_ASSERT("small image ok", olvi_limits_check_image(&l, 10, 10, 4) == 0);
    T_ASSERT("zero width bad", olvi_limits_check_image(&l, 0, 10, 4) != 0);
    T_ASSERT("huge dims bad", olvi_limits_check_image(&l, 0xffffffffu, 2, 4) != 0);
}

static void test_io_readers(void) {
    uint8_t buf[8] = {1,2,3,4,5,6,7,8};
    OlviReader r;
    uint8_t b=0; uint16_t u16=0; uint32_t u32=0;
    OlviError e;
    e = olvi_reader_from_memory(&r, buf, sizeof(buf));
    T_EQ_INT("mem reader ok", e, OLVI_OK);
    e = olvi_reader_read_u8(&r, &b); T_EQ_INT("read u8 ok", e, OLVI_OK); T_EQ_INT("u8 val", b, 1);
    e = olvi_reader_read_u16le(&r, &u16); T_EQ_INT("read u16le ok", e, OLVI_OK); T_EQ_INT("u16le", u16, 0x0302);
    e = olvi_reader_read_u16be(&r, &u16); T_EQ_INT("read u16be ok", e, OLVI_OK); T_EQ_INT("u16be", u16, 0x0405);
    /* pos is now 5; remaining 3 bytes, so u32 read must fail safely */
    e = olvi_reader_read_u32le(&r, &u32); T_EQ_INT("u32 truncated", e, OLVI_ERR_TRUNCATED);
}

static void test_io_truncation(void) {
    uint8_t buf[2] = {1,2};
    OlviReader r; uint32_t u32=0; OlviError e;
    e = olvi_reader_from_memory(&r, buf, sizeof(buf));
    T_EQ_INT("mem reader ok", e, OLVI_OK);
    e = olvi_reader_read_u32le(&r, &u32);
    T_EQ_INT("truncated", e, OLVI_ERR_TRUNCATED);
}

static void test_image_alloc(void) {
    OlviImage img; OlviError e; OlviLimits l = olvi_limits_default();
    olvi_image_init(&img);
    e = olvi_image_alloc(&img, 2, 3, OLVI_PIX_RGBA8, &l);
    T_EQ_INT("alloc ok", e, OLVI_OK);
    T_EQ_INT("width", img.width, 2);
    T_EQ_INT("height", img.height, 3);
    T_EQ_INT("size", (long long)img.pixels_size, 24);
    olvi_image_free(&img);
    T_ASSERT("freed", img.pixels == NULL);
}

static void test_png_export(void) {
    /* build a tiny 2x2 RGBA image and export it */
    OlviImage img; OlviError e; OlviLimits l = olvi_limits_default();
    OlviErrorInfo err; FILE *fp; unsigned char sig[8];
    const OlviExporter *exp;
    olvi_error_clear(&err);
    olvi_image_init(&img);
    e = olvi_image_alloc(&img, 2, 2, OLVI_PIX_RGBA8, &l);
    T_EQ_INT("alloc", e, OLVI_OK);
    /* red, green, blue, white */
    img.pixels[0]=255; img.pixels[1]=0; img.pixels[2]=0; img.pixels[3]=255;
    img.pixels[4]=0; img.pixels[5]=255; img.pixels[6]=0; img.pixels[7]=255;
    img.pixels[8]=0; img.pixels[9]=0; img.pixels[10]=255; img.pixels[11]=255;
    img.pixels[12]=255; img.pixels[13]=255; img.pixels[14]=255; img.pixels[15]=255;
    exp = olvi_exporter_find("png");
    T_ASSERT("png exporter exists", exp != NULL);
    if (exp) {
        e = exp->export_path(&img, "build/test_out.png", &err);
        T_EQ_INT("png export ok", e, OLVI_OK);
        fp = fopen("build/test_out.png", "rb");
        T_ASSERT("png file opened", fp != NULL);
        if (fp) {
            size_t n = fread(sig, 1, 8, fp);
            fclose(fp);
            T_EQ_INT("png sig bytes", (long long)n, 8);
            T_ASSERT("png signature", sig[0]==137 && sig[1]=='P' && sig[2]=='N' && sig[3]=='G');
        }
    }
    olvi_image_free(&img);
}

/* Build a minimal valid PCX (8-bit, 2x2, grayscale, no VGA palette) in memory. */
static void build_min_pcx_8bit(uint8_t *buf, size_t *out_size) {
    /* 128-byte header */
    memset(buf, 0, 128);
    buf[0] = 10; /* manufacturer */
    buf[1] = 5;  /* version */
    buf[2] = 1;  /* encoding RLE */
    buf[3] = 8;  /* bits per plane */
    /* xmin,ymin,xmax,ymax = 0,0,1,1 */
    buf[4]=0; buf[5]=0; buf[6]=0; buf[7]=0; buf[8]=1; buf[9]=0; buf[10]=1; buf[11]=0;
    /* hdpi/vdpi */
    buf[12]=1; buf[13]=0; buf[14]=1; buf[15]=0;
    buf[65] = 1; /* nplanes */
    buf[66] = 2; buf[67] = 0; /* bytes_per_line = 2 */
    buf[68] = 1; buf[69] = 0; /* palette info */
    /* pixel data: 2 rows * 2 bytes. Values < 0xC0 are literals;
     * 0xFF would be an RLE marker, so encode it as RLE run of 1: 0xC1 0xFF. */
    /* row 0: 0x00, 0xFF (encoded as C1 FF)  row 1: 0x80, 0x40 */
    buf[128] = 0x00; buf[129] = 0xC1; buf[130] = 0xFF; buf[131] = 0x80; buf[132] = 0x40;
    *out_size = 133;
}

static void test_pcx_decode_minimal(void) {
    uint8_t buf[256]; size_t sz = 0;
    OlviReader r; OlviContext ctx; OlviImage img; OlviErrorInfo err; OlviError e;
    const OlviFormat *fmt = NULL;
    build_min_pcx_8bit(buf, &sz);
    olvi_context_init(&ctx);
    olvi_error_clear(&err);
    olvi_image_init(&img);
    e = olvi_reader_from_memory(&r, buf, sz);
    T_EQ_INT("reader", e, OLVI_OK);
    e = olvi_decode(&ctx, &r, &img, &fmt, NULL, &err);
    T_EQ_INT("pcx decode ok", e, OLVI_OK);
    if (e == OLVI_OK) {
        T_ASSERT("format is pcx", fmt && strcmp(fmt->id, "pcx") == 0);
        T_EQ_INT("width", img.width, 2);
        T_EQ_INT("height", img.height, 2);
        T_EQ_INT("format rgba", img.format, OLVI_PIX_RGBA8);
        /* pixel (0,0) = 0x00 gray */
        T_EQ_INT("p00 r", img.pixels[0], 0);
        T_EQ_INT("p00 a", img.pixels[3], 255);
        /* pixel (1,0) = 0xFF gray */
        T_EQ_INT("p10 r", img.pixels[4], 255);
        /* pixel (0,1) = 0x80 */
        T_EQ_INT("p01 r", img.pixels[8], 0x80);
    } else {
        fprintf(stderr, "  detail: %s\n", olvi_error_message(&err));
    }
    olvi_image_free(&img);
}

static void test_pcx_reject_bad(void) {
    uint8_t buf[256]; size_t sz = 0;
    OlviReader r; OlviContext ctx; OlviImage img; OlviErrorInfo err; OlviError e;
    build_min_pcx_8bit(buf, &sz);
    buf[0] = 0x00; /* bad manufacturer */
    olvi_context_init(&ctx);
    olvi_error_clear(&err);
    olvi_image_init(&img);
    e = olvi_reader_from_memory(&r, buf, sz);
    (void)e;
    e = olvi_decode(&ctx, &r, &img, NULL, NULL, &err);
    T_ASSERT("bad pcx rejected", e != OLVI_OK);
    olvi_image_free(&img);
}

static void test_pcx_truncated(void) {
    uint8_t buf[256]; size_t sz = 0;
    OlviReader r; OlviContext ctx; OlviImage img; OlviErrorInfo err; OlviError e;
    build_min_pcx_8bit(buf, &sz);
    olvi_context_init(&ctx);
    olvi_error_clear(&err);
    olvi_image_init(&img);
    e = olvi_reader_from_memory(&r, buf, 130); /* truncated pixel data */
    (void)e;
    e = olvi_decode(&ctx, &r, &img, NULL, NULL, &err);
    T_ASSERT("truncated pcx rejected", e == OLVI_ERR_TRUNCATED || e == OLVI_ERR_BAD_DATA);
    olvi_image_free(&img);
}

static void make_tga24(uint8_t *buf) {
    memset(buf, 0, 30);
    buf[2]=2; buf[12]=2; buf[14]=2; buf[16]=24; buf[17]=0x20;
    buf[18]=0; buf[19]=0; buf[20]=255;  /* red */
    buf[21]=0; buf[22]=255; buf[23]=0;  /* green */
    buf[24]=255; buf[25]=0; buf[26]=0;  /* blue */
    buf[27]=255; buf[28]=255; buf[29]=255; /* white */
}

static void test_tga_decode_minimal(void) {
    uint8_t tga[30];
    OlviReader r; OlviImage img; OlviErrorInfo err; OlviError e; OlviLimits lim;
    const OlviFormat *fmt = olvi_format_find("tga");
    T_ASSERT("tga format registered", fmt != NULL);
    if (!fmt) return;
    make_tga24(tga);
    lim = olvi_limits_default();
    olvi_error_clear(&err);
    olvi_image_init(&img);
    e = olvi_reader_from_memory(&r, tga, sizeof(tga));
    T_EQ_INT("mem reader", e, OLVI_OK);
    e = fmt->decode(&r, &img, &lim, &err);
    T_EQ_INT("tga decode ok", e, OLVI_OK);
    T_EQ_INT("w", img.width, 2);
    T_EQ_INT("h", img.height, 2);
    T_EQ_INT("red r", img.pixels[0], 255);
    T_EQ_INT("green g", img.pixels[5], 255);
    T_EQ_INT("blue b", img.pixels[10], 255);
    olvi_image_free(&img);
}

static void test_tga_reject_bad(void) {
    uint8_t tga[30]; OlviReader r; OlviImage img; OlviErrorInfo err; OlviError e; OlviLimits lim;
    const OlviFormat *fmt = olvi_format_find("tga");
    if (!fmt) return;
    make_tga24(tga); tga[2] = 99;
    lim = olvi_limits_default(); olvi_error_clear(&err); olvi_image_init(&img);
    olvi_reader_from_memory(&r, tga, sizeof(tga));
    e = fmt->decode(&r, &img, &lim, &err);
    T_ASSERT("bad tga rejected", e != OLVI_OK);
    olvi_image_free(&img);
}

static void make_ilbm2(uint8_t *buf, size_t *out_size) {
    /* minimal FORM ILBM 2x2 2-plane */
    static const uint8_t d[] = {
        'F','O','R','M', 0,0,0,68,
        'I','L','B','M',
        'B','M','H','D', 0,0,0,20,
        0,2, 0,2, 0,0, 0,0, 2,0,0,0, 0,0, 1,1, 0,2, 0,2,
        'C','M','A','P', 0,0,0,12,
        255,0,0, 0,255,0, 0,0,255, 255,255,255,
        'B','O','D','Y', 0,0,0,8,
        0x40,0x00, 0x00,0x00, 0x40,0x00, 0xC0,0x00
    };
    memcpy(buf, d, sizeof(d));
    *out_size = sizeof(d);
}

static void test_ilbm_decode_minimal(void) {
    uint8_t ilbm[128]; size_t sz=0; OlviReader r; OlviImage img; OlviErrorInfo err; OlviError e; OlviLimits lim;
    const OlviFormat *fmt = olvi_format_find("ilbm");
    T_ASSERT("ilbm format registered", fmt != NULL);
    if (!fmt) return;
    make_ilbm2(ilbm, &sz);
    lim = olvi_limits_default(); olvi_error_clear(&err); olvi_image_init(&img);
    e = olvi_reader_from_memory(&r, ilbm, sz); T_EQ_INT("mem reader", e, OLVI_OK);
    e = fmt->decode(&r, &img, &lim, &err);
    T_EQ_INT("ilbm decode ok", e, OLVI_OK);
    T_EQ_INT("w", img.width, 2);
    T_EQ_INT("h", img.height, 2);
    T_EQ_INT("red", img.pixels[0], 255);
    T_EQ_INT("green", img.pixels[5], 255);
    T_EQ_INT("blue", img.pixels[10], 255);
    T_EQ_INT("white", img.pixels[12], 255);
    olvi_image_free(&img);
}

static void test_ilbm_reject_bad(void) {
    uint8_t ilbm[128]; size_t sz=0; OlviReader r; OlviImage img; OlviErrorInfo err; OlviError e; OlviLimits lim;
    const OlviFormat *fmt = olvi_format_find("ilbm");
    if (!fmt) return;
    make_ilbm2(ilbm, &sz);
    ilbm[8] = 'X'; /* break form type */
    lim = olvi_limits_default(); olvi_error_clear(&err); olvi_image_init(&img);
    olvi_reader_from_memory(&r, ilbm, sz);
    e = fmt->decode(&r, &img, &lim, &err);
    T_ASSERT("bad ilbm rejected", e != OLVI_OK);
    olvi_image_free(&img);
}

static size_t make_macpaint_white(uint8_t *buf, size_t cap) {
    size_t pos = 0;
    uint32_t remaining = 72u * 720u;
    memset(buf, 0, cap);
    buf[3] = 2; /* version */
    pos = 512;
    while (remaining > 0) {
        uint32_t n = remaining >= 128 ? 128 : remaining;
        buf[pos++] = (uint8_t)((256u - (n - 1u)) & 0xff);
        buf[pos++] = 0x00;
        remaining -= n;
    }
    return pos;
}

static void test_macpaint_decode_minimal(void) {
    uint8_t mp[2000];
    size_t sz;
    OlviReader r; OlviImage img; OlviErrorInfo err; OlviError e; OlviLimits lim;
    const OlviFormat *fmt = olvi_format_find("macpaint");
    T_ASSERT("macpaint format registered", fmt != NULL);
    if (!fmt) return;
    sz = make_macpaint_white(mp, sizeof(mp));
    lim = olvi_limits_default(); olvi_error_clear(&err); olvi_image_init(&img);
    e = olvi_reader_from_memory(&r, mp, sz); T_EQ_INT("mem reader", e, OLVI_OK);
    e = fmt->decode(&r, &img, &lim, &err);
    T_EQ_INT("macpaint decode ok", e, OLVI_OK);
    T_EQ_INT("w", img.width, 576);
    T_EQ_INT("h", img.height, 720);
    T_EQ_INT("white pixel", img.pixels[0], 255);
    olvi_image_free(&img);
}

static void test_macpaint_reject_bad(void) {
    uint8_t mp[600];
    OlviReader r; OlviImage img; OlviErrorInfo err; OlviError e; OlviLimits lim;
    const OlviFormat *fmt = olvi_format_find("macpaint");
    if (!fmt) return;
    memset(mp, 0, sizeof(mp));
    mp[3] = 2;
    lim = olvi_limits_default(); olvi_error_clear(&err); olvi_image_init(&img);
    olvi_reader_from_memory(&r, mp, sizeof(mp));
    e = fmt->decode(&r, &img, &lim, &err);
    T_ASSERT("truncated macpaint rejected", e != OLVI_OK);
    olvi_image_free(&img);
}

static void make_pict_v2(uint8_t *buf, size_t *out_size) {
    memset(buf, 0, 530);
    /* picSize=0 */
    buf[512] = 0; buf[513] = 0;
    /* frame top,left,bottom,right = 0,0,10,10 */
    buf[514]=0; buf[515]=0; buf[516]=0; buf[517]=0; buf[518]=0; buf[519]=10; buf[520]=0; buf[521]=10;
    /* VersionOp 0x0011, version opcode 0x02FF, version 2 */
    buf[522]=0x00; buf[523]=0x11; buf[524]=0x02; buf[525]=0xFF; buf[526]=0x00; buf[527]=0x02;
    *out_size = 528;
}

static void test_pict_detect_stub(void) {
    uint8_t p[530]; size_t sz=0; OlviReader r; OlviImage img; OlviErrorInfo err; OlviError e; OlviLimits lim; int conf=0;
    const OlviFormat *fmt = olvi_format_find("pict");
    T_ASSERT("pict format registered", fmt != NULL);
    if (!fmt) return;
    make_pict_v2(p, &sz);
    lim = olvi_limits_default(); olvi_error_clear(&err); olvi_image_init(&img);
    e = olvi_reader_from_memory(&r, p, sz); T_EQ_INT("mem reader", e, OLVI_OK);
    e = fmt->probe(&r, &conf, &err);
    T_EQ_INT("pict probe ok", e, OLVI_OK);
    T_ASSERT("pict confidence", conf >= 60);
    r.pos = 0;
    e = fmt->decode(&r, &img, &lim, &err);
    T_EQ_INT("pict decode deferred", e, OLVI_ERR_UNSUPPORTED);
    T_ASSERT("pict message", err.message[0] != '\0');
    olvi_image_free(&img);
}

static void test_catalog(void) {
    const OlviModuleInfo *m;
    T_ASSERT("catalog has entries", olvi_module_count() >= 5);
    T_ASSERT("find tga", (m = olvi_module_find("tga")) != NULL);
    if (m) {
        T_ASSERT("tga has package", m->package != NULL);
        /* built-in status depends on compile flags; in this build TGA is enabled */
        T_ASSERT("tga builtin in this build", olvi_module_is_builtin("tga") == 1);
    }
    T_ASSERT("find pcx", (m = olvi_module_find("pcx")) != NULL);
    if (m) T_ASSERT("pcx builtin", olvi_module_is_builtin("pcx") == 1);
    T_ASSERT("find pict", (m = olvi_module_find("pict")) != NULL);
    if (m) {
        T_ASSERT("pict has package", m->package != NULL);
        T_ASSERT("pict builtin in this build", olvi_module_is_builtin("pict") == 1);
    }
    T_ASSERT("unknown module", olvi_module_find("nope") == NULL);
    T_ASSERT("status name", strcmp(olvi_module_status_name(OLVI_MODULE_BUILTIN), "built-in") == 0);
}

int main(void) {
    /* ensure build dir exists for png test */
    /* (make creates build/; when running directly it may exist) */
    test_error_strings();
    test_limits();
    test_io_readers();
    test_io_truncation();
    test_image_alloc();
    test_png_export();
    test_pcx_decode_minimal();
    test_pcx_reject_bad();
    test_pcx_truncated();
    test_tga_decode_minimal();
    test_tga_reject_bad();
    test_ilbm_decode_minimal();
    test_ilbm_reject_bad();
    test_macpaint_decode_minimal();
    test_macpaint_reject_bad();
    test_pict_detect_stub();
    test_catalog();

    printf("olvi tests: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
