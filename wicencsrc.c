/* IWICBitmapFrameEncode::WriteSource の測定: ゲストの作った源への要求の順、書き出すファイル、失敗。 */
#include "wicsource.h"

#define ENCODER 8
static const GUID BMP = {0x0af1d87e, 0xfcfe, 0x4188, {0xbd, 0xeb, 0xa7, 0x90, 0x64, 0x71, 0xcb, 0xe3}};
static unsigned char target[16384];
static void *stream, *encoder, *frame, *bag;

static DWORD position(void) {
    DWORD at[2] = {0xffffffffu, 0};
    CALL4(stream, STREAM_SEEK, 0, 0, 1, at);
    return at[0];
}

static void called(const char *label, HRESULT hr) {
    put(" -> ");
    put(label);
    put(" ");
    put_hex((DWORD)hr);
    put(" at=");
    put_hex(position());
    put(" refs=");
    number(refs);
    put("\r\n");
}

static GUID format_of_code(DWORD code) {
    GUID format = formats[0].guid;
    format.data4[7] = (BYTE)code;
    format.data1 = 0x6fddc324;
    format.data2 = 0x4e03;
    format.data3 = 0x4bfe;
    format.data4[0] = 0xb1;
    format.data4[1] = 0x85;
    format.data4[2] = 0x3d;
    format.data4[3] = 0x77;
    format.data4[4] = 0x76;
    format.data4[5] = 0x8d;
    format.data4[6] = 0xc9;
    return format;
}

static void dump(DWORD n) {
    static const char hex[] = "0123456789abcdef";
    char one[3] = {0, 0, 0};
    DWORD i;
    put("file=");
    for (i = 0; i < n && i < sizeof target; i++) {
        one[0] = hex[target[i] >> 4];
        one[1] = hex[target[i] & 15];
        put(one);
    }
    put("\r\n");
}

/* set: 1 は大きさ (fw, fh)、2 は形式 code。 */
static void opened(DWORD set, DWORD code, DWORD fw, DWORD fh) {
    GUID format = format_of_code(code);
    stream = encoder = frame = bag = NULL;
    fill(target, 0xee, sizeof target);
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, target, sizeof target);
    CALL3(wic, ENCODER, &BMP, NULL, &encoder);
    CALL2(encoder, 3, stream, 2);
    CALL2(encoder, 10, &frame, &bag);
    CALL1(frame, 3, bag);
    if (set & 1) {
        CALL2(frame, 4, fw, fh);
    }
    if (set & 2) {
        CALL1(frame, 6, &format);
    }
    refs = 1;
}

static void written(const WICRECT *rect) {
    put(" write:");
    called("source", CALL2(frame, 11, &source, rect));
}

static void finish(void) {
    called("framecommit", CALL0(frame, 12));
    called("commit", CALL0(encoder, 11));
    dump(position());
    RELEASE(bag);
    RELEASE(frame);
    RELEASE(encoder);
    RELEASE(stream);
    put("released refs=");
    number(refs);
    put("\r\n");
}

static void plain(const char *name, DWORD set, DWORD code, DWORD from, DWORD w, DWORD h, DWORD fw, DWORD fh, const WICRECT *rect) {
    put(name);
    put(" ");
    put(formats[from].name);
    put(" ");
    number(code);
    put("\r\n");
    format_at = from;
    wide = w;
    high = h;
    opened(set, code, fw, fh);
    written(rect);
    finish();
}

void entry(void) {
    static const WICRECT part = {1, 0, 2, 2}, whole = {0, 0, 3, 2}, lines = {0, 0, 3, 1}, outside = {2, 0, 3, 2}, empty = {0, 0, 0, 0}, wider = {0, 0, 4, 2};
    static const DWORD targets[] = {0x01, 0x03, 0x04, 0x09, 0x0a, 0x0c, 0x0e, 0x0f, 0x10, 0x1d};
    static const DWORD stages[] = {SIZED, FORMATTED, RESOLVED, COLORED, COPIED};
    DWORD i, j, count = sizeof formats / sizeof *formats;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    source.table = source_table;
    wic = factory();
    answer = ODD;
    for (i = 0; i < count; i++) {
        plain("to24", 3, 0x0c, i, 3, 2, 3, 2, NULL);
        plain("own", 0, 0, i, 3, 2, 0, 0, NULL);
    }
    for (i = 0; i < sizeof targets / sizeof *targets; i++) {
        for (j = 0; j < count; j++) {
            if (formats[j].bits == 24 || formats[j].bits == 8 || (formats[j].bits == 32 && j < 16)) {
                plain("conv", 3, targets[i], j, 3, 2, 3, 2, NULL);
            }
        }
    }
    for (i = 0; i < count; i++) {
        if (formats[i].bits == 24) {
            plain("big", 3, 0x0c, i, 13, 19, 13, 19, NULL);
            plain("bigconv", 3, 0x0f, i, 13, 19, 13, 19, NULL);
            plain("all", 3, 0x0c, i, 3, 2, 3, 2, NULL);
            plain("rect-whole", 3, 0x0c, i, 3, 2, 3, 2, &whole);
            plain("no-size", 2, 0x0c, i, 3, 2, 0, 0, NULL);
            plain("no-format", 1, 0x0c, i, 3, 2, 3, 2, NULL);
            plain("part", 3, 0x0c, i, 3, 2, 2, 2, &part);
            plain("no-size-part", 2, 0x0c, i, 3, 2, 0, 0, &part);
            plain("neither-part", 0, 0x0c, i, 3, 2, 0, 0, &part);
            plain("source-wider", 3, 0x0c, i, 3, 2, 2, 2, NULL);
            plain("source-taller", 3, 0x0c, i, 3, 2, 3, 1, NULL);
            plain("source-narrower", 3, 0x0c, i, 3, 2, 4, 2, NULL);
            plain("source-shorter", 3, 0x0c, i, 3, 2, 3, 3, NULL);
            plain("outside", 3, 0x0c, i, 3, 2, 3, 2, &outside);
            plain("empty", 3, 0x0c, i, 3, 2, 3, 2, &empty);
            plain("rect-wider", 3, 0x0c, i, 3, 2, 3, 2, &wider);
            put("two\r\n");
            format_at = i;
            wide = 3;
            high = 2;
            opened(3, 0x0c, 3, 2);
            written(&lines);
            written(&lines);
            written(&lines);
            finish();
            for (j = 0; j < sizeof stages / sizeof *stages; j++) {
                put("fail ");
                number(stages[j]);
                put("\r\n");
                opened(0, 0, 0, 0);
                fail_at = stages[j];
                skipped = 0;
                copies_left = 0;
                written(NULL);
                fail_at = NEVER;
                written(NULL);
                finish();
            }
            put("fail-second-copy\r\n");
            high = 19;
            wide = 13;
            opened(3, 0x0c, 13, 19);
            fail_at = COPIED;
            copies_left = 1;
            written(NULL);
            fail_at = NEVER;
            written(NULL);
            finish();
        }
    }
    RELEASE(wic);
    ExitProcess(42);
}
