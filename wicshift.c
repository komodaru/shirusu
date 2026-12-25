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
static DWORD sizes, asks, turn_size, turn_format, other;
static const GUID odd = {0x12345678, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};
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
    *w = sizes < turn_size ? wide : 9;
    *h = sizes < turn_size ? high : 11;
    sizes++;
    return (HRESULT)(fail_at == SIZED ? answer : 0);
}

static HRESULT WINAPI my_format(void *this, GUID *format) {
    (void)this;
    say("format");
    *format = asks < turn_format ? formats[format_at].guid : other == 99 ? odd : formats[other].guid;
    asks++;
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
    for (row = 0; to != NULL && stride < 0x10000 && row < (DWORD)rect->h && (DWORD)rect->w < 0x10000 && (DWORD)rect->h < 0x10000; row++) {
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
    static const DWORD others[] = {F_BGR24, F_IDX4, 99};
    static const char *const names[] = {"scaler", "cubic", "turn0", "turn1", "turn2", "clipper", "same", "bgr24", "bgra", "idx2", "bitmap0", "bitmap1", "bitmap2", "rect", "palette"};
    DWORD m;
    for (m = 0; m < 4; m++)
        for (j = 0; j < 15; j++)
            for (k = m == 3 ? 1 : 0; k < 4; k++) {
                void *made = NULL; HRESULT hr = 0;
                WICRECT part = {1, 1, 7, 9};
                GUID got; UINT w = 0, h = 0;
                format_at = F_GRAY8;
                other = others[m == 3 ? 0 : m];
                sizes = asks = 0;
                turn_size = m == 3 ? k : 99;
                turn_format = m == 3 ? 99 : k;
                refs = 1;
                put(names[j]); put(m == 3 ? " size " : m == 0 ? " bgr24 " : m == 1 ? " idx4 " : " odd "); number(k);
                if (j < 2) { CALL1(wic, NEW_SCALER, &made); hr = CALL4(made, INITIALIZE, &source, 7, 10, j ? 4 : 1); }
                else if (j < 5) { CALL1(wic, NEW_FLIP, &made); hr = CALL2(made, INITIALIZE, &source, j - 2); }
                else if (j == 5) { CALL1(wic, NEW_CLIPPER, &made); hr = CALL2(made, INITIALIZE, &source, &part); }
                else if (j < 10) { static const DWORD to[] = {F_GRAY8, F_BGR24, F_BGRA, F_IDX2}; CALL1(wic, NEW_CONVERTER, &made); hr = CALL7(made, INITIALIZE, &source, &formats[to[j - 6]].guid, 0, NULL, 0, 0, j == 9 ? 1 : 0); }
                else if (j < 13) hr = CALL3(wic, NEW_BITMAP_SOURCE, &source, j - 10, &made);
                else if (j == 13) hr = CALL6(wic, NEW_BITMAP_RECT, &source, 1, 1, 7, 9, &made);
                else { CALL1(wic, NEW_PALETTE, &made); hr = CALL3(made, PALETTE_BITMAP, &source, 4, FALSE); }
                told("made", hr); refed();
                if (made && j != 14 && hr == 0) {
                    put("  "); told("size", CALL2(made, GET_SIZE, &w, &h)); put(" "); number(w); put("x"); number(h);
                    fill(&got, 0, sizeof got);
                    told("format", CALL1(made, GET_FORMAT, &got)); put(" "); put_hex(got.data1); put_hex(got.data4[7]); put("\r\n");
                    copied(made, 0, 0, 5, 3, 100, 1024);
                    put("  "); told("size", CALL2(made, GET_SIZE, &w, &h)); put(" "); number(w); put("x"); number(h);
                    told("format", CALL1(made, GET_FORMAT, &got)); put(" "); put_hex(got.data1); put_hex(got.data4[7]); put("\r\n");
                }
                if (made) freed(made);
            }
    (void)i;
    RELEASE(wic);
    ExitProcess(42);
}
