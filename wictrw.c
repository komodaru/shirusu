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
/* IWICBitmapSourceTransform を持つ源。 */
static DWORD can_turn, shrink, other_format, supports_answer, copy_answer, size_answer;
static FACE transform;

static void said(const char *name, DWORD value) {
    put(" ");
    put(name);
    put("=");
    number(value);
}

static HRESULT WINAPI tr_query(void *this, const GUID *iid, void **got) {
    (void)this;
    say("t.query:");
    put_hex(iid->data1);
    *got = NULL;
    return (HRESULT)0x80004002u;
}

static DWORD WINAPI tr_add(void *this) {
    (void)this;
    say("t.addref");
    return ++refs;
}

static DWORD WINAPI tr_release(void *this) {
    (void)this;
    say("t.release");
    return --refs;
}

static HRESULT WINAPI tr_copy(void *this, const WICRECT *rect, UINT w, UINT h, GUID *format, DWORD turn, UINT stride, UINT size, unsigned char *to) {
    DWORD row, i, bits = formats[format_at].bits;
    (void)this;
    say("t.copy:");
    if (rect == NULL) put("null");
    else {
        number((DWORD)rect->x); put(","); number((DWORD)rect->y); put(","); number((DWORD)rect->w); put(","); number((DWORD)rect->h);
    }
    put(";");
    number(w); put(","); number(h); put(",");
    if (format == NULL) put("null"); else put_format(format);
    put(",");
    number(turn); put(","); number(stride); put(","); number(size);
    if (to == NULL) put(",null");
    else if (to >= pixels && to < pixels + sizeof pixels) { put(",+"); number((DWORD)(to - pixels)); }
    else put(",temp");
    for (row = 0; to != NULL && rect != NULL && row < (DWORD)rect->h && row < 64 && (DWORD)rect->w < 256; row++) {
        for (i = 0; i < ((DWORD)rect->w * bits + 7) / 8; i++) {
            if (stride < 0x1000 && row * stride + i < 2048) {
                to[row * stride + i] = (unsigned char)(((DWORD)rect->x * bits / 8 + i) * 7 + ((DWORD)rect->y + row) * 13 + turn * 31 + w);
            }
        }
    }
    return (HRESULT)copy_answer;
}

static DWORD csize_fail, csize_over_w, csize_over_h;
static HRESULT WINAPI tr_size(void *this, UINT *w, UINT *h) {
    (void)this;
    say("t.closestsize:");
    number(*w);
    put(",");
    number(*h);
    if (shrink) {
        if (*w < (wide + 1) / 2) *w = (wide + 1) / 2; else if (*w > wide) *w = wide;
        if (*h < (high + 1) / 2) *h = (high + 1) / 2; else if (*h > high) *h = high;
    } else {
        *w = wide;
        *h = high;
    }
    if (csize_over_w) { *w = csize_over_w; *h = csize_over_h; }
    return (HRESULT)csize_fail;
}

static HRESULT WINAPI tr_format(void *this, GUID *format) {
    (void)this;
    say("t.closestformat:");
    put_format(format);
    if (!other_format) *format = formats[format_at].guid;
    return 0;
}

static HRESULT WINAPI tr_supports(void *this, DWORD turn, BOOL *yes) {
    (void)this;
    say("t.supports:");
    number(turn);
    *yes = (can_turn >> turn) & 1;
    return (HRESULT)supports_answer;
}

static const void *const transform_table[] = {tr_query, tr_add, tr_release, tr_copy, tr_size, tr_format, tr_supports};

static HRESULT WINAPI my_query2(void *this, const GUID *iid, void **got) {
    if (iid->data1 == 0x3b16811b) {
        say("query:3b16811b");
        *got = &transform;
        refs++;
        return 0;
    }
    return my_query(this, iid, got);
}

static DWORD WINAPI my_add2(void *this) { say("s.addref"); return my_add(this); }
static DWORD WINAPI my_release2(void *this) { say("s.release"); return my_release(this); }

static const void *const source2_table[] = {my_query2, my_add2, my_release2, my_size, my_format, my_resolution, my_palette, my_copy};

static void start(DWORD format) {
    format_at = format;
    refs = 1;
    fail_at = NEVER;
    skipped = 0;
    wrote = 0;
    copies_left = 0;
    answer = ODD;
}


static void tried(void *made, const char *name, const WICRECT *rect, UINT stride, UINT size, unsigned char *to) {
    put(name);
    fill(pixels, 0xcc, sizeof pixels);
    told("copy", CALL4(made, COPY_PIXELS, rect, stride, size, to));
    hashed();
    ended();
}

static void *opened(DWORD turn) {
    void *made = NULL;
    CALL1(wic, NEW_FLIP, &made);
    told("in", CALL2(made, 8, &source, turn));
    said("refs", refs);
    ended();
    return made;
}

static void closed(void *made) {
    RELEASE(made);
    put(" freed");
    said("refs", refs);
    ended();
}

static void scaled(const char *name, DWORD format, DWORD w, DWORD h, DWORD mode) {
    void *made = NULL;
    UINT a = 0, b = 0;
    GUID got;
    static const WICRECT part = {1, 2, 3, 2};
    put(name); said("fmt", format); said("w", w); said("h", h); said("mode", mode);
    CALL1(wic, NEW_SCALER, &made);
    told("in", CALL4(made, 8, &source, w, h, mode));
    said("refs", refs);
    ended();
    put("  got");
    told("size", CALL2(made, GET_SIZE, &a, &b)); said("w", a); said("h", b);
    told("format", CALL1(made, 4, &got)); put(" "); if (got.data1) put_format(&got);
    ended();
    {
        WICRECT all = {0, 0, 0, 0};
        all.w = (int)w; all.h = (int)h;
        copied(made, &all, 100, 4096);
        copied(made, &part, 100, 4096);
    }
    RELEASE(made);
    put(" freed"); said("refs", refs); ended();
}

static void fresh(DWORD format, DWORD shrinks) {
    start(format);
    can_turn = 0xffffffffu;
    shrink = shrinks;
    csize_fail = 0;
    csize_over_w = 0;
    csize_over_h = 0;
    other_format = 0;
    copy_answer = 0;
    supports_answer = 0;
}

static void init(const char *name, DWORD format, DWORD w, DWORD h, DWORD mode) {
    void *made = NULL;
    UINT a = 0, b = 0;
    GUID got;
    static const WICRECT part = {1, 1, 2, 2};
    put(name); said("fmt", format); said("w", w); said("h", h); said("mode", mode);
    CALL1(wic, NEW_SCALER, &made);
    told("in", CALL4(made, 8, &source, w, h, mode));
    said("refs", refs);
    ended();
    fail_at = NEVER; csize_fail = 0; supports_answer = 0; copy_answer = 0;
    put("  got");
    told("size", CALL2(made, GET_SIZE, &a, &b)); said("w", a); said("h", b);
    got.data1 = 0;
    told("format", CALL1(made, 4, &got)); put(" "); if (got.data1) put_format(&got);
    ended();
    copied(made, &part, 100, 4096);
    put("  again"); told("in", CALL4(made, 8, &source, w, h, mode)); said("refs", refs); ended();
    RELEASE(made);
    put(" freed"); said("refs", refs); ended();
}

static void midway(const char *name, DWORD format, DWORD w, DWORD h, DWORD at_row, DWORD copies) {
    void *made = NULL;
    static const WICRECT all = {0, 0, 5, 8};
    put(name); said("fmt", format); said("row", at_row);
    CALL1(wic, NEW_SCALER, &made);
    told("in", CALL4(made, 8, &source, w, h, 1));
    ended();
    copy_answer = ODD;
    csize_over_h = 0;
    skipped = 0;
    put("  one");
    fail_at = NEVER;
    if (copies) { fail_at = FORMATTED; skipped = at_row; }
    copied(made, &all, 100, 4096);
    fail_at = NEVER; copy_answer = 0;
    put("  two");
    copied(made, &all, 100, 4096);
    RELEASE(made);
}

static void direct(void) {
    void *made = NULL, *palette = NULL;
    UINT a = 0, b = 0;
    DWORD dpi[4] = {0, 0, 0, 0};
    GUID got;
    static const WICRECT part = {1, 2, 3, 2}, outside = {6, 9, 4, 4}, negative = {0, 0, -1, 2};
    fresh(F_BGR24, 1);
    put("direct");
    CALL1(wic, NEW_PALETTE, &palette);
    CALL1(wic, NEW_SCALER, &made);
    told("in", CALL4(made, 8, &source, 7, 10, 1));
    ended();
    put("res"); told("resolution", CALL2(made, 5, &dpi[0], &dpi[2])); said("x", dpi[1]); said("y", dpi[3]); ended();
    put("resnull"); told("resolution", CALL2(made, 5, NULL, &dpi[2])); ended();
    put("pal"); told("palette", CALL1(made, 6, palette)); ended();
    put("palnull"); told("palette", CALL1(made, 6, NULL)); ended();
    put("sizenull"); told("size", CALL2(made, GET_SIZE, NULL, &b)); ended();
    put("fmtnull"); told("format", CALL1(made, 4, NULL)); ended();
    put("nullrect"); copied(made, NULL, 100, 4096);
    put("outside"); copied(made, &outside, 100, 4096);
    put("negative"); copied(made, &negative, 100, 4096);
    put("narrow"); copied(made, &part, 1, 4096);
    put("short"); copied(made, &part, 100, 3);
    put("nullout"); told("copy", CALL4(made, COPY_PIXELS, &part, 100, 4096, NULL)); ended();
    put("fmtfail"); fail_at = FORMATTED; copied(made, &part, 100, 4096); fail_at = NEVER;
    format_at = F_BGRA;
    put("changed"); copied(made, &part, 100, 4096);
    put("changedfmt"); told("format", CALL1(made, 4, &got)); put(" "); put_format(&got); ended();
    format_at = F_BGR24;
    RELEASE(made);
    put(" freed"); said("refs", refs); ended();
    RELEASE(palette);
}

static HRESULT WINAPI my_query3(void *this, const GUID *iid, void **got) {
    return my_query(this, iid, got);
}
static const void *const plain_table[] = {my_query3, my_add2, my_release2, my_size, my_format, my_resolution, my_palette, my_copy};

void entry(void) {
    void *made = NULL, *palette = NULL;
    UINT dpi = 0;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    source.table = plain_table;
    transform.table = transform_table;
    wic = factory();
    wide = WIDE;
    high = HIGH;
    fresh(F_BGR24, 0); init("ok", F_BGR24, 5, 8, 0);
    fresh(F_BGR24, 0); init("zero", F_BGR24, 0, 8, 0);
    fresh(F_BGR24, 0); init("badmode", F_BGR24, 5, 8, 9);
    fresh(F_BGR24, 0); init("huge", F_BGR24, 0x40000000u, 8, 0);
    fresh(F_BGR24, 0); fail_at = FORMATTED; skipped = 1; init("fmt1", F_BGR24, 5, 8, 0);
    fresh(F_BGR24, 0); fail_at = SIZED; init("size0", F_BGR24, 5, 8, 0);
    fresh(F_BGR565, 0); fail_at = SIZED; skipped = 1; init("size1", F_BGR565, 5, 8, 0);
    fresh(F_IDX8, 0); fail_at = COLORED; init("pal", F_IDX8, 5, 8, 0);
    source.table = source2_table;
    fresh(F_BGR24, 0); can_turn = 0xffffffffu;
    put("flipnulls");
    CALL1(wic, NEW_PALETTE, &palette);
    CALL1(wic, NEW_FLIP, &made);
    told("in", CALL2(made, 8, &source, 1));
    ended();
    put("pal"); told("palette", CALL1(made, 6, palette)); ended();
    put("palnull"); told("palette", CALL1(made, 6, NULL)); ended();
    put("fmtnull"); told("format", CALL1(made, 4, NULL)); ended();
    put("resnull"); told("resolution", CALL2(made, 5, NULL, &dpi)); ended();
    put("sizenull"); told("size", CALL2(made, GET_SIZE, NULL, &dpi)); ended();
    RELEASE(made);
    RELEASE(palette);
    RELEASE(wic);
    ExitProcess(42);
}
