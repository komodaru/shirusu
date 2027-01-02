/* GIF の絵への WriteSource: 源の形式ごとの色の決め方と番号。 */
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
#define IBITMAP_PALETTE 9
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

static void start(const char *name) {
    put(name);
    put("\r\n");
}

static const GUID GIF = {0x1f8a5601, 0x7d4d, 0x4cbd, {0x9c, 0x82, 0x1b, 0xc8, 0xd4, 0xee, 0xb9, 0xa5}};
static const DWORD COLORS[] = {0xff000000, 0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff, 0x00123456, 0xff808080, 0x80abcdef};

static void *palette_of(DWORD count) {
    void *palette = NULL;
    CALL1(wic, NEW_PALETTE_SLOT, &palette);
    CALL2(palette, 4, COLORS, count);
    return palette;
}

typedef unsigned short wchar_t;
typedef struct { DWORD type; unsigned short vt, cf; DWORD hint; wchar_t *name; BYTE clsid[16]; } OPTION;
IMPORT void WINAPI CoTaskMemFree(void *memory);

static void plain(const char *name) {
    start(name);
    container = &GIF;
    opened();
}

static void *made_palette(const DWORD *colors, DWORD count) {
    void *palette = NULL;
    CALL1(wic, NEW_PALETTE_SLOT, &palette);
    CALL2(palette, 4, colors, count);
    return palette;
}

static unsigned char wide[8192];

static const GUID WIDE_RGB[3] = {
    {0xd98c6b95, 0x3efe, 0x47d6, {0xbb, 0x25, 0xeb, 0x17, 0x48, 0xab, 0x0c, 0xf1}},
    {0xf5c7ad2d, 0x6a8d, 0x43dd, {0xa7, 0xa8, 0xa2, 0x99, 0x35, 0x26, 0x1a, 0xe9}},
    {0x3cc4a650, 0xa527, 0x4d37, {0xa9, 0x16, 0x31, 0x42, 0xc7, 0xeb, 0xed, 0xba}},
};

static void *source_of(DWORD code, DWORD w, DWORD h, DWORD bits, void *palette) {
    GUID format = code >= 0x100 ? WIDE_RGB[code - 0x100] : format_of_code(code);
    DWORD stride = (w * bits + 7) / 8;
    void *made = NULL;
    CALL7(wic, 20, w, h, &format, stride, stride * h, wide, &made);
    if (palette != NULL) {
        CALL1(made, IBITMAP_PALETTE, palette);
    }
    return made;
}

static void bytes_in(DWORD step) {
    DWORD i;
    for (i = 0; i < sizeof wide; i++) {
        wide[i] = (unsigned char)(i * step);
    }
}

static unsigned char out8[1024];
static unsigned char bgr[4096];

struct step {
    DWORD code, bits, w, h, fill;
    void *source_palette, *local;
    DWORD pixels;
};

static void frames_of(const char *name, void *global, const struct step *steps, DWORD count) {
    DWORD i;
    plain(name);
    if (global != NULL) {
        called(" global", CALL1(encoder, ENC_PALETTE, global));
    }
    for (i = 0; i < count; i++) {
        if (i != 0) {
            CALL2(encoder, ENC_FRAME, &frame, &bag);
        }
        bytes_in(steps[i].fill);
        called(" initialize", CALL1(frame, F_INITIALIZE, bag));
        if (steps[i].local != NULL) {
            called(" palette", CALL1(frame, F_PALETTE, steps[i].local));
        }
        if (steps[i].pixels) {
            GUID index8 = format_of_code(0x04);
            called(" size", CALL2(frame, F_SIZE, steps[i].w, steps[i].h));
            called(" format", CALL1(frame, F_FORMAT, &index8));
            called(" pixels", CALL4(frame, 10, steps[i].h, steps[i].w, steps[i].w * steps[i].h, wide));
        } else {
            void *source = source_of(steps[i].code, steps[i].w, steps[i].h, steps[i].bits, steps[i].source_palette);
            called(" source", CALL2(frame, F_SOURCE, source, NULL));
            RELEASE(source);
        }
        if (i + 1 != count) {
            called(" framecommit", CALL0(frame, F_COMMIT));
        }
    }
    finish();
}

void entry(void) {
    static const DWORD CLEARED[] = {0xff000000, 0xffff0000, 0x00000000, 0xff0000ff};
    static const DWORD HALF[] = {0xff000000, 0x7fff0000, 0x8000ff00, 0xff0000ff};
    static struct step s[3];
    static DWORD many[16];
    void *four, *cleared, *sixteen, *half;
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < 16; i++) {
        many[i] = 0xff000000 | (i * 0x100f11);
    }
    sixteen = made_palette(many, 16);
    cleared = made_palette(CLEARED, 4);
    half = made_palette(HALF, 4);
    four = palette_of(4);
#define STEP(n, c, b, ww, hh, f, sp, lp, p) s[n].code = c; s[n].bits = b; s[n].w = ww; s[n].h = hh; s[n].fill = f; s[n].source_palette = sp; s[n].local = lp; s[n].pixels = p
#define ONE(name, global, c, b, ww, hh, f, sp, lp) STEP(0, c, b, ww, hh, f, sp, lp, 0); frames_of(name, global, s, 1)
    ONE("index1", NULL, 0x01, 1, 9, 3, 0x1b, sixteen, NULL);
    ONE("index1-half", NULL, 0x01, 1, 9, 3, 0x1b, half, NULL);
    ONE("index2", NULL, 0x02, 2, 9, 3, 0x1b, sixteen, NULL);
    ONE("index4-half", NULL, 0x03, 4, 8, 3, 0x1b, half, NULL);
    ONE("index4-local", NULL, 0x03, 4, 4, 4, 0x11, sixteen, four);
    ONE("index4-global", four, 0x03, 4, 4, 4, 0x11, sixteen, NULL);
    ONE("index8", NULL, 0x04, 8, 4, 4, 0x11, sixteen, NULL);
    ONE("index8-local", NULL, 0x04, 8, 4, 4, 0x11, sixteen, four);
    ONE("index8-global", four, 0x04, 8, 4, 4, 0x11, sixteen, NULL);
    ONE("black", NULL, 0x05, 1, 9, 3, 1, NULL, NULL);
    ONE("gray2", NULL, 0x06, 2, 9, 3, 0x1b, NULL, NULL);
    ONE("gray4", NULL, 0x07, 4, 6, 4, 1, NULL, NULL);
    ONE("gray8", NULL, 0x08, 8, 20, 14, 1, NULL, NULL);
    ONE("bgr555", NULL, 0x09, 16, 6, 4, 37, NULL, NULL);
    ONE("bgr565", NULL, 0x0a, 16, 6, 4, 37, NULL, NULL);
    ONE("gray16", NULL, 0x0b, 16, 6, 4, 37, NULL, NULL);
    ONE("bgr24", NULL, 0x0c, 24, 30, 20, 7, NULL, NULL);
    ONE("bgr24-local", NULL, 0x0c, 24, 5, 3, 37, NULL, four);
    ONE("rgb24", NULL, 0x0d, 24, 6, 4, 37, NULL, NULL);
    ONE("bgr32", NULL, 0x0e, 32, 6, 4, 37, NULL, NULL);
    ONE("bgra", NULL, 0x0f, 32, 6, 4, 37, NULL, NULL);
    ONE("bgra-local", NULL, 0x0f, 32, 6, 4, 37, NULL, four);
    ONE("bgra-cleared", NULL, 0x0f, 32, 6, 4, 37, NULL, cleared);
    ONE("bgra-global", four, 0x0f, 32, 6, 4, 37, NULL, NULL);
    ONE("pbgra", NULL, 0x10, 32, 6, 4, 37, NULL, NULL);
    ONE("pbgra-local", NULL, 0x10, 32, 6, 4, 37, NULL, four);
    ONE("rgb32", NULL, 0x100, 32, 6, 4, 37, NULL, NULL);
    ONE("rgba32", NULL, 0x101, 32, 6, 4, 37, NULL, NULL);
    ONE("rgba32-local", NULL, 0x101, 32, 6, 4, 37, NULL, four);
    ONE("prgba32", NULL, 0x102, 32, 6, 4, 37, NULL, NULL);
    ONE("rgb48", NULL, 0x15, 48, 6, 4, 37, NULL, NULL);
    ONE("rgba64", NULL, 0x16, 64, 6, 4, 37, NULL, NULL);
    ONE("rgba64-local", NULL, 0x16, 64, 6, 4, 37, NULL, four);
    RELEASE(wic);
    ExitProcess(42);
}
