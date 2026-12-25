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
static void *under;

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

/* 出来た物に、源をたどる方法を順に頼む。 */
static void used(void *made, HRESULT hr) {
    DWORD w = FILLED, h = FILLED, dpi[4] = {FILLED, FILLED, FILLED, FILLED}, count = FILLED, colors[256], i;
    GUID format;
    void *palette = NULL;
    WICRECT rect = {0, 0, 2, 3};
    told("made", hr);
    put(" refs=");
    number(refs);
    put("\r\n");
    if (made == NULL) {
        RELEASE(under);
        return;
    }
    fill(&format, 0xcc, 16);
    put("  ");
    told("size", CALL2(made, GET_SIZE, &w, &h));
    put(" ");
    put_hex(w);
    put(" ");
    put_hex(h);
    put("\r\n  ");
    told("format", CALL1(made, GET_FORMAT, &format));
    put(" ");
    put_format(&format);
    put("\r\n  ");
    told("resolution", CALL2(made, GET_RESOLUTION, &dpi[0], &dpi[2]));
    put(" ");
    put_hex(dpi[1]);
    put(" ");
    put_hex(dpi[3]);
    put("\r\n  ");
    CALL1(wic, NEW_PALETTE, &palette);
    told("palette", CALL1(made, COPY_PALETTE, palette));
    fill(colors, 0xcc, sizeof colors);
    CALL3(palette, PALETTE_COLORS, 256, colors, &count);
    put(" ");
    put_hex(count);
    for (i = 0; i < 4; i++) {
        put(" ");
        put_hex(colors[i]);
    }
    SetLastError(MARK);
    RELEASE(palette);
    for (i = 0; i < 2; i++) {
        put("\r\n  ");
        fill(pixels, 0xcc, sizeof pixels);
        told("copy", CALL4(made, COPY_PIXELS, &rect, 256, 1024, pixels));
        hashed(1024);
    }
    put("\r\n");
    RELEASE(made);
    put("   refs=");
    number(refs);
    RELEASE(under);
    put(" refs=");
    number(refs);
    put("\r\n");
}

static void *inner(DWORD kind);
static void all(DWORD kind) {
    static const DWORD targets[] = {F_BGR24, F_GRAY8, F_BGRA, F_BGR565, F_IDX8};
    static const DWORD turns[] = {0, 1, 2};
    WICRECT part = {2, 3, 9, 13};
    void *made, *given = NULL;
    DWORD i;
    CALL1(wic, NEW_PALETTE, &given);
    CALL2(given, PALETTE_PREDEFINED, 7, 0);
#define TRY(title, make)                                                                                                                                       \
    refs = 1;                                                                                                                                                  \
    under = inner(kind);                                                                                                                                       \
    copies_left = 1;                                                                                                                                           \
    made = NULL;                                                                                                                                               \
    put(title);                                                                                                                                                \
    make
    TRY(" scaler", (CALL1(wic, NEW_SCALER, &made), used(made, CALL4(made, INITIALIZE, under, 7, 10, 1))));
    TRY(" fant", (CALL1(wic, NEW_SCALER, &made), used(made, CALL4(made, INITIALIZE, under, 7, 10, 3))));
    for (i = 0; i < 3; i++) {
        TRY(" turn", (number(turns[i]), CALL1(wic, NEW_FLIP, &made), used(made, CALL2(made, INITIALIZE, under, turns[i]))));
    }
    TRY(" clipper", (CALL1(wic, NEW_CLIPPER, &made), used(made, CALL2(made, INITIALIZE, under, &part))));
    for (i = 0; i < 5; i++) {
        TRY(" converter:", (put(formats[targets[i]].name), CALL1(wic, NEW_CONVERTER, &made), used(made, CALL7(made, INITIALIZE, under, &formats[targets[i]].guid, 0, targets[i] == F_IDX8 ? given : NULL, 0, 0, 0))));
    }
    for (i = 0; i < 3; i++) {
        HRESULT hr;
        TRY(" bitmap", (number(i), hr = CALL3(wic, NEW_BITMAP_SOURCE, under, i, &made), used(made, hr)));
    }
    {
        HRESULT hr;
        TRY(" rect", (hr = CALL6(wic, NEW_BITMAP_RECT, under, 1, 2, 5, 6, &made), used(made, hr)));
    }
    for (i = 0; i < 2; i++) {
        void *palette = NULL;
        DWORD count = FILLED;
        CALL1(wic, NEW_PALETTE, &palette);
        refs = 1;
        put(" ");
        under = inner(kind);
        put(" optimal");
        number(i);
        told("made", CALL3(palette, PALETTE_BITMAP, under, 16, i));
        CALL1(palette, PALETTE_COUNT, &count);
        put(" ");
        put_hex(count);
        put(" refs=");
        number(refs);
        put("\r\n");
        SetLastError(MARK);
        RELEASE(palette);
        RELEASE(under);
    }
    RELEASE(given);
}

static const char *const inner_names[] = {"scaler", "fant", "turn0", "turn1", "turn2", "clipper", "same", "bgr24", "dithered", "bitmap0", "bitmap1"};

static void *inner(DWORD kind) {
    WICRECT part = {1, 1, 11, 17};
    void *made = NULL, *given = NULL;
    HRESULT hr = 0;
    switch (kind) {
    case 0:
    case 1:
        CALL1(wic, NEW_SCALER, &made);
        hr = CALL4(made, INITIALIZE, &source, 12, 18, kind ? 3 : 1);
        break;
    case 2:
    case 3:
    case 4:
        CALL1(wic, NEW_FLIP, &made);
        hr = CALL2(made, INITIALIZE, &source, kind - 2);
        break;
    case 5:
        CALL1(wic, NEW_CLIPPER, &made);
        hr = CALL2(made, INITIALIZE, &source, &part);
        break;
    case 6:
    case 7:
        CALL1(wic, NEW_CONVERTER, &made);
        hr = CALL7(made, INITIALIZE, &source, &formats[kind == 6 ? F_GRAY8 : F_BGR24].guid, 0, NULL, 0, 0, 0);
        break;
    case 8:
        CALL1(wic, NEW_CONVERTER, &made);
        CALL1(wic, NEW_PALETTE, &given);
        CALL2(given, PALETTE_PREDEFINED, 3, 0);
        hr = CALL7(made, INITIALIZE, &source, &formats[F_IDX8].guid, 8, given, 0, 0, 0);
        RELEASE(given);
        break;
    default:
        hr = CALL3(wic, NEW_BITMAP_SOURCE, &source, kind - 9, &made);
    }
    told("inner", hr);
    return made;
}

void entry(void) {
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    source.table = source_table;
    wic = factory();
    wide = WIDE;
    high = HIGH;
    format_at = F_GRAY8;
    for (i = 0; i < 11; i++) {
        put("under ");
        put(inner_names[i]);
        put("\r\n");
        all(i);
    }
    RELEASE(wic);
    ExitProcess(42);
}
