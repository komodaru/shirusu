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

static void negotiated(const GUID *g, DWORD key) {
    GUID format = *g;
    HRESULT hr;
    opened();
    CALL1(frame, 3, bag);
    CALL2(frame, 4, 3, 2);
    SetLastError(MARK);
    hr = CALL1(frame, 6, &format);
    put_hex(key);
    put(" ");
    put_hex((DWORD)hr);
    put(" ");
    dump("", (const unsigned char *)&format, 16);
    RELEASE(frame);
    RELEASE(encoder);
    RELEASE(stream);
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

void entry(void) {
    DWORD i;
    static const GUID others[] = {{0xd98c6b95, 0x3efe, 0x47d6, {0xbb, 0x25, 0xeb, 0x17, 0x48, 0xab, 0x0c, 0xf1}}, {0xf5c7ad2d, 0x6a8d, 0x43dd, {0xa7, 0xa8, 0xa2, 0x99, 0x35, 0x26, 0x1a, 0xe9}}, {0x3cc4a650, 0xa527, 0x4d37, {0xa9, 0x16, 0x31, 0x42, 0xc7, 0xeb, 0xed, 0xba}}, {0xe6cd0116, 0xeeba, 0x4161, {0xaa, 0x85, 0x27, 0xdd, 0x9f, 0xb3, 0xa8, 0x95}}, {1, 2, 3, {4, 5, 6, 7, 8, 9, 10, 11}}};
    static const double dpis[] = {96.0, 72.0, 300.0, 0.0, -10.0, 1.0, 100000000.0};
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < sizeof pixels; i++) {
        pixels[i] = (unsigned char)(i * 37 + 11);
    }
    for (i = 0; i < 0x40; i++) {
        GUID g = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0}};
        g.data4[7] = (BYTE)i;
        negotiated(&g, i);
    }
    for (i = 0; i < 5; i++) {
        negotiated(&others[i], 0x100 + i);
    }
    case_of("before-init");
    called(" size", CALL2(frame, 4, 3, 2), stream);
    called(" res", CALL4(frame, 5, 0, 0x40580000, 0, 0x40580000), stream);
    {
        GUID g = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0c}};
        called(" format", CALL1(frame, 6, &g), stream);
    }
    called(" pixels", write_lines(2, 16, 32), stream);
    called(" frameinit", CALL1(frame, 3, NULL), stream);
    called(" frameinit2", CALL1(frame, 3, bag), stream);
    finish();
    case_of("no-size");
    CALL1(frame, 3, bag);
    SetLastError(MARK);
    {
        GUID g = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0c}};
        called(" format", CALL1(frame, 6, &g), stream);
    }
    called(" pixels", write_lines(2, 16, 32), stream);
    finish();
    case_of("no-format");
    CALL1(frame, 3, bag);
    CALL2(frame, 4, 3, 2);
    SetLastError(MARK);
    called(" pixels", write_lines(2, 16, 32), stream);
    finish();
    case_of("zero-size");
    CALL1(frame, 3, bag);
    SetLastError(MARK);
    called(" size0", CALL2(frame, 4, 0, 2), stream);
    called(" size00", CALL2(frame, 4, 3, 0), stream);
    called(" size", CALL2(frame, 4, 3, 2), stream);
    called(" again", CALL2(frame, 4, 3, 3), stream);
    finish();
    case_of("line-by-line");
    ready(0x0c, 3, 3);
    called(" pixels", write_lines(1, 16, 16), stream);
    called(" size-late", CALL2(frame, 4, 3, 4), stream);
    {
        GUID g = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0f}};
        called(" format-late", CALL1(frame, 6, &g), stream);
        guid(" given=", &g);
    }
    called(" pixels", write_lines(1, 16, 16), stream);
    called(" commit-early", CALL0(frame, 12), stream);
    called(" pixels", write_lines(1, 16, 16), stream);
    called(" pixels-over", write_lines(1, 16, 16), stream);
    finish();
    case_of("tight-stride");
    ready(0x0c, 3, 2);
    called(" stride8", write_lines(2, 8, 32), stream);
    called(" size17", write_lines(2, 9, 17), stream);
    called(" stride9", write_lines(2, 9, 18), stream);
    finish();
    case_of("stride10");
    ready(0x0c, 3, 2);
    called(" pixels", write_lines(2, 10, 19), stream);
    finish();
    case_of("too-many");
    ready(0x0c, 3, 2);
    called(" pixels", write_lines(3, 16, 48), stream);
    called(" zero", write_lines(0, 16, 48), stream);
    called(" null", CALL4(frame, 10, 2, 16, 32, NULL), stream);
    finish();
    case_of("incomplete");
    ready(0x0c, 3, 2);
    called(" pixels", write_lines(1, 16, 16), stream);
    finish();
    case_of("nothing");
    finish();
    case_of("no-frame-commit");
    ready(0x0c, 3, 2);
    write_lines(2, 16, 32);
    SetLastError(MARK);
    called(" commit", CALL0(encoder, 11), stream);
    called(" framecommit", CALL0(frame, 12), stream);
    finish();
    case_of("second-frame");
    ready(0x0c, 3, 2);
    write_lines(2, 16, 32);
    CALL0(frame, 12);
    SetLastError(MARK);
    {
        void *second = FILL, *bag2 = FILL;
        called(" second", CALL2(encoder, 10, &second, &bag2), stream);
    }
    finish();
    case_of("double-init");
    called(" init", CALL2(encoder, 3, stream, 2), stream);
    called(" frameinit", CALL1(frame, 3, bag), stream);
    called(" frameinit", CALL1(frame, 3, bag), stream);
    finish();
    for (i = 0; i < 7; i++) {
        case_of("dpi");
        ready(0x0c, 1, 1);
        called(" res", CALL4(frame, 5, ((const DWORD *)&dpis[i])[0], ((const DWORD *)&dpis[i])[1], ((const DWORD *)&dpis[(i + 1) % 7])[0], ((const DWORD *)&dpis[(i + 1) % 7])[1]), stream);
        called(" pixels", write_lines(1, 4, 4), stream);
        finish();
    }
    ExitProcess(42);
}
