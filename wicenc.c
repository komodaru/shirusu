#include "wicfile.h"

static const GUID BMP = {0x0af1d87e, 0xfcfe, 0x4188, {0xbd, 0xeb, 0xa7, 0x90, 0x64, 0x71, 0xcb, 0xe3}};
static unsigned char target[8192];
static unsigned char pixels[256];

static void dump(const char *label, const unsigned char *p, DWORD n) {
    DWORD i;
    static const char hex[] = "0123456789abcdef";
    char one[3] = {0, 0, 0};
    put(label);
    for (i = 0; i < n; i++) {
        one[0] = hex[p[i] >> 4];
        one[1] = hex[p[i] & 15];
        put(one);
    }
    put("\r\n");
}

static DWORD position(void *stream) {
    DWORD at[2] = {0, 0};
    CALL4(stream, STREAM_SEEK, 0, 0, 1, at);
    return at[0];
}

static void called(const char *label, HRESULT hr, void *stream) {
    put(label);
    put(" ");
    put_hex((DWORD)hr);
    put(" error=");
    put_hex(GetLastError());
    put(" at=");
    put_hex(position(stream));
    put("\r\n");
    SetLastError(MARK);
}

static void guid(const char *label, const GUID *g) {
    dump(label, (const unsigned char *)g, 16);
}

/* 形式 format (番号 code) で w×h を書き、ファイル全体を出す。 */
static void one(const char *name, DWORD code, DWORD w, DWORD h, DWORD stride) {
    void *stream = NULL, *encoder = NULL, *frame = NULL, *bag = NULL, *palette = NULL;
    GUID format = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0}};
    static const DWORD colors[4] = {0xff000000, 0xffff0000, 0x8000ff00, 0xff0000ff};
    DWORD i;
    format.data4[7] = (BYTE)code;
    put(name);
    put("\r\n");
    for (i = 0; i < sizeof target; i++) {
        target[i] = 0xee;
    }
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, target, sizeof target);
    SetLastError(MARK);
    called(" create", CALL3(wic, 8, &BMP, NULL, &encoder), stream);
    called(" init", CALL2(encoder, 3, stream, 2), stream);
    called(" frame", CALL2(encoder, 10, &frame, &bag), stream);
    called(" frameinit", CALL1(frame, 3, bag), stream);
    called(" size", CALL2(frame, 4, w, h), stream);
    called(" format", CALL1(frame, 6, &format), stream);
    guid(" given=", &format);
    if (code <= 4) {
        CALL1(wic, 9, &palette);
        CALL2(palette, 3 + 1, colors, 4);
        called(" palette", CALL1(frame, 8, palette), stream);
    }
    called(" pixels", CALL4(frame, 10, h, stride, stride * h, pixels), stream);
    called(" framecommit", CALL1(frame, 12, 0) , stream);
    called(" commit", CALL1(encoder, 11, 0), stream);
    i = position(stream);
    if (i < sizeof target) {
        dump(" file=", target, i);
    }
}

void entry(void) {
    DWORD i;
    static const DWORD codes[] = {0x0c, 0x0e, 0x0f, 0x10, 0x03, 0x04, 0x02, 0x01, 0x05, 0x0a, 0x08, 0x09, 0x07, 0x1c};
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < sizeof pixels; i++) {
        pixels[i] = (unsigned char)(i * 37 + 11);
    }
    for (i = 0; i < sizeof codes / sizeof *codes; i++) {
        one("code", codes[i], 3, 2, 16);
    }
    ExitProcess(42);
}
