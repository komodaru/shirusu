/*
 * ゲストの作った源 (IWICBitmapSource) の色からパレットを作る測定 (IWICPalette::InitializeFromBitmap): 形式ごとの呼ぶ順と
 * 読み方、選ぶ色、途中の失敗の答え。
 */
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

static DWORD size_calls, format_calls, wide2, high2, format2;
/* 大きさと形式が変わるのは何度目の呼び出しからか。 */
static DWORD size_from, format_from;
/* 0 でなければ、三度目からの形式。 */
static DWORD format3;
/* 0 でなければ、このインターフェイスを尋ねると、何も渡さず成功の答えを返す。 */
static DWORD empty_iid;

static HRESULT WINAPI empty_query(void *this, const GUID *iid, void **got) {
    HRESULT hr = my_query(this, iid, got);
    return empty_iid != 0 && iid->data1 == empty_iid ? 1 : hr;
}

/* 二度目からの大きさと形式が変わる源の方法。 */
static HRESULT WINAPI changing_size(void *this, UINT *w, UINT *h) {
    HRESULT hr = my_size(this, w, h);
    if (++size_calls >= size_from && wide2) {
        *w = wide2;
        *h = high2;
    }
    return hr;
}

static HRESULT WINAPI changing_format(void *this, GUID *format) {
    HRESULT hr = my_format(this, format);
    if (++format_calls >= format_from && format2) {
        *format = formats[format2 - 1].guid;
    }
    if (format_calls >= 3 && format3) {
        *format = formats[format3 - 1].guid;
    }
    return hr;
}

/* 画素は二度目に答えた形式の幅で書く (書かない所は記録できる値にならない)。 */
static HRESULT WINAPI changing_copy(void *this, const WICRECT *rect, UINT stride, UINT size, unsigned char *to) {
    DWORD first = format_at;
    HRESULT hr;
    if (format2 && format_calls >= format_from) {
        format_at = format2 - 1;
    }
    if (format3 && format_calls >= 3) {
        format_at = format3 - 1;
    }
    hr = my_copy(this, rect, stride, size, to);
    format_at = first;
    return hr;
}

static const void *const changing_table[] = {empty_query, my_add, my_release, changing_size, changing_format, my_resolution, my_palette, changing_copy};


/* パレットを作って、答えと色の数と色の要約と源の参照の数を書く。 */
static void made(DWORD count, int transparent) {
    void *palette = NULL;
    static DWORD colors[256];
    DWORD got = 0, hash = 2166136261u, k;
    HRESULT hr;
    CALL1(wic, NEW_PALETTE, &palette);
    SetLastError(MARK);
    hr = CALL3(palette, PALETTE_BITMAP, &source, count, transparent);
    told("made", hr);
    CALL1(palette, PALETTE_COUNT, &got);
    fill(colors, 0xcc, sizeof colors);
    CALL3(palette, PALETTE_COLORS, 256, colors, &got);
    for (k = 0; k < sizeof colors; k++) {
        hash = (hash ^ ((unsigned char *)colors)[k]) * 16777619u;
    }
    put(" colors=");
    number(got);
    put(" ");
    put_hex(hash);
    RELEASE(palette);
    refed();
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
    refs = 1;
    wide2 = high2 = format2 = size_calls = format_calls = 0;
    size_from = format_from = 2;
    format3 = 0;
    empty_iid = 0;
}

static void started(const char *name, DWORD format) {
    put(name);
    put(" ");
    put(formats[format].name);
    reset(format);
}

void entry(void) {
    static const DWORD kinds[] = {F_GRAY8, F_BGR24, F_BGRA, F_IDX4};
    static const DWORD counts[] = {2, 3, 16, 256};
    static const DWORD odd[][2] = {{0, 0}, {0, 5}, {5, 0}, {1, 1}, {0x7fffffff, 1}, {0x80000000u, 1}, {1, 0x80000000u}};
    DWORD i, k, stage;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    source.table = changing_table;
    wic = factory();
    for (i = 0; i < FORMATS; i++) {
        started("format", i);
        made(16, 0);
    }
    for (k = 0; k < 4; k++) {
        started("count", F_BGR24);
        put(" ");
        number(counts[k]);
        made(counts[k], 0);
        started("clear", F_GRAY8);
        put(" ");
        number(counts[k]);
        made(counts[k], 1);
    }
    for (k = 0; k < sizeof odd / sizeof *odd; k++) {
        for (i = 0; i < 2; i++) {
            started("odd", kinds[i]);
            put(" ");
            put_hex(odd[k][0]);
            put(" ");
            put_hex(odd[k][1]);
            wide = odd[k][0];
            high = odd[k][1];
            made(16, 0);
        }
    }
    for (stage = QUERIED; stage <= COPIED; stage++) {
        for (i = 0; i < 4; i++) {
            for (k = 0; k < 2; k++) {
                /* 尋ねたインターフェイスを渡さずに成功の答えを返す源では、Windows は落ちる。 */
                if (stage == QUERIED && k) {
                    continue;
                }
                started("fail", kinds[i]);
                put(" ");
                number(stage);
                fail_at = stage;
                answer = k ? 1 : ODD;
                /* 成功の答えの写しは画素を書く (書かなければ残っていた値が色になる)。 */
                wrote = k;
                made(16, 0);
            }
        }
    }
    for (i = 0; i < 4; i++) {
        started("second", kinds[i]);
        put(" format");
        fail_at = FORMATTED;
        skipped = 1;
        made(16, 0);
        started("second", kinds[i]);
        put(" size");
        fail_at = SIZED;
        skipped = 1;
        made(16, 0);
        started("third", kinds[i]);
        put(" copy");
        fail_at = COPIED;
        copies_left = 2;
        made(16, 0);
    }
    {
        static const DWORD pairs[][2] = {{F_GRAY8, F_BGR24}, {F_BGR24, F_GRAY8}, {F_GRAY8, F_IDX8}, {F_IDX8, F_GRAY8}, {F_BGR24, F_IDX8}, {F_IDX8, F_BGR24},
            {F_GRAY8, F_CMYK}, {F_CMYK, F_GRAY8}, {F_BGR24, F_BGRA}, {F_BGRA, F_BGR24}};
        static const DWORD sizes[][4] = {{13, 19, 5, 4}, {5, 4, 13, 19}, {13, 19, 0, 0}, {0, 0, 5, 4}};
        for (k = 0; k < sizeof pairs / sizeof *pairs; k++) {
            started("change", pairs[k][0]);
            put(" ");
            put(formats[pairs[k][1]].name);
            format2 = pairs[k][1] + 1;
            made(16, 0);
        }
        for (k = 0; k < sizeof sizes / sizeof *sizes; k++) {
            for (i = 0; i < 2; i++) {
                started("resize", kinds[i]);
                put(" ");
                number(sizes[k][0]);
                put(" ");
                number(sizes[k][2]);
                wide = sizes[k][0];
                high = sizes[k][1];
                wide2 = sizes[k][2];
                high2 = sizes[k][3];
                if (wide2 == 0) {
                    wide2 = 1;
                    high2 = 0;
                }
                made(16, 0);
            }
        }
        for (stage = SIZED; stage <= COPIED; stage++) {
            started("cmyk", F_CMYK);
            put(" ");
            number(stage);
            fail_at = stage;
            made(16, 0);
        }
    }
    {
        static const DWORD firsts[] = {F_GRAY8, F_BGR24, F_IDX8, F_CMYK};
        static const DWORD thirds[] = {F_GRAY8, F_BGR24, F_IDX8, F_CMYK, F_BGRA};
        static const DWORD spans[][4] = {{13, 19, 0x7fffffffu, 1}, {0x7fffffffu, 1, 13, 19}, {13, 19, 0, 0}, {13, 19, 20, 19}, {13, 19, 13, 18}};
        /* 三度目の形式だけが違う。 */
        for (i = 0; i < 4; i++) {
            for (k = 0; k < 5; k++) {
                if (firsts[i] == thirds[k]) {
                    continue;
                }
                started("later", firsts[i]);
                put(" ");
                put(formats[thirds[k]].name);
                format2 = thirds[k] + 1;
                format_from = 3;
                made(16, 0);
            }
        }
        for (k = 0; k < FORMATS; k++) {
            started("cmyks", F_CMYK);
            put(" ");
            put(formats[k].name);
            format2 = k + 1;
            format_from = 3;
            made(16, 0);
        }
        /* 二度目が索引で三度目が違う。 */
        for (k = 0; k < 2; k++) {
            started("indexed", k ? F_GRAY8 : F_BGR24);
            format2 = F_IDX8 + 1;
            format3 = F_GRAY8 + 1;
            made(16, 0);
        }
        for (k = 0; k < sizeof spans / sizeof *spans; k++) {
            for (i = 0; i < 2; i++) {
                started("span", kinds[i]);
                put(" ");
                number(k);
                wide = spans[k][0];
                high = spans[k][1];
                wide2 = spans[k][2];
                high2 = spans[k][3];
                if (wide2 == 0) {
                    wide2 = 1;
                    high2 = 0;
                }
                made(16, 0);
            }
        }
        for (k = 0; k < 2; k++) {
            /* 二度目のパレットだけを断る。 */
            started("again", F_BGR24);
            put(" palette ");
            number(k);
            format2 = F_IDX8 + 1;
            fail_at = COLORED;
            skipped = 1;
            answer = k ? 1 : ODD;
            made(16, 0);
        }
        /* 二度目だけ bgr24 と答える源 (変換器がそのまま通す)。 */
        {
            static const DWORD later[] = {F_GRAY8, F_IDX8, F_BGRA, F_CMYK};
            for (k = 0; k < 4; k++) {
                started("through", F_GRAY8);
                put(" ");
                put(formats[later[k]].name);
                format2 = F_BGR24 + 1;
                format3 = later[k] + 1;
                made(16, 0);
            }
            for (k = 0; k < sizeof spans / sizeof *spans; k++) {
                started("throughspan", F_GRAY8);
                put(" ");
                number(k);
                format2 = F_BGR24 + 1;
                wide = spans[k][0];
                high = spans[k][1];
                wide2 = spans[k][2];
                high2 = spans[k][3];
                if (wide2 == 0) {
                    wide2 = 1;
                    high2 = 0;
                }
                made(16, 0);
            }
            for (stage = SIZED; stage <= COPIED; stage++) {
                started("throughfail", F_GRAY8);
                put(" ");
                number(stage);
                format2 = F_BGR24 + 1;
                fail_at = stage;
                made(16, 0);
            }
        }
        started("change", F_BGR24);
        put(" cmyk");
        format2 = F_CMYK + 1;
        made(16, 0);
        for (i = 0; i < 2; i++) {
            started("empty", i ? F_GRAY8 : F_BGR24);
            empty_iid = IID_CONVERTING.data1;
            made(16, 0);
        }
    }
    RELEASE(wic);
    ExitProcess(42);
}
