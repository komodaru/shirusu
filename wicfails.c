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
    static const DWORD kinds[] = {F_GRAY8, F_BGR24, F_IDX4};
    fail_at = COPIED;
    for (i = 0; i < 3; i++) {
        format_at = kinds[i];
        for (j = 0; j < 5; j++) {
            for (k = 0; k < 7; k++) {
                void *made;
                put(formats[format_at].name); put(" mode"); number(j); put(" fail"); number(k); put("\r\n");
                CALL1(wic, NEW_SCALER, &made);
                answer = ODD;
                CALL4(made, INITIALIZE, &source, 7, 10, j);
                copies_left = k;
                copied(made, 0, 0, 2, 5, 100, 8192);
                copied(made, 0, 0, 2, 5, 100, 8192);
                copied(made, 0, 5, 2, 2, 100, 8192);
                RELEASE(made);
            }
        }
        for (j = 0; j < 4; j++) for (k = 0; k < 3; k++) {
            void *made, *over;
            put(formats[format_at].name); put(" pair"); number(j); put(" fail"); number(k); put("\r\n");
            CALL1(wic, NEW_CONVERTER, &made);
            CALL7(made, INITIALIZE, &source, &formats[F_BGRA].guid, 0, NULL, 0, 0, 0);
            CALL1(wic, NEW_FLIP, &over);
            CALL2(over, INITIALIZE, j & 1 ? made : (void *)&source, j & 2 ? 8 : 16);
            copies_left = k;
            copied(over, 1, 1, 3, 3, 100, 8192);
            copied(over, 1, 1, 3, 3, 100, 8192);
            RELEASE(over);
            RELEASE(made);
        }
        for (k = 0; k < 4; k++) {
            void *made;
            put(formats[format_at].name); put(" quarter fail"); number(k); put("\r\n");
            CALL1(wic, NEW_FLIP, &made);
            CALL2(made, INITIALIZE, &source, 1);
            copies_left = k;
            copied(made, 0, 0, 19, 13, 100, 8192);
            copied(made, 0, 0, 19, 13, 100, 8192);
            RELEASE(made);
        }
        for (k = 0; k < 3; k++) {
            void *made = NULL;
            put(formats[format_at].name); put(" late fail"); number(k); put("\r\n");
            refs = 1;
            CALL3(wic, NEW_BITMAP_SOURCE, &source, 1, &made);
            copies_left = k;
            copied(made, 0, 0, 2, 2, 100, 8192);
            refed();
            copied(made, 0, 0, 2, 2, 100, 8192);
            refed();
            freed(made);
        }
    }
    (void)i; (void)j; (void)k;
    RELEASE(wic);
    ExitProcess(42);
}
