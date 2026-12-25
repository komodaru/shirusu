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
    *w = wide;
    *h = high;
    return fail_at == SIZED ? refuse() : 0;
}

static HRESULT WINAPI my_format(void *this, GUID *format) {
    (void)this;
    say("format");
    if (format == NULL) {
        say("null");
        return (HRESULT)0x80070057;
    }
    *format = formats[format_at].guid;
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
        if (skipped == 0) {
            return (HRESULT)answer;
        }
        skipped--;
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

static inline void copied(void *made, const WICRECT *rect, UINT stride, UINT size) {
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

static inline void freed(void *made) {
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
/*
 * ゲストの作った源 (IWICBitmapSource) の上の大きさの変換の測定。源の呼ばれた方法と引数を順に書き、作る・尋ねる・写すの答えを書く。
 */

static void title(DWORD format, DWORD mode, UINT w, UINT h) {
    put(formats[format].name);
    put(" mode");
    number(mode);
    put(" ");
    number(w);
    put("x");
    number(h);
}

static void *made_of(DWORD format, DWORD mode, UINT w, UINT h) {
    void *made = NULL;
    HRESULT hr;
    refs = 1;
    format_at = format;
    title(format, mode, w, h);
    CALL1(wic, NEW_SCALER, &made);
    SetLastError(MARK);
    hr = CALL4(made, INITIALIZE, &source, w, h, mode);
    told("made", hr);
    if (GetLastError() != MARK) {
        put(" error=");
        put_hex(GetLastError());
    }
    SetLastError(MARK);
    put(" refs=");
    number(refs);
    ended();
    return made;
}

static void gone(void *made) {
    RELEASE(made);
    put("  freed refs=");
    number(refs);
    ended();
}

static void part(void *made, int x, int y, int w, int h, UINT stride) {
    WICRECT rect = {x, y, w, h};
    put("  rect ");
    number((DWORD)x);
    put(",");
    number((DWORD)y);
    put(",");
    number((DWORD)w);
    put(",");
    number((DWORD)h);
    copied(made, &rect, stride, sizeof pixels);
}

static void facts(void *made) {
    UINT w = 0, h = 0;
    GUID format;
    DWORD x[2] = {0, 0}, y[2] = {0, 0};
    void *palette = NULL;
    put("  size:");
    told("size", CALL2(made, GET_SIZE, &w, &h));
    put(" ");
    number(w);
    put("x");
    number(h);
    ended();
    fill(&format, 0, sizeof format);
    put("  format:");
    told("format", CALL1(made, GET_FORMAT, &format));
    put(" ");
    put_hex(format.data1);
    put(":");
    number(format.data4[7]);
    ended();
    put("  resolution:");
    told("resolution", CALL2(made, GET_RESOLUTION, x, y));
    put(" ");
    put_hex(x[1]);
    put(" ");
    put_hex(y[1]);
    ended();
    CALL1(wic, NEW_PALETTE, &palette);
    put("  palette:");
    told("palette", CALL1(made, COPY_PALETTE, palette));
    ended();
    RELEASE(palette);
}

static void nulls(void *made) {
    UINT w;
    DWORD x[2];
    WICRECT rect = {0, 0, 2, 2}, outside = {6, 0, 2, 2}, negative = {-1, 0, 2, 2}, empty = {0, 0, 0, 0};
    put("  null size:");
    told("size", CALL2(made, GET_SIZE, &w, NULL));
    ended();
    put("  null format:");
    told("format", CALL1(made, GET_FORMAT, NULL));
    ended();
    put("  null resolution:");
    told("resolution", CALL2(made, GET_RESOLUTION, x, NULL));
    ended();
    put("  null palette:");
    told("palette", CALL1(made, COPY_PALETTE, NULL));
    ended();
    put("  null out:");
    told("copy", CALL4(made, COPY_PIXELS, &rect, 100, 1024, NULL));
    ended();
    put("  outside:");
    copied(made, &outside, 100, 1024);
    put("  negative:");
    copied(made, &negative, 100, 1024);
    put("  empty:");
    copied(made, &empty, 100, 1024);
    put("  narrow:");
    copied(made, &rect, 1, 1024);
    put("  short:");
    copied(made, &rect, 100, 101);
    put("  whole:");
    copied(made, NULL, 100, 4096);
}

static void formats_each(void) {
    DWORD i;
    for (i = 0; i < FORMATS; i++) {
        void *made = made_of(i, 1, 7, 10);
        facts(made);
        part(made, 1, 2, 2, 2, 100);
        part(made, 4, 2, 2, 2, 100);
        part(made, 0, 0, 7, 10, 100);
        gone(made);
    }
}

static void modes(void) {
    static const DWORD some[] = {F_BGR24, F_IDX8, F_BW};
    DWORD i, mode, t;
    static const UINT sizes[][2] = {{7, 10}, {26, 38}, {13, 19}};
    for (i = 0; i < 3; i++) {
        for (mode = 0; mode < 5; mode++) {
            for (t = 0; t < 3; t++) {
                UINT w = sizes[t][0], h = sizes[t][1];
                void *made = made_of(some[i], mode, w, h);
                part(made, 0, 0, (int)w, 3, 128);
                part(made, 0, 3, (int)w, 3, 128);
                part(made, 1, 2, 2, 2, 128);
                part(made, 1, 3, 2, 2, 128);
                part(made, 1, 3, 2, 2, 128);
                part(made, (int)w - 3, (int)h - 2, 3, 2, 128);
                part(made, 0, 0, (int)w, (int)h, w * 4 < 100 ? 100 : 104);
                gone(made);
            }
        }
    }
}

static void broken_making(void) {
    static const DWORD some[] = {F_BGR24, F_IDX8};
    static const DWORD ats[] = {QUERIED, SIZED, FORMATTED, RESOLVED, COLORED};
    DWORD i, k, after;
    answer = ODD;
    for (i = 0; i < 2; i++) {
        for (k = 0; k < 5; k++) {
            for (after = 0; after < 3; after++) {
                void *made;
                fail_at = ats[k];
                skipped = after;
                put("fail ");
                number(ats[k]);
                put(" after ");
                number(after);
                put(" ");
                made = made_of(some[i], 1, 7, 10);
                fail_at = NEVER;
                skipped = 0;
                facts(made);
                gone(made);
            }
        }
    }
}

/* 途中の行で断った後の同じ物の写しは、ここでは測らない (Windows の残す行が補間ごとに違う)。初めの行で断った後は写し直す。 */
static void broken_copying(void) {
    DWORD mode, k, again;
    answer = ODD;
    for (mode = 0; mode < 5; mode++) {
        for (k = 0; k < 6; k++) {
            for (again = 0; again < (k == 0 ? 2u : 1u); again++) {
                void *made;
                put("copy fail ");
                number(k);
                put(" ");
                made = made_of(F_BGR24, mode, 7, 10);
                fail_at = COPIED;
                copies_left = k;
                part(made, 0, 0, 7, 10, 100);
                fail_at = NEVER;
                if (k == 0) {
                    if (again) {
                        part(made, 0, 1, 7, 9, 100);
                    } else {
                        part(made, 0, 0, 7, 10, 100);
                    }
                }
                gone(made);
            }
        }
    }
}

static void refused_making(void) {
    void *made;
    static const struct {
        UINT w, h;
        DWORD mode;
    } asked[] = {{0, 10, 1}, {7, 0, 1}, {0x7fffffff, 0x7fffffff, 1}, {7, 10, 9}, {0, 10, 9}};
    DWORD k;
    for (k = 0; k < sizeof asked / sizeof *asked; k++) {
        put("refused ");
        number(k);
        put(" ");
        made = made_of(F_BGR24, asked[k].mode, asked[k].w, asked[k].h);
        facts(made);
        put(" again ");
        put("made=");
        put_hex((DWORD)CALL4(made, INITIALIZE, &source, 7, 10, 1));
        ended();
        put("  twice made=");
        put_hex((DWORD)CALL4(made, INITIALIZE, &source, 7, 10, 1));
        ended();
        gone(made);
    }
    put("nulls ");
    made = made_of(F_BGR24, 1, 7, 10);
    nulls(made);
    gone(made);
}

void entry(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    source.table = source_table;
    wic = factory();
    wide = WIDE;
    high = HIGH;
    formats_each();
    modes();
    broken_making();
    broken_copying();
    refused_making();
    RELEASE(wic);
    ExitProcess(42);
}
