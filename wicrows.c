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

static int filter;
/* 組み込んだ順の絵の、行の頭も入れたバイト数。at が行の頭なら *head を立てる。 */
static DWORD woven_w, woven_h;
static DWORD woven_scan(DWORD w, DWORD h, DWORD at, int *head) {
    static const unsigned char passes[7][4] = {{0, 0, 8, 8}, {4, 0, 8, 8}, {0, 4, 4, 8}, {2, 0, 4, 4}, {0, 2, 2, 4}, {1, 0, 2, 2}, {0, 1, 1, 2}};
    DWORD i, total = 0;
    for (i = 0; i < 7; i++) {
        DWORD across = w > passes[i][0] ? (w - passes[i][0] + passes[i][2] - 1) / passes[i][2] : 0;
        DWORD down = h > passes[i][1] ? (h - passes[i][1] + passes[i][3] - 1) / passes[i][3] : 0;
        if (across != 0 && down != 0) {
            DWORD size = (across + 1) * down;
            if (at >= total && at < total + size && (at - total) % (across + 1) == 0) {
                *head = 1;
            }
            total += size;
        }
    }
    return total;
}

static int woven_head(DWORD at) {
    int head = 0;
    woven_scan(woven_w, woven_h, at, &head);
    return head;
}

static DWORD woven_size(DWORD w, DWORD h) {
    int head;
    woven_w = w;
    woven_h = h;
    return woven_scan(w, h, 0, &head);
}


static unsigned char plain[70000];
static void stream(DWORD count, DWORD how) {
    DWORD i, a = 1, b = 0;
    begin("IDAT");
    one(0x78);
    one(0x9c);
    one(how < 2);
    one(count);
    one(count >> 8);
    one(~count);
    one(~count >> 8);
    for (i = 0; i < count; i++) {
        one(plain[i]);
        a = (a + plain[i]) % 65521;
        b = (b + a) % 65521;
    }
    if (how == 2) {
        one(7);
    }
    if (how < 2) {
        four((b << 16 | a) ^ how);
    }
    end();
    begin("IEND");
    end();
}

static DWORD digest(DWORD w, DWORD h) {
    void *flow = NULL, *decoder = NULL, *frame = NULL;
    DWORD i, sum = 2166136261u;
    HRESULT hr;
    CALL1(wic, NEW_STREAM, &flow);
    CALL2(flow, STREAM_FROM_MEMORY, work, used);
    hr = CALL4(wic, DECODER_STREAM, flow, NULL, 0, &decoder);
    RELEASE(flow);
    if (hr != 0) {
        return (DWORD)hr;
    }
    CALL2(decoder, DECODER_FRAME, 0, &frame);
    hr = CALL4(frame, COPY_PIXELS, NULL, w, w * h, pixels);
    RELEASE(frame);
    RELEASE(decoder);
    if (hr != 0) {
        return (DWORD)hr;
    }
    for (i = 0; i < w * h; i++) {
        sum = (sum ^ pixels[i]) * 16777619u;
    }
    return sum;
}

void entry(void) {
    static const DWORD runs[][5] = {{17, 1000, 0, 3, 4200}, {17, 1000, 2, 3, 4200}, {17, 1000, 0, 3, 2100}, {17, 1000, 2, 3, 2100}, {17, 1000, 1, 3, 2100}, {17, 1000, 3, 3, 2100},
        {17, 1000, 4, 3, 2100}, {130, 70, 2, 3, 2100}, {130, 70, 4, 3, 2100}, {130, 70, 2, 0, 2400}, {17, 1000, 2, 0, 2400}, {17, 1000, 0, 0, 4200}, {17, 1000, 2, 0, 5400}, {130, 70, 0, 3, 2100}};
    DWORD i, j, x, total;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < sizeof runs / sizeof *runs; i++) {
        DWORD w = runs[i][0], h = runs[i][1];
        total = woven_size(w, h);
        for (j = 0; j < total + 9; j++) {
            plain[j] = woven_head(j) ? (unsigned char)runs[i][2] : (unsigned char)(1 + j * 7 % 250);
        }
        header(w, h, 8, 1);
        stream(runs[i][4], runs[i][3]);
        digest(w, h);
        put("run\r\n");
        for (j = 0; j < h; j++) {
            for (x = 0; x < w; x++) {
                put_byte(pixels[j * w + x]);
            }
            put("\r\n");
        }
    }
    ExitProcess(0);
}
