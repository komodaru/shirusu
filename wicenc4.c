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

static void palette_of(void **palette, DWORD count) {
    static DWORD colors[300];
    DWORD i;
    for (i = 0; i < 300; i++) {
        colors[i] = 0xff000000 + i * 0x010203;
    }
    colors[1] = 0x80112233;
    CALL1(wic, 9, palette);
    CALL2(*palette, 4, colors, count);
}
static void sized(const char *name, DWORD code, DWORD w, DWORD h, DWORD stride, DWORD size) {
    case_of(name);
    ready(code, w, h);
    called(" pixels", write_lines(h, stride, size), stream);
    finish();
}
static void with_palette(const char *name, DWORD code, DWORD on_frame, DWORD on_encoder, DWORD w) {
    void *a = NULL, *b = NULL;
    case_of(name);
    if (on_encoder) {
        palette_of(&a, on_encoder);
        SetLastError(MARK);
        called(" encoder-palette", CALL1(encoder, 7, a), stream);
    }
    ready(code, w, 2);
    if (on_frame) {
        palette_of(&b, on_frame);
        SetLastError(MARK);
        called(" frame-palette", CALL1(frame, 8, b), stream);
    }
    called(" pixels", write_lines(2, 16, 32), stream);
    finish();
}
void entry(void) {
    DWORD i;
    static const DWORD codes[] = {0x01, 0x03, 0x04, 0x09, 0x0a, 0x0c, 0x0e, 0x0f, 0x10, 0x1d};
    static const DWORD strides[] = {9, 10, 11, 12, 13, 16, 20};
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < sizeof pixels; i++) {
        pixels[i] = (unsigned char)(i * 37 + 11);
    }
    for (i = 0; i < sizeof codes / sizeof *codes; i++) {
        put_hex(codes[i]);
        put("\r\n");
        opened();
        ready(codes[i], 3, 2);
        called(" pixels", write_lines(2, 32, 64), stream);
        finish();
    }
    for (i = 0; i < sizeof strides / sizeof *strides; i++) {
        put_hex(strides[i]);
        sized(" stride24", 0x0c, 3, 2, strides[i], strides[i] * 2);
        sized(" stride24-exact", 0x0c, 3, 2, strides[i], strides[i] + 9);
    }
    sized("stride1-1", 0x01, 9, 2, 2, 4);
    sized("stride1-5", 0x01, 9, 2, 5, 10);
    with_palette("frame4", 0x04, 4, 0, 3);
    with_palette("encoder4", 0x04, 0, 4, 3);
    with_palette("both", 0x04, 3, 5, 3);
    with_palette("frame300", 0x04, 300, 0, 3);
    with_palette("idx1-2", 0x01, 2, 0, 9);
    with_palette("idx1-4", 0x01, 4, 0, 9);
    with_palette("idx4-16", 0x03, 16, 0, 3);
    with_palette("idx4-17", 0x03, 17, 0, 3);
    with_palette("bgr24-palette", 0x0c, 4, 0, 3);
    with_palette("bgr24-encoder-palette", 0x0c, 0, 4, 3);
    case_of("offset-stream");
    {
        static const char lead[] = "lead!";
        RELEASE(frame);
        RELEASE(encoder);
        CALL3(stream, STREAM_WRITE, lead, 5, 0);
        CALL3(wic, 8, &BMP, NULL, &encoder);
        CALL2(encoder, 3, stream, 2);
        CALL2(encoder, 10, &frame, &bag);
        ready(0x0c, 3, 2);
        called(" pixels", write_lines(1, 12, 12), stream);
        called(" pixels2", write_lines(1, 12, 12), stream);
        finish();
    }
    case_of("counts");
    {
        static const GUID unknown = {0, 0, 0x000000c0, {0x46, 0, 0, 0, 0, 0, 0, 0}};
        void *got = NULL;
        DWORD n;
        CALL1(stream, 1, 0);
        n = CALL0(stream, 2);
        line(" stream", n);
        CALL1(encoder, 1, 0);
        line(" encoder", CALL0(encoder, 2));
        CALL1(frame, 1, 0);
        line(" frame", CALL0(frame, 2));
        CALL1(bag, 1, 0);
        line(" bag", CALL0(bag, 2));
        called(" qi-encoder", CALL2(encoder, 0, &unknown, &got), stream);
        if (got) {
            line("  same", got == encoder);
            CALL0(got, 2);
        }
        got = NULL;
        called(" qi-frame", CALL2(frame, 0, &unknown, &got), stream);
        if (got) {
            line("  same", got == frame);
            CALL0(got, 2);
        }
        line(" release-frame", CALL0(frame, 2));
        line(" encoder-after", (CALL0(encoder, 1), CALL0(encoder, 2)));
        line(" release-encoder", CALL0(encoder, 2));
        line(" stream-after", (CALL0(stream, 1), CALL0(stream, 2)));
        RELEASE(stream);
    }
    ExitProcess(42);
}
