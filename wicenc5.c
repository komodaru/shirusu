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

static const GUID MY_UNKNOWN = {0x00000000, 0x0000, 0x0000, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID IID_ENC = {0x00000103, 0xa8f2, 0x4877, {0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94}};
static const GUID IID_FRAME = {0x00000105, 0xa8f2, 0x4877, {0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94}};
static const GUID MY_SOURCE = {0x00000120, 0xa8f2, 0x4877, {0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94}};
static DWORD count(void *o) {
    CALL0(o, 1);
    return CALL0(o, 2);
}
static void counts(const char *label) {
    put(label);
    put(" stream=");
    put_hex(stream ? count(stream) : 0);
    put(" encoder=");
    put_hex(encoder ? count(encoder) : 0);
    put(" frame=");
    put_hex(frame ? count(frame) : 0);
    put(" bag=");
    put_hex(bag ? count(bag) : 0);
    put("\r\n");
}
static void asked(const char *label, void *o, const GUID *iid) {
    void *got = NULL;
    SetLastError(MARK);
    called(label, CALL2(o, 0, iid, &got), stream);
    if (got) {
        line("  same", got == o);
        CALL0(got, 2);
    }
}
static void seek(DWORD to) {
    CALL4(stream, STREAM_SEEK, to, 0, 0, 0);
}
static void *colors_made(DWORD value) {
    void *palette = NULL;
    static DWORD colors[2];
    colors[0] = value;
    colors[1] = value + 1;
    CALL1(wic, 9, &palette);
    CALL2(palette, 4, colors, 2);
    return palette;
}
void entry(void) {
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < sizeof pixels; i++) {
        pixels[i] = (unsigned char)(i * 37 + 11);
    }
    stream = encoder = frame = bag = NULL;
    CALL1(wic, NEW_STREAM, &stream);
    counts("new");
    CALL2(stream, STREAM_FROM_MEMORY, target, sizeof target);
    CALL3(wic, 8, &BMP, NULL, &encoder);
    counts("created");
    CALL2(encoder, 3, stream, 2);
    counts("initialized");
    CALL2(encoder, 10, &frame, &bag);
    counts("framed");
    ready(0x0c, 3, 2);
    counts("ready");
    write_lines(2, 12, 24);
    counts("written");
    CALL0(frame, 12);
    counts("framecommit");
    CALL0(encoder, 11);
    counts("commit");
    asked("encoder-unknown", encoder, &MY_UNKNOWN);
    asked("encoder-encoder", encoder, &IID_ENC);
    asked("encoder-frame", encoder, &IID_FRAME);
    asked("frame-unknown", frame, &MY_UNKNOWN);
    asked("frame-frame", frame, &IID_FRAME);
    asked("frame-source", frame, &MY_SOURCE);
    asked("bag-unknown", bag, &MY_UNKNOWN);
    line("release-encoder", CALL0(encoder, 2));
    encoder = NULL;
    counts("encoder-gone");
    RELEASE(frame);
    frame = NULL;
    counts("frame-gone");
    RELEASE(stream);
    {
        void *f = NULL, *b = NULL;
        put("seek-before-write\r\n");
        opened();
        ready(0x0c, 3, 2);
        seek(100);
        called(" pixels", write_lines(1, 12, 12), stream);
        seek(200);
        called(" pixels2", write_lines(1, 12, 12), stream);
        seek(300);
        called(" framecommit", CALL0(frame, 12), stream);
        called(" commit", CALL0(encoder, 11), stream);
        dump(" file=", target, 200);
        RELEASE(frame);
        RELEASE(encoder);
        RELEASE(stream);
        for (i = 0; i < sizeof target; i++) {
            target[i] = 0xee;
        }
        (void)f;
        (void)b;
    }
    case_of("palette-copy");
    {
        void *a = colors_made(0xff102030), *b = colors_made(0xff405060);
        SetLastError(MARK);
        called(" before-init", CALL1(frame, 8, a), stream);
        CALL1(frame, 3, bag);
        SetLastError(MARK);
        called(" null", CALL1(frame, 8, NULL), stream);
        called(" set", CALL1(frame, 8, a), stream);
        CALL2(frame, 4, 3, 2);
        {
            GUID g = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 4}};
            CALL1(frame, 6, &g);
        }
        called(" again", CALL1(frame, 8, b), stream);
        CALL2(a, 4, pixels, 5);
        CALL2(b, 4, pixels, 6);
        called(" pixels", write_lines(1, 4, 4), stream);
        called(" after", CALL1(frame, 8, a), stream);
        called(" pixels2", write_lines(1, 4, 4), stream);
        finish();
        RELEASE(a);
        RELEASE(b);
    }
    case_of("order");
    ready(0x0c, 3, 2);
    called(" stride-and-lines", CALL4(frame, 10, 3, 8, 64, pixels), stream);
    called(" size-and-lines", CALL4(frame, 10, 3, 9, 4, pixels), stream);
    called(" stride-and-size", CALL4(frame, 10, 2, 8, 4, pixels), stream);
    called(" zero-and-stride", CALL4(frame, 10, 0, 8, 4, pixels), stream);
    called(" null-zero", CALL4(frame, 10, 0, 9, 18, NULL), stream);
    called(" null-lines", CALL4(frame, 10, 3, 9, 27, NULL), stream);
    called(" big-stride", CALL4(frame, 10, 2, 0x80000000u, 64, pixels), stream);
    finish();
    case_of("huge");
    ready(0x0c, 0x10000000, 0x10000000);
    called(" pixels", write_lines(1, 12, 12), stream);
    called(" pixels-wide", write_lines(1, 0x30000000, 0x30000000), stream);
    finish();
    case_of("small-stream");
    CALL2(stream, STREAM_FROM_MEMORY, target, 60);
    RELEASE(frame);
    RELEASE(encoder);
    RELEASE(stream);
    {
        static const DWORD rooms[] = {0, 10, 54, 60, 66, 70};
        for (i = 0; i < 6; i++) {
            stream = encoder = frame = bag = NULL;
            line(" room", rooms[i]);
            CALL1(wic, NEW_STREAM, &stream);
            CALL2(stream, STREAM_FROM_MEMORY, target, rooms[i]);
            CALL3(wic, 8, &BMP, NULL, &encoder);
            SetLastError(MARK);
            called("  init", CALL2(encoder, 3, stream, 2), stream);
            called("  frame", CALL2(encoder, 10, &frame, &bag), stream);
            if (frame) {
                ready(0x0c, 3, 2);
                called("  pixels", write_lines(1, 12, 12), stream);
                called("  pixels2", write_lines(1, 12, 12), stream);
                called("  framecommit", CALL0(frame, 12), stream);
                RELEASE(frame);
            }
            called("  commit", CALL0(encoder, 11), stream);
            RELEASE(encoder);
            RELEASE(stream);
        }
    }
    {
        put("raw-stream\r\n");
        stream = encoder = frame = bag = NULL;
        CALL1(wic, NEW_STREAM, &stream);
        CALL3(wic, 8, &BMP, NULL, &encoder);
        SetLastError(MARK);
        called(" init", CALL2(encoder, 3, stream, 2), stream);
        called(" frame", CALL2(encoder, 10, &frame, &bag), stream);
        CALL2(stream, STREAM_FROM_MEMORY, target, sizeof target);
        called(" init-cache1", CALL2(encoder, 3, stream, 1), stream);
        called(" init-cache3", CALL2(encoder, 3, stream, 3), stream);
    }
    ExitProcess(42);
}
