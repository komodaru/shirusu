#include "wicfile.h"
#include "wicjpeg.h"
static const GUID IID_TRANSFORM = {0x3b16811b, 0x6a43, 0x4ec9, {0xb7, 0x13, 0x3d, 0x5a, 0x0c, 0x13, 0xb9, 0x40}};
static unsigned char pixels[65536];
typedef HRESULT (WINAPI *COPY8)(void *, const void *, UINT, UINT, GUID *, UINT, UINT, UINT, void *);
static void digest(const char *name, HRESULT hr, DWORD size) {
    DWORD hash = 2166136261u, i;
    put(name); put_hex((DWORD)hr); put(" ");
    for (i = 0; i < size; i++) hash = (hash ^ pixels[i]) * 16777619u;
    put_hex(hash); put(" "); bytes("", pixels, size > 24 ? 24 : size);
}
void entry(void) {
    DWORD i, at = 0;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < 80; i++) {
        void *decoder, *frame = NULL, *t = NULL, *s;
        DWORD w, h, bits, n, m, lastw = 0, lasth = 0;
        GUID f;
        put(files[i].name); put("\r\n");
        decoder = decoder_of(small + at, files[i].size);
        at += files[i].size;
        if (placed(decoder) != 1) continue;
        CALL2(decoder, DECODER_FRAME, 0, &frame);
        outline(frame, &w, &h, &bits);
        CALL1(frame, GET_FORMAT, &f);
        if (QUERY(frame, &IID_TRANSFORM, &t) == 0) {
            for (n = 1; n <= w + 1; n++) for (m = (n == 1 || n == w) ? 1 : (h * n + w - 1) / w; m <= ((n == 1 || n == w) ? h + 1 : (h * n + w - 1) / w); m++) {
                UINT a = n, b = m; HRESULT hr = CALL2(t, 4, &a, &b);
                put("closest "); put_hex(n); put(","); put_hex(m); put(" "); put_hex((DWORD)hr); put(" "); put_hex(a); put(","); put_hex(b); put("\r\n");
                if ((a != lastw || b != lasth) && a * b * 4 < sizeof pixels) {
                    GUID g = f; UINT row = (a * bits + 7) / 8;
                    fill(pixels, 0xcc, row * b);
                    hr = ((COPY8)(*(void ***)t)[3])(t, NULL, a, b, &g, 0, row, row * b, pixels);
                    digest("  transform ", hr, row * b);
                    lastw = a; lasth = b;
                }
            }
            RELEASE(t);
        }
        for (n = 1; n <= w + 2; n++) for (m = 0; m < 5; m++) {
            UINT high = m == 4 ? 1 : (h * n + w - 1) / w, row; HRESULT hr;
            static const DWORD ways[5] = {0, 3, 1, 2, 0};
            CALL1(wic, NEW_SCALER, &s);
            hr = CALL4(s, 8, frame, n, high, ways[m]);
            row = (n * bits + 7) / 8;
            fill(pixels, 0xcc, row * high);
            put("scale "); put_hex(n); put(","); put_hex(high); put(" "); put_hex(ways[m]); put(" "); put_hex((DWORD)hr);
            digest(" ", CALL4(s, COPY_PIXELS, NULL, row, row * high, pixels), row * high);
            RELEASE(s);
        }
        RELEASE(frame); RELEASE(decoder);
    }
    ExitProcess(42);
}
