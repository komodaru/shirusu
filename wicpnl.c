/* PNG のエンコーダー: 形式ごとに書き出すファイルの中身を測る。 */
#include "wicfile.h"

IMPORT HRESULT WINAPI CreateStreamOnHGlobal(HANDLE memory, int delete_on_release, void **stream);

static const GUID PNG = {0x1b7cfaf4, 0x713f, 0x473c, {0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf}};
static unsigned char target[131072];
static unsigned char pixels[131072];
static DWORD seed;
static DWORD dpi_mode, palette_mode;

static unsigned char noise(void) {
    seed = seed * 1103515245u + 12345u;
    return (unsigned char)(seed >> 16);
}

/* kind: 0 = 一定、1 = 横と縦の勾配、2 = 乱れた値、3 = 短い繰り返し。 */
static void pattern(DWORD kind, DWORD stride, DWORD height) {
    DWORD x, y;
    seed = 7;
    for (y = 0; y < height; y++) {
        for (x = 0; x < stride; x++) {
            unsigned char v = 0x5a;
            if (kind == 1) {
                v = (unsigned char)(x + y * 3);
            } else if (kind == 2) {
                v = noise();
            } else if (kind == 3) {
                v = (unsigned char)((x % 5) * 40 + (y % 3));
            }
            if (kind == 4) {
                v = noise() & 0x11;
            } else if (kind == 5) {
                v = noise() & 0x33;
            }
            pixels[y * stride + x] = v;
        }
    }
}

static void save(const char *label, DWORD code, DWORD w, DWORD h, DWORD bits, DWORD kind) {
    void *stream = NULL, *encoder = NULL, *frame = NULL, *bag = NULL;
    DWORD at[2] = {0, 0}, stride = (w * bits + 7) / 8;
    GUID format = WIC_FORMAT(0);
    format.data4[7] = (BYTE)code;
    pattern(kind, stride, h);
    fill(target, 0xee, sizeof target);
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, target, sizeof target);
    CALL3(wic, 8, &PNG, NULL, &encoder);
    put(label);
    line(" w", w);
    line(" h", h);
    line(" kind", kind);
    show(" initialize", CALL2(encoder, 3, stream, 2));
    show(" frame", CALL2(encoder, 10, &frame, &bag));
    show(" init", CALL1(frame, 3, bag));
    show(" size", CALL2(frame, 4, w, h));
    show(" format", CALL1(frame, 6, &format));
    if (dpi_mode != 0) {
        static const DWORD dpis[][4] = {{0, 0x40580000, 0, 0x40580000}, {0, 0x40620000, 0, 0x40720c00}, {0, 0, 0, 0}, {0, 0x40580000, 0, 0}};
        const DWORD *d = dpis[dpi_mode - 1];
        show(" resolution", CALL4(frame, 5, d[0], d[1], d[2], d[3]));
    }
    if (palette_mode != 0) {
        static DWORD colors[256];
        void *palette = NULL;
        DWORD i, n = palette_mode & 0x1ff;
        for (i = 0; i < 256; i++) {
            colors[i] = 0xff000000u | (i * 0x010305u);
            if (palette_mode & 0x200) {
                if (i < 2) {
                    colors[i] = (i * 0x80000000u) | 0x123456u;
                }
            }
        }
        CALL1(wic, NEW_PALETTE, &palette);
        CALL2(palette, 4, colors, n);
        show(" palette", CALL1(frame, 8, palette));
    }
    put(" is ");
    put_format(&format);
    put("\r\n");
    show(" pixels", CALL4(frame, 10, h, stride, stride * h, pixels));
    CALL4(stream, STREAM_SEEK, 0, 0, 1, at);
    line(" after pixels", at[0]);
    show(" framecommit", CALL0(frame, 12));
    CALL4(stream, STREAM_SEEK, 0, 0, 1, at);
    line(" after framecommit", at[0]);
    show(" commit", CALL0(encoder, 11));
    CALL4(stream, STREAM_SEEK, 0, 0, 1, at);
    line(" length", at[0]);
    bytes(" file", target, at[0] > 131072 ? 131072 : at[0]);
    RELEASE(bag);
    RELEASE(frame);
    RELEASE(encoder);
    RELEASE(stream);
}

void entry(void) {
    DWORD kind;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    save("gray1 big", 0x05, 800, 150, 1, 4);
    save("gray2 big", 0x06, 400, 150, 2, 4);
    save("gray4 big", 0x07, 300, 150, 4, 4);
    save("gray4 noise", 0x07, 300, 150, 4, 2);
    save("gray4 grad", 0x07, 300, 150, 4, 1);
    save("bw big", 0x05, 800, 150, 1, 5);
    palette_mode = 2;
    save("idx1 big", 0x01, 800, 150, 1, 4);
    palette_mode = 16;
    save("idx4 big", 0x03, 300, 150, 4, 5);
    palette_mode = 256;
    save("idx8 big", 0x04, 300, 150, 8, 5);
    save("idx8 grad", 0x04, 300, 150, 8, 1);
    palette_mode = 0;
    save("gray8 grad", 0x08, 300, 150, 8, 1);
    (void)dpi_mode;
    ExitProcess(42);
}
