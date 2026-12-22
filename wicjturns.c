#include "wicfile.h"
#include "wicjpeg.h"
static unsigned char pixels[65536];
static void copy(const char *name, void *frame, int x, int y, int w, int h, DWORD bits) {
    WICRECT r; DWORD hash = 2166136261u, i, row = ((DWORD)w * bits + 7) / 8; HRESULT hr;
    r.x = x; r.y = y; r.w = w; r.h = h;
    if (row * h > sizeof pixels) return;
    fill(pixels, 0xcc, row * h);
    hr = CALL4(frame, COPY_PIXELS, &r, row, row * h, pixels);
    for (i = 0; i < row * h; i++) hash = (hash ^ pixels[i]) * 16777619u;
    put(name); put(" "); put_hex(x); put(","); put_hex(y); put(","); put_hex(w); put(","); put_hex(h); put(" "); put_hex(hr); put(" "); put_hex(hash); put("\r\n");
}
void entry(void) {
    DWORD i, at = 0;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < 80; i++) {
        void *decoder, *frame = NULL; DWORD w, h, bits, y, k;
        put(files[i].name); put("\r\n");
        decoder = decoder_of(small + at, files[i].size);
        if (placed(decoder) == 1) {
            CALL2(decoder, DECODER_FRAME, 0, &frame);
            outline(frame, &w, &h, &bits);
            RELEASE(frame); RELEASE(decoder);
            for (y = 1; y < h; y++) for (k = 0; k < 6; k++) {
                void *stream = NULL; int tall;
                if (k > 0 && k < 5 && y <= k) continue;
                CALL1(wic, NEW_STREAM, &stream); CALL2(stream, STREAM_FROM_MEMORY, small + at, files[i].size);
                CALL4(wic, DECODER_STREAM, stream, NULL, 0, &decoder); RELEASE(stream);
                CALL2(decoder, DECODER_FRAME, 0, &frame);
                /* 0..4: k 行目を写し、y 行目から 1 行、次の 5 行。5: 終わりの行を写し、戻る。 */
                put("new\r\n");
                copy("a", frame, 0, k == 5 ? h - 1 : k, w, 1, bits);
                tall = h - y > 5 ? 5 : h - y;
                copy("b", frame, 0, y, w, tall, bits);
                if (y + tall + 2 < h) copy("c", frame, 0, y + tall + 2, w, 1, bits);
                RELEASE(frame); RELEASE(decoder);
            }
        }
        at += files[i].size;
    }
    ExitProcess(42);
}
