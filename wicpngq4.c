/* WIC の GIF のメタデータの書き手: 受ける名前と型、書かれる塊と順。 */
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

static const GUID PNG = {0x1b7cfaf4, 0x713f, 0x473c, {0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf}};
int _fltused;
static unsigned char target[65536];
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
        opened();
}

static unsigned char wide[8192];

typedef unsigned short WCHAR;
typedef struct { unsigned short vt, r1, r2, r3; DWORD lo, hi; } VAR;

static void set(void *writer, const char *label, const WCHAR *name, unsigned short vt, DWORD lo, DWORD hi) {
    VAR v = {0};
    v.vt = vt;
    v.lo = lo;
    v.hi = hi;
    called(label, CALL2(writer, 7, name, &v));
}

static void one_frame(void) {
    GUID index8 = format_of_code(0x04);
    CALL1(frame, F_PALETTE, palette_of(4));
    CALL2(frame, F_SIZE, 2, 2);
    CALL1(frame, F_FORMAT, &index8);
    called(" pixels", CALL4(frame, 10, 2, 2, 4, wide));
}

static void begin(const char *name, void **writer) {
    plain(name);
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    called(" get", CALL1(frame, 13, writer));
}

__attribute__((unused)) static void tells(void *writer) {
    BYTE guid[16] = {0};
    WCHAR text[8];
    UINT count;
    DWORD room;
    called(" container", CALL1(writer, 3, guid));
    bytes(" guid", guid, 16);
    for (room = 0; room < 4; room++) {
        fill((unsigned char *)text, 0xee, sizeof text);
        count = 0xeeeeeeee;
        called(" location", CALL3(writer, 4, room, text, &count));
        line(" count", count);
        bytes(" text", (unsigned char *)text, 8);
    }
    count = 0;
    called(" sizing", CALL3(writer, 4, 0, NULL, &count));
    line(" count", count);
    called(" nocount", CALL3(writer, 4, 8, text, NULL));
}

void entry(void) {
    void *writer = NULL;
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    container = &PNG;
    for (i = 0; i < 4; i++) {
        wide[i] = (unsigned char)i;
    }
    begin("phys", &writer);
    called(" dpi", ((HRESULT (WINAPI *)(void *, double, double))(*(void ***)frame)[5])(frame, 96.0, 96.0));
    set(writer, " t", L"/tEXt/{str=A}", 30, (DWORD)"1", 0);
    set(writer, " g", L"/gAMA/ImageGamma", 19, 1, 0);
    one_frame();
    finish();
    begin("dup-gama", &writer);
    set(writer, " a", L"/gAMA/ImageGamma", 19, 1, 0);
    set(writer, " b", L"/[1]gAMA/ImageGamma", 19, 2, 0);
    set(writer, " c", L"/[1]tIME/Year", 18, 1, 0);
    one_frame();
    finish();
    begin("plain-name", &writer);
    set(writer, " t", L"/tEXt/Title", 30, (DWORD)"x", 0);
    set(writer, " u", L"/[1]tEXt/{wstr=W}", 30, (DWORD)"y", 0);
    set(writer, " v", L"/[2]tEXt/{str=Ab Cd}", 30, (DWORD)"z", 0);
    set(writer, " w", L"/[3]tEXt/{str=\\/}", 30, (DWORD)"q", 0);
    one_frame();
    finish();
    begin("key79", &writer);
    set(writer, " k", L"/tEXt/{str=kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk}", 30, (DWORD)"x", 0);
    set(writer, " h", L"/hIST/Frequencies", 18, 1, 0);
    one_frame();
    finish();
    begin("srgb-range", &writer);
    set(writer, " s", L"/sRGB/RenderingIntent", 17, 3, 0);
    set(writer, " s4", L"/sRGB/RenderingIntent", 17, 4, 0);
    one_frame();
    finish();
    begin("multi-byte", &writer);
    set(writer, " m", L"/tEXt/{str=A}", 31, (DWORD)L"a\x00ff" L"\x0100\xd83d\xde00" L"b", 0);
    one_frame();
    finish();
    begin("after", &writer);
    one_frame();
    set(writer, " t", L"/tEXt/{str=A}", 30, (DWORD)"1", 0);
    finish();
    plain("encoder");
    {
        void *global = NULL;
        called(" get", CALL1(encoder, 12, &global));
    }
    CALL1(frame, F_INITIALIZE, bag);
    one_frame();
    finish();
    begin("itxt-compressed-empty", &writer);
    set(writer, " k", L"/iTXt/Keyword", 30, (DWORD)"K", 0);
    set(writer, " t", L"/iTXt/TextEntry", 31, (DWORD)L"", 0);
    set(writer, " l", L"/iTXt/LanguageTag", 30, (DWORD)"ja", 0);
    set(writer, " tr", L"/iTXt/TranslatedKeyword", 31, (DWORD)L"\x3042", 0);
    one_frame();
    finish();
    RELEASE(wic);
    ExitProcess(42);
}
