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

static void probe(const GUID *container, const wchar_t *name) {
    opening(container);
    read_one(name);
    read_one(name);
    shutting();
}

void entry(void) {
    static const wchar_t interlace[] = L"InterlaceOption", quality[] = L"ImageQuality";
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    void *names;
    CALL3(wic, 23, 0x3fu, 0, &names);
    SetLastError(MARK);
    probe(&PNG_C, interlace);
    probe(&JPEG_C, quality);
    ExitProcess(42);
}
