/* IWICBitmapFrameEncode::WriteSource: WIC のビットマップを源にした書き出し。大きさ・形式・解像度の引き継ぎ、矩形、形式の変換、
 * 誤った呼び出しの答えを測る。 */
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

static const GUID BMP = {0x0af1d87e, 0xfcfe, 0x4188, {0xbd, 0xeb, 0xa7, 0x90, 0x64, 0x71, 0xcb, 0xe3}};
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

static unsigned char target[1024];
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
    CALL3(wic, ENCODER, &BMP, NULL, &encoder);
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

static unsigned char samples[1024];

/* 大きさ w x h、形式 code の WIC のビットマップ。dpi が 0 でなければ解像度を決める。 */
static void *bitmap_of(DWORD code, DWORD w, DWORD h, DWORD bits) {
    GUID format = format_of_code(code);
    DWORD stride = (w * bits + 7) / 8;
    void *made = NULL;
    CALL7(wic, NEW_BITMAP_MEMORY, w, h, &format, stride, stride * h, samples, &made);
    return made;
}

static void source_written(void *source, const int *rect) {
    SetLastError(MARK);
    called(" source", CALL2(frame, F_SOURCE, source, rect));
}

/* set: 1 は大きさ (fw, fh)、2 は形式 code。 */
static void framed(DWORD set, DWORD code, DWORD fw, DWORD fh) {
    GUID format = format_of_code(code);
    opened();
    CALL1(frame, F_INITIALIZE, bag);
    if (set & 1) {
        CALL2(frame, F_SIZE, fw, fh);
    }
    if (set & 2) {
        CALL1(frame, F_FORMAT, &format);
    }
    SetLastError(MARK);
}

typedef struct {
    DWORD code, bits;
} KIND;
/* パレットの無い形式。 */
static const KIND KINDS[] = {{0x09, 16}, {0x0a, 16}, {0x0c, 24}, {0x0d, 24}, {0x0e, 32}, {0x0f, 32}, {0x10, 32}};
static const DWORD TARGET_CODES[] = {0x09, 0x0a, 0x0c, 0x0e, 0x0f, 0x10};

static void converted(void) {
    DWORD i, j;
    for (i = 0; i < sizeof KINDS / sizeof *KINDS; i++) {
        void *source = bitmap_of(KINDS[i].code, 3, 2, KINDS[i].bits);
        start("own");
        line("from", KINDS[i].code);
        framed(0, 0, 0, 0);
        source_written(source, NULL);
        finish();
        for (j = 0; j < sizeof TARGET_CODES / sizeof *TARGET_CODES; j++) {
            line("to", TARGET_CODES[j]);
            framed(3, TARGET_CODES[j], 3, 2);
            source_written(source, NULL);
            finish();
        }
        RELEASE(source);
    }
}

static void shaped(const char *name, DWORD set, DWORD fw, DWORD fh, const int *rect) {
    void *source = bitmap_of(0x0c, 5, 4, 24);
    start(name);
    framed(set, 0x0c, fw, fh);
    source_written(source, rect);
    finish();
    RELEASE(source);
}

static void shapes(void) {
    static const int whole[] = {0, 0, 5, 4}, part[] = {1, 1, 2, 2}, lines[] = {0, 1, 5, 2}, outside[] = {4, 0, 3, 2}, beyond[] = {0, 3, 5, 2}, empty[] = {0, 0, 0, 0}, flat[] = {0, 0, 5, 0}, wider[] = {0, 0, 6, 4}, negative[] = {-1, 0, 5, 4}, thin[] = {1, 0, 4, 4};
    shaped("all", 3, 5, 4, NULL);
    shaped("rect-whole", 3, 5, 4, whole);
    shaped("no-size", 2, 0, 0, NULL);
    shaped("no-format", 1, 5, 4, NULL);
    shaped("part", 3, 2, 2, part);
    shaped("no-size-part", 2, 0, 0, part);
    shaped("neither-part", 0, 0, 0, part);
    shaped("source-wider", 3, 3, 4, NULL);
    shaped("source-taller", 3, 5, 2, NULL);
    shaped("source-narrower", 3, 6, 4, NULL);
    shaped("source-shorter", 3, 5, 6, NULL);
    shaped("lines", 3, 5, 4, lines);
    shaped("outside", 3, 3, 2, outside);
    shaped("beyond", 3, 5, 4, beyond);
    shaped("beyond-one", 3, 5, 1, beyond);
    shaped("empty", 3, 5, 4, empty);
    shaped("flat", 3, 5, 4, flat);
    shaped("no-size-empty", 2, 0, 0, empty);
    shaped("rect-wider", 3, 5, 4, wider);
    shaped("no-size-wider", 2, 0, 0, wider);
    shaped("negative", 3, 5, 4, negative);
    shaped("thin", 3, 5, 4, thin);
}

static void sequences(void) {
    static const int top[] = {0, 0, 5, 1}, two[] = {0, 2, 5, 2};

    void *source = bitmap_of(0x0c, 5, 4, 24), *other = bitmap_of(0x0f, 5, 4, 32), *converter = NULL, *clipper = NULL;
    DWORD i;
    start("halves");
    framed(3, 0x0c, 5, 4);
    source_written(source, top);
    source_written(source, top);
    source_written(source, two);
    source_written(source, NULL);
    source_written(source, NULL);
    source_written(source, top);
    finish();
    start("mixed-sources");
    framed(0, 0, 0, 0);
    source_written(source, two);
    source_written(other, NULL);
    finish();
    start("pixels-then-source");
    framed(3, 0x0c, 5, 4);
    called(" pixels", write_lines(1, 16, 16));
    source_written(source, NULL);
    finish();
    start("source-then-pixels");
    framed(0, 0, 0, 0);
    source_written(source, top);
    called(" pixels", write_lines(1, 16, 16));
    finish();
    start("resolution-set");
    framed(3, 0x0c, 5, 4);
    CALL4(frame, F_RESOLUTION, 0, 0x40580000, 0, 0x40520000);
    source_written(source, NULL);
    finish();
    start("resolution-of-source");
    CALL4(other, 10, 0, 0x406c0000, 0, 0x40620000);
    framed(0, 0, 0, 0);
    source_written(other, NULL);
    finish();
    start("resolution-zero");
    CALL4(other, 10, 0, 0, 0, 0);
    framed(0, 0, 0, 0);
    source_written(other, NULL);
    finish();
    start("null-source");
    framed(3, 0x0c, 5, 4);
    source_written(NULL, NULL);
    finish();
    start("unready-source");
    CALL1(wic, NEW_CONVERTER, &converter);
    framed(3, 0x0c, 5, 4);
    source_written(converter, NULL);
    finish();
    start("clipped-source");
    CALL1(wic, NEW_CLIPPER, &clipper);
    CALL2(clipper, INITIALIZE, source, two);
    framed(0, 0, 0, 0);
    source_written(clipper, NULL);
    finish();
    start("uninitialized");
    opened();
    source_written(source, NULL);
    finish();
    start("committed");
    framed(0, 0, 0, 0);
    source_written(source, NULL);
    CALL0(frame, F_COMMIT);
    source_written(source, NULL);
    source_written(NULL, NULL);
    finish();
    start("size-twice");
    framed(0, 0, 0, 0);
    source_written(source, top);
    called(" size", CALL2(frame, F_SIZE, 5, 4));
    {
        GUID g = format_of_code(0x0c);
        called(" format", CALL1(frame, F_FORMAT, &g));
    }
    finish();
    for (i = 0; i < 2; i++) {
        start("refused-then");
        framed(0, 0, 0, 0);
        if (i == 0) {
            static const int empty[] = {0, 0, 0, 0};
            source_written(source, empty);
        } else {
            static const int outside[] = {4, 0, 3, 2};
            source_written(source, outside);
        }
        source_written(other, NULL);
        finish();
    }
    RELEASE(clipper);
    RELEASE(converter);
    RELEASE(other);
    RELEASE(source);
}

void entry(void) {
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < sizeof samples; i++) {
        samples[i] = (unsigned char)(i * 53 + 7);
    }
    for (i = 0; i < sizeof pixels; i++) {
        pixels[i] = (unsigned char)(i * 37 + 11);
    }
    converted();
    shapes();
    sequences();
    RELEASE(wic);
    ExitProcess(42);
}
