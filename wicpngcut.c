/*
 * 圧縮の誤りで失う PNG の行の測定: 圧縮しない区画だけの流れをゲストで組み、誤りの位置・行の幅・画素の塊の分け方ごとに、残った行の数を
 * 書く。大きさの上限も書く。
 */
#include "wicfile.h"

static unsigned char work[400000];
static unsigned char pixels[200000];
static DWORD used, at_length;

static void one(DWORD value) {
    work[used++] = (unsigned char)value;
}

static void four(DWORD value) {
    one(value >> 24);
    one(value >> 16);
    one(value >> 8);
    one(value);
}

static void begin(const char *name) {
    at_length = used;
    four(0);
    while (*name != 0) {
        one((unsigned char)*name++);
    }
}

static void end(void) {
    DWORD now = used;
    used = at_length;
    four(now - at_length - 8);
    used = now;
    four(0);
}

static void header(DWORD w, DWORD h, DWORD depth, DWORD laced) {
    static const unsigned char signature[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    DWORD i;
    used = 0;
    for (i = 0; i < 8; i++) {
        one(signature[i]);
    }
    begin("IHDR");
    four(w);
    four(h);
    one(depth);
    one(0);
    one(0);
    one(0);
    one(laced);
    end();
}

/* count バイトの流れの、破れ方。 */
#define SOUND 0
#define BAD_SUM 1
#define BAD_BLOCK 2
#define ENDS 3

/* 幅 w、高さ h の 1 画素 1 バイトの絵の流れを、block バイトずつの圧縮しない区画で、count バイトまで置く。split バイトで画素の塊を分ける。 */
static void stream(DWORD w, DWORD count, DWORD block, DWORD how, DWORD split) {
    DWORD i, a = 1, b = 0, left = 0, start;
    begin("IDAT");
    start = used;
    one(0x78);
    one(0x9c);
    for (i = 0; i < count; i++) {
        DWORD value = i % (w + 1) == 0 ? 0 : 0x5a;
        if (left == 0) {
            left = count - i < block ? count - i : block;
            one(how != BAD_BLOCK && how != ENDS && left == count - i);
            one(left);
            one(left >> 8);
            one(~left);
            one(~left >> 8);
        }
        one(value);
        left--;
        a = (a + value) % 65521;
        b = (b + a) % 65521;
    }
    if (how == BAD_BLOCK) {
        one(7);
    }
    if (how == BAD_SUM || how == SOUND) {
        four((b << 16 | a) ^ (how == BAD_SUM));
    }
    end();
    if (split != 0 && used - 4 - start > split) {
        /* 終わりの split バイトを、二つ目の塊に移す。 */
        DWORD size = used - 4 - start;
        unsigned char tail[64];
        for (i = 0; i < split; i++) {
            tail[i] = work[start + size - split + i];
        }
        used = start + size - split;
        end();
        begin("IDAT");
        for (i = 0; i < split; i++) {
            one(tail[i]);
        }
        end();
    }
    begin("IEND");
    end();
}

/* 残った行の数。中身が行ごとに揃っていなければ 0x80000000 を足す。 */
static DWORD kept(DWORD w, DWORD h) {
    void *flow = NULL, *decoder = NULL, *frame = NULL;
    DWORD y, x, rows = 0, mixed = 0, gone = 0;
    HRESULT hr;
    CALL1(wic, NEW_STREAM, &flow);
    CALL2(flow, STREAM_FROM_MEMORY, work, used);
    hr = CALL4(wic, DECODER_STREAM, flow, NULL, 0, &decoder);
    RELEASE(flow);
    if (hr != 0) {
        return (DWORD)hr;
    }
    CALL2(decoder, DECODER_FRAME, 0, &frame);
    fill(pixels, 0xcc, w * h);
    hr = CALL4(frame, COPY_PIXELS, NULL, w, w * h, pixels);
    RELEASE(frame);
    RELEASE(decoder);
    if (hr != 0) {
        return (DWORD)hr;
    }
    for (y = 0; y < h; y++) {
        DWORD full = 0;
        for (x = 0; x < w; x++) {
            full += pixels[y * w + x] == 0x5a;
        }
        if (full == w && !gone) {
            rows++;
        } else if (full != 0) {
            mixed = 0x80000000u;
            gone = 1;
        } else {
            gone = 1;
        }
    }
    return rows | mixed;
}

/* 値の並びを、変わったところだけ書く。 */
static DWORD last;
static int first;
static void step(DWORD at, DWORD value) {
    if (first || value != last) {
        put(" ");
        put_hex(at);
        put(":");
        put_hex(value);
    }
    last = value;
    first = 0;
}

static void begin_line(const char *name, DWORD a, DWORD b) {
    put(name);
    put(" ");
    put_hex(a);
    put(" ");
    put_hex(b);
    first = 1;
}

void entry(void) {
    static const DWORD widths[] = {1, 5, 15, 31, 100, 254, 255, 256, 257, 511, 600, 1023, 1024, 2000, 4095, 5000, 8191, 8192, 9000};
    static const DWORD sizes[][2] = {{999999, 1}, {1, 999999}, {1000000, 1}, {999999, 999999}, {65535, 65535}, {65536, 65536}, {32768, 65536}, {0x7fff, 0x1ffff}, {500000, 500000}};
    DWORD i, j, k;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    /* 誤りの位置ごとの、残った行。 */
    for (i = 0; i < sizeof widths / sizeof *widths; i++) {
        DWORD w = widths[i], h = 20000 / (w + 1) + 2;
        for (k = BAD_SUM; k <= ENDS; k++) {
            DWORD jump = w < 20 ? 257 : 509;
            begin_line("broken at", w, k);
            for (j = 1; j < h * (w + 1); j += jump) {
                header(w, h, 8, 0);
                stream(w, j, 65535, k, 0);
                step(j, kept(w, h));
            }
            for (j = h * (w + 1) > 5 ? h * (w + 1) - 5 : 1; j < h * (w + 1) + 5; j++) {
                header(w, h, 8, 0);
                stream(w, j, 65535, k, 0);
                step(j, kept(w, h));
            }
            put("\r\n");
        }
    }
    /* 小さい絵の、高さごと。 */
    for (i = 0; i < 8; i++) {
        begin_line("height", widths[i], 0);
        for (j = 1; j <= 1200 / (widths[i] + 1) + 3; j++) {
            header(widths[i], j, 8, 0);
            stream(widths[i], j * (widths[i] + 1), 65535, BAD_SUM, 0);
            step(j, kept(widths[i], j));
        }
        put("\r\n");
    }
    /* 1 バイトずつの誤りの位置。 */
    for (i = 0; i < 6; i++) {
        DWORD w = widths[i + 2];
        begin_line("each", w, 0);
        for (j = 1; j <= 1500; j++) {
            header(w, 1600 / (w + 1) + 1, 8, 0);
            stream(w, j, 65535, BAD_BLOCK, 0);
            step(j, kept(w, 1600 / (w + 1) + 1));
        }
        put("\r\n");
    }
    /* 終わりの塊に移すバイト数。 */
    for (i = 2; i < 12; i += 3) {
        DWORD w = widths[i];
        begin_line("split", w, 0);
        for (j = 0; j < 60; j++) {
            header(w, 10, 8, 0);
            stream(w, 10 * (w + 1), 65535, BAD_SUM, j);
            step(j, kept(w, 10));
        }
        put("\r\n");
    }
    /* 画素の塊の長さ: 一行 99 画素の絵を、区画の長さを変えて伸ばす。 */
    begin_line("length", 99, 0);
    for (j = 700; j <= 1400; j++) {
        DWORD size = 200 * 100, blocks = j;
        header(99, 200, 8, 0);
        stream(99, size, size / blocks, BAD_SUM, 0);
        step(used, kept(99, 200));
    }
    put("\r\n");
    begin_line("tall", 99, 0);
    for (j = 40; j <= 1900; j++) {
        header(99, j, 8, 0);
        stream(99, j * 100, 65535, BAD_SUM, 0);
        step(j, j - kept(99, j));
    }
    put("\r\n");
    for (i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        for (k = 1; k <= 8; k *= 8) {
            void *flow = NULL, *decoder = NULL;
            header(sizes[i][0], sizes[i][1], k, 0);
            stream(9, 10, 10, SOUND, 0);
            CALL1(wic, NEW_STREAM, &flow);
            CALL2(flow, STREAM_FROM_MEMORY, work, used);
            begin_line("size", sizes[i][0], sizes[i][1]);
            put(" ");
            put_hex((DWORD)CALL4(wic, DECODER_STREAM, flow, NULL, 0, &decoder));
            put("\r\n");
            if (decoder != NULL) {
                RELEASE(decoder);
            }
            RELEASE(flow);
        }
    }
    RELEASE(wic);
    ExitProcess(0);
}
