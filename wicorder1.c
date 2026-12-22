#include "wic.h"
static void *wic;
static DWORD seed;
static unsigned char pixels[4096], got[4096];
static DWORD next(void) { seed = seed * 214013u + 2531011u; return seed >> 16; }
static void *made(DWORD slot) { void *o = NULL; CALL1(wic, slot, &o); return o; }
static void *bitmap(DWORD w, DWORD h, DWORD format, DWORD stride) {
    void *o = NULL;
    CALL7(wic, NEW_BITMAP_MEMORY, w, h, &formats[format].guid, stride, stride * h, pixels, &o);
    return o;
}
static unsigned char last[256][3], steps[256][3][32], used[256][3];
static DWORD colors[256];
static void thresholds(DWORD dither, DWORD format, DWORD kind, DWORD side) {
    DWORD level, i, c, k;
    fill(steps, 0, sizeof steps); fill(used, 0, sizeof used); fill(last, 0, sizeof last);
    for (level = 0; level < 256; level++) {
        void *source, *converter = made(NEW_CONVERTER);
        fill(pixels, (unsigned char)level, 256);
        source = bitmap(16, 16, F_GRAY8, 16);
        if (CALL7(converter, INITIALIZE, source, &formats[format].guid, dither, NULL, 0, 0, kind) != 0) { put("no\r\n"); return; }
        if (level == 0 && format == F_IDX8) {
            void *palette = made(NEW_PALETTE); DWORD n;
            CALL1(converter, COPY_PALETTE, palette); CALL3(palette, PALETTE_COLORS, 256, colors, &n); RELEASE(palette);
        }
        CALL4(converter, COPY_PIXELS, NULL, 16 * formats[format].bits / 8, 4096, got);
        RELEASE(converter); RELEASE(source);
        for (i = 0; i < 256; i++) {
            DWORD v = format == F_IDX8 ? colors[got[i]] : ((unsigned short *)got)[i];
            DWORD part[3];
            if (format == F_IDX8) { part[0] = v >> 16 & 255; part[1] = v >> 8 & 255; part[2] = v & 255; }
            else if (format == F_BGR565) { part[0] = v >> 11; part[1] = v >> 5 & 63; part[2] = v & 31; }
            else { part[0] = v >> 10 & 31; part[1] = v >> 5 & 31; part[2] = v & 31; }
            for (c = 0; c < 3; c++) {
                if (part[c] != last[i][c]) {
                    if (part[c] < last[i][c]) put("down\r\n");
                    if (used[i][c] < 32) steps[i][c][used[i][c]++] = (unsigned char)level;
                    last[i][c] = (unsigned char)part[c];
                }
            }
        }
    }
    for (c = 0; c < 3; c++) {
        for (i = 0; i < side; i++) for (k = 0; k < side; k++) { line("cell", i << 8 | k); bytes("s", steps[i * 16 + k][c], used[i * 16 + k][c]); }
    }
}
static void rects(DWORD format, DWORD dither, DWORD kind) {
    void *converter = made(NEW_CONVERTER), *source = bitmap(16, 16, F_BGRA, 64);
    DWORD i, each = formats[format].bits, stride = (16 * each + 7) / 8;
    WICRECT r;
    put("rects "); put(formats[format].name); line("", dither);
    show("init", CALL7(converter, INITIALIZE, source, &formats[format].guid, dither, NULL, 0, 0, kind));
    fill(got, 0, 4096); CALL4(converter, COPY_PIXELS, NULL, stride, 4096, got); bytes("whole", got, stride * 16);
    fill(got, 0, 4096); CALL4(converter, COPY_PIXELS, NULL, stride, 4096, got); bytes("again", got, stride * 16);
    r.x = 3; r.y = 2; r.w = 9; r.h = 5;
    fill(got, 0, 4096); CALL4(converter, COPY_PIXELS, &r, stride, 4096, got); bytes("part", got, stride * 5);
    r.y = 3; fill(got, 0, 4096); CALL4(converter, COPY_PIXELS, &r, stride, 4096, got); bytes("odd", got, stride * 5);
    fill(got, 0, 4096);
    for (i = 0; i < 16; i++) { r.x = 0; r.w = 16; r.y = (int)i; r.h = 1; CALL4(converter, COPY_PIXELS, &r, stride, stride, got + stride * i); }
    bytes("rows", got, stride * 16);
    RELEASE(converter); RELEASE(source);
}
static void clear(DWORD n, DWORD high, DWORD dither, void *palette, DWORD kind) {
    void *converter = made(NEW_CONVERTER), *source = bitmap(256, 1, F_BGRA, 1024), *copied = made(NEW_PALETTE);
    DWORD c = 0;
    line("clear", n); line(" high", high);
    if (show(" hr", CALL7(converter, INITIALIZE, source, &formats[F_IDX8].guid, dither, palette, 0, high, kind)) == 0) {
        CALL4(converter, COPY_PIXELS, NULL, 256, 256, got); bytes(" is", got, 256);
        CALL1(converter, COPY_PALETTE, copied); CALL3(copied, PALETTE_COLORS, 256, colors, &c);
        line(" count", c); line(" last", colors[c - 1]);
    }
    RELEASE(converter); RELEASE(source); RELEASE(copied);
}
void entry(void) {
    static const DWORD kinds[] = {3, 4, 5, 6, 7, 8, 9};
    static const DWORD highs[] = {0x3e112e0bu, 0x3fc99999u, 0x3fc93333u, 0x40080000u, 0x403e0000u, 0x4051800au, 0x40518000u, 0x40568000u, 0x3fe00000u};
    static const DWORD odd[] = {0xffffffffu, 0x00ffffffu, 0x80808080u, 0x00000000u, 0xff000000u, 0x00123456u};
    DWORD d, k, i;
    void *own;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (d = 1; d < 8; d++) for (k = 0; k < 7; k++) {
        line("kind", d << 8 | kinds[k]);
        thresholds(d, F_IDX8, kinds[k], d == 1 || d == 4 || d == 6 ? 8 : 16);
    }
    line("kind", 0x105); thresholds(1, 5, 0, 8);
    line("kind", 0x106); thresholds(1, 6, 0, 8);
    seed = 3;
    for (i = 0; i < 4096; i++) pixels[i] = (unsigned char)next();
    bytes("noise", pixels, 1024);
    rects(F_IDX8, 1, 7); rects(F_IDX8, 3, 7); rects(F_IDX8, 7, 7); rects(F_IDX8, 8, 7); rects(5, 1, 0); rects(6, 1, 0); rects(F_BW, 8, 0); rects(1, 8, 0); rects(2, 8, 0); rects(F_IDX4, 8, 11);
    for (i = 0; i < 1024; i++) pixels[i] = (unsigned char)(i % 4 == 3 ? i / 4 : next());
    bytes("alpha", pixels, 1024);
    own = made(NEW_PALETTE);
    CALL2(own, PALETTE_CUSTOM, odd, 6);
    for (i = 0; i < 9; i++) {
        clear(1, highs[i], 0, own, 0); clear(2, highs[i], 8, own, 0); clear(3, highs[i], 0, NULL, 1); clear(4, highs[i], 1, NULL, 3); clear(5, highs[i], 0, NULL, 9);
    }
    CALL2(own, PALETTE_CUSTOM, odd, 3);
    clear(6, 0x40490000u, 0, own, 0);
    ExitProcess(42);
}
