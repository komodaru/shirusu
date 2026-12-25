/*
 * ゲストの作った源 (IWICBitmapSource) が断るか、変わった答えを返すときの、WIC の物の答えの測定。源の呼ばれた方法と引数を順に書き、
 * 作る・大きさと形式と解像度を聞く・パレットを写す・画素を写す、の答えを書く。
 */
#include "wic.h"

#define WIDE 13
#define HIGH 19
#define ODD 0x80041234u

enum { NEVER, QUERIED, SIZED, FORMATTED, RESOLVED, COLORED, COPIED };

static void *wic;
static DWORD refs, format_at, fail_at, answer, copies_left, wide, high, colorful;
static unsigned char pixels[8192];

typedef struct {
    const void *const *table;
} FACE;
static FACE source;

static void say(const char *name) {
    put(" ");
    put(name);
}

static void number(DWORD value) {
    char text[12];
    int at = 11;
    text[at] = 0;
    do {
        text[--at] = (char)('0' + value % 10);
        value /= 10;
    } while (value != 0);
    put(text + at);
}

static HRESULT WINAPI my_query(void *this, const GUID *iid, void **got) {
    (void)this;
    say("query:");
    put_hex(iid->data1);
    *got = NULL;
    if (same_guid(iid, &IID_UNKNOWN) || same_guid(iid, &IID_SOURCE)) {
        *got = &source;
        refs++;
        return 0;
    }
    return (HRESULT)(fail_at == QUERIED ? answer : 0x80004002u);
}

static DWORD WINAPI my_add(void *this) {
    (void)this;
    return ++refs;
}

static DWORD WINAPI my_release(void *this) {
    (void)this;
    return --refs;
}

static HRESULT WINAPI my_size(void *this, UINT *w, UINT *h) {
    (void)this;
    say("size");
    *w = wide;
    *h = high;
    return (HRESULT)(fail_at == SIZED ? answer : 0);
}

static HRESULT WINAPI my_format(void *this, GUID *format) {
    (void)this;
    say("format");
    *format = formats[format_at].guid;
    return (HRESULT)(fail_at == FORMATTED ? answer : 0);
}

static HRESULT WINAPI my_resolution(void *this, DWORD *x, DWORD *y) {
    (void)this;
    say("resolution");
    x[0] = 0;
    x[1] = 0x40520000;
    y[0] = 0;
    y[1] = 0x40590000;
    return (HRESULT)(fail_at == RESOLVED ? answer : 0);
}

static HRESULT WINAPI my_palette(void *this, void *palette) {
    static const DWORD colors[4] = {0xff102030, 0xff8090a0, 0x80ff0000, 0xffffffff};
    (void)this;
    say("palette");
    if (fail_at == COLORED) {
        return (HRESULT)answer;
    }
    return colorful ? CALL2(palette, PALETTE_CUSTOM, colors, 4) : (HRESULT)0x88982f45;
}

static HRESULT WINAPI my_copy(void *this, const WICRECT *rect, UINT stride, UINT size, unsigned char *to) {
    DWORD row, i, bits = formats[format_at].bits;
    (void)this;
    say("copy:");
    if (rect == NULL) {
        put("null");
        return (HRESULT)0x80070057;
    }
    number((DWORD)rect->x);
    put(",");
    number((DWORD)rect->y);
    put(",");
    number((DWORD)rect->w);
    put(",");
    number((DWORD)rect->h);
    put(",");
    number(stride);
    put(",");
    number(size);
    for (row = 0; row < (DWORD)rect->h; row++) {
        for (i = 0; i < ((DWORD)rect->w * bits + 7) / 8; i++) {
            to[row * stride + i] = (unsigned char)(((DWORD)rect->x * bits / 8 + i) * 7 + ((DWORD)rect->y + row) * 13);
        }
    }
    if (fail_at == COPIED && copies_left-- == 0) {
        return (HRESULT)answer;
    }
    return 0;
}

static const void *const source_table[] = {my_query, my_add, my_release, my_size, my_format, my_resolution, my_palette, my_copy};

static void told(const char *name, HRESULT hr) {
    DWORD error = GetLastError();
    put(" -> ");
    put(name);
    put(" ");
    put_hex((DWORD)hr);
    if (error != MARK) {
        put(" error=");
        put_hex(error);
    }
    SetLastError(MARK);
}

static void hashed(DWORD count) {
    DWORD hash = 2166136261u, k;
    for (k = 0; k < count; k++) {
        hash = (hash ^ pixels[k]) * 16777619u;
    }
    put(" ");
    put_hex(hash);
}


static void copied(void *made, int x, int y, int w, int h, UINT stride, UINT size) {
    WICRECT rect = {x, y, w, h};
    fill(pixels, 0xcc, sizeof pixels);
    put("  ");
    told("copy", CALL4(made, COPY_PIXELS, &rect, stride, size, pixels));
    hashed(sizeof pixels);
    put("\r\n");
}
static void raw(void *made, const void *rect, UINT stride, UINT size, void *to) {
    fill(pixels, 0xcc, sizeof pixels);
    put("  ");
    told("copy", CALL4(made, COPY_PIXELS, rect, stride, size, to));
    hashed(1024);
    put("\r\n");
}
static void refed(void) {
    put(" refs=");
    number(refs);
    put("\r\n");
}
static void freed(void *made) {
    RELEASE(made);
    put("  freed");
    refed();
}
void entry(void) {
    DWORD i, j, k;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    source.table = source_table;
    wic = factory();
    wide = WIDE;
    high = HIGH;
    colorful = 1;
    static const DWORD kinds[] = {F_GRAY8, F_IDX4};
    static const WICRECT rects[] = {{0, 0, 2, 3}, {-1, 0, 2, 2}, {0, 0, 0, 2}, {0, 0, 2, 0}, {0, 0, -2, 2}, {0, 0, 2, -2}, {12, 0, 2, 2}, {0, 18, 2, 2}, {100, 100, 2, 2}, {0, 0, 0x7fffffff, 1}};
    static const GUID odd = {0x12345678, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};
    for (i = 0; i < 2; i++) {
        format_at = kinds[i];
        for (j = 0; j < 12; j++) {
            void *made = NULL; HRESULT hr = 0;
            WICRECT part = {1, 1, 11, 17};
            static const char *const names[] = {"scaler", "fant", "turn0", "turn1", "turn2", "turn8", "clipper", "same", "bgr24", "bitmap0", "bitmap1", "bitmap2"};
            refs = 1;
            put(formats[format_at].name); put(" "); put(names[j]);
            if (j < 2) { CALL1(wic, NEW_SCALER, &made); hr = CALL4(made, INITIALIZE, &source, 13, 19, j ? 3 : 1); }
            else if (j < 6) { CALL1(wic, NEW_FLIP, &made); hr = CALL2(made, INITIALIZE, &source, j == 5 ? 8 : j - 2); }
            else if (j == 6) { CALL1(wic, NEW_CLIPPER, &made); hr = CALL2(made, INITIALIZE, &source, &part); }
            else if (j < 9) { CALL1(wic, NEW_CONVERTER, &made); hr = CALL7(made, INITIALIZE, &source, &formats[j == 7 ? kinds[i] : F_BGR24].guid, 0, NULL, 0, 0, 0); }
            else hr = CALL3(wic, NEW_BITMAP_SOURCE, &source, j - 9, &made);
            told("made", hr); put("\r\n");
            for (k = 0; k < sizeof rects / sizeof *rects; k++) raw(made, &rects[k], 100, 1024, pixels);
            raw(made, NULL, 100, 4000, pixels);
            raw(made, &rects[0], 100, 1024, NULL);
            raw(made, &rects[0], 1, 1024, pixels);
            raw(made, &rects[0], 0, 1024, pixels);
            raw(made, &rects[0], 100, 201, pixels);
            raw(made, &rects[0], 100, 0, pixels);
            raw(made, &rects[0], 0x7fffffff, 0xffffffffu, pixels);
            raw(made, &rects[0], 100, 0xffffffffu, pixels);
            put("  null"); told("size", CALL2(made, GET_SIZE, NULL, &k)); told("size", CALL2(made, GET_SIZE, &k, NULL));
            told("format", CALL1(made, GET_FORMAT, NULL)); told("palette", CALL1(made, COPY_PALETTE, NULL));
            told("resolution", CALL2(made, GET_RESOLUTION, NULL, pixels)); told("resolution", CALL2(made, GET_RESOLUTION, pixels, NULL));
            put("\r\n");
            freed(made);
        }
#define FIRST(title, new, first, call) refs = 1; made = NULL; put(formats[format_at].name); put(title); CALL1(wic, new, &made); first; put(" |"); told("made", call); refed(); freed(made);
        {
            void *made;
            WICRECT part = {1, 1, 11, 17};
            for (k = 0; k < sizeof rects / sizeof *rects; k++) { put(" at "); number(k); FIRST(" clip", NEW_CLIPPER, (void)0, CALL2(made, INITIALIZE, &source, &rects[k])) }
            FIRST(" clip null", NEW_CLIPPER, (void)0, CALL2(made, INITIALIZE, &source, NULL))
            FIRST(" clip twice", NEW_CLIPPER, CALL2(made, INITIALIZE, &source, &part), CALL2(made, INITIALIZE, &source, &part))
            FIRST(" flip twice", NEW_FLIP, CALL2(made, INITIALIZE, &source, 0), CALL2(made, INITIALIZE, &source, 0))
            FIRST(" flip odd", NEW_FLIP, (void)0, CALL2(made, INITIALIZE, &source, 0x100))
            FIRST(" flip odd", NEW_FLIP, (void)0, CALL2(made, INITIALIZE, &source, 7))
            FIRST(" scale twice", NEW_SCALER, CALL4(made, INITIALIZE, &source, 7, 10, 1), CALL4(made, INITIALIZE, &source, 7, 10, 1))
            FIRST(" scale none", NEW_SCALER, (void)0, CALL4(made, INITIALIZE, &source, 0, 10, 1))
            FIRST(" scale none", NEW_SCALER, (void)0, CALL4(made, INITIALIZE, &source, 7, 0, 1))
            FIRST(" scale huge", NEW_SCALER, (void)0, CALL4(made, INITIALIZE, &source, 0x7fffffff, 0x7fffffff, 1))
            FIRST(" scale mode", NEW_SCALER, (void)0, CALL4(made, INITIALIZE, &source, 7, 10, 9))
            FIRST(" scale again", NEW_SCALER, CALL4(made, INITIALIZE, &source, 7, 10, 9), CALL4(made, INITIALIZE, &source, 7, 10, 1))
            FIRST(" convert twice", NEW_CONVERTER, CALL7(made, INITIALIZE, &source, &formats[F_BGR24].guid, 0, NULL, 0, 0, 0), CALL7(made, INITIALIZE, &source, &formats[F_BGR24].guid, 0, NULL, 0, 0, 0))
            FIRST(" convert odd", NEW_CONVERTER, (void)0, CALL7(made, INITIALIZE, &source, &odd, 0, NULL, 0, 0, 0))
            FIRST(" convert dither", NEW_CONVERTER, (void)0, CALL7(made, INITIALIZE, &source, &formats[F_BGR24].guid, 77, NULL, 0, 0, 0))
            FIRST(" convert same dither", NEW_CONVERTER, (void)0, CALL7(made, INITIALIZE, &source, &formats[kinds[i]].guid, 77, NULL, 0, 0, 0))
            FIRST(" convert idx2 custom", NEW_CONVERTER, (void)0, CALL7(made, INITIALIZE, &source, &formats[F_IDX2].guid, 0, NULL, 0, 0, 0))
            FIRST(" convert idx2 optimal", NEW_CONVERTER, (void)0, CALL7(made, INITIALIZE, &source, &formats[F_IDX2].guid, 0, NULL, 0, 0, 1))
            FIRST(" convert idx2 many", NEW_CONVERTER, (void)0, CALL7(made, INITIALIZE, &source, &formats[F_IDX2].guid, 0, NULL, 0, 0, 7))
            for (k = 0; k < sizeof rects / sizeof *rects; k++) {
                refs = 1; made = NULL; put(" rect "); number(k);
                told("made", CALL6(wic, NEW_BITMAP_RECT, &source, rects[k].x, rects[k].y, rects[k].w, rects[k].h, &made)); refed();
                if (made) freed(made);
            }
            refs = 1; put(" bitmap3"); told("made", CALL3(wic, NEW_BITMAP_SOURCE, &source, 3, &made)); refed();
            put(" bitmapnull"); told("made", CALL3(wic, NEW_BITMAP_SOURCE, &source, 0, NULL)); refed();
        }
    }
    (void)i; (void)j; (void)k;
    RELEASE(wic);
    ExitProcess(42);
}
