/* GIF のエンコーダーの呼び出しの順、複数の絵、絵の設定の入れ物、解像度、透過色を持つ全体の表を測る。 */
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
static const DWORD COLORS[] = {0xff000000, 0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff, 0x00123456, 0xff808080, 0x80abcdef};

static void *palette_of(DWORD count) {
    void *palette = NULL;
    CALL1(wic, NEW_PALETTE_SLOT, &palette);
    CALL2(palette, 4, COLORS, count);
    return palette;
}

static void format_told(DWORD code) {
    GUID format = format_of_code(code);
    called(" format", CALL1(frame, F_FORMAT, &format));
    line(" chosen", format.data4[7]);
}


typedef unsigned short wchar_t;
typedef struct { DWORD type; unsigned short vt, cf; DWORD hint; wchar_t *name; BYTE clsid[16]; } OPTION;
IMPORT void WINAPI CoTaskMemFree(void *memory);

static void plain(const char *name) {
    start(name);
    container = &GIF;
    opened();
}

static void put_name(const wchar_t *name) {
    DWORD j;
    for (j = 0; name[j]; j++) {
        char c[2] = {(char)name[j], 0};
        put(c);
    }
}

static void listing(void) {
    DWORD count = 0xcccccccc, got = 0xcccccccc, i;
    OPTION options[24];
    plain("bag");
    called(" count", CALL1(bag, 5, &count));
    line("  n", count);
    if (count != 0 && count != 0xcccccccc) {
        called(" info", CALL4(bag, 6, 0, count, options, &got));
        line("  got", got);
        for (i = 0; i < count; i++) {
            put("option ");
            put_name(options[i].name);
            put("\r\n");
            line(" type", options[i].type);
            line(" vt", options[i].vt);
            line(" hint", options[i].hint);
            CoTaskMemFree(options[i].name);
        }
    }
    closed();
}

/* 大きさ w x h の絵を、色 colors 個のパレット (0 は無し) で書けるまで進める。 */
static void set_up(DWORD w, DWORD h, DWORD colors) {
    void *palette = colors ? palette_of(colors) : NULL;
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    called(" size", CALL2(frame, F_SIZE, w, h));
    format_told(0x04);
    if (palette != NULL) {
        called(" palette", CALL1(frame, F_PALETTE, palette));
        RELEASE(palette);
    }
}

static void lines(DWORD w, DWORD h) {
    called(" pixels", CALL4(frame, F_PIXELS, h, w, w * h, pixels));
}

static void fill_pixels(DWORD colors) {
    DWORD i;
    for (i = 0; i < sizeof pixels; i++) {
        pixels[i] = (unsigned char)(i % colors);
    }
}

static void stale(void) {
    void *first, *second = NULL, *other = NULL;
    void *second_bag = NULL, *other_bag = NULL, *palette;
    plain("stale");
    fill_pixels(4);
    called(" early-frame", CALL2(encoder, ENC_FRAME, &other, &other_bag));
    line("  made", other != NULL);
    set_up(3, 2, 4);
    called(" busy-frame", CALL2(encoder, ENC_FRAME, &other, &other_bag));
    lines(3, 2);
    called(" framecommit", CALL0(frame, F_COMMIT));
    called(" next", CALL2(encoder, ENC_FRAME, &second, &second_bag));
    first = frame;
    palette = palette_of(4);
    called(" old-initialize", CALL1(first, F_INITIALIZE, bag));
    called(" old-size", CALL2(first, F_SIZE, 3, 2));
    {
        GUID format = format_of_code(0x04);
        called(" old-format", CALL1(first, F_FORMAT, &format));
    }
    called(" old-palette", CALL1(first, F_PALETTE, palette));
    called(" old-pixels", CALL4(first, F_PIXELS, 1, 3, 3, pixels));
    called(" old-commit", CALL0(first, F_COMMIT));
    frame = second;
    set_up(3, 2, 4);
    called(" old-commit-open", CALL0(first, F_COMMIT));
    called(" old-pixels-open", CALL4(first, F_PIXELS, 1, 3, 3, pixels));
    lines(3, 2);
    called(" commit-early", CALL0(encoder, ENC_COMMIT));
    called(" framecommit", CALL0(frame, F_COMMIT));
    called(" commit", CALL0(encoder, ENC_COMMIT));
    called(" commit-again", CALL0(encoder, ENC_COMMIT));
    called(" after-frame", CALL2(encoder, ENC_FRAME, &other, &other_bag));
    called(" after-pixels", CALL4(frame, F_PIXELS, 1, 3, 3, pixels));
    file();
    RELEASE(palette);
    RELEASE(first);
    RELEASE(bag);
    bag = second_bag;
    closed();
}

static void short_frames(void) {
    plain("no-frame-commit");
    called(" commit", CALL0(encoder, ENC_COMMIT));
    closed();
    plain("no-pixels");
    set_up(3, 2, 4);
    called(" framecommit", CALL0(frame, F_COMMIT));
    called(" commit", CALL0(encoder, ENC_COMMIT));
    file();
    closed();
    plain("no-size");
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    called(" pixels", CALL4(frame, F_PIXELS, 1, 3, 3, pixels));
    called(" framecommit", CALL0(frame, F_COMMIT));
    called(" commit", CALL0(encoder, ENC_COMMIT));
    file();
    closed();
    plain("part");
    fill_pixels(4);
    set_up(3, 3, 4);
    lines(3, 1);
    called(" framecommit", CALL0(frame, F_COMMIT));
    called(" over", CALL4(frame, F_PIXELS, 3, 3, 9, pixels));
    called(" rest", CALL4(frame, F_PIXELS, 2, 3, 6, pixels));
    called(" framecommit", CALL0(frame, F_COMMIT));
    called(" commit", CALL0(encoder, ENC_COMMIT));
    file();
    closed();
}

static void resolved(const char *name, DWORD x, DWORD y) {
    plain(name);
    fill_pixels(4);
    set_up(3, 2, 4);
    called(" resolution", CALL4(frame, F_RESOLUTION, 0, x, 0, y));
    lines(3, 2);
    finish();
}

static void *made_palette(const DWORD *colors, DWORD count) {
    void *palette = NULL;
    CALL1(wic, NEW_PALETTE_SLOT, &palette);
    CALL2(palette, 4, colors, count);
    return palette;
}

static void clear_global(const char *name, DWORD local) {
    static const DWORD CLEAR[] = {0xff000000, 0x00ff0000, 0xff0000ff};
    void *palette = made_palette(CLEAR, 3);
    plain(name);
    fill_pixels(3);
    called(" global", CALL1(encoder, ENC_PALETTE, palette));
    set_up(3, 2, 0);
    if (local) {
        called(" palette", CALL1(frame, F_PALETTE, palette));
    }
    lines(3, 2);
    finish();
    RELEASE(palette);
}

static void palettes(void) {
    static const DWORD ONE[] = {0xff123456};
    void *palette = made_palette(ONE, 1);
    void *empty = NULL;
    CALL1(wic, NEW_PALETTE_SLOT, &empty);
    plain("one");
    fill_pixels(1);
    set_up(3, 2, 0);
    called(" palette", CALL1(frame, F_PALETTE, palette));
    lines(3, 2);
    finish();
    plain("one-global");
    called(" global", CALL1(encoder, ENC_PALETTE, palette));
    set_up(3, 2, 0);
    lines(3, 2);
    finish();
    RELEASE(palette);
    palette = palette_of(4);
    plain("late-global");
    fill_pixels(4);
    set_up(3, 2, 4);
    called(" global", CALL1(encoder, ENC_PALETTE, palette));
    lines(3, 1);
    called(" global-written", CALL1(encoder, ENC_PALETTE, palette));
    called(" palette-written", CALL1(frame, F_PALETTE, palette));
    called(" size-written", CALL2(frame, F_SIZE, 3, 2));
    called(" initialize-written", CALL1(frame, F_INITIALIZE, bag));
    lines(3, 1);
    finish();
    plain("odd-arguments");
    called(" global-null", CALL1(encoder, ENC_PALETTE, NULL));
    called(" global-empty", CALL1(encoder, ENC_PALETTE, empty));
    called(" contexts", CALL2(encoder, ENC_CONTEXTS, 0, NULL));
    called(" thumbnail", CALL1(encoder, ENC_THUMBNAIL, NULL));
    called(" preview", CALL1(encoder, ENC_PREVIEW, NULL));
    {
        GUID told = format_of_code(0);
        called(" container", CALL1(encoder, ENC_CONTAINER, &told));
        bytes("  guid", (const unsigned char *)&told, 16);
    }
    {
        void *writer = NULL;
        called(" metadata", CALL1(encoder, ENC_METADATA, &writer));
        line("  made", writer != NULL);
        if (writer != NULL) {
            RELEASE(writer);
        }
    }
    called(" frame-palette-early", CALL1(frame, F_PALETTE, palette));
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    called(" frame-palette-null", CALL1(frame, F_PALETTE, NULL));
    called(" frame-palette-empty", CALL1(frame, F_PALETTE, empty));
    called(" frame-contexts", CALL2(frame, F_CONTEXTS, 0, NULL));
    called(" frame-thumbnail", CALL1(frame, F_THUMBNAIL, NULL));
    {
        void *writer = NULL;
        called(" frame-metadata", CALL1(frame, F_METADATA, &writer));
        line("  made", writer != NULL);
        if (writer != NULL) {
            RELEASE(writer);
        }
    }
    closed();
    RELEASE(palette);
    RELEASE(empty);
}

static void sized_pair(const char *name, DWORD w, DWORD h, DWORD w2, DWORD h2) {
    void *second = NULL, *second_bag = NULL, *palette = palette_of(4);
    plain(name);
    fill_pixels(4);
    set_up(w, h, 4);
    lines(w, h);
    called(" framecommit", CALL0(frame, F_COMMIT));
    called(" next", CALL2(encoder, ENC_FRAME, &second, &second_bag));
    RELEASE(frame);
    RELEASE(bag);
    frame = second;
    bag = second_bag;
    set_up(w2, h2, 4);
    lines(w2, h2);
    finish();
    RELEASE(palette);
}


static void next_frame(void) {
    void *second = NULL, *second_bag = NULL;
    called(" next", CALL2(encoder, ENC_FRAME, &second, &second_bag));
    RELEASE(frame);
    RELEASE(bag);
    frame = second;
    bag = second_bag;
}


/* 絵の局所の表は first と second の色 (0 は決めない)。global は始めの全体の表、later は 1 枚目の後の全体の表。 */
static const DWORD SETS[][4] = {
    {0, 0, 0, 0},
    {0xff000000, 0xffff0000, 0xff00ff00, 0xff0000ff},
    {0xffffffff, 0x00808080, 0xff0000ff, 0xff123456},
    {0xff654321, 0xffff00ff, 0xff00ffff, 0xffffff00},
    {0xff000000, 0x00ff0000, 0xff00ff00, 0xff0000ff},
    {0xff000000, 0xffff0000, 0x0000ff00, 0xff0000ff},
};

static void set_global(DWORD set) {
    void *palette = made_palette(SETS[set], 4);
    called(" global", CALL1(encoder, ENC_PALETTE, palette));
    RELEASE(palette);
}

static void one_frame(DWORD set, DWORD w, DWORD h) {
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    called(" size", CALL2(frame, F_SIZE, w, h));
    format_told(0x04);
    if (set != 0) {
        void *palette = made_palette(SETS[set], 4);
        called(" palette", CALL1(frame, F_PALETTE, palette));
        RELEASE(palette);
    }
    lines(w, h);
}

static void frames(const char *name, DWORD global, DWORD later, DWORD first, DWORD second, DWORD third) {
    plain(name);
    fill_pixels(4);
    if (global) {
        set_global(global);
    }
    one_frame(first, 3, 2);
    called(" framecommit", CALL0(frame, F_COMMIT));
    if (later) {
        set_global(later);
    }
    next_frame();
    one_frame(second, 3, 2);
    if (third < 4) {
        called(" framecommit", CALL0(frame, F_COMMIT));
        next_frame();
        one_frame(third, 3, 2);
    }
    finish();
}

static void screen(const char *name, DWORD w, DWORD h, DWORD w2, DWORD h2, DWORD w3, DWORD h3) {
    plain(name);
    fill_pixels(4);
    one_frame(1, w, h);
    file();
    called(" framecommit", CALL0(frame, F_COMMIT));
    next_frame();
    one_frame(1, w2, h2);
    file();
    called(" framecommit", CALL0(frame, F_COMMIT));
    file();
    next_frame();
    one_frame(1, w3, h3);
    file();
    finish();
}




static void frame_palette(DWORD set) {
    void *palette = made_palette(SETS[set], 4);
    called(" palette", CALL1(frame, F_PALETTE, palette));
    RELEASE(palette);
}

/* 絵の色を決めた後、書く前に、全体か絵の色を替える。 */
static void before_writing(const char *name, DWORD global, DWORD frame_set, DWORD later_global, DWORD later_frame) {
    plain(name);
    fill_pixels(4);
    if (global) {
        set_global(global);
    }
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    called(" size", CALL2(frame, F_SIZE, 3, 2));
    format_told(0x04);
    if (frame_set) {
        frame_palette(frame_set);
    }
    if (later_global) {
        set_global(later_global);
    }
    if (later_frame) {
        frame_palette(later_frame);
    }
    lines(3, 2);
    finish();
}

void entry(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    before_writing("frame-then-global", 0, 5, 2, 0);
    before_writing("frame-twice", 1, 5, 0, 1);
    before_writing("global-twice", 2, 0, 1, 0);
    before_writing("global-only-twice", 2, 0, 5, 0);
    RELEASE(wic);
    ExitProcess(42);
}
