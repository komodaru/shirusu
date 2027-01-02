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

static unsigned char wide[8192];

static unsigned char out8[1024];
static unsigned char bgr[4096];

typedef unsigned short WCHAR;
typedef struct { unsigned short vt, r1, r2, r3; DWORD lo, hi; } VAR;
static unsigned char blob[64];

static void set(void *writer, const char *label, const WCHAR *name, unsigned short vt, DWORD lo, DWORD hi) {
    VAR v = {0};
    v.vt = vt;
    v.lo = lo;
    v.hi = hi;
    called(label, CALL2(writer, 7, name, &v));
}

static void *made_palette(const DWORD *colors, DWORD count) {
    void *palette = NULL;
    CALL1(wic, NEW_PALETTE_SLOT, &palette);
    CALL2(palette, 4, colors, count);
    return palette;
}

static void one_frame(void) {
    GUID index8 = format_of_code(0x04);
    CALL1(frame, F_PALETTE, palette_of(4));
    CALL2(frame, F_SIZE, 2, 2);
    CALL1(frame, F_FORMAT, &index8);
    called(" pixels", CALL4(frame, 10, 2, 2, 4, wide));
}

static void vec(void *writer, const char *label, const WCHAR *name, const unsigned char *data, DWORD n) {
    set(writer, label, name, 0x1011, n, (DWORD)data);
}

static void begin(const char *name, void **writer) {
    plain(name);
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    called(" get", CALL1(frame, 13, writer));
}

static void tells(void *writer) {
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
    static unsigned char netscape[] = "NETSCAPE2.0";
    static unsigned char other[] = "OTHERAPP1.0";
    static unsigned char loop[] = {3, 1, 5, 0, 0};
    static const DWORD CLEARED[] = {0xff000000, 0xffff0000, 0x00000000, 0xff0000ff};
    void *writer = NULL, *global = NULL, *cleared, *second = NULL;
    VAR v = {0};
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < 4; i++) {
        wide[i] = (unsigned char)i;
    }
    cleared = made_palette(CLEARED, 4);

    plain("early");
    writer = NULL;
    called(" get", CALL1(frame, 13, &writer));
    CALL1(frame, F_INITIALIZE, bag);
    called(" get", CALL1(frame, 13, &writer));
    tells(writer);
    v.vt = 18;
    v.lo = 7;
    called(" noname", CALL2(writer, 7, NULL, &v));
    called(" novalue", CALL2(writer, 7, L"/grctlext/Delay", NULL));
    set(writer, " ui4", L"/grctlext/Delay", 19, 7, 0);
    set(writer, " item", L"/grctlext/Nothing", 18, 7, 0);
    set(writer, " block", L"/nothing/Delay", 18, 7, 0);
    vec(writer, " short", L"/appext/Application", netscape, 10);
    vec(writer, " long", L"/appext/Application", netscape, 12);
    {
        static unsigned char bad[] = {2, 7, 0, 0};
        vec(writer, " run", L"/appext/Data", bad, 4);
    }
    one_frame();
    finish();

    begin("comment-app-delay", &writer);
    set(writer, " comment", L"/commentext/TextEntry", 30, (DWORD)"c", 0);
    vec(writer, " d", L"/appext/Data", loop, 5);
    vec(writer, " a", L"/appext/Application", netscape, 11);
    set(writer, " delay", L"/grctlext/Delay", 18, 7, 0);
    one_frame();
    finish();

    begin("app-comment-app2", &writer);
    vec(writer, " a", L"/appext/Application", netscape, 11);
    vec(writer, " d", L"/appext/Data", loop, 5);
    set(writer, " comment", L"/commentext/TextEntry", 30, (DWORD)"c", 0);
    vec(writer, " a1", L"/[1]appext/Application", other, 11);
    vec(writer, " d1", L"/[1]appext/Data", loop, 5);
    vec(writer, " a0", L"/appext/Application", other, 11);
    set(writer, " comment2", L"/commentext/TextEntry", 30, (DWORD)"dd", 0);
    one_frame();
    finish();

    begin("place", &writer);
    set(writer, " left", L"/imgdesc/Left", 18, 3, 0);
    set(writer, " top", L"/imgdesc/Top", 18, 1, 0);
    set(writer, " width", L"/imgdesc/Width", 18, 9, 0);
    set(writer, " interlace", L"/imgdesc/InterlaceFlag", 11, 0xffff, 0);
    one_frame();
    finish();

    plain("transparent-comment");
    CALL1(frame, F_INITIALIZE, bag);
    CALL1(frame, 13, &writer);
    set(writer, " comment", L"/commentext/TextEntry", 30, (DWORD)"c", 0);
    CALL1(frame, F_PALETTE, cleared);
    one_frame();
    finish();

    plain("transparent-override");
    CALL1(frame, F_INITIALIZE, bag);
    CALL1(frame, F_PALETTE, cleared);
    CALL1(frame, 13, &writer);
    set(writer, " comment", L"/commentext/TextEntry", 30, (DWORD)"c", 0);
    set(writer, " flag", L"/grctlext/TransparencyFlag", 11, 0, 0);
    set(writer, " index", L"/grctlext/TransparentColorIndex", 17, 1, 0);
    set(writer, " disposal", L"/grctlext/Disposal", 17, 9, 0);
    set(writer, " input", L"/grctlext/UserInputFlag", 11, 0xffff, 0);
    one_frame();
    finish();

    plain("global");
    CALL1(encoder, 7, cleared);
    called(" get", CALL1(encoder, 12, &global));
    tells(global);
    set(global, " resolution", L"/logscrdesc/ColorResolution", 17, 3, 0);
    set(global, " background", L"/logscrdesc/BackgroundColorIndex", 17, 2, 0);
    set(global, " width", L"/logscrdesc/Width", 18, 9, 0);
    set(global, " aspect", L"/logscrdesc/PixelAspectRatio", 17, 5, 0);
    set(global, " comment", L"/commentext/TextEntry", 30, (DWORD)"g", 0);
    set(global, " delay", L"/grctlext/Delay", 18, 5, 0);
    vec(global, " a", L"/appext/Application", netscape, 11);
    vec(global, " d", L"/appext/Data", loop, 5);
    CALL1(frame, F_INITIALIZE, bag);
    CALL1(frame, 13, &writer);
    set(writer, " disposal", L"/grctlext/Disposal", 17, 1, 0);
    one_frame();
    set(global, " late", L"/commentext/TextEntry", 30, (DWORD)"z", 0);
    set(writer, " latef", L"/commentext/TextEntry", 30, (DWORD)"z", 0);
    finish();

    {
        static unsigned char bad[] = {3, 7, 0, 0};
        begin("unended-data", &writer);
        vec(writer, " a", L"/appext/Application", netscape, 11);
        vec(writer, " d", L"/appext/Data", bad, 4);
        one_frame();
        finish();
        begin("empty-data", &writer);
        vec(writer, " a", L"/appext/Application", netscape, 11);
        vec(writer, " d", L"/appext/Data", bad, 0);
        one_frame();
        finish();
    }

    begin("refused-keeps-block", &writer);
    set(writer, " comment", L"/commentext/TextEntry", 18, 7, 0);
    vec(writer, " short", L"/appext/Application", netscape, 10);
    set(writer, " left", L"/imgdesc/Left", 19, 7, 0);
    set(writer, " delay", L"/grctlext/Nothing", 18, 7, 0);
    vec(writer, " d", L"/appext/Data", loop, 5);
    one_frame();
    finish();

    begin("null-value", &writer);
    called(" novalue", CALL2(writer, 7, L"/grctlext/Delay", NULL));
    called(" noname", CALL2(writer, 7, NULL, &v));
    one_frame();
    finish();

    begin("after-two", &writer);
    set(writer, " delay", L"/grctlext/Delay", 18, 7, 0);
    one_frame();
    CALL0(frame, F_COMMIT);
    CALL2(encoder, ENC_FRAME, &frame, &bag);
    CALL1(frame, F_INITIALIZE, bag);
    one_frame();
    finish();

    begin("lifetime", &writer);
    line(" addref", CALL0(writer, 1));
    line(" release", CALL0(writer, 2));
    CALL1(frame, 13, &second);
    line(" same", second == writer);
    line(" release2", CALL0(second, 2));
    set(writer, " delay", L"/grctlext/Delay", 18, 7, 0);
    line(" release1", CALL0(writer, 2));
    one_frame();
    finish();
    RELEASE(wic);
    ExitProcess(42);
}
