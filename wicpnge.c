/* PNG のエンコーダー: 形式ごとに書き出すファイルの中身を測る。 */
#include "wicfile.h"

IMPORT HRESULT WINAPI CreateStreamOnHGlobal(HANDLE memory, int delete_on_release, void **stream);

static const GUID PNG = {0x1b7cfaf4, 0x713f, 0x473c, {0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf}};
static unsigned char target[131072];
static unsigned char pixels[131072];
static DWORD seed;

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
    bytes(" file", target, at[0] > 60000 ? 60000 : at[0]);
    RELEASE(bag);
    RELEASE(frame);
    RELEASE(encoder);
    RELEASE(stream);
}

void entry(void) {
    DWORD kind;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (kind = 0; kind < 4; kind++) {
        save("bgr24", 0x0c, 7, 5, 24, kind);
    }
    save("bgra32", 0x0f, 7, 5, 32, 1);
    save("bgr32", 0x0e, 7, 5, 32, 1);
    save("rgb24", 0x0d, 7, 5, 24, 1);
    save("pbgra32", 0x10, 7, 5, 32, 1);
    save("gray8", 0x08, 7, 5, 8, 1);
    save("gray1", 0x05, 11, 3, 1, 2);
    save("bgr565", 0x0a, 7, 5, 16, 1);
    save("bgr555", 0x09, 7, 5, 16, 1);
    save("gray16", 0x0b, 7, 5, 16, 1);
    save("rgb48", 0x15, 5, 4, 48, 1);
    save("rgba64", 0x16, 5, 4, 64, 1);
    save("one", 0x0c, 1, 1, 24, 2);
    save("big gradient", 0x0c, 200, 120, 24, 1);
    save("big noise", 0x0c, 120, 100, 24, 2);
    save("big repeat", 0x0c, 200, 120, 24, 3);
    ExitProcess(42);
}
