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

static void start(const char *name) {
    put(name);
    put("\r\n");
}

static const GUID GIF = {0x1f8a5601, 0x7d4d, 0x4cbd, {0x9c, 0x82, 0x1b, 0xc8, 0xd4, 0xee, 0xb9, 0xa5}};
static const DWORD COLORS[] = {0xff000000, 0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff, 0x00123456, 0xff808080, 0x80abcdef};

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

static char text[] = "ab";
static WCHAR wtext[] = {'c', 'd', 0};
static unsigned char bytes4[4] = {1, 2, 3, 4};

static void typed(void *writer, const WCHAR *name) {
    static const unsigned short TYPES[] = {0, 16, 17, 18, 19, 2, 3, 11, 30, 31, 0x1011, 0x1010, 20};
    DWORD i;
    for (i = 0; i < sizeof TYPES / sizeof *TYPES; i++) {
        unsigned short vt = TYPES[i];
        VAR v = {0};
        v.vt = vt;
        v.lo = vt == 30 ? (DWORD)text : vt == 31 ? (DWORD)wtext : vt >= 0x1000 ? 4 : 1;
        v.hi = vt >= 0x1000 ? (DWORD)bytes4 : 0;
        put_hex(vt);
        put("=");
        put_hex((DWORD)CALL2(writer, 7, name, &v));
        put(" ");
    }
    put("\r\n");
}

static void all(void *writer) {
    static const WCHAR *const NAMES[] = {
        L"/grctlext/Disposal", L"/grctlext/UserInputFlag", L"/grctlext/TransparencyFlag", L"/grctlext/Delay", L"/grctlext/TransparentColorIndex",
        L"/imgdesc/Left", L"/imgdesc/Top", L"/imgdesc/Width", L"/imgdesc/Height", L"/imgdesc/LocalColorTableFlag", L"/imgdesc/InterlaceFlag",
        L"/imgdesc/SortFlag", L"/imgdesc/LocalColorTableSize", L"/appext/Application", L"/appext/Data", L"/commentext/TextEntry",
        L"/logscrdesc/Signature", L"/logscrdesc/Width", L"/logscrdesc/Height", L"/logscrdesc/GlobalColorTableFlag", L"/logscrdesc/ColorResolution",
        L"/logscrdesc/SortFlag", L"/logscrdesc/GlobalColorTableSize", L"/logscrdesc/BackgroundColorIndex", L"/logscrdesc/PixelAspectRatio",
    };
    DWORD i;
    for (i = 0; i < sizeof NAMES / sizeof *NAMES; i++) {
        line("item", i);
        typed(writer, NAMES[i]);
    }
}

void entry(void) {
    void *writer = NULL, *global = NULL;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    plain("frame-types");
    CALL1(frame, F_INITIALIZE, bag);
    called(" get", CALL1(frame, 13, &writer));
    all(writer);
    closed();
    plain("encoder-types");
    called(" get", CALL1(encoder, 12, &global));
    all(global);
    closed();
    RELEASE(wic);
    ExitProcess(42);
}
