/* ゲストの作った源からのビットマップの測定。 */
/* ゲストの作った源 (IWICBitmapSource) と、呼び出しの記録の関数。wicguest.c と wicguestfail.c が使う。 */
#include "wic.h"

#define WIDE 13
#define HIGH 19
#define ODD 0x80041234u

enum { NEVER, QUERIED, SIZED, FORMATTED, RESOLVED, COLORED, COPIED };

static void *wic;
/* 断る前に通す回数。 */
static DWORD skipped;
/* 0 でなければ、写しの別の答えは画素を書いてから返す。 */
static DWORD wrote;
static DWORD refs, format_at, fail_at, answer, copies_left, wide, high;
static unsigned char pixels[4096];

typedef struct {
    const void *const *table;
} FACE;
static FACE source;
static DWORD size_calls, format_calls, wide2, high2, format2;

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

/* 頼んだ回数だけ通した後の答え。 */
static HRESULT refuse(void) {
    if (skipped != 0) {
        skipped--;
        return 0;
    }
    return (HRESULT)answer;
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
    if (w == NULL || h == NULL) {
        say("null");
        return (HRESULT)0x80070057;
    }
    size_calls++;
    *w = size_calls > 1 && wide2 ? wide2 : wide;
    *h = size_calls > 1 && high2 ? high2 : high;
    return fail_at == SIZED ? refuse() : 0;
}

static HRESULT WINAPI my_format(void *this, GUID *format) {
    (void)this;
    say("format");
    if (format == NULL) {
        say("null");
        return (HRESULT)0x80070057;
    }
    format_calls++;
    *format = formats[format_calls > 1 && format2 ? format2 - 1 : format_at].guid;
    return fail_at == FORMATTED ? refuse() : 0;
}

static HRESULT WINAPI my_resolution(void *this, DWORD *x, DWORD *y) {
    (void)this;
    say("resolution");
    if (x == NULL || y == NULL) {
        say(x == NULL ? (y == NULL ? "null null" : "null out") : "out null");
        return (HRESULT)0x80070057;
    }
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
    if (palette == NULL) {
        say("null");
        return (HRESULT)0x80070057;
    }
    if (fail_at == COLORED) {
        return (HRESULT)answer;
    }
    return CALL2(palette, PALETTE_CUSTOM, colors, 4);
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
    if (to == NULL) {
        put(",null");
    } else if (to >= pixels && to < pixels + sizeof pixels) {
        put(",+");
        number((DWORD)(to - pixels));
    } else {
        put(",temp");
    }
    HRESULT answered = 0;
    if (fail_at == COPIED && copies_left-- == 0) {
        answered = (HRESULT)answer;
        if (!wrote) {
            return answered;
        }
    }
    for (row = 0; to != NULL && row < (DWORD)rect->h && row < 64 && (DWORD)rect->w < 256; row++) {
        for (i = 0; i < ((DWORD)rect->w * bits + 7) / 8; i++) {
            if (stride < 0x1000 && row * stride + i < 2048) {
                to[row * stride + i] = (unsigned char)(((DWORD)rect->x * bits / 8 + i) * 7 + ((DWORD)rect->y + row) * 13 + 1);
            }
        }
    }
    return answered;
}

static const void *const source_table[] = {my_query, my_add, my_release, my_size, my_format, my_resolution, my_palette, my_copy};

static void told(const char *name, HRESULT hr) {
    put(" -> ");
    put(name);
    put(" ");
    put_hex((DWORD)hr);
}

static void ended(void) {
    put("\r\n");
}

static void hashed(void) {
    DWORD hash = 2166136261u, k;
    for (k = 0; k < sizeof pixels; k++) {
        hash = (hash ^ pixels[k]) * 16777619u;
    }
    put(" ");
    put_hex(hash);
}

static void copied(void *made, const WICRECT *rect, UINT stride, UINT size) {
    fill(pixels, 0xcc, sizeof pixels);
    put(" ");
    told("copy", CALL4(made, COPY_PIXELS, rect, stride, size, pixels));
    hashed();
    ended();
}

static void refed(void) {
    put(" refs=");
    number(refs);
    ended();
}

static void freed(void *made) {
    put(" release ");
    number(RELEASE(made));
    refed();
}

/* 作った物の大きさ・形式・解像度・パレット。NULL の出力先も渡す。 */
static const DWORD options[] = {0, 1, 2, 3, 8, 16, 9, 11};
static const char *const option_names[] = {"turn0", "turn1", "turn2", "turn3", "turn8", "turn16", "turn9", "turn11"};

static inline void *turned(DWORD option, HRESULT *hr) {
    void *made = NULL;
    CALL1(wic, NEW_FLIP, &made);
    *hr = CALL2(made, INITIALIZE, &source, option);
    return made;
}

static inline void *clipped(const WICRECT *rect, HRESULT *hr) {
    void *made = NULL;
    CALL1(wic, NEW_CLIPPER, &made);
    *hr = CALL2(made, INITIALIZE, &source, rect);
    return made;
}

static void reset(DWORD format) {
    format_at = format;
    fail_at = NEVER;
    skipped = 0;
    wrote = 0;
    answer = ODD;
    copies_left = 0;
    wide = WIDE;
    high = HIGH;
    wide2 = high2 = format2 = 0;
    refs = 1;
}

static void shown(HRESULT hr, void *made) {
    UINT w = 0, h = 0;
    DWORD x[2] = {0, 0}, y[2] = {0, 0}, i;
    GUID format;
    DWORD error = GetLastError();
    told("made", hr);
    if (error != MARK) {
        put(" error=");
        put_hex(error);
    }
    refed();
    if (hr >= 0 && made != NULL) {
        size_calls = format_calls = 0;
        CALL2(made, GET_SIZE, &w, &h);
        CALL1(made, GET_FORMAT, &format);
        CALL2(made, GET_RESOLUTION, x, y);
        put(" size ");
        number(w);
        put("x");
        number(h);
        put(" format ");
        put_hex(format.data1);
        put("-");
        put_hex(((unsigned char *)&format)[15]);
        put(" res ");
        put_hex(x[1]);
        put(" ");
        put_hex(y[1]);
        ended();
        copied(made, NULL, 64, 2048);
        for (i = 0; i < 1; i++) freed(made);
    }
}

static void bitmap(DWORD option, void *src, void *out) {
    void *made = NULL;
    HRESULT hr;
    put("bitmap");
    number(option);
    size_calls = format_calls = 0;
    SetLastError(MARK);
    hr = CALL3(wic, NEW_BITMAP_SOURCE, src, option, out ? &made : NULL);
    shown(hr, made);
}

static void rect(int x, int y, int w, int h, void *out) {
    void *made = NULL;
    HRESULT hr;
    put("rect ");
    number((DWORD)x);
    put(",");
    number((DWORD)y);
    put(",");
    number((DWORD)w);
    put(",");
    number((DWORD)h);
    size_calls = format_calls = 0;
    SetLastError(MARK);
    hr = CALL6(wic, NEW_BITMAP_RECT, &source, x, y, w, h, out ? &made : NULL);
    shown(hr, made);
}

static void both(void) {
    DWORD f = format_at, fa = fail_at, s = skipped, a = answer, c = copies_left, wr = wrote, w = wide, h = high, w2 = wide2, h2 = high2, f2 = format2;
#define AGAIN format_at = f, fail_at = fa, skipped = s, answer = a, copies_left = c, wrote = wr, wide = w, high = h, wide2 = w2, high2 = h2, format2 = f2, refs = 1
    bitmap(2, &source, &source);
    AGAIN;
    rect(1, 2, 5, 6, &source);
}

static void over(void *src, int x, int y, int w, int h) {
    void *made = NULL;
    HRESULT hr;
    UINT mw = 0, mh = 0;
    put("rect ");
    put_hex((DWORD)x);
    put(",");
    put_hex((DWORD)y);
    put(",");
    put_hex((DWORD)w);
    put(",");
    put_hex((DWORD)h);
    hr = CALL6(wic, NEW_BITMAP_RECT, src, x, y, w, h, &made);
    told("made", hr);
    if (hr >= 0) {
        CALL2(made, GET_SIZE, &mw, &mh);
        put(" size ");
        number(mw);
        put("x");
        number(mh);
        copied(made, NULL, 64, 2048);
        RELEASE(made);
    } else {
        ended();
    }
}

void entry(void) {
    static const int rects[][4] = {{-1, 0, 5, 5}, {-5, 0, 5, 5}, {-10, 0, 5, 5}, {0, -2, 3, 3}, {-1, -1, 100, 100}, {(int)0x80000000u, 0, 5, 5}, {-13, 0, 20, 5},
        {-1, 0, 1, 1}, {0x7fffffff, 0, 1, 1}, {1, 0, 0x7fffffff, 1}, {-1, 0, 0x7fffffff, 1}, {0, 0, (int)0x80000000u, 1}, {-1, 0, 0, 1}};
    static unsigned char data[13 * 19];
    void *own = NULL;
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    source.table = source_table;
    wic = factory();
    for (i = 0; i < sizeof data; i++) {
        data[i] = (unsigned char)(i + 1);
    }
    CALL7(wic, NEW_BITMAP_MEMORY, 13, 19, &formats[F_GRAY8].guid, 13, sizeof data, data, &own);
    for (i = 0; i < sizeof rects / sizeof *rects; i++) {
        reset(F_GRAY8);
        put("guest ");
        over(&source, rects[i][0], rects[i][1], rects[i][2], rects[i][3]);
        put("own ");
        over(own, rects[i][0], rects[i][1], rects[i][2], rects[i][3]);
    }
    put("no colors\r\n");
    reset(F_IDX8);
    RELEASE(wic);
    ExitProcess(42);
}
