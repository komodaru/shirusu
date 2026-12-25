/* 小さい塊の途中で切れた GIF の画素の行の測定。 */
#include "wic.h"

static void *wic;
static unsigned char made[2000], shown[1024];
static DWORD len;

static void add(unsigned char b) { made[len++] = b; }
static unsigned char data[700];
static DWORD used, acc, have;
static void code(DWORD value) {
    acc |= value << have;
    have += 9;
    while (have >= 8) {
        data[used++] = (unsigned char)acc;
        acc >>= 8;
        have -= 8;
    }
}

static void build(DWORD w, DWORD h, int laced, DWORD block) {
    static const char head[] = "GIF89a";
    DWORD i, at;
    len = used = acc = have = 0;
    for (i = 0; i < 6; i++) add((unsigned char)head[i]);
    add((unsigned char)w); add(0); add((unsigned char)h); add(0);
    add(0x87); add(0); add(0);
    for (i = 0; i < 768; i++) add((unsigned char)(i / 3));
    add(0x2c); add(0); add(0); add(0); add(0); add((unsigned char)w); add(0); add((unsigned char)h); add(0);
    add(laced ? 0x40 : 0); add(8);
    code(256);
    for (i = 0; i < w * h; i++) code(i + 1);
    code(257);
    if (have) data[used++] = (unsigned char)acc;
    for (at = 0; at < used; at += block) {
        DWORD n = used - at < block ? used - at : block;
        add((unsigned char)n);
        for (i = 0; i < n; i++) add(data[at + i]);
    }
    add(0); add(0x3b);
}

static void run(DWORD w, DWORD h, int laced, DWORD block, DWORD cut, int bytewise) {
    void *stream, *decoder = NULL, *frame = NULL;
    HRESULT hr;
    DWORD y;
    put("image w="); put_hex(w); put(" h="); put_hex(h); put(" laced="); put_hex(laced); put(" block="); put_hex(block);
    put(" cut="); put_hex(cut); put(" rows="); put_hex(bytewise); put("\r\n");
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, made, cut);
    hr = CALL4(wic, DECODER_STREAM, stream, NULL, 0, &decoder);
    if (hr >= 0 && decoder != NULL) {
        hr = CALL2(decoder, DECODER_FRAME, 0, &frame);
        if (hr >= 0) {
            fill(shown, 0xcc, sizeof shown);
            if (bytewise) {
                for (y = 0; y < h; y++) {
                    int rect[4] = {0, (int)y, (int)w, 1};
                    hr = CALL4(frame, COPY_PIXELS, rect, w, w, shown + y * w);
                    if (hr < 0) show("  row", hr);
                }
            } else {
                hr = CALL4(frame, COPY_PIXELS, NULL, w, w * h, shown);
                show("  copy", hr);
            }
            for (y = 0; y < h; y++) bytes("  ", shown + y * w, w);
            RELEASE(frame);
        } else {
            show("  frame", hr);
        }
        RELEASE(decoder);
    } else {
        show("  open", hr);
    }
    RELEASE(stream);
}

void entry(void) {
    static const DWORD shapes[][3] = {{8, 8, 0}, {8, 8, 1}, {5, 12, 0}, {3, 20, 0}, {7, 16, 1}, {20, 5, 0}, {1, 40, 0}, {2, 30, 0}};
    DWORD s, k, b;
    static const DWORD blocks[] = {2, 3, 5, 7, 13, 20};
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (s = 0; s < 8; s++) {
        for (b = 0; b < 6; b++) {
            build(shapes[s][0], shapes[s][1], (int)shapes[s][2], blocks[b]);
            for (k = 1; 792 + k * (blocks[b] + 1) + 1 < len - 2; k++) {
                run(shapes[s][0], shapes[s][1], (int)shapes[s][2], blocks[b], 792 + k * (blocks[b] + 1) + 1, 0);
            }
        }
    }
    RELEASE(wic);
    ExitProcess(42);
}
