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

static void *stream, *encoder, *frame, *bag;

static void opened(void) {
    stream = encoder = frame = bag = NULL;
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, target, sizeof target);
    CALL3(wic, 8, &BMP, NULL, &encoder);
    CALL2(encoder, 3, stream, 2);
    CALL2(encoder, 10, &frame, &bag);
    SetLastError(MARK);
}

static HRESULT write_lines(DWORD lines, DWORD stride, DWORD size) {
    return CALL4(frame, 10, lines, stride, size, pixels);
}

static void ready(DWORD code, DWORD w, DWORD h) {
    GUID format = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0}};
    format.data4[7] = (BYTE)code;
    CALL1(frame, 3, bag);
    CALL2(frame, 4, w, h);
    CALL1(frame, 6, &format);
    SetLastError(MARK);
}

static void finish(void) {
    DWORD i;
    called(" framecommit", CALL0(frame, 12), stream);
    called(" commit", CALL0(encoder, 11), stream);
    i = position(stream);
    if (i < sizeof target) {
        dump(" file=", target, i);
    }
    RELEASE(frame);
    RELEASE(encoder);
    RELEASE(stream);
    for (i = 0; i < sizeof target; i++) {
        target[i] = 0xee;
    }
}

static void case_of(const char *name) {
    put(name);
    put("\r\n");
    opened();
}

static const GUID ODD = {0x35e33c3c, 0, 0, {0}};
void entry(void) {
    DWORD i;
    GUID odd = {0x6de33c3c, 0, 0, {0}};
    static const unsigned char bytes[16] = {0x3c, 0xe3, 0x6d, 0x35, 0xd2, 0x54, 0x23, 0x4a, 0xbb, 0x04, 0x9b, 0x7b, 0xf9, 0xb1, 0xd4, 0x2d};
    (void)ODD;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < 16; i++) {
        ((unsigned char *)&odd)[i] = bytes[i];
    }
    for (i = 0; i < sizeof pixels; i++) {
        pixels[i] = (unsigned char)(i * 37 + 11);
    }
    {
        void *converter = NULL;
        BOOL can = 0;
        GUID a = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0c}}, b = a;
        b.data4[7] = 0x0f;
        CALL1(wic, 10, &converter);
        SetLastError(MARK);
        CALL3(converter, 9, &a, &b, &can);
        line("canconvert", GetLastError());
    }
    case_of("first");
    SetLastError(MARK);
    CALL1(frame, 3, bag);
    CALL2(frame, 4, 3, 2);
    {
        GUID g = odd;
        SetLastError(MARK);
        called(" format", CALL1(frame, 6, &g), stream);
        dump(" out=", (const unsigned char *)&g, 16);
    }
    called(" pixels", write_lines(2, 24, 48), stream);
    finish();
    ExitProcess(42);
}
