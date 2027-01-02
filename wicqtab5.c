/* エンコーダーの絵の設定の IPropertyBag2: 並ぶ性質、読み書き、Initialize の答えと、設定どおりに書き出すファイル。 */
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
#define F_COMMIT 12
#define F_METADATA 13

static unsigned char target[65536];
int _fltused = 1;
static void *stream;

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

static unsigned char img[64 * 64 * 4];

typedef unsigned short wchar_t;
typedef struct { DWORD type; unsigned short vt, cf; DWORD hint; wchar_t *name; BYTE clsid[16]; } OPTION;
typedef struct { unsigned short vt, r1, r2, r3; DWORD value, high; } VAR;

IMPORT void WINAPI CoTaskMemFree(void *memory);

static const GUID JPEG_C = {0x19e4a5aa, 0x5662, 0x4fc5, {0xa0, 0xc0, 0x17, 0x58, 0x02, 0x8e, 0x10, 0x57}};
static const GUID PNG_C = {0x1b7cfaf4, 0x713f, 0x473c, {0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf}};
static const GUID BMP_C = {0x0af1d87e, 0xfcfe, 0x4188, {0xbd, 0xeb, 0xa7, 0x90, 0x64, 0x71, 0xcb, 0xe3}};

static void *made, *boxed, *picture, *backing;

static void opening(const GUID *container) {
    CALL1(wic, NEW_STREAM, &backing);
    CALL2(backing, STREAM_FROM_MEMORY, target, sizeof target);
    CALL3(wic, 8, container, NULL, &made);
    CALL2(made, 3, backing, 2);
    CALL2(made, 10, &picture, &boxed);
    SetLastError(MARK);
}

static void shutting(void) {
    RELEASE(boxed);
    RELEASE(picture);
    RELEASE(made);
    RELEASE(backing);
}

static void put_name(const wchar_t *name) {
    DWORD j;
    for (j = 0; name[j]; j++) {
        char c[2] = {(char)name[j], 0};
        put(c);
    }
}

static void shown(const VAR *value) {
    line("  vt", value->vt);
    line("  value", value->value);
    line("  high", value->high);
}

static void read_one(const wchar_t *name) {
    OPTION option = {0};
    VAR value = {0, 0x1111, 0x2222, 0x3333, 0x44444444u, 0x55555555u};
    HRESULT errors = 0x66666666;
    option.name = (wchar_t *)name;
    put("read ");
    put_name(name);
    put("\r\n");
    called(" hr", CALL5(boxed, 3, 1, &option, NULL, &value, &errors));
    line("  errors", errors);
    shown(&value);
}

static DWORD where(void) {
    DWORD at[2] = {0, 0};
    CALL4(backing, STREAM_SEEK, 0, 0, 1, at);
    return at[0];
}

typedef struct {
    unsigned short dims, features;
    DWORD element, locks;
    void *data;
    DWORD count;
    long lower;
} ARRAY;

static int tv[130];
static unsigned char hv[300];

/* name の設定に、大きさ element の要素が count 個の配列を書き、8x8 の絵を書き出す。 */
static void tabled(const wchar_t *name, DWORD vt, DWORD element, const void *values, DWORD count, float quality, DWORD code, long lower) {
    static ARRAY array;
    OPTION options[2] = {{0}, {0}};
    VAR written[2] = {{0}, {0}};
    GUID format = format_of_code(code);
    DWORD i, seed = 1, n = 0, stride = code == 8 ? 16 : 48;
    union { float f; DWORD d; } bits;
    array.dims = 1;
    array.features = 0;
    array.element = element;
    array.locks = 0;
    array.data = (void *)values;
    array.count = count;
    array.lower = lower;
    options[n].name = name;
    written[n].vt = (unsigned short)vt;
    written[n].value = (DWORD)&array;
    n++;
    if (quality >= 0) {
        bits.f = quality;
        options[n].name = L"ImageQuality";
        written[n].vt = 4;
        written[n].value = bits.d;
        n++;
    }
    for (i = 0; i < sizeof target; i++) {
        target[i] = 0;
    }
    for (i = 0; i < stride * 16; i++) {
        seed = seed * 1103515245u + 12345u;
        img[i] = (unsigned char)(seed >> 16);
    }
    line("table", vt);
    line(" count", count);
    line(" code", code);
    opening(&JPEG_C);
    SetLastError(MARK);
    called(" write", CALL3(boxed, 4, n, options, written));
    called(" init", CALL1(picture, F_INITIALIZE, boxed));
    CALL2(picture, F_SIZE, 16, 16);
    CALL1(picture, F_FORMAT, &format);
    called(" pixels", CALL4(picture, F_PIXELS, 16, stride, stride * 16, img));
    called(" frame", CALL0(picture, F_COMMIT));
    CALL0(made, 11);
    line(" length", where());
    bytes(" file", target, where() < 4096 ? where() : 0);
    shutting();
}


static const unsigned char dc_counts[16] = {0, 2, 3, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0};
static const unsigned char ac_counts[16] = {0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7d};

static void filled(DWORD counted, const unsigned char *counts, DWORD values) {
    DWORD i, n = 0, run, size;
    for (i = 0; i < 300; i++) {
        hv[i] = 0;
    }
    for (i = 0; i < counted; i++) {
        hv[i] = counts[i];
    }
    if (values == 12) {
        for (i = 0; i < 12; i++) {
            hv[counted + i] = (unsigned char)(11 - i);
        }
        return;
    }
    for (run = 0; run < 16; run++) {
        for (size = 0; size < 11; size++) {
            if (size != 0 || run == 0 || run == 15) {
                hv[counted + n++] = (unsigned char)((run << 4) | size);
            }
        }
    }
}

static void dc(DWORD total, DWORD first, DWORD top) {
    DWORD i;
    for (i = 0; i < 300; i++) {
        hv[i] = 0;
    }
    hv[0] = (unsigned char)first;
    for (i = 1; i < 16 && total; i++) {
        DWORD n = i < 4 ? 2 : 1;
        if (n > total) {
            n = total;
        }
        if (i < 12) {
            hv[i] = (unsigned char)n;
        }
        total -= n;
    }
    for (i = 0; i < 12; i++) {
        hv[12 + i] = (unsigned char)i;
    }
    if (top) {
        hv[23] = (unsigned char)top;
    }
}

static void bad(DWORD lines, DWORD slot) {
    static ARRAY array;
    OPTION options[1] = {{0}};
    VAR written[1] = {{0}};
    GUID format = format_of_code(0x0c);
    DWORD i;
    for (i = 0; i < sizeof target; i++) {
        target[i] = 0;
    }
    array.dims = 1;
    array.element = 1;
    array.data = hv;
    array.count = 24;
    options[0].name = L"JpegLumaDcHuffmanTable";
    written[0].vt = 0x2011;
    written[0].value = (DWORD)&array;
    line("table", lines);
    line(" count", slot);
    line(" code", 0x0c);
    opening(&JPEG_C);
    CALL3(boxed, 4, 1, options, written);
    CALL1(picture, F_INITIALIZE, boxed);
    CALL2(picture, F_SIZE, 16, 32);
    CALL1(picture, F_FORMAT, &format);
    SetLastError(MARK);
    called(" first", CALL4(picture, F_PIXELS, lines, 48, 48 * lines, img));
    called(" again", CALL4(picture, F_PIXELS, lines, 48, 48 * lines, img));
    called(" frame", CALL0(picture, F_COMMIT));
    called(" encoder", CALL0(made, 11));
    line(" length", where());
    bytes(" file", target, where() < 4096 ? where() : 0);
    shutting();
}

static void full(DWORD one, DWORD two, DWORD values) {
    DWORD i;
    for (i = 0; i < 300; i++) {
        hv[i] = 0;
    }
    hv[0] = (unsigned char)one;
    hv[1] = (unsigned char)two;
    for (i = 0; i < values; i++) {
        hv[12 + i] = (unsigned char)i;
    }
}

void entry(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    full(1, 2, 3);
    bad(4, 0);
    full(0, 4, 4);
    bad(4, 0);
    full(1, 1, 2);
    bad(4, 0);
    full(2, 0, 2);
    bad(32, 0);
    full(0, 0, 0);
    bad(4, 0);
    bad(16, 0);
    ExitProcess(42);
}
