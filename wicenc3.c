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

static unsigned char source_pixels[64];
static void *source_of(DWORD code, DWORD w, DWORD h, DWORD stride) {
    GUID format = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0}};
    void *made = NULL;
    format.data4[7] = (BYTE)code;
    CALL7(wic, 20, w, h, &format, stride, stride * h, source_pixels, &made);
    return made;
}
static void written(const char *label, void *source, const int *rect) {
    called(label, CALL2(frame, 11, source, rect), stream);
}
static void format_now(const char *label) {
    GUID g = {0, 0, 0, {0}};
    (void)label;
    (void)g;
}
static void shape(const char *name, DWORD set, DWORD code, DWORD sw, DWORD sh, DWORD scode, DWORD stride, const int *rect, DWORD w, DWORD h) {
    void *source;
    GUID format = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0}};
    case_of(name);
    format.data4[7] = (BYTE)code;
    CALL1(frame, 3, bag);
    if (set & 1) {
        CALL2(frame, 4, w, h);
    }
    if (set & 2) {
        CALL1(frame, 6, &format);
    }
    source = source_of(scode, sw, sh, stride);
    SetLastError(MARK);
    written(" source", source, rect);
    if (set & 4) {
        written(" source2", source, rect);
    }
    finish();
    RELEASE(source);
}
void entry(void) {
    static const int whole[] = {0, 0, 3, 2}, part[] = {1, 0, 2, 2}, narrow[] = {0, 0, 2, 2}, line0[] = {0, 0, 3, 1}, out_of[] = {2, 0, 3, 2}, empty[] = {0, 0, 0, 0}, wide[] = {0, 0, 4, 2};
    DWORD i;
    static const DWORD unk[] = {0x3c613a02, 0x44eab234, 0x45ae7c9a, 0x6dfdc6a9};
    static const DWORD unknown[] = {0, 0, 0x000000c0, 0x46000000};
    static const DWORD iids[][4] = {{0, 0, 0x000000c0, 0x46000000}};
    (void)unk;
    (void)iids;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < sizeof pixels; i++) {
        pixels[i] = (unsigned char)(i * 37 + 11);
    }
    for (i = 0; i < sizeof source_pixels; i++) {
        source_pixels[i] = (unsigned char)(i * 53 + 7);
    }
    shape("all", 3, 0x0c, 3, 2, 0x0c, 12, NULL, 3, 2);
    shape("rect-whole", 3, 0x0c, 3, 2, 0x0c, 12, whole, 3, 2);
    shape("no-size", 2, 0x0c, 3, 2, 0x0c, 12, NULL, 3, 2);
    shape("no-format", 1, 0x0c, 3, 2, 0x0c, 12, NULL, 3, 2);
    shape("neither", 0, 0x0c, 3, 2, 0x0c, 12, NULL, 3, 2);
    shape("neither-rect", 0, 0x0c, 3, 2, 0x0c, 12, part, 3, 2);
    shape("no-size-rect", 2, 0x0c, 3, 2, 0x0c, 12, part, 3, 2);
    shape("convert-bgra", 3, 0x0c, 3, 2, 0x0f, 12, NULL, 3, 2);
    shape("convert-gray", 3, 0x0c, 3, 2, 0x08, 4, NULL, 3, 2);
    shape("no-format-gray", 1, 0x0c, 3, 2, 0x08, 4, NULL, 3, 2);
    shape("no-format-rgb24", 1, 0x0c, 3, 2, 0x0d, 12, NULL, 3, 2);
    shape("no-format-rgba64", 1, 0x0c, 3, 2, 0x16, 24, NULL, 3, 2);
    shape("source-wider", 3, 0x0c, 3, 2, 0x0c, 12, NULL, 2, 2);
    shape("source-taller", 3, 0x0c, 3, 2, 0x0c, 12, NULL, 3, 1);
    shape("source-smaller", 3, 0x0c, 2, 2, 0x0c, 12, NULL, 3, 2);
    shape("source-shorter", 3, 0x0c, 3, 1, 0x0c, 12, NULL, 3, 2);
    shape("part", 3, 0x0c, 3, 2, 0x0c, 12, part, 2, 2);
    shape("part-frame", 3, 0x0c, 3, 2, 0x0c, 12, part, 3, 2);
    shape("narrow", 3, 0x0c, 3, 2, 0x0c, 12, narrow, 3, 2);
    shape("two-halves", 7, 0x0c, 3, 2, 0x0c, 12, line0, 3, 2);
    shape("out-of", 3, 0x0c, 3, 2, 0x0c, 12, out_of, 3, 2);
    shape("empty", 3, 0x0c, 3, 2, 0x0c, 12, empty, 3, 2);
    shape("wide", 3, 0x0c, 3, 2, 0x0c, 12, wide, 3, 2);
    shape("twice", 7, 0x0c, 3, 2, 0x0c, 12, NULL, 3, 2);
    shape("indexed-nopalette", 3, 0x04, 3, 2, 0x0c, 12, NULL, 3, 2);
    case_of("null-source");
    ready(0x0c, 3, 2);
    written(" source", NULL, NULL);
    finish();
    case_of("unready-source");
    {
        void *source = source_of(0x0c, 3, 2, 12);
        SetLastError(MARK);
        written(" source", source, NULL);
        finish();
        RELEASE(source);
    }
    case_of("methods");
    {
        void *got = FILL, *info = FILL;
        GUID container;
        CALL1(wic, 8, &BMP);
        called(" container", CALL1(encoder, 4, &container), stream);
        guid(" is=", &container);
        called(" info", CALL1(encoder, 5, &info), stream);
        called(" colors", CALL2(encoder, 6, 0, NULL), stream);
        called(" palette", CALL1(encoder, 7, NULL), stream);
        called(" thumbnail", CALL1(encoder, 8, NULL), stream);
        called(" preview", CALL1(encoder, 9, NULL), stream);
        called(" metadata", CALL1(encoder, 12, &got), stream);
        line("  out", placed(got));
        got = FILL;
        called(" frame-metadata-uninit", CALL1(frame, 13, &got), stream);
        CALL1(frame, 3, bag);
        SetLastError(MARK);
        got = FILL;
        called(" frame-metadata", CALL1(frame, 13, &got), stream);
        line("  out", placed(got));
        called(" frame-colors", CALL2(frame, 7, 0, NULL), stream);
        called(" frame-thumbnail", CALL1(frame, 9, NULL), stream);
        called(" frame-palette-null", CALL1(frame, 8, NULL), stream);
        called(" size-huge", CALL2(frame, 4, 0x10000000, 0x10000000), stream);
        called(" format-null", CALL1(frame, 6, NULL), stream);
        finish();
    }
    case_of("uninitialized-encoder");
    {
        void *e2 = NULL, *f2 = FILL, *b2 = FILL;
        GUID container;
        CALL3(wic, 8, &BMP, NULL, &e2);
        SetLastError(MARK);
        called(" frame", CALL2(e2, 10, &f2, &b2), stream);
        called(" commit", CALL0(e2, 11), stream);
        called(" container", CALL1(e2, 4, &container), stream);
        called(" init-null", CALL2(e2, 3, NULL, 2), stream);
        called(" init-cache0", CALL2(e2, 3, stream, 0), stream);
        RELEASE(e2);
        finish();
    }
    ExitProcess(42);
}
