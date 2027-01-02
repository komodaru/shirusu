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

static unsigned char samples[1024];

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

static unsigned char samples[8192];

static void *source_of(DWORD code, DWORD w, DWORD h, DWORD bits, void *palette) {
    GUID format = format_of_code(code);
    DWORD stride = (w * bits + 7) / 8;
    void *made = NULL;
    CALL7(wic, 20, w, h, &format, stride, stride * h, samples, &made);
    if (palette != NULL) {
        CALL1(made, IBITMAP_PALETTE, palette);
    }
    return made;
}

static void written_from(const char *name, DWORD code, DWORD bits, DWORD w, DWORD h, void *source_palette, void *global, void *local) {
    void *source = source_of(code, w, h, bits, source_palette);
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
    RELEASE(source);
}

/* 色が n 通りの BGR の絵 (w x h)。 */
static void colors_in(DWORD step, DWORD n) {
    DWORD i;
    for (i = 0; i < 2048; i++) {
        DWORD c = (i % n) * step;
        samples[3 * i] = (unsigned char)c;
        samples[3 * i + 1] = (unsigned char)(c >> 8);
        samples[3 * i + 2] = (unsigned char)(c >> 16);
    }
}

static void bytes_in(DWORD step) {
    DWORD i;
    for (i = 0; i < sizeof samples; i++) {
        samples[i] = (unsigned char)(i * step);
    }
}

void entry(void) {
    void *four, *sixteen;
    DWORD i;
    static DWORD many[16];
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < 16; i++) {
        many[i] = 0xff000000 | (i * 0x100f11);
    }
    many[3] = 0x00ff0000;
    four = palette_of(4);
    sixteen = made_palette(many, 16);
    colors_in(0x030507, 5);
    written_from("bgr-five", 0x0c, 24, 5, 3, NULL, NULL, NULL);
    colors_in(0x010203, 300);
    written_from("bgr-many", 0x0c, 24, 30, 20, NULL, NULL, NULL);
    colors_in(0x030507, 5);
    written_from("bgr-five-local", 0x0c, 24, 5, 3, NULL, NULL, four);
    written_from("bgr-five-global", 0x0c, 24, 5, 3, NULL, four, NULL);
    bytes_in(1);
    written_from("gray8", 0x08, 8, 20, 14, NULL, NULL, NULL);
    written_from("gray4", 0x07, 4, 6, 4, NULL, NULL, NULL);
    written_from("black", 0x05, 1, 9, 3, NULL, NULL, NULL);
    bytes_in(0x11);
    written_from("index8", 0x04, 8, 4, 4, sixteen, NULL, NULL);
    written_from("index4", 0x03, 4, 4, 4, sixteen, NULL, NULL);
    written_from("index8-local", 0x04, 8, 4, 4, sixteen, NULL, four);
    written_from("index8-global", 0x04, 8, 4, 4, sixteen, four, NULL);
    bytes_in(37);
    written_from("bgra", 0x0f, 32, 4, 3, NULL, NULL, NULL);
    RELEASE(wic);
    ExitProcess(42);
}
