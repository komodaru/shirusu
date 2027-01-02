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

static void got(void *reader, const char *label, const WCHAR *name) {
    VAR v;
    fill((unsigned char *)&v, 0xee, sizeof v);
    v.vt = 0;
    HRESULT hr = CALL2(reader, 5, name, &v);
    called(label, hr);
    if (hr == 0) {
        line(" vt", v.vt);
        line(" lo", v.vt == 0x1011 ? v.lo : v.lo);
        if (v.vt == 0x1011) {
            bytes(" data", (const unsigned char *)v.hi, v.lo);
        }
        if (v.vt == 30) {
            bytes(" data", (const unsigned char *)v.lo, 4);
        }
    }
}

static void shown(void *writer) {
    GUID format = {0};
    WCHAR at[64];
    UINT n = 0;
    called(" container", CALL1(writer, 3, &format));
    bytes(" format", (const unsigned char *)&format, 16);
    called(" location", CALL3(writer, 4, 64, at, &n));
    bytes(" at", (const unsigned char *)at, n * 2);
}

static void one_frame(void) {
    GUID index8 = format_of_code(0x04);
    called(" palette", CALL1(frame, F_PALETTE, palette_of(4)));
    CALL2(frame, F_SIZE, 2, 2);
    CALL1(frame, F_FORMAT, &index8);
    called(" pixels", CALL4(frame, 10, 2, 2, 4, wide));
}

void entry(void) {
    static unsigned char netscape[] = "NETSCAPE2.0";
    static unsigned char loop[] = {3, 1, 5, 0, 0};
    static char text[] = "hello";
    void *writer = NULL, *global = NULL;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    wide[0] = 0;
    wide[1] = 1;
    wide[2] = 2;
    wide[3] = 3;

    plain("frame-writer");
    called(" early", CALL1(frame, 13, &writer));
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    called(" get", CALL1(frame, 13, &writer));
    shown(writer);
    got(writer, " delay-before", L"/grctlext/Delay");
    set(writer, " delay", L"/grctlext/Delay", 18, 50, 0);
    got(writer, " delay-read", L"/grctlext/Delay");
    set(writer, " disposal", L"/grctlext/Disposal", 17, 2, 0);
    set(writer, " delay-ui4", L"/grctlext/Delay", 19, 60, 0);
    set(writer, " left", L"/imgdesc/Left", 18, 3, 0);
    set(writer, " top", L"/imgdesc/Top", 18, 1, 0);
    set(writer, " app", L"/appext/Application", 0x1011, 11, (DWORD)netscape);
    set(writer, " appdata", L"/appext/Data", 0x1011, 5, (DWORD)loop);
    set(writer, " comment", L"/commentext/TextEntry", 30, (DWORD)text, 0);
    set(writer, " unknown", L"/grctlext/Nothing", 18, 1, 0);
    set(writer, " badblock", L"/nothing/x", 18, 1, 0);
    got(writer, " app-read", L"/appext/Application");
    one_frame();
    got(writer, " delay-late", L"/grctlext/Delay");
    set(writer, " delay-late-set", L"/grctlext/Delay", 18, 70, 0);
    finish();

    plain("encoder-writer");
    called(" get", CALL1(encoder, 12, &global));
    shown(global);
    set(global, " app", L"/appext/Application", 0x1011, 11, (DWORD)netscape);
    set(global, " appdata", L"/appext/Data", 0x1011, 5, (DWORD)loop);
    set(global, " comment", L"/commentext/TextEntry", 30, (DWORD)text, 0);
    set(global, " screen", L"/logscrdesc/Width", 18, 9, 0);
    set(global, " delay", L"/grctlext/Delay", 18, 5, 0);
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    one_frame();
    finish();

    plain("empty-writers");
    called(" get", CALL1(encoder, 12, &global));
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    called(" get2", CALL1(frame, 13, &writer));
    one_frame();
    finish();

    plain("delay-only");
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    called(" get", CALL1(frame, 13, &writer));
    set(writer, " delay", L"/grctlext/Delay", 18, 50, 0);
    one_frame();
    finish();
    RELEASE(wic);
    ExitProcess(42);
}
