#include "wic.h"
static void *wic;
static DWORD tried(void *bits, DWORD w, DWORD h) {
    void *s = NULL; DWORD hr;
    CALL1(wic, NEW_SCALER, &s);
    hr = (DWORD)CALL4(s, INITIALIZE, bits, w, h, 0);
    RELEASE(s);
    return hr;
}
static void search(const char *name, void *bits, DWORD other, int wide) {
    DWORD low = 1, high = 0xffffffffu;
    while (high - low > 1) {
        DWORD at = low + (high - low) / 2, hr = wide ? tried(bits, at, other) : tried(bits, other, at);
        if (hr == 0x80070216u) high = at; else low = at;
    }
    put(name); put(" "); put_hex(other); put(" last="); put_hex(low); put(" hr="); put_hex(wide ? tried(bits, low, other) : tried(bits, other, low)); put("\r\n");
}
void entry(void) {
    static unsigned char data[64]; DWORD i;
    static const int f[] = {F_BW, F_GRAY8, 4, F_BGR24, F_BGRA, 15, 16};
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < 7; i++) {
        void *bits = NULL; DWORD o;
        CALL7(wic, NEW_BITMAP_MEMORY, 1, 1, &formats[f[i]].guid, 8, 8, data, &bits);
        put(formats[f[i]].name); put("\r\n");
        for (o = 1; o < 5000; o = o * 7 + 2) search(" height", bits, o, 0);
        search(" width", bits, 1, 1);
        search(" width", bits, 9, 1);
        search(" width", bits, 100, 1);
    }
    ExitProcess(42);
}
