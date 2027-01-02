/* IWICBitmapEncoder の PNG: 画素を直接書いて保存する形。書き出したファイルのバイト、形式の選ばれ方、誤った順の呼び出しの答え、
 * 流れの位置と区切り、参照の数を測る。 */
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

static const GUID PNG = {0x19e4a5aa, 0x5662, 0x4fc5, {0xa0, 0xc0, 0x17, 0x58, 0x02, 0x8e, 0x10, 0x57}};
static const GUID IID_ENCODER = {0x00000103, 0xa8f2, 0x4877, {0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94}};
static const GUID IID_ENCODE = {0x00000105, 0xa8f2, 0x4877, {0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94}};
static const GUID IID_BAG = {0x22f55882, 0x280b, 0x11d0, {0xa8, 0xa9, 0x00, 0xa0, 0xc9, 0x0c, 0x20, 0x04}};
static const GUID MICROSOFT = {0xf0e749ca, 0xedef, 0x4589, {0xa7, 0x3a, 0xee, 0x0e, 0x62, 0x6a, 0x2a, 0x2b}};
static const GUID NOTHING = {1, 2, 3, {4, 5, 6, 7, 8, 9, 10, 11}};
static const GUID OTHERS[] = {
    {0x49ca140e, 0xcab6, 0x493b, {0x9d, 0xdf, 0x60, 0x18, 0x7c, 0x37, 0x53, 0x2a}},
    {0xa1182111, 0x186d, 0x4d42, {0xbc, 0x6a, 0x9c, 0x83, 0x03, 0xa8, 0xdf, 0xf9}},
    {0xe6cd0116, 0xeeba, 0x4161, {0xaa, 0x85, 0x27, 0xdd, 0x9f, 0xb3, 0xa8, 0x95}},
    {0xa5022b24, 0x7109, 0x443b, {0x99, 0x48, 0x25, 0xb6, 0xed, 0x8f, 0x39, 0xfd}},
    {0x1339f224, 0x6bfe, 0x4c3e, {0x93, 0x02, 0xe4, 0xf3, 0xa6, 0xd0, 0xca, 0x2a}},
    {0xa884022a, 0xaf13, 0x4c16, {0xb7, 0x46, 0x61, 0x9b, 0xf6, 0x18, 0xb8, 0x78}},
    {0x05ec7c2b, 0xf1e6, 0x4961, {0xad, 0x46, 0xe1, 0xcc, 0x81, 0x0a, 0x87, 0xd2}},
    {0xf5c7ad2d, 0x6a8d, 0x43dd, {0xa7, 0xa8, 0xa2, 0x99, 0x35, 0x26, 0x1a, 0xe9}},
    {0x837d6738, 0x208a, 0x43e0, {0x89, 0x95, 0x79, 0xab, 0x74, 0x40, 0x74, 0x02}},
    {0x356de33c, 0x54d2, 0x4a23, {0xbb, 0x04, 0x9b, 0x7b, 0xf9, 0xb1, 0xd4, 0x2d}},
    {0x4c9c9f45, 0x1d89, 0x4e31, {0x9b, 0xc7, 0x69, 0x34, 0x3a, 0x0d, 0xca, 0x69}},
    {0x3cc4a650, 0xa527, 0x4d37, {0xa9, 0x16, 0x31, 0x42, 0xc7, 0xeb, 0xed, 0xba}},
    {0xb8145053, 0x2116, 0x49f0, {0x88, 0x35, 0xed, 0x84, 0x4b, 0x20, 0x5c, 0x51}},
    {0x91b4db54, 0x2df9, 0x42f0, {0xb4, 0x49, 0x29, 0x09, 0xbb, 0x3d, 0xf8, 0x8e}},
    {0x9c215c5d, 0x1acc, 0x4f0e, {0xa4, 0xbc, 0x70, 0xfb, 0x3a, 0xe8, 0xfd, 0x28}},
    {0xff95ba6e, 0x11e0, 0x4263, {0xbb, 0x45, 0x01, 0x72, 0x1f, 0x34, 0x60, 0xa4}},
    {0x25238d72, 0xfcf9, 0x4522, {0xb5, 0x14, 0x55, 0x78, 0xe5, 0xad, 0x55, 0xe0}},
    {0x1562ff7c, 0xd352, 0x46f9, {0x97, 0x9e, 0x42, 0x97, 0x6b, 0x79, 0x22, 0x46}},
    {0xe605a384, 0xb468, 0x46ce, {0xbb, 0x2e, 0x36, 0xf1, 0x80, 0xe6, 0x43, 0x13}},
    {0x8c518e8e, 0xa4ec, 0x468b, {0xae, 0x70, 0xc9, 0xa3, 0x5a, 0x9c, 0x55, 0x30}},
    {0xe3fed78f, 0xe8db, 0x4acf, {0x84, 0xc1, 0xe9, 0x7f, 0x61, 0x36, 0xb3, 0x27}},
    {0xd98c6b95, 0x3efe, 0x47d6, {0xbb, 0x25, 0xeb, 0x17, 0x48, 0xab, 0x0c, 0xf1}},
    {0x00de6b9a, 0xc101, 0x434b, {0xb5, 0x02, 0xd0, 0x16, 0x5e, 0xe1, 0x12, 0x2c}},
    {0x58ad26c2, 0xc623, 0x4d9d, {0xb3, 0x20, 0x38, 0x7e, 0x49, 0xf8, 0xc4, 0x42}}};

static unsigned char target[1048576];
static unsigned char pixels[256];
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

static void clear(void) {
    fill(target, 0xee, sizeof target);
}

/* 流れ・エンコーダー・枠を作る。枠は初期化の前。 */
static void opened(void) {
    stream = encoder = frame = bag = NULL;
    clear();
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, target, sizeof target);
    CALL3(wic, ENCODER, &PNG, NULL, &encoder);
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

static void ready(DWORD code, DWORD w, DWORD h) {
    GUID format = format_of_code(code);
    CALL1(frame, F_INITIALIZE, bag);
    CALL2(frame, F_SIZE, w, h);
    CALL1(frame, F_FORMAT, &format);
    SetLastError(MARK);
}

static HRESULT write_lines(DWORD lines, DWORD stride, DWORD size) {
    return CALL4(frame, F_PIXELS, lines, stride, size, pixels);
}

static void start(const char *name) {
    put(name);
    put("\r\n");
}

static void *palette_of(DWORD count, DWORD first) {
    static DWORD colors[32];
    void *palette = NULL;
    DWORD i;
    for (i = 0; i < 32; i++) {
        colors[i] = 0xff000000u + i * 0x010203u;
    }
    colors[0] = first;
    colors[1] = 0x80112233u;
    CALL1(wic, NEW_PALETTE, &palette);
    if (count != 0) {
        CALL2(palette, PALETTE_CUSTOM, colors, count);
    }
    SetLastError(MARK);
    return palette;
}

static unsigned char img[64 * 64 * 4];

static void one(DWORD code, DWORD w, DWORD h, DWORD bpp, int pattern) {
    GUID format = format_of_code(code);
    DWORD stride = (w * bpp + 7) / 8, x, y;
    unsigned seed = 1;
    for (y = 0; y < h; y++) {
        for (x = 0; x < stride; x++) {
            seed = seed * 1103515245u + 12345u;
            img[y * stride + x] = pattern == 0 ? 0x80 : pattern == 1 ? (unsigned char)(x * 7 + y * 13) : (unsigned char)(seed >> 16);
        }
    }
    start("case");
    line(" code", code);
    line(" w", w);
    line(" h", h);
    line(" pattern", pattern);
    opened();
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    called(" size", CALL2(frame, F_SIZE, w, h));
    called(" format", CALL1(frame, F_FORMAT, &format));
    put(" got ");
    put_format(&format);
    put_byte(format.data4[7]);
    put("\r\n");
    called(" pixels", CALL4(frame, F_PIXELS, h, stride, stride * h, img));
    line("  at", position());
    finish();
}

static void chosen_formats(void) {
    DWORD c;
    for (c = 0x01; c <= 0x30; c++) {
        GUID format = format_of_code(c);
        opened();
        CALL1(frame, F_INITIALIZE, bag);
        put("format ");
        put_byte(c);
        put(" ");
        put_hex((DWORD)CALL1(frame, F_FORMAT, &format));
        put(" ");
        put_byte(format.data4[7]);
        put("\r\n");
        closed();
    }
}

int _fltused = 1;
static unsigned char large[600 * 3 * 400];

static void timing(DWORD code, DWORD w, DWORD h, DWORD bpp, DWORD step, int noisy) {
    GUID format = format_of_code(code);
    DWORD stride = (w * bpp + 7) / 8, done, i;
    unsigned seed = 1;
    for (i = 0; i < stride * h; i++) {
        seed = seed * 1103515245u + 12345u;
        large[i] = noisy ? (unsigned char)(seed >> 16) : (unsigned char)(i / 7);
    }
    start("timing");
    line(" code", code);
    line(" w", w);
    line(" h", h);
    line(" step", step);
    line(" noisy", noisy);
    opened();
    CALL1(frame, F_INITIALIZE, bag);
    CALL2(frame, F_SIZE, w, h);
    CALL1(frame, F_FORMAT, &format);
    for (done = 0; done < h; done += step) {
        DWORD lines = h - done < step ? h - done : step;
        CALL4(frame, F_PIXELS, lines, stride, stride * lines, large + done * stride);
        line(" at", position());
    }
    called(" framecommit", CALL0(frame, F_COMMIT));
    line(" at", position());
    called(" commit", CALL0(encoder, ENC_COMMIT));
    line(" at", position());
    closed();
}

static void resolution(double x, double y) {
    const DWORD *a = (const DWORD *)&x, *b = (const DWORD *)&y;
    GUID format = format_of_code(0x0c);
    start("resolution");
    opened();
    CALL1(frame, F_INITIALIZE, bag);
    CALL2(frame, F_SIZE, 3, 2);
    CALL1(frame, F_FORMAT, &format);
    called(" set", CALL4(frame, F_RESOLUTION, a[0], a[1], b[0], b[1]));
    called(" pixels", write_lines(2, 12, 24));
    finish();
}

void entry(void) {
    DWORD i;
    static const double dpi[] = {96.0, 72.0, 96.5, 96.49, 0.4, 0.5, 1.0, 65535.0, 65536.0, 1e9, 0.0, -1.0};
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < sizeof pixels; i++) {
        pixels[i] = (unsigned char)(i * 37 + 11);
    }
    timing(0x0c, 600, 400, 24, 400, 1);
    timing(0x0c, 600, 400, 24, 8, 1);
    timing(0x0c, 600, 400, 24, 16, 1);
    timing(0x0c, 600, 400, 24, 7, 1);
    timing(0x08, 600, 400, 8, 8, 1);
    timing(0x0c, 16, 400, 24, 1, 0);
    for (i = 0; i < sizeof dpi / sizeof *dpi; i++) {
        resolution(dpi[i], dpi[i]);
    }
    resolution(100.0, 200.0);
    {
        start("empty");
        opened();
        CALL1(frame, F_INITIALIZE, bag);
        called(" framecommit", CALL0(frame, F_COMMIT));
        called(" commit", CALL0(encoder, ENC_COMMIT));
        file();
        closed();
        start("unfinished");
        opened();
        CALL1(frame, F_INITIALIZE, bag);
        CALL2(frame, F_SIZE, 3, 3);
        {
            GUID format = format_of_code(0x0c);
            CALL1(frame, F_FORMAT, &format);
        }
        called(" pixels", write_lines(2, 12, 24));
        called(" framecommit", CALL0(frame, F_COMMIT));
        called(" commit", CALL0(encoder, ENC_COMMIT));
        file();
        closed();
    }
    ExitProcess(42);
}
