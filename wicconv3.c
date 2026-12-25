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
    static const DWORD stages[] = {SIZED, FORMATTED};
    DWORD i, j, k;
    void *made, *palette = NULL;
    HRESULT hr;
    UINT w;
    GUID got;
    DWORD dpi[4];
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    source.table = source_table;
    wic = factory();
    wide = 13;
    high = 19;
    CALL1(wic, NEW_PALETTE, &palette);
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 2; j++) {
            for (k = 0; k < 2; k++) {
                format_at = F_BGR24;
                refs = 1;
                put(i == 0 ? "size" : "format");
                put(j == 0 ? " first" : " second");
                put(k == 0 ? " gray" : " same");
                fail_at = stages[i];
                answer = ODD;
                skip_size = j;
                skip_format = j;
                made = converted(k == 0 ? F_GRAY8 : F_BGR24, 0, NULL, 0, &hr);
                told("made", hr);
                refed();
                fail_at = NEVER;
                skip_size = 0;
                skip_format = 0;
                asked(made, palette);
                hr = CALL7(made, INITIALIZE, &source, &formats[F_GRAY8].guid, 0, 0, 0, 0, 0);
                told("again", hr);
                refed();
                asked(made, palette);
                freed(made);
            }
        }
    }
    for (k = 0; k < 2; k++) {
        format_at = F_BGR24;
        refs = 1;
        put(k == 0 ? "nulls gray" : "nulls same");
        made = converted(k == 0 ? F_GRAY8 : F_BGR24, 0, NULL, 0, &hr);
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
    /* 変換器の上の変換器と、索引の源の向き。 */
    format_at = F_IDX4;
    refs = 1;
    put("indexed palette calls");
    made = converted(F_BGRA, 0, NULL, 0, &hr);
    told("made", hr);
    refed();
    copied(made, &part, 64, 2048);
    asked(made, palette);
    freed(made);
    RELEASE(palette);
    RELEASE(wic);
    ExitProcess(42);
}
