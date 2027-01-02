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

static unsigned char target[4096];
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

static const GUID PNG = {0x1b7cfaf4, 0x713f, 0x473c, {0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf}};
static const GUID JPG = {0x19e4a5aa, 0x5662, 0x4fc5, {0xa0, 0xc0, 0x17, 0x58, 0x02, 0x8e, 0x10, 0x57}};
static const GUID *container = &BMP;

static void finish(void) {
    called(" framecommit", CALL0(frame, F_COMMIT));
    called(" commit", CALL0(encoder, ENC_COMMIT));
    file();
    closed();
}

static HRESULT write_lines(DWORD lines, DWORD stride, DWORD size) {
    return CALL4(frame, F_PIXELS, lines, stride, size, pixels);
}

static void start(const char *name) {
    put(name);
    put("\r\n");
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

#define NEW_PALETTE 9
static const DWORD COLORS[] = {0xff000000, 0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff, 0x80123456, 0xff808080, 0x00abcdef,
                               0xff102030, 0xff405060, 0xff708090, 0xffa0b0c0, 0xffd0e0f0, 0xff010203, 0xfffefdfc, 0xff7f7f7f};
static const DWORD OPAQUE_COLORS[] = {0xff000000, 0xffff0000, 0xff00ff00, 0xff0000ff};

static void *indexed(DWORD code, DWORD bits, const DWORD *colors, DWORD count) {
    void *source = bitmap_of(code, 5, 3, bits), *palette = NULL;
    CALL1(wic, NEW_PALETTE, &palette);
    CALL2(palette, 4, colors, count);
    CALL1(source, 9, palette);
    RELEASE(palette);
    return source;
}

static void one(const char *name, DWORD code, DWORD bits, const DWORD *colors, DWORD count) {
    static const GUID *const CONTAINERS[] = {&BMP, &PNG, &JPG};
    void *source = indexed(code, bits, colors, count);
    DWORD i;
    for (i = 0; i < 3; i++) {
        container = CONTAINERS[i];
        start(name);
        line("container", i);
        framed(0, 0, 0, 0);
        source_written(source, NULL);
        finish();
        start(name);
        framed(2, 0x0c, 0, 0);
        source_written(source, NULL);
        finish();
        start(name);
        framed(2, code, 0, 0);
        source_written(source, NULL);
        finish();
    }
    RELEASE(source);
}

void entry(void) {
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < sizeof samples; i++) {
        samples[i] = (unsigned char)(i * 53 + 7);
    }
    one("idx8", 0x04, 8, COLORS, 16);
    one("idx4", 0x03, 4, COLORS, 16);
    one("idx2", 0x02, 2, OPAQUE_COLORS, 4);
    one("idx1", 0x01, 1, OPAQUE_COLORS, 2);
    RELEASE(wic);
    ExitProcess(42);
}
