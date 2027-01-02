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

static void *source_of(DWORD code, DWORD w, DWORD h, DWORD bits, void *palette) {
    GUID format = format_of_code(code);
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

static void converted(const char *name, void *source, void *palette) {
    GUID index8 = format_of_code(0x04);
    void *converter = NULL;
    UINT size[2] = {0, 0};
    CALL2(source, 3, &size[0], &size[1]);
    CALL1(wic, 10, &converter);
    called(" initialize", CALL7(converter, 8, source, &index8, 8, palette, 0, 0x40490000, 0));
    fill(out8, 0xee, sizeof out8);
    called(name, CALL4(converter, 7, NULL, size[0], size[0] * size[1], out8));
    bytes(name, out8, size[0] * size[1]);
    RELEASE(converter);
}

static void measured(const char *name, DWORD code, DWORD bits, DWORD w, DWORD h, void *source_palette, void *global, void *local) {
    void *source = source_of(code, w, h, bits, source_palette);
    void *palette = local != NULL ? local : global;
    plain(name);
    if (global != NULL) {
        called(" global", CALL1(encoder, ENC_PALETTE, global));
    }
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    if (local != NULL) {
        called(" palette", CALL1(frame, F_PALETTE, local));
    }
    called(" source", CALL2(frame, F_SOURCE, source, NULL));
    finish();
    if (palette != NULL) {
        converted(" converted", source, palette);
        if (code == 0x0f) {
            GUID bgr24 = format_of_code(0x0c);
            void *converter = NULL, *made = NULL;
            CALL1(wic, 10, &converter);
            CALL7(converter, 8, source, &bgr24, 0, NULL, 0, 0, 0);
            CALL4(converter, 7, NULL, w * 3, w * h * 3, bgr);
            CALL7(wic, 20, w, h, &bgr24, w * 3, w * h * 3, bgr, &made);
            converted(" viabgr", made, palette);
            RELEASE(made);
            RELEASE(converter);
        }
    }
    RELEASE(source);
}

void entry(void) {
    static const DWORD CLEARED[] = {0xff000000, 0xffff0000, 0x00000000, 0xff0000ff};
    static DWORD many[16];
    void *four, *sixteen, *cleared;
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < 16; i++) {
        many[i] = 0xff000000 | (i * 0x100f11);
    }
    sixteen = made_palette(many, 16);
    cleared = made_palette(CLEARED, 4);
    four = palette_of(4);
    bytes_in(0x11);
    measured("index8-none", 0x04, 8, 4, 4, sixteen, NULL, NULL);
    measured("index8-global", 0x04, 8, 4, 4, sixteen, four, NULL);
    measured("index8-local", 0x04, 8, 4, 4, sixteen, NULL, four);
    measured("index4-global", 0x03, 4, 4, 4, sixteen, four, NULL);
    measured("index4-local", 0x03, 4, 4, 4, sixteen, NULL, four);
    measured("index1-local", 0x01, 1, 9, 3, sixteen, NULL, four);
    bytes_in(37);
    measured("bgra-local", 0x0f, 32, 6, 4, NULL, NULL, four);
    measured("bgra-global", 0x0f, 32, 6, 4, NULL, four, NULL);
    measured("bgra-cleared", 0x0f, 32, 6, 4, NULL, NULL, cleared);
    measured("bgr-cleared", 0x0c, 24, 6, 4, NULL, NULL, cleared);
    measured("gray8-local", 0x08, 8, 6, 4, NULL, NULL, four);
    measured("gray8-few", 0x08, 8, 6, 1, NULL, NULL, NULL);
    measured("bgr-two", 0x0c, 24, 2, 1, NULL, NULL, NULL);
    RELEASE(wic);
    ExitProcess(42);
}
