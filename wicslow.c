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
    /* 遅れて写すビットマップと、毎回読むビットマップの、ほかの方法。 */
    static const DWORD kinds[] = {F_GRAY8, F_IDX4};
    WICRECT part = {1, 2, 4, 3};
    DWORD resolution[4] = {0, 0x40000000, 0, 0x40100000};
    for (i = 0; i < 2; i++) for (j = 0; j < 3; j++) for (k = 0; k < 8; k++) {
        void *made = NULL, *lock = NULL, *palette = NULL;
        format_at = kinds[i];
        refs = 1;
        put(formats[format_at].name); put(" bitmap"); number(j); put(" do"); number(k);
        told("made", CALL3(wic, NEW_BITMAP_SOURCE, &source, j, &made));
        if (k < 4) {
            told("lock", CALL3(made, LOCK, k < 2 ? &part : NULL, k & 1 ? 3 : 1, &lock));
            if (lock) { UINT size = 0; unsigned char *at = NULL; UINT stride = 0; CALL1(lock, LOCK_STRIDE, &stride); CALL2(lock, LOCK_DATA, &size, &at); put(" "); number(stride); put(" "); number(size); put(" "); put_hex(at[0]); if (k & 1) at[0] = 0x55; RELEASE(lock); }
        } else if (k == 4) { CALL1(wic, NEW_PALETTE, &palette); CALL2(palette, PALETTE_PREDEFINED, 3, 0); told("set", CALL1(made, SET_PALETTE, palette)); RELEASE(palette); }
        else if (k == 5) told("set", CALL4(made, SET_RESOLUTION, resolution[0], resolution[1], resolution[2], resolution[3]));
        else if (k == 6) { void *twice = NULL; told("again", CALL3(wic, NEW_BITMAP_SOURCE, made, 0, &twice)); RELEASE(twice); }
        refed();
        copied(made, 1, 2, 4, 3, 100, 8192);
        freed(made);
    }
    (void)i; (void)j; (void)k;
    RELEASE(wic);
    ExitProcess(42);
}
