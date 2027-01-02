/* GIF のエンコーダー。画素の形式の選び方、パレット、大域と局所の色の表、圧縮したバイトを測る。 */
#include "wicfile.h"

IMPORT HRESULT WINAPI CreateStreamOnHGlobal(HANDLE memory, int delete_on_release, void **stream);

#define ENCODER 8
#define ENC_INITIALIZE 3
#define ENC_CONTAINER 4
#define ENC_CONTEXTS 6
#define ENC_PALETTE 7
#define ENC_THUMBNAIL 8
#define ENC_PREVIEW 9
#define ENC_FRAME 10
#define ENC_COMMIT 11
#define ENC_METADATA 12
#define F_INITIALIZE 3
#define F_SIZE 4
#define F_RESOLUTION 5
#define F_FORMAT 6
#define F_CONTEXTS 7
#define F_PALETTE 8
#define F_THUMBNAIL 9
#define F_PIXELS 10
#define F_SOURCE 11
#define F_COMMIT 12
#define F_METADATA 13
#define NEW_PALETTE_SLOT 9

static const GUID BMP = {0x0af1d87e, 0xfcfe, 0x4188, {0xbd, 0xeb, 0xa7, 0x90, 0x64, 0x71, 0xcb, 0xe3}};

static unsigned char target[65536];
static unsigned char pixels[8192];
static void *stream, *encoder, *frame, *bag;

static DWORD position(void) {
    DWORD at[2] = {0xffffffffu, 0};
    if (stream != NULL) {
        CALL4(stream, STREAM_SEEK, 0, 0, 1, at);
    }
    return at[0];
}

static void called(const char *label, HRESULT hr) {
    DWORD error = GetLastError();
    put(label);
    put(" ");
    put_hex((DWORD)hr);
    if (error != MARK) {
        put(" error=");
        put_hex(error);
    }
    put(" at=");
    put_hex(position());
    put("\r\n");
    SetLastError(MARK);
}

static GUID format_of_code(DWORD code) {
    GUID format = WIC_FORMAT(0);
    format.data4[7] = (BYTE)code;
    return format;
}

static const GUID PNG = {0x1b7cfaf4, 0x713f, 0x473c, {0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf}};
static const GUID JPG = {0x19e4a5aa, 0x5662, 0x4fc5, {0xa0, 0xc0, 0x17, 0x58, 0x02, 0x8e, 0x10, 0x57}};
static const GUID *container = &BMP;

static void clear(void) {
    fill(target, 0xee, sizeof target);
}

/* 流れ・エンコーダー・枠を作る。枠は初期化の前。 */
static void opened(void) {
    stream = encoder = frame = bag = NULL;
    clear();
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, target, sizeof target);
    CALL3(wic, ENCODER, container, NULL, &encoder);
    CALL2(encoder, ENC_INITIALIZE, stream, 2);
    CALL2(encoder, ENC_FRAME, &frame, &bag);
    SetLastError(MARK);
}

static void closed(void) {
    if (bag != NULL) {
        RELEASE(bag);
    }
    if (frame != NULL) {
        RELEASE(frame);
    }
    if (encoder != NULL) {
        RELEASE(encoder);
    }
    if (stream != NULL) {
        RELEASE(stream);
    }
    stream = encoder = frame = bag = NULL;
}

static void file(void) {
    DWORD end = position();
    bytes(" file", target, end < sizeof target ? end : 0);
}

static void finish(void) {
    called(" framecommit", CALL0(frame, F_COMMIT));
    called(" commit", CALL0(encoder, ENC_COMMIT));
    file();
    closed();
}

static HRESULT write_lines(DWORD lines, DWORD stride, DWORD size) {
    return CALL4(frame, F_PIXELS, lines, stride, size, pixels);
}

static void start(const char *name) {
    put(name);
    put("\r\n");
}

static unsigned char samples[1024];

/* 大きさ w x h、形式 code の WIC のビットマップ。dpi が 0 でなければ解像度を決める。 */
static void *bitmap_of(DWORD code, DWORD w, DWORD h, DWORD bits) {
    GUID format = format_of_code(code);
    DWORD stride = (w * bits + 7) / 8;
    void *made = NULL;
    CALL7(wic, NEW_BITMAP_MEMORY, w, h, &format, stride, stride * h, samples, &made);
    return made;
}

static void source_written(void *source, const int *rect) {
    SetLastError(MARK);
    called(" source", CALL2(frame, F_SOURCE, source, rect));
}

/* set: 1 は大きさ (fw, fh)、2 は形式 code。 */
static void framed(DWORD set, DWORD code, DWORD fw, DWORD fh) {
    GUID format = format_of_code(code);
    opened();
    CALL1(frame, F_INITIALIZE, bag);
    if (set & 1) {
        CALL2(frame, F_SIZE, fw, fh);
    }
    if (set & 2) {
        CALL1(frame, F_FORMAT, &format);
    }
    SetLastError(MARK);
}


static const GUID GIF = {0x1f8a5601, 0x7d4d, 0x4cbd, {0x9c, 0x82, 0x1b, 0xc8, 0xd4, 0xee, 0xb9, 0xa5}};
static const DWORD COLORS_[] = {0xff000000, 0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff, 0x00123456, 0xff808080, 0x80abcdef};




static DWORD many[256];

static void *palette_from(const DWORD *colors, DWORD count) {
    void *palette = NULL;
    CALL1(wic, NEW_PALETTE_SLOT, &palette);
    CALL2(palette, 4, colors, count);
    return palette;
}

static void frame_in(DWORD w, DWORD h, DWORD colors, void *local, DWORD seed, DWORD parts) {
    DWORD i, at = 0;
    for (i = 0; i < w * h; i++) {
        seed = seed * 1103515245 + 12345;
        pixels[i] = (unsigned char)((seed >> 16) % colors);
    }
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    called(" size", CALL2(frame, F_SIZE, w, h));
    if (local != NULL) {
        called(" palette", CALL1(frame, F_PALETTE, local));
    }
    {
        GUID format = format_of_code(0x04);
        CALL1(frame, F_FORMAT, &format);
        SetLastError(MARK);
    }
    for (i = 0; i < parts; i++) {
        DWORD lines = h / parts;
        called(" pixels", CALL4(frame, F_PIXELS, lines, w, w * lines, pixels + at));
        at += w * lines;
    }
    called(" framecommit", CALL0(frame, F_COMMIT));
}

static void run_frames(const char *name, DWORD w, DWORD h, DWORD colors, void *global, void *first, void *second, DWORD parts) {
    container = &GIF;
    start(name);
    opened();
    if (global != NULL) {
        called(" global", CALL1(encoder, ENC_PALETTE, global));
    }
    frame_in(w, h, colors, first, 1, parts);
    if (second != NULL) {
        RELEASE(bag);
        RELEASE(frame);
        CALL2(encoder, ENC_FRAME, &frame, &bag);
        SetLastError(MARK);
        frame_in(w, h, colors, second, 2, parts);
    }
    called(" commit", CALL0(encoder, ENC_COMMIT));
    file();
    closed();
}

void entry(void) {
    void *four, *three, *sixteen, *all, *clear;
    static const DWORD CLEAR[] = {0x00000000, 0x00ff0000, 0xff0000ff};
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < 256; i++) {
        many[i] = 0xff000000 | (i * 0x010203);
    }
    four = palette_from(COLORS_, 4);
    three = palette_from(COLORS_ + 1, 3);
    sixteen = palette_from(many, 16);
    all = palette_from(many, 256);
    clear = palette_from(CLEAR, 3);
    run_frames("other-local", 5, 4, 3, four, three, NULL, 1);
    run_frames("two", 5, 4, 3, NULL, four, three, 1);
    run_frames("two-global", 5, 4, 4, four, NULL, four, 1);
    run_frames("halves", 16, 8, 16, NULL, sixteen, NULL, 2);
    run_frames("one-wide", 1, 1, 4, NULL, four, NULL, 1);
    run_frames("two-clear", 4, 2, 3, NULL, clear, NULL, 1);
    run_frames("sixteen", 40, 20, 16, NULL, sixteen, NULL, 1);
    run_frames("full", 96, 85, 256, NULL, all, NULL, 1);
    RELEASE(wic);
    ExitProcess(42);
}
