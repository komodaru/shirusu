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
    static const DWORD from[] = {F_GRAY8, F_BGR24, F_BGRA, F_BGR565, F_BW, F_IDX4};
    static const DWORD to[] = {F_GRAY8, F_BGR24, F_BGRA, F_BGR565, F_BW};
    static const DWORD stages[] = {QUERIED, SIZED, FORMATTED, RESOLVED, COLORED};
    DWORD i, j, k;
    void *made, *palette = NULL, *given = NULL;
    HRESULT hr;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    source.table = source_table;
    wic = factory();
    wide = 13;
    high = 19;
    CALL1(wic, NEW_PALETTE, &palette);
    CALL1(wic, NEW_PALETTE, &given);
    CALL2(given, PALETTE_PREDEFINED, 3, 0);
    for (i = 0; i < 6; i++) {
        format_at = from[i];
        for (j = 0; j < 5; j++) {
            refs = 1;
            put(formats[from[i]].name);
            say(formats[to[j]].name);
            made = converted(to[j], 0, NULL, 0, &hr);
            told("made", hr);
            refed();
            asked(made, palette);
            copies(made);
            if (j == 0 || j == 4) {
                refusals(made);
            }
            freed(made);
        }
        /* 索引の形式へ: 渡したパレットと、絵から選ぶパレット。 */
        for (j = 0; j < 2; j++) {
            refs = 1;
            put(formats[from[i]].name);
            say(j == 0 ? "idx8 given" : "idx8 chosen");
            made = converted(F_IDX8, 0, j == 0 ? given : NULL, j == 0 ? 0 : 1, &hr);
            told("made", hr);
            refed();
            asked(made, palette);
            copied(made, NULL, 128, 4096);
            freed(made);
        }
    }
    /* 誤差を散らすディザ。 */
    format_at = F_BGR24;
    refs = 1;
    put("dither");
    made = converted(F_BW, 4, NULL, 0, &hr);
    refed();
    copies(made);
    copied(made, &next, 64, 2048);
    copied(made, &low, 64, 2048);
    freed(made);
    /* 途中の失敗。 */
    for (i = 0; i < 5; i++) {
        for (j = 0; j < 2; j++) {
            for (k = 0; k < 3; k++) {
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
                made = converted(k == 0 ? F_BGR24 : F_GRAY8, 0, NULL, 0, &hr);
                told("made", hr);
                refed();
                asked(made, palette);
                copied(made, &part, 64, 2048);
                fail_at = NEVER;
                asked(made, palette);
                freed(made);
            }
        }
    }
    for (k = 0; k < 4; k++) {
        format_at = F_BGR24;
        refs = 1;
        put("broken");
        number(k);
        made = converted(k < 2 ? F_BGR24 : F_GRAY8, 0, NULL, 0, &hr);
        ended();
        fail_at = COPIED;
        copies_left = k & 1;
        answer = ODD;
        copied(made, &part, 64, 2048);
        answer = 1;
        copies_left = k & 1;
        copied(made, &part, 64, 2048);
        fail_at = NEVER;
        freed(made);
    }
    /* 写しのときに源の大きさが変わる。 */
    for (k = 0; k < 2; k++) {
        format_at = F_BGR24;
        refs = 1;
        put("shrunk");
        number(k);
        made = converted(k == 0 ? F_BGR24 : F_GRAY8, 0, NULL, 0, &hr);
        ended();
        wide = 9;
        high = 11;
        copies(made);
        asked(made, NULL);
        wide = 13;
        high = 19;
        freed(made);
    }
    /* 変換器を二度初期化する。 */
    format_at = F_BGR24;
    refs = 1;
    put("twice");
    made = converted(F_GRAY8, 0, NULL, 0, &hr);
    told("made", hr);
    refed();
    told("again", CALL7(made, INITIALIZE, &source, &formats[F_GRAY8].guid, 0, 0, 0, 0, 0));
    refed();
    freed(made);
    RELEASE(palette);
    RELEASE(given);
    RELEASE(wic);
    ExitProcess(42);
}
