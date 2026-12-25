/*
 * ゲストの作った源の上の形式の変換器の測定: 形式の組ごとの、源への要求の順と答えと画素、引数の拒み、矩形と置き場の確かめ、
 * ディザ。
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
    if (iid->data1 == 0x7543696au) {
        for (DWORD n = 0; n < 16; n++) {
            char t[3] = {"0123456789abcdef"[((const unsigned char *)iid)[n] >> 4], "0123456789abcdef"[((const unsigned char *)iid)[n] & 15], 0};
            put(t);
        }
    }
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
    if (fail_at == COPIED && copies_left-- == 0) {
        return (HRESULT)answer;
    }
    for (row = 0; to != NULL && row < (DWORD)rect->h && row < 64 && (DWORD)rect->w < 256; row++) {
        for (i = 0; i < ((DWORD)rect->w * bits + 7) / 8; i++) {
            if (stride < 0x1000 && row * stride + i < 2048) {
                to[row * stride + i] = (unsigned char)(((DWORD)rect->x * bits / 8 + i) * 7 + ((DWORD)rect->y + row) * 13 + 1);
            }
        }
    }
    return 0;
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


static void facts(void *made, void *palette) {
    UINT w, h;
    GUID got;
    DWORD dpi[4] = {0, 0, 0, 0};
    put(" ");
    told("size", CALL2(made, GET_SIZE, &w, &h));
    told("format", CALL1(made, GET_FORMAT, &got));
    told("resolution", CALL2(made, GET_RESOLUTION, &dpi[0], &dpi[2]));
    if (palette != NULL) {
        told("palette", CALL1(made, COPY_PALETTE, palette));
    }
    ended();
}

static void *converted(const GUID *target, DWORD dither, void *palette, DWORD high_word, DWORD kind, HRESULT *hr) {
    void *made = NULL;
    CALL1(wic, NEW_CONVERTER, &made);
    *hr = CALL7(made, INITIALIZE, &source, target, dither, palette, 0, high_word, kind);
    return made;
}

static const WICRECT part = {1, 2, 11, 6};
static const WICRECT low = {0, 5, 13, 2};
static const WICRECT next = {0, 7, 13, 2};

static void copies(void *made) {
    copied(made, NULL, 128, 4096);
    copied(made, &part, 64, 2048);
    copied(made, &low, 64, 2048);
    copied(made, &next, 64, 2048);
}

static void start(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    source.table = source_table;
    wic = factory();
    wide = 13;
    high = 19;
}

void entry(void) {
    static const DWORD from[] = {F_GRAY8, F_BGR24, F_BGRA, F_BGR565, F_BW, F_IDX4};
    static const DWORD to[] = {F_GRAY8, F_BGR24, F_BGRA, F_BGR565, F_BW};
    static const WICRECT out_of = {12, 18, 2, 2};
    static const WICRECT odd_rects[] = {{0, 0, 0, 2}, {-1, 0, 2, 2}, {0, 0, 2, 0}, {0, 0, 2, -2}, {0, 0, -2, 2}, {0, 0, 0x7fffffff, 1}, {0, 0, 2, 0x7fffffff}};
    static GUID strange = {0x12345678, 0, 0, {0, 0, 0, 0, 0, 0, 0, 1}};
    DWORD i, j;
    void *made, *palette = NULL, *given = NULL, *fixed = NULL, *blank = NULL;
    HRESULT hr;
    start();
    CALL1(wic, NEW_PALETTE, &palette);
    CALL1(wic, NEW_PALETTE, &given);
    CALL2(given, PALETTE_PREDEFINED, 3, 0);
    CALL1(wic, NEW_PALETTE, &fixed);
    CALL2(fixed, PALETTE_PREDEFINED, 2, 0);
    CALL1(wic, NEW_PALETTE, &blank);
    for (i = 0; i < 6; i++) {
        format_at = from[i];
        for (j = 0; j < 5; j++) {
            refs = 1;
            put(formats[from[i]].name);
            say(formats[to[j]].name);
            made = converted(&formats[to[j]].guid, 0, NULL, 0, 0, &hr);
            told("made", hr);
            refed();
            facts(made, palette);
            copies(made);
            if (j == 0 || j == 4) {
                copied(made, &out_of, 100, 1024);
                for (hr = 0; hr < (HRESULT)(sizeof odd_rects / sizeof *odd_rects); hr++) {
                    copied(made, &odd_rects[hr], 100, 1024);
                }
                copied(made, &part, 1, 1024);
                copied(made, &part, 0, 1024);
                copied(made, &part, 100, 511);
                copied(made, &part, 100, 510);
                copied(made, &part, 100, 20);
                put(" ");
                told("null out", CALL4(made, COPY_PIXELS, &part, 100, 1024, NULL));
                ended();
            }
            freed(made);
        }
        refs = 1;
        put(formats[from[i]].name);
        say("idx8 given");
        made = converted(&formats[F_IDX8].guid, 0, given, 0, 0, &hr);
        told("made", hr);
        refed();
        facts(made, palette);
        copied(made, NULL, 128, 4096);
        freed(made);
    }
    /* 引数の拒み。 */
    for (i = 0; i < 3; i++) {
        static const DWORD srcs[] = {F_BGR24, F_IDX4, F_GRAY8};
        format_at = srcs[i];
        for (j = 0; j < 8; j++) {
            const GUID *target = &formats[F_BW].guid;
            DWORD dither = 0, kind = 0, high_word = 0;
            void *with = NULL;
            /* 灰色の源を索引の形式へパレット無しで変えると、Windows は落ちる。 */
            if (j == 4 && i == 2) {
                continue;
            }
            refs = 1;
            put("refuse");
            number(i);
            say("");
            number(j);
            if (j == 0) target = &strange;
            if (j == 1) dither = 99;
            if (j == 2) kind = 99;
            if (j == 3) high_word = 0x40690000;
            if (j == 4) target = &formats[F_IDX8].guid;
            if (j == 5) { target = &formats[F_IDX8].guid; kind = 3; dither = 99; }
            if (j == 6) { target = &formats[F_IDX8].guid; with = blank; }
            if (j == 7) { target = &formats[srcs[i]].guid; dither = 99; high_word = 0x40690000; }
            made = converted(target, dither, with, high_word, kind, &hr);
            told("made", hr);
            refed();
            copied(made, &part, 64, 2048);
            told("again", CALL7(made, INITIALIZE, &source, &formats[F_GRAY8].guid, 0, 0, 0, 0, 0));
            refed();
            freed(made);
        }
    }
    /* ディザ。誤差を散らすものは、続きでない行なら始めの行からたどる。 */
    for (i = 0; i < 4; i++) {
        format_at = F_BGR24;
        refs = 1;
        put("dither");
        number(i);
        made = i < 2 ? converted(&formats[F_BW].guid, 8, i & 1 ? fixed : NULL, 0, i & 1 ? 0 : 2, &hr) : converted(&formats[F_IDX8].guid, 8, i & 1 ? given : NULL, 0, i & 1 ? 0 : 2, &hr);
        told("made", hr);
        refed();
        copies(made);
        copied(made, &next, 64, 2048);
        copied(made, &low, 64, 2048);
        freed(made);
    }
    RELEASE(palette);
    RELEASE(given);
    RELEASE(fixed);
    RELEASE(blank);
    RELEASE(wic);
    ExitProcess(42);
}
