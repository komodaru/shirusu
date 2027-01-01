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

static void after(const char *label) {
    GUID g = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0f}};
    void *f = NULL, *b = NULL;
    put(label);
    put("\r\n");
    SetLastError(MARK);
    called(" size", CALL2(frame, 4, 3, 2), stream);
    called(" res", CALL4(frame, 5, 0, 0x40580000, 0, 0x40580000), stream);
    called(" format", CALL1(frame, 6, &g), stream);
    line("  out", g.data4[7]);
    called(" pixels", write_lines(1, 12, 12), stream);
    called(" null-pixels", CALL4(frame, 10, 1, 12, 12, NULL), stream);
    called(" frameinit", CALL1(frame, 3, NULL), stream);
    called(" newframe", CALL2(encoder, 10, &f, &b), stream);
    called(" encinit", CALL2(encoder, 3, stream, 2), stream);
    called(" encinit-null", CALL2(encoder, 3, NULL, 2), stream);
    called(" framecommit", CALL0(frame, 12), stream);
    called(" commit", CALL0(encoder, 11), stream);
}
static void released(void) {
    DWORD i;
    RELEASE(frame);
    RELEASE(encoder);
    RELEASE(stream);
    for (i = 0; i < sizeof target; i++) {
        target[i] = 0xee;
    }
}
void entry(void) {
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < sizeof pixels; i++) {
        pixels[i] = (unsigned char)(i * 37 + 11);
    }
    opened();
    ready(0x0c, 3, 2);
    write_lines(2, 12, 24);
    after("after-pixels");
    released();
    opened();
    ready(0x0c, 3, 2);
    write_lines(2, 12, 24);
    CALL0(frame, 12);
    after("after-framecommit");
    released();
    opened();
    ready(0x0c, 3, 2);
    write_lines(2, 12, 24);
    CALL0(frame, 12);
    CALL0(encoder, 11);
    after("after-commit");
    released();
    put("no-frame\r\n");
    stream = encoder = frame = bag = NULL;
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, target, sizeof target);
    CALL3(wic, 8, &BMP, NULL, &encoder);
    CALL2(encoder, 3, stream, 2);
    SetLastError(MARK);
    called(" commit", CALL0(encoder, 11), stream);
    called(" commit2", CALL0(encoder, 11), stream);
    called(" newframe", CALL2(encoder, 10, &frame, &bag), stream);
    released();
    put("null-bag\r\n");
    stream = encoder = frame = bag = NULL;
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, target, sizeof target);
    CALL3(wic, 8, &BMP, NULL, &encoder);
    CALL2(encoder, 3, stream, 2);
    SetLastError(MARK);
    called(" newframe", CALL2(encoder, 10, &frame, NULL), stream);
    called(" newframe-null", CALL2(encoder, 10, NULL, &bag), stream);
    if (frame) {
        CALL1(frame, 3, NULL);
        CALL2(frame, 4, 1, 1);
        {
            GUID g = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0c}};
            CALL1(frame, 6, &g);
        }
        called(" pixels", write_lines(1, 3, 3), stream);
        finish();
    }
    put("create-vendor\r\n");
    {
        static const GUID microsoft = {0xf0e749ca, 0xedef, 0x4589, {0xa7, 0x3a, 0xee, 0x0e, 0x62, 0x6a, 0x2a, 0x2b}};
        static const GUID nothing = {1, 2, 3, {4, 5, 6, 7, 8, 9, 10, 11}};
        void *e = FILL;
        stream = NULL;
        CALL1(wic, NEW_STREAM, &stream);
        SetLastError(MARK);
        called(" vendor", CALL3(wic, 8, &BMP, &microsoft, &e), stream);
        line("  out", placed(e));
        e = FILL;
        called(" other-vendor", CALL3(wic, 8, &BMP, &nothing, &e), stream);
        line("  out", placed(e));
        e = FILL;
        called(" other-container", CALL3(wic, 8, &nothing, NULL, &e), stream);
        line("  out", placed(e));
        e = FILL;
        called(" null-container", CALL3(wic, 8, NULL, NULL, &e), stream);
        line("  out", placed(e));
        called(" null-out", CALL3(wic, 8, &BMP, NULL, NULL), stream);
        RELEASE(stream);
    }
    put("stream-released\r\n");
    opened();
    ready(0x0c, 3, 2);
    line(" stream-release", CALL0(stream, 2));
    stream = NULL;
    {
        HRESULT a = write_lines(2, 12, 24), b = CALL0(frame, 12), c = CALL0(encoder, 11);
        line(" pixels", a);
        line(" framecommit", b);
        line(" commit", c);
        dump(" file=", target, 78);
    }
    ExitProcess(42);
}
