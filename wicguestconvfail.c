/*
 * ゲストの作った源の上の形式の変換器の測定: 初期化の途中と写しの途中の失敗、NULL の出力先、源の大きさが変わるとき。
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
    static const DWORD stages[] = {QUERIED, SIZED, FORMATTED, RESOLVED, COLORED};
    DWORD i, j, k;
    void *made, *palette = NULL;
    HRESULT hr;
    UINT w;
    DWORD dpi[4];
    start();
    CALL1(wic, NEW_PALETTE, &palette);
    for (i = 0; i < 5; i++) {
        for (j = 0; j < 2; j++) {
            for (k = 0; k < 3; k++) {
                /* QueryInterface の成功はポインタを書くことなので、尋ねを断る所は失敗の答えだけ。 */
                if (stages[i] == QUERIED && j == 1) {
                    continue;
                }
                format_at = k == 2 ? F_IDX4 : F_BGR24;
                fail_at = stages[i];
                answer = j == 0 ? ODD : 1;
                refs = 1;
                put("stage ");
                number(i);
                say("");
                put_hex(answer);
                say(k == 0 ? "same" : k == 1 ? "gray" : "idx");
                made = converted(&formats[k == 0 ? F_BGR24 : F_GRAY8].guid, 0, NULL, 0, 0, &hr);
                told("made", hr);
                refed();
                facts(made, palette);
                copied(made, &part, 64, 2048);
                fail_at = NEVER;
                facts(made, palette);
                told("again", CALL7(made, INITIALIZE, &source, &formats[F_GRAY8].guid, 0, 0, 0, 0, 0));
                refed();
                facts(made, palette);
                freed(made);
            }
        }
    }
    /* 二度目の尋ねの失敗。 */
    for (i = 0; i < 2; i++) {
        for (k = 0; k < 2; k++) {
            format_at = F_BGR24;
            fail_at = i == 0 ? SIZED : FORMATTED;
            answer = ODD;
            skipped = 1;
            refs = 1;
            put("second ");
            number(i);
            say(k == 0 ? "same" : "gray");
            made = converted(&formats[k == 0 ? F_BGR24 : F_GRAY8].guid, 0, NULL, 0, 0, &hr);
            told("made", hr);
            refed();
            fail_at = NEVER;
            skipped = 0;
            facts(made, palette);
            told("again", CALL7(made, INITIALIZE, &source, &formats[F_GRAY8].guid, 0, 0, 0, 0, 0));
            refed();
            facts(made, palette);
            freed(made);
        }
    }
    /* 写しの途中の失敗と、失敗でない別の答え。 */
    for (k = 0; k < 4; k++) {
        format_at = F_BGR24;
        refs = 1;
        put("broken");
        number(k);
        made = converted(&formats[k < 2 ? F_BGR24 : F_GRAY8].guid, 0, NULL, 0, 0, &hr);
        ended();
        fail_at = COPIED;
        copies_left = k & 1;
        answer = ODD;
        copied(made, &part, 64, 2048);
        answer = 1;
        wrote = 1;
        copies_left = k & 1;
        copied(made, &part, 64, 2048);
        wrote = 0;
        fail_at = NEVER;
        freed(made);
    }
    /* 写しのときに源の大きさが変わる。 */
    for (k = 0; k < 2; k++) {
        format_at = F_BGR24;
        refs = 1;
        put("shrunk");
        number(k);
        made = converted(&formats[k == 0 ? F_BGR24 : F_GRAY8].guid, 0, NULL, 0, 0, &hr);
        ended();
        wide = 9;
        high = 11;
        copies(made);
        facts(made, NULL);
        wide = 13;
        high = 19;
        freed(made);
    }
    /* NULL の出力先。 */
    for (k = 0; k < 2; k++) {
        format_at = F_BGR24;
        refs = 1;
        put(k == 0 ? "nulls gray" : "nulls same");
        made = converted(&formats[k == 0 ? F_GRAY8 : F_BGR24].guid, 0, NULL, 0, 0, &hr);
        ended();
        put(" ");
        told("size null", CALL2(made, GET_SIZE, NULL, &w));
        told("format null", CALL1(made, GET_FORMAT, NULL));
        ended();
        put(" ");
        told("resolution null", CALL2(made, GET_RESOLUTION, NULL, dpi));
        ended();
        put(" ");
        told("palette null", CALL1(made, COPY_PALETTE, NULL));
        ended();
        freed(made);
    }
    /* NULL の源と、二度の初期化。 */
    format_at = F_BGR24;
    refs = 1;
    CALL1(wic, NEW_CONVERTER, &made);
    put("null");
    told("made", CALL7(made, INITIALIZE, NULL, &formats[F_GRAY8].guid, 0, 0, 0, 0, 0));
    ended();
    freed(made);
    refs = 1;
    put("twice");
    made = converted(&formats[F_GRAY8].guid, 0, NULL, 0, 0, &hr);
    told("made", hr);
    refed();
    told("again", CALL7(made, INITIALIZE, &source, &formats[F_GRAY8].guid, 0, 0, 0, 0, 0));
    refed();
    freed(made);
    RELEASE(palette);
    RELEASE(wic);
    ExitProcess(42);
}
