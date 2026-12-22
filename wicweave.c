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
    static const DWORD edges[][2] = {{150, 61}, {41, 90}, {333, 33}, {2, 900}, {5000, 1}, {5000, 2}, {1111, 5}, {9, 2222}, {12, 7}, {900, 3}, {6, 1500}, {4, 1}};
    static const DWORD meters[] = {1, 1000, 2834, 3779, 3937, 5905, 7874, 12345, 23622, 99999, 123457, 16777217, 16777219, 33554435, 1000000007, 0x80000081u, 0xfffffffeu};
    DWORD i, j, k, f, last, total;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < sizeof edges / sizeof *edges; i++) {
        total = woven_size(edges[i][0], edges[i][1]);
        for (f = 1; f <= 4; f += 3) {
            for (j = 0; j < total + 9; j++) {
                plain[j] = woven_head(j) ? (unsigned char)f : (unsigned char)(1 + j * 7 % 250);
            }
            for (k = 0; k < 4; k += k == 1 ? 2 : 1) {
                put("weave ");
                put_hex(i);
                put(" ");
                put_hex(f);
                put(" ");
                put_hex(k);
                last = 0;
                for (j = 0; j < total + 4;) {
                    DWORD now;
                    header(edges[i][0], edges[i][1], 8, 1);
                    stream(j, k);
                    now = digest(edges[i][0], edges[i][1]);
                    if (now != last) {
                        put(" ");
                        put_hex(j);
                        put(":");
                        put_hex(now);
                    }
                    last = now;
                    j += (j & 2047) >= 2044 || (j & 2047) < 3 || j + 6 > total ? 1 : ((j & 2047) < 2020 && total > 500 ? 23 : 1);
                }
                put("\r\n");
            }
        }
    }
    for (i = 0; i < sizeof meters / sizeof *meters; i++) {
        void *flow = NULL, *decoder = NULL, *frame = NULL;
        DWORD both[4];
        header(1, 1, 8, 0);
        begin("pHYs");
        four(meters[i]);
        four(meters[i] * 3);
        one(1);
        end();
        plain[0] = plain[1] = 0;
        stream(2, 0);
        CALL1(wic, NEW_STREAM, &flow);
        CALL2(flow, STREAM_FROM_MEMORY, work, used);
        CALL4(wic, DECODER_STREAM, flow, NULL, 0, &decoder);
        CALL2(decoder, DECODER_FRAME, 0, &frame);
        CALL2(frame, GET_RESOLUTION, both, both + 2);
        put("meters ");
        put_hex(meters[i]);
        for (j = 0; j < 4; j++) {
            put(" ");
            put_hex(both[j ^ 1]);
        }
        put("\r\n");
    }
    ExitProcess(0);
}
