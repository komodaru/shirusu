/*
 * ゲストの作った源 (IWICBitmapSource) の上の切り抜きと向きの変換の測定。源の呼ばれた方法と引数を順に書き、WIC の物の答えと画素を書く。
 * 源が画素を書く先は、呼んだ側の置き場の中ならその位置 (+n)、他の置き場なら temp と書く。
 */
#include "wic.h"

#define WIDE 13
#define HIGH 19
#define ODD 0x80041234u

enum { NEVER, QUERIED, SIZED, FORMATTED, RESOLVED, COLORED, COPIED };

static void *wic;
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
    return (HRESULT)(fail_at == SIZED ? answer : 0);
}

static HRESULT WINAPI my_format(void *this, GUID *format) {
    (void)this;
    say("format");
    if (format == NULL) {
        say("null");
        return (HRESULT)0x80070057;
    }
    *format = formats[format_at].guid;
    return (HRESULT)(fail_at == FORMATTED ? answer : 0);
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
static void asked(void *made, void *palette) {
    UINT w = 0, h = 0;
    DWORD dpi[4] = {0, 0, 0, 0};
    GUID got;
    fill(&got, 0, sizeof got);
    put(" ");
    told("size", CALL2(made, GET_SIZE, &w, &h));
    say("");
    number(w);
    put("x");
    number(h);
    told("format", CALL1(made, GET_FORMAT, &got));
    say("");
    put_hex(got.data1);
    put_hex(got.data4[7]);
    told("resolution", CALL2(made, GET_RESOLUTION, &dpi[0], &dpi[2]));
    say("");
    put_hex(dpi[1]);
    put_hex(dpi[3]);
    told("palette", CALL1(made, COPY_PALETTE, palette));
    ended();
}

static void refused(void *made) {
    UINT w = 0;
    DWORD dpi[2];
    put(" ");
    told("size null", CALL2(made, GET_SIZE, NULL, &w));
    told("size null", CALL2(made, GET_SIZE, &w, NULL));
    told("format null", CALL1(made, GET_FORMAT, NULL));
    told("resolution null", CALL2(made, GET_RESOLUTION, NULL, dpi));
    told("resolution null", CALL2(made, GET_RESOLUTION, dpi, NULL));
    told("palette null", CALL1(made, COPY_PALETTE, NULL));
    ended();
}

static const DWORD options[] = {0, 1, 2, 3, 8, 16, 9, 11};
static const char *const option_names[] = {"turn0", "turn1", "turn2", "turn3", "turn8", "turn16", "turn9", "turn11"};

static void *turned(DWORD option, HRESULT *hr) {
    void *made = NULL;
    CALL1(wic, NEW_FLIP, &made);
    *hr = CALL2(made, INITIALIZE, &source, option);
    return made;
}

static void *clipped(const WICRECT *rect, HRESULT *hr) {
    void *made = NULL;
    CALL1(wic, NEW_CLIPPER, &made);
    *hr = CALL2(made, INITIALIZE, &source, rect);
    return made;
}

void entry(void) {
    static const DWORD kinds[] = {F_GRAY8, F_BGR24, F_BGRA, F_BGR565, F_BW, F_IDX4};
    static const WICRECT whole[] = {{0, 0, 13, 19}, {0, 0, 19, 13}};
    static const WICRECT rects[] = {{0, 0, 2, 3}, {3, 5, 9, 2}, {-1, 0, 2, 2}, {0, 0, 0, 2}, {0, 0, 2, 0}, {0, 0, 2, -2}, {12, 18, 2, 2}, {100, 100, 2, 2}, {0, 0, 0x7fffffff, 1}};
    static const WICRECT part = {1, 2, 11, 16};
    static const DWORD stages[] = {QUERIED, SIZED, FORMATTED};
    static const DWORD answers[] = {ODD, 1};
    DWORD i, j, k;
    void *made, *palette = NULL;
    HRESULT hr;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    source.table = source_table;
    wic = factory();
    wide = 13;
    high = 19;
    for (i = 0; i < 6; i++) {
        format_at = kinds[i];
        for (j = 0; j < 8; j++) {
            refs = 1;
            put(formats[format_at].name);
            say(option_names[j]);
            made = turned(options[j], &hr);
            told("made", hr);
            refed();
            copied(made, NULL, 128, 4096);
            copied(made, &whole[options[j] & 1], 128, 4096);
            copied(made, &part, 64, 2048);
            freed(made);
        }
        refs = 1;
        put(formats[format_at].name);
        say("clip");
        made = clipped(&part, &hr);
        told("made", hr);
        refed();
        copied(made, NULL, 64, 2048);
        freed(made);
    }
    /* 引数の拒みと、大きさと行の幅の確かめ。 */
    format_at = F_GRAY8;
    for (j = 0; j < 5; j++) {
        refs = 1;
        if (j < 4) {
            put("args");
            say(option_names[j == 3 ? 4 : j]);
            made = turned(options[j == 3 ? 4 : j], &hr);
        } else {
            put("args clip");
            made = clipped(&part, &hr);
        }
        ended();
        for (k = 0; k < sizeof rects / sizeof *rects; k++) {
            copied(made, &rects[k], 100, 1024);
        }
        copied(made, &rects[0], 1, 1024);
        copied(made, &rects[0], 0, 1024);
        copied(made, &rects[0], 100, 201);
        copied(made, &rects[0], 100, 202);
        copied(made, &rects[0], 0x7fffffff, 0xffffffffu);
        put(" ");
        told("null out", CALL4(made, COPY_PIXELS, &rects[0], 100, 1024, NULL));
        ended();
        refused(made);
        copied(made, &rects[0], 100, 1024);
        freed(made);
    }
    /* パレット。 */
    format_at = F_IDX4;
    CALL1(wic, NEW_PALETTE, &palette);
    for (j = 0; j < 3; j++) {
        UINT count = 0;
        refs = 1;
        put(j == 2 ? "palette clip" : "palette turn");
        made = j == 2 ? clipped(&part, &hr) : turned(j, &hr);
        ended();
        asked(made, palette);
        CALL1(palette, PALETTE_COUNT, &count);
        put(" colors ");
        number(count);
        ended();
        fail_at = RESOLVED;
        answer = ODD;
        asked(made, palette);
        fail_at = COLORED;
        asked(made, palette);
        answer = 1;
        asked(made, palette);
        fail_at = NEVER;
        put(" again");
        told("made", CALL2(made, INITIALIZE, &source, j == 2 ? (DWORD)&part : 0));
        refed();
        freed(made);
    }
    RELEASE(palette);
    /* 初期化の途中の失敗。 */
    format_at = F_GRAY8;
    for (i = 0; i < 3; i++) {
        /* QueryInterface の成功はポインタを書くことなので、尋ねを断る所は失敗の答えだけ。 */
        for (j = 0; j < (stages[i] == QUERIED ? 1u : 2u); j++) {
            fail_at = stages[i];
            answer = answers[j];
            for (k = 0; k < 3; k++) {
                refs = 1;
                put("stage ");
                number(i);
                say("");
                put_hex(answer);
                made = k == 2 ? clipped(&part, &hr) : turned(k, &hr);
                told("made", hr);
                refed();
                fail_at = NEVER;
                asked(made, NULL);
                copied(made, &rects[0], 100, 1024);
                freed(made);
                fail_at = stages[i];
            }
        }
    }
    fail_at = NEVER;
    /* 写しの途中の失敗。0 は大きさを聞く所。 */
    for (j = 0; j < 5; j++) {
        static const DWORD tried[] = {0, 1, 2, 4, 1};
        for (k = 0; k < 4; k++) {
            refs = 1;
            put("broken");
            say(option_names[tried[j]]);
            say("");
            number(k);
            made = turned(options[tried[j]], &hr);
            ended();
            fail_at = k == 3 ? SIZED : COPIED;
            copies_left = k;
            answer = k == 2 ? 1 : ODD;
            copied(made, j == 4 ? &part : NULL, 128, 4096);
            fail_at = NEVER;
            freed(made);
        }
    }
    /* 写しのときに源の大きさが変わる。 */
    for (j = 1; j < 5; j++) {
        refs = 1;
        put("shrunk");
        say(option_names[j]);
        made = turned(options[j], &hr);
        ended();
        wide = 9;
        high = 11;
        copied(made, &rects[0], 100, 1024);
        copied(made, NULL, 100, 2048);
        asked(made, NULL);
        wide = 13;
        high = 19;
        freed(made);
    }
    RELEASE(wic);
    ExitProcess(42);
}
