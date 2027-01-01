/* アイコンの二枚の絵の並び: 色の深さと PNG。 */
#include "wicmeta.h"

static unsigned char buf[1 << 16];
static unsigned char got[1 << 16];

static void le(unsigned char *p, DWORD v, int n) {
    int i;
    for (i = 0; i < n; i++)
        p[i] = (unsigned char)(v >> (8 * i));
}

static void be(unsigned char *p, DWORD v) {
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

static DWORD crc(const unsigned char *p, DWORD n) {
    DWORD c = 0xffffffff, i;
    int k;
    for (i = 0; i < n; i++) {
        c ^= p[i];
        for (k = 0; k < 8; k++)
            c = c & 1 ? 0xedb88320 ^ (c >> 1) : c >> 1;
    }
    return c ^ 0xffffffff;
}

static unsigned char *chunk(unsigned char *p, const char *type, DWORD n) {
    DWORD i;
    be(p, n);
    for (i = 0; i < 4; i++)
        p[4 + i] = (unsigned char)type[i];
    be(p + 8 + n, crc(p + 4, n + 4));
    return p + 12 + n;
}

static DWORD png(unsigned char *out, int w, int h, int type, int index) {
    static unsigned char raw[1 << 14];
    static const unsigned char sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    unsigned char *p = out, *d;
    int px = type == 6 ? 4 : 2, x, y;
    DWORD n = 0, a = 1, b = 0, i;
    for (i = 0; i < 8; i++)
        *p++ = sig[i];
    d = p + 8;
    be(d, w);
    be(d + 4, h);
    d[8] = 8;
    d[9] = (unsigned char)type;
    d[10] = d[11] = d[12] = 0;
    p = chunk(p, "IHDR", 13);
    for (y = 0; y < h; y++) {
        raw[n++] = 0;
        for (x = 0; x < w; x++) {
            if (type == 6) {
                raw[n++] = 0;
                raw[n++] = 0;
                raw[n++] = (unsigned char)index;
                raw[n++] = 255;
            } else {
                raw[n++] = (unsigned char)index;
                raw[n++] = 255;
            }
        }
    }
    (void)px;
    for (i = 0; i < n; i++) {
        a = (a + raw[i]) % 65521;
        b = (b + a) % 65521;
    }
    d = p + 8;
    d[0] = 0x78;
    d[1] = 0x01;
    d[2] = 1;
    le(d + 3, n, 2);
    le(d + 5, ~n, 2);
    for (i = 0; i < n; i++)
        d[7 + i] = raw[i];
    be(d + 7 + n, b << 16 | a);
    p = chunk(p, "IDAT", n + 11);
    p = chunk(p, "IEND", 0);
    return (DWORD)(p - out);
}

static DWORD dib(unsigned char *b, int w, int h, int bpp, int index) {
    DWORD pal = bpp <= 8 ? 4u << bpp : 0, row = (DWORD)(w * bpp + 31) / 32 * 4, k;
    DWORD size = 40 + pal + row * h + (DWORD)(w + 31) / 32 * 4 * h;
    int x, y;
    for (k = 0; k < size; k++)
        b[k] = 0;
    le(b, 40, 4);
    le(b + 4, w, 4);
    le(b + 8, 2 * h, 4);
    le(b + 12, 1, 2);
    le(b + 14, bpp, 2);
    if (pal)
        b[40] = (unsigned char)index;
    for (y = 0; y < h; y++) {
        unsigned char *r = b + 40 + pal + row * y;
        for (x = 0; x < w; x++) {
            if (bpp == 16)
                le(r + 2 * x, index, 2);
            else if (bpp == 24)
                r[3 * x] = (unsigned char)index;
            else if (bpp == 32) {
                r[4 * x] = (unsigned char)index;
                r[4 * x + 3] = 255;
            }
        }
    }
    return size;
}

struct item {
    int w, h, kind; /* 1-32: DIB の深さ、106: RGBA の PNG、104: 灰と透明の PNG */
};

static char pair(struct item x, struct item y) {
    struct item s[2] = {x, y};
    DWORD at = 38, i;
    void *stream = NULL, *decoder = NULL, *frame = NULL;
    for (i = 0; i < 38; i++)
        buf[i] = 0;
    le(buf + 2, 1, 2);
    le(buf + 4, 2, 2);
    for (i = 0; i < 2; i++) {
        unsigned char *d = buf + 6 + 16 * i;
        DWORD n = s[i].kind > 100 ? png(buf + at, s[i].w, s[i].h, s[i].kind - 100, i) : dib(buf + at, s[i].w, s[i].h, s[i].kind, i);
        d[0] = (unsigned char)s[i].w;
        d[1] = (unsigned char)s[i].h;
        le(d + 4, 1, 2);
        le(d + 6, s[i].kind > 100 ? 32 : s[i].kind, 2);
        le(d + 8, n, 4);
        le(d + 12, at, 4);
        at += n;
    }
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, buf, at);
    CALL4(wic, DECODER_STREAM, stream, NULL, 0, &decoder);
    RELEASE(stream);
    if (decoder == NULL)
        return '!';
    CALL2(decoder, DECODER_FRAME, 0, &frame);
    got[0] = 99;
    if (frame != NULL) {
        CALL4(frame, COPY_PIXELS, NULL, 256, sizeof got, got);
        RELEASE(frame);
    }
    RELEASE(decoder);
    return got[0] == 0 ? '0' : got[0] == 99 ? '?' : '1';
}

static const int cases[][4] = {{8, 8, 12, 12}, {1, 1, 12, 12}, {24, 24, 12, 12}, {24, 32, 12, 12}, {32, 24, 12, 12}, {8, 32, 4, 4}, {32, 8, 12, 12}, {16, 32, 8, 8}, {24, 32, 30, 30}, {4, 8, 30, 30}, {106, 106, 12, 12}, {32, 106, 12, 12}, {106, 32, 12, 12}};

void entry(void) {
    char row[61];
    int k, i, j;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (k = 0; k < (int)(sizeof cases / sizeof *cases); k++) {
        struct item b = {cases[k][2], cases[k][3], cases[k][1]};
        put("case\n");
        for (i = 1; i <= 60; i++) {
            for (j = 1; j <= 60; j++) {
                struct item a = {i, j, cases[k][0]};
                char first = pair(a, b), second = pair(b, a);
                row[j - 1] = first == '0' ? '>' : second == '0' ? '<' : '=';
            }
            row[60] = 0;
            put(row);
            put("\n");
        }
    }
    ExitProcess(42);
}
