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

/* 絵の並びを番号の列にする。 */
static void order(const int *side, int n, char *text) {
    DWORD at = 6 + 16 * n, i;
    void *stream = NULL, *decoder = NULL;
    int k;
    for (i = 0; i < at; i++)
        buf[i] = 0;
    le(buf + 2, 1, 2);
    le(buf + 4, n, 2);
    for (k = 0; k < n; k++) {
        unsigned char *d = buf + 6 + 16 * k;
        DWORD len = dib(buf + at, side[k], side[k], 32, k);
        d[0] = d[1] = (unsigned char)side[k];
        le(d + 4, 1, 2);
        le(d + 6, 32, 2);
        le(d + 8, len, 4);
        le(d + 12, at, 4);
        at += len;
    }
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, buf, at);
    CALL4(wic, DECODER_STREAM, stream, NULL, 0, &decoder);
    RELEASE(stream);
    for (k = 0; k < n; k++) {
        void *frame = NULL;
        got[0] = 99;
        if (decoder != NULL)
            CALL2(decoder, DECODER_FRAME, k, &frame);
        if (frame != NULL) {
            CALL4(frame, COPY_PIXELS, NULL, 256, sizeof got, got);
            RELEASE(frame);
        }
        text[k] = (char)('0' + got[0]);
    }
    text[n] = 0;
    if (decoder != NULL)
        RELEASE(decoder);
}

void entry(void) {
    char text[8], row[4096];
    int m, y, x;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (m = 2; m <= 40; m++) {
        int n = 0;
        for (y = 2; y <= m; y++) {
            for (x = 1; x < y; x++) {
                int side[3] = {m, y, x};
                order(side, 3, text);
                row[n++] = text[0] == '0' && text[1] == '1' ? '>' : text[0] == '0' && text[1] == '2' ? '=' : text[0] == '1' ? 'y' : 'x';
            }
        }
        row[n] = 0;
        put(row);
        put("\n");
    }
    ExitProcess(42);
}
