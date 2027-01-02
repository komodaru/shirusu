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

static unsigned char data[700];

void entry(void) {
    static unsigned char netscape[] = "NETSCAPE2.0";
    void *writer = NULL, *global = NULL;
    DWORD i, n;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < 4; i++) {
        wide[i] = (unsigned char)i;
    }

    /* Application の長さと Data の形 */
    begin("app-lengths", &writer);
    vec(writer, " a10", L"/appext/Application", netscape, 10);
    vec(writer, " a12", L"/appext/Application", netscape, 12);
    vec(writer, " a11", L"/appext/Application", netscape, 11);
    for (n = 0; n < 8; n++) {
        static unsigned char t[8][6] = {{0}, {1, 7}, {2, 7, 8}, {2, 7}, {1, 7, 0}, {1, 7, 1, 8}, {3, 1, 5, 0}, {0, 0}};
        static DWORD len[8] = {1, 2, 3, 2, 3, 4, 4, 2};
        line("case", n);
        vec(writer, " data", L"/appext/Data", t[n], len[n]);
    }
    vec(writer, " empty", L"/appext/Data", data, 0);
    closed();

    begin("app-only", &writer);
    vec(writer, " a", L"/appext/Application", netscape, 11);
    one_frame();
    finish();

    begin("data-only", &writer);
    {
        static unsigned char t[] = {1, 7, 1, 8};
        vec(writer, " d", L"/appext/Data", t, 4);
    }
    one_frame();
    finish();

    begin("data-long", &writer);
    data[0] = 255;
    for (i = 1; i < 256; i++) {
        data[i] = 9;
    }
    data[256] = 2;
    data[257] = 4;
    data[258] = 5;
    vec(writer, " d", L"/appext/Data", data, 259);
    vec(writer, " a", L"/appext/Application", netscape, 11);
    one_frame();
    finish();

    /* 順: 後から決めた塊の並び */
    begin("order", &writer);
    set(writer, " comment", L"/commentext/TextEntry", 30, (DWORD)"c1", 0);
    vec(writer, " a", L"/appext/Application", netscape, 11);
    set(writer, " delay", L"/grctlext/Delay", 18, 7, 0);
    set(writer, " interlace", L"/imgdesc/InterlaceFlag", 11, 0xffff, 0);
    one_frame();
    finish();

    begin("order2", &writer);
    set(writer, " delay", L"/grctlext/Delay", 18, 7, 0);
    set(writer, " comment", L"/commentext/TextEntry", 30, (DWORD)"c2", 0);
    set(writer, " comment", L"/commentext/TextEntry", 30, (DWORD)"c3", 0);
    set(writer, " second", L"/[1]commentext/TextEntry", 30, (DWORD)"c4", 0);
    one_frame();
    finish();

    begin("gce", &writer);
    set(writer, " disposal", L"/grctlext/Disposal", 17, 9, 0);
    set(writer, " input", L"/grctlext/UserInputFlag", 11, 0xffff, 0);
    set(writer, " flag", L"/grctlext/TransparencyFlag", 11, 0xffff, 0);
    set(writer, " index", L"/grctlext/TransparentColorIndex", 17, 200, 0);
    one_frame();
    finish();

    begin("desc", &writer);
    set(writer, " width", L"/imgdesc/Width", 18, 7, 0);
    set(writer, " height", L"/imgdesc/Height", 18, 8, 0);
    set(writer, " lct", L"/imgdesc/LocalColorTableFlag", 11, 0, 0);
    set(writer, " size", L"/imgdesc/LocalColorTableSize", 17, 5, 0);
    set(writer, " sort", L"/imgdesc/SortFlag", 11, 0xffff, 0);
    one_frame();
    finish();

    plain("screen");
    called(" get", CALL1(encoder, 12, &global));
    set(global, " flag", L"/logscrdesc/GlobalColorTableFlag", 11, 0xffff, 0);
    set(global, " res", L"/logscrdesc/ColorResolution", 17, 5, 0);
    set(global, " sort", L"/logscrdesc/SortFlag", 11, 0xffff, 0);
    set(global, " tsize", L"/logscrdesc/GlobalColorTableSize", 17, 3, 0);
    set(global, " back", L"/logscrdesc/BackgroundColorIndex", 17, 3, 0);
    set(global, " aspect", L"/logscrdesc/PixelAspectRatio", 17, 49, 0);
    set(global, " height", L"/logscrdesc/Height", 18, 11, 0);
    CALL1(frame, F_INITIALIZE, bag);
    one_frame();
    finish();

    plain("remove");
    CALL1(encoder, 12, &global);
    CALL1(frame, F_INITIALIZE, bag);
    CALL1(frame, 13, &writer);
    set(writer, " delay", L"/grctlext/Delay", 18, 7, 0);
    set(writer, " comment", L"/commentext/TextEntry", 30, (DWORD)"c5", 0);
    called(" remove-item", CALL1(writer, 8, L"/grctlext/Delay"));
    called(" remove-block", CALL1(writer, 8, L"/commentext"));
    called(" remove-none", CALL1(writer, 8, L"/appext"));
    set(global, " delay", L"/grctlext/Delay", 18, 5, 0);
    one_frame();
    finish();

    plain("two-frames");
    CALL1(encoder, 12, &global);
    set(global, " comment", L"/commentext/TextEntry", 30, (DWORD)"g", 0);
    CALL1(frame, F_INITIALIZE, bag);
    one_frame();
    CALL0(frame, F_COMMIT);
    set(global, " late", L"/appext/Application", 0x1011, 11, (DWORD)netscape);
    CALL2(encoder, ENC_FRAME, &frame, &bag);
    CALL1(frame, F_INITIALIZE, bag);
    CALL1(frame, 13, &writer);
    set(writer, " delay", L"/grctlext/Delay", 18, 9, 0);
    one_frame();
    finish();
    RELEASE(wic);
    ExitProcess(42);
}
