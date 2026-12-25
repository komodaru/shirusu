#include "wicsource.h"

static void asked(void *made, void *palette) {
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

static void *converted(DWORD target, DWORD dither, void *palette, DWORD kind, HRESULT *hr) {
    void *made = NULL;
    CALL1(wic, NEW_CONVERTER, &made);
    *hr = CALL7(made, INITIALIZE, &source, &formats[target].guid, dither, palette, 0, 0, kind);
    return made;
}

static const WICRECT part = {1, 2, 11, 6};
static const WICRECT low = {0, 5, 13, 2};
static const WICRECT next = {0, 7, 13, 2};
static const WICRECT out_of = {12, 18, 2, 2};
static const WICRECT empty = {0, 0, 0, 2};
static const WICRECT negative = {-1, 0, 2, 2};

static void copies(void *made) {
    copied(made, NULL, 128, 4096);
    copied(made, &part, 64, 2048);
    copied(made, &low, 64, 2048);
    copied(made, &next, 64, 2048);
}

static void refusals(void *made) {
    copied(made, &out_of, 100, 1024);
    copied(made, &empty, 100, 1024);
    copied(made, &negative, 100, 1024);
    copied(made, &part, 1, 1024);
    copied(made, &part, 0, 1024);
    copied(made, &part, 100, 20);
    put(" ");
    told("null out", CALL4(made, COPY_PIXELS, &part, 100, 1024, NULL));
    ended();
}

void entry(void) {
    static const DWORD srcs[] = {F_BGR24, F_IDX4, F_GRAY8};
    static GUID strange = {0x12345678, 0, 0, {0, 0, 0, 0, 0, 0, 0, 1}};
    DWORD i, k;
    void *made, *given = NULL, *empty_palette = NULL;
    HRESULT hr;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    source.table = source_table;
    wic = factory();
    wide = 13;
    high = 19;
    CALL1(wic, NEW_PALETTE, &given);
    CALL2(given, PALETTE_PREDEFINED, 2, 0);
    CALL1(wic, NEW_PALETTE, &empty_palette);
    for (i = 0; i < 3; i++) {
        format_at = srcs[i];
        for (k = 0; k < 8; k++) {
            const GUID *target = &formats[F_BW].guid;
            DWORD dither = 0, kind = 0, low = 0, high_word = 0;
            void *palette = NULL;
            refs = 1;
            put("refuse");
            number(i);
            say("");
            number(k);
            if (k == 0) target = &strange;
            if (k == 1) dither = 99;
            if (k == 2) kind = 99;
            if (k == 3) high_word = 0x40690000;
            if (k == 4) target = &formats[i == 2 ? F_BGR24 : F_IDX8].guid;
            if (k == 5) { target = &formats[F_IDX8].guid; kind = 3; dither = 99; }
            if (k == 6) { target = &formats[F_IDX8].guid; palette = empty_palette; }
            if (k == 7) { target = &formats[i == 0 ? F_BGR24 : i == 1 ? F_IDX4 : F_GRAY8].guid; dither = 99; high_word = 0x40690000; }
            CALL1(wic, NEW_CONVERTER, &made);
            hr = CALL7(made, INITIALIZE, &source, target, dither, palette, low, high_word, kind);
            told("made", hr);
            refed();
            copied(made, &part, 64, 2048);
            hr = CALL7(made, INITIALIZE, &source, &formats[F_GRAY8].guid, 0, 0, 0, 0, 0);
            told("again", hr);
            refed();
            freed(made);
        }
    }
    /* NULL の源と、源を持たない矩形。 */
    format_at = F_BGR24;
    refs = 1;
    CALL1(wic, NEW_CONVERTER, &made);
    put("null");
    told("made", CALL7(made, INITIALIZE, NULL, &formats[F_GRAY8].guid, 0, 0, 0, 0, 0));
    ended();
    put("null format");
    told("made", CALL7(made, INITIALIZE, &source, NULL, 0, 0, 0, 0, 0));
    refed();
    freed(made);
    /* 縦の大きさと行の幅の確かめ。 */
    for (k = 0; k < 2; k++) {
        static const WICRECT odd_rects[] = {{0, 0, 2, 0}, {0, 0, 2, -2}, {0, 0, -2, 2}, {0, 0, 0x7fffffff, 1}, {0, 0, 2, 0x7fffffff}};
        refs = 1;
        put("rects");
        number(k);
        made = converted(k == 0 ? F_GRAY8 : F_BGR24, 0, NULL, 0, &hr);
        ended();
        for (i = 0; i < 5; i++) {
            copied(made, &odd_rects[i], 100, 1024);
        }
        copied(made, &part, 100, 511);
        copied(made, &part, 100, 510);
        copied(made, &part, 33, 1024);
        copied(made, &part, 32, 1024);
        freed(made);
    }
    /* 誤差を散らすディザ。 */
    for (k = 0; k < 4; k++) {
        format_at = F_BGR24;
        refs = 1;
        put("dither");
        number(k);
        made = converted(k < 2 ? F_BW : F_IDX8, k & 1 ? 1 : 4, given, 0, &hr);
        told("made", hr);
        refed();
        copies(made);
        copied(made, &next, 64, 2048);
        copied(made, &low, 64, 2048);
        freed(made);
    }
    RELEASE(given);
    RELEASE(empty_palette);
    RELEASE(wic);
    ExitProcess(42);
}
