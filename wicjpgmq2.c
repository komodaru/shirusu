/* WIC の PNG のメタデータの書き手: 受ける名前と型、書かれるチャンクと順。 */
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


static const GUID JPEG = {0x19e4a5aa, 0x5662, 0x4fc5, {0xa0, 0xc0, 0x17, 0x58, 0x02, 0x8e, 0x10, 0x57}};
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

static const GUID *container = &JPEG;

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
    GUID bgr = format_of_code(0x0c);
    CALL2(frame, F_SIZE, 2, 2);
    CALL1(frame, F_FORMAT, &bgr);
    called(" pixels", CALL4(frame, 10, 2, 6, 12, wide));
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

static char big[70000];
void entry(void) {
    void *writer = NULL;
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    container = &JPEG;
    for (i = 0; i < sizeof wide; i++) {
        wide[i] = (unsigned char)(i * 20);
    }
    begin("empty-str", &writer);
    set(writer, " c", L"/com/TextEntry", 30, (DWORD)"", 0);
    one_frame();
    finish();
    begin("high", &writer);
    set(writer, " c", L"/com/TextEntry", 30, (DWORD)"\xe9\x82\xa0", 0);
    one_frame();
    finish();
    begin("lpwstr-ascii", &writer);
    set(writer, " c", L"/com/TextEntry", 31, (DWORD)L"abc", 0);
    one_frame();
    finish();
    begin("lpwstr-then-good", &writer);
    set(writer, " c", L"/com/TextEntry", 31, (DWORD)L"abc", 0);
    set(writer, " d", L"/com/TextEntry", 30, (DWORD)"ok", 0);
    one_frame();
    finish();
    begin("good-then-lpwstr", &writer);
    set(writer, " d", L"/com/TextEntry", 30, (DWORD)"ok", 0);
    set(writer, " c", L"/com/TextEntry", 31, (DWORD)L"abc", 0);
    one_frame();
    finish();
    begin("wrong-then-good", &writer);
    set(writer, " c", L"/com/TextEntry", 18, 3, 0);
    set(writer, " d", L"/com/TextEntry", 30, (DWORD)"ok", 0);
    one_frame();
    finish();
    begin("bstr", &writer);
    set(writer, " c", L"/com/TextEntry", 8, (DWORD)L"abc", 0);
    one_frame();
    finish();
    begin("null", &writer);
    set(writer, " c", L"/com/TextEntry", 30, 0, 0);
    one_frame();
    finish();
    begin("name-unknown", &writer);
    set(writer, " c", L"/com/Nothing", 30, (DWORD)"x", 0);
    one_frame();
    finish();
    begin("name-unknown-then", &writer);
    set(writer, " c", L"/com/Nothing", 30, (DWORD)"x", 0);
    set(writer, " d", L"/com/TextEntry", 30, (DWORD)"ok", 0);
    one_frame();
    finish();
    begin("block-only", &writer);
    set(writer, " c", L"/com", 30, (DWORD)"x", 0);
    one_frame();
    finish();
    begin("lower", &writer);
    set(writer, " c", L"/com/textentry", 30, (DWORD)"lc", 0);
    set(writer, " d", L"/COM/TEXTENTRY", 30, (DWORD)"uc", 0);
    one_frame();
    finish();
    begin("skip", &writer);
    set(writer, " c", L"/[1]com/TextEntry", 30, (DWORD)"x", 0);
    one_frame();
    finish();
    begin("ifd-com", &writer);
    set(writer, " i", L"/app1/ifd/{ushort=274}", 18, 6, 0);
    set(writer, " c", L"/com/TextEntry", 30, (DWORD)"after", 0);
    one_frame();
    finish();
    begin("com-ifd", &writer);
    set(writer, " c", L"/com/TextEntry", 30, (DWORD)"first", 0);
    set(writer, " i", L"/app1/ifd/{ushort=274}", 18, 6, 0);
    one_frame();
    finish();
    begin("after-pixels", &writer);
    one_frame();
    set(writer, " c", L"/com/TextEntry", 30, (DWORD)"late", 0);
    finish();
    begin("twice", &writer);
    set(writer, " c", L"/com/TextEntry", 30, (DWORD)"one", 0);
    one_frame();
    set(writer, " d", L"/com/TextEntry", 30, (DWORD)"two", 0);
    finish();
    for (i = 0; i < 65533; i++) {
        big[i] = 'a';
    }
    begin("max", &writer);
    set(writer, " c", L"/com/TextEntry", 30, (DWORD)big, 0);
    one_frame();
    called(" framecommit", CALL0(frame, F_COMMIT));
    called(" commit", CALL0(encoder, ENC_COMMIT));
    bytes(" head", target, 32);
    closed();
    big[65533] = 'a';
    begin("over", &writer);
    set(writer, " c", L"/com/TextEntry", 30, (DWORD)big, 0);
    one_frame();
    called(" framecommit", CALL0(frame, F_COMMIT));
    called(" commit", CALL0(encoder, ENC_COMMIT));
    bytes(" head", target, 32);
    closed();
    begin("nopixels", &writer);
    set(writer, " c", L"/com/TextEntry", 30, (DWORD)"x", 0);
    finish();
    RELEASE(wic);
    ExitProcess(42);
}
