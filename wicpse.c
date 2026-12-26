#include "wic.h"
static const unsigned char small[] = {
137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,5,0,0,0,4,8,2,0,0,0,201,81,98,23,0,0,0,48,80,76,84,
69,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,
39,40,41,42,43,44,45,46,47,173,151,142,239,0,0,0,9,116,69,88,116,84,105,116,108,101,0,97,98,99,252,154,121,237,0,0,0,75,73,68,
65,84,120,218,1,64,0,191,255,0,0,11,22,33,44,55,66,77,88,99,110,121,132,143,154,0,37,48,59,70,81,92,103,114,125,136,147,158,169,180,
191,0,74,85,96,107,118,129,140,151,162,173,184,195,206,217,228,0,111,122,133,144,155,166,177,188,199,210,221,232,243,3,14,1,172,29,25,99,108,254,
10,0,0,0,0,73,69,78,68,174,66,96,130,137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,5,0,0,0,4,8,2,0,
0,0,201,81,98,23,0,0,0,9,116,69,88,116,84,105,116,108,101,0,97,98,99,252,154,121,237,0,0,0,9,116,69,88,116,84,105,116,108,101,
0,97,98,99,252,154,121,237,0,0,0,75,73,68,65,84,120,218,1,64,0,191,255,0,0,11,22,33,44,55,66,77,88,99,110,121,132,143,154,0,
37,48,59,70,81,92,103,114,125,136,147,158,169,180,191,0,74,85,96,107,118,129,140,151,162,173,184,195,206,217,228,0,111,122,133,144,155,166,177,188,
199,210,221,232,243,3,14,1,172,29,25,99,108,254,10,0,0,0,0,73,69,78,68,174,66,96,130,137,80,78,71,13,10,26,10,0,0,0,13,73,
72,68,82,0,0,0,5,0,0,0,4,8,2,0,0,0,201,81,98,23,0,1,134,160,116,69,88,116,120,120,120,120,120,120,120,120,120,120,120,120,
120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,120,0,0,0,75,73,68,65,84,120,218,1,64,
0,191,255,0,0,11,22,33,44,55,66,77,88,99,110,121,132,143,154,0,37,48,59,70,81,92,103,114,125,136,147,158,169,180,191,0,74,85,96,107,
118,129,140,151,162,173,184,195,206,217,228,0,111,122,133,144,155,166,177,188,199,210,221,232,243,3,14,1,172,29,25,99,108,254,10,0,0,0,0,73,
69,78,68,174,66,96,130,137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,5,0,0,0,4,8,2,0,0,0,201,81,98,23,
0,0,0,9,116,69,88,116,84,105,116,108,101,0,97,98,99,252,154,121,237,137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,
5,0,0,0,4,8,3,0,0,0,113,237,5,114,0,0,0,48,80,76,84,69,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,
18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,173,151,142,239,0,0,0,9,116,69,
88,116,84,105,116,108,101,0,97,98,99,252,154,121,237,0,0,0,25,73,68,65,84,120,218,99,96,224,102,99,228,97,96,5,81,12,92,32,138,129,
31,68,1,0,5,138,0,127,84,108,197,226,0,0,0,0,73,69,78,68,174,66,96,130,137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,
0,0,0,5,0,0,0,4,8,2,0,0,0,201,81,98,23,0,0,0,9,116,69,88,116,84,105,116,108,101,0,97,98,99,252,154,121,237,0,0,
0,0,73,69,78,68,174,66,96,130,
};
static const struct { const char *name; DWORD size, wide, high; } files[] = {
{"rgbplte", 213, 5, 4},
{"texts", 174, 5, 4},
{"huge", 180, 5, 4},
{"toidat", 54, 5, 4},
{"pal", 163, 5, 4},
{"noidat", 66, 5, 4},
};
static const GUID IID_STREAM = {0x0000000c, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
typedef unsigned long long ULONGLONG;
typedef struct { void *name; DWORD type; ULONGLONG size; DWORD rest[14]; } STAT;
_Static_assert(sizeof(STAT) == 72, "STATSTG");
static void *wic;
typedef struct { const void *const *table; const unsigned char *data; DWORD size, at, refs; } MINE;
static MINE mine;
static DWORD fail_read, fail_seek, short_read, short_by, zero_read, told_more, told_less, ref_log;
static char prior[64], token[64];
static DWORD times, filled;
static void num(DWORD value) {
    char text[12]; int at = 11; text[at] = 0;
    do { text[--at] = (char)('0' + value % 10); value /= 10; } while (value != 0);
    put(text + at);
}
static void flush(void) {
    if (times == 0) return;
    put(" "); put(prior);
    if (times > 1) { put("*"); num(times); }
    times = 0;
}
static void add(const char *s) { while (*s && filled < 63) token[filled++] = *s++; token[filled] = 0; }
static void addn(DWORD value) {
    char text[12]; int at = 11; text[at] = 0;
    do { text[--at] = (char)('0' + value % 10); value /= 10; } while (value != 0);
    add(text + at);
}
static void end(void) {
    DWORD i = 0; while (token[i] && token[i] == prior[i]) i++;
    if (times != 0 && token[i] == 0 && prior[i] == 0) times++;
    else { flush(); for (i = 0; i <= filled; i++) prior[i] = token[i]; times = 1; }
    filled = 0; token[0] = 0;
}
static void say(const char *name) { add(name); end(); }
static HRESULT WINAPI st_query(MINE *this, const GUID *iid, void **got) {
    add("q:"); addn(iid->data1); end();
    if (same_guid(iid, &IID_UNKNOWN) || same_guid(iid, &IID_STREAM)) { *got = this; this->refs++; return 0; }
    *got = NULL; return (HRESULT)0x80004002u;
}
static DWORD WINAPI st_add(MINE *this) { if (ref_log) say("+"); return ++this->refs; }
static DWORD WINAPI st_release(MINE *this) { if (ref_log) say("-"); return --this->refs; }
static HRESULT WINAPI st_read(MINE *this, unsigned char *to, DWORD count, DWORD *done) {
    DWORD left = this->at < this->size ? this->size - this->at : 0, n = count < left ? count : left, i;
    add("r"); addn(count); if (done == NULL) add("nodone");
    if (fail_read != 0 && --fail_read == 0) { add("FAIL"); end(); return (HRESULT)0x80041234u; }
    if (short_read != 0 && --short_read == 0) { add("SHORT"); n = n > short_by ? n - short_by : 0; }
    if (zero_read != 0 && --zero_read == 0) { add("ZERO"); n = 0; }
    end();
    for (i = 0; i < n; i++) to[i] = this->data[this->at + i];
    this->at += n; if (done != NULL) *done = n;
    return n == count ? 0 : 1;
}
static HRESULT WINAPI st_write(MINE *this, const void *from, DWORD count, DWORD *done) { (void)this; (void)from; (void)done; (void)count; say("write"); return (HRESULT)0x80004001u; }
static HRESULT WINAPI st_seek(MINE *this, DWORD low, DWORD high, DWORD origin, ULONGLONG *out) {
    add("s"); addn(origin); add(":"); if (high == 0xffffffffu) { add("-"); addn(0u - low); } else addn(low);
    if (out == NULL) add("n");
    if (fail_seek != 0 && --fail_seek == 0) { add("FAIL"); end(); return (HRESULT)0x80041234u; }
    end();
    this->at = origin == 0 ? low : origin == 1 ? this->at + low : this->size + low;
    if (out != NULL) *out = this->at;
    return 0;
}
static HRESULT WINAPI st_set_size(MINE *this, DWORD low, DWORD high) { (void)this; (void)low; (void)high; say("setsize"); return (HRESULT)0x80004001u; }
static HRESULT WINAPI st_copy_to(MINE *this, void *to, DWORD low, DWORD high, void *a, void *b) { (void)this; (void)to; (void)low; (void)high; (void)a; (void)b; say("copyto"); return (HRESULT)0x80004001u; }
static HRESULT WINAPI st_commit(MINE *this, DWORD flags) { (void)this; (void)flags; say("commit"); return 0; }
static HRESULT WINAPI st_revert(MINE *this) { (void)this; say("revert"); return 0; }
static HRESULT WINAPI st_lock(MINE *this, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e) { (void)this; (void)a; (void)b; (void)c; (void)d; (void)e; say("lock"); return (HRESULT)0x80004001u; }
static HRESULT WINAPI st_stat(MINE *this, STAT *to, DWORD flag) {
    DWORD i; unsigned char *p = (unsigned char *)to;
    add("stat"); addn(flag); end();
    for (i = 0; i < sizeof(STAT); i++) p[i] = 0;
    to->type = 2; to->size = this->size + told_more - told_less; return 0;
}
static HRESULT WINAPI st_clone(MINE *this, void **got) { (void)this; say("clone"); *got = NULL; return (HRESULT)0x80004001u; }
static const void *const st_table[] = {st_query, st_add, st_release, st_read, st_write, st_seek, st_set_size, st_copy_to, st_commit, st_revert, st_lock, st_lock, st_stat, st_clone};
static DWORD offset(DWORD n) { DWORD i, at = 0; for (i = 0; i < n; i++) at += files[i].size; return at; }
static void disarm(void) { fail_read = fail_seek = short_read = zero_read = 0; short_by = 1; }
static void reset(DWORD n) {
    mine.table = st_table; mine.data = small + offset(n); mine.size = files[n].size; mine.at = 0; mine.refs = 1;
    disarm(); told_more = told_less = 0;
}
static void done(const char *what, HRESULT hr) {
    flush(); put(" -> "); put(what); put("="); put_hex((DWORD)hr); put(" refs"); num(mine.refs); put(" at"); num(mine.at); put("\r\n");
}
static DWORD check(const unsigned char *p, DWORD n) { DWORD i, h = 2166136261u; for (i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h; }
static unsigned char p[200000];
static void copy(void *frame, const char *what, const int *rect, DWORD stride) {
    DWORD i; HRESULT hr;
    for (i = 0; i < sizeof(p); i++) p[i] = 0xCD;
    put("  "); put(what); put(":"); hr = CALL4(frame, COPY_PIXELS, rect, stride, sizeof(p), p);
    flush(); put(" sum="); put_hex(check(p, 4096)); done(what, hr);
}
typedef void (*ARM)(DWORD);
static void arm_read(DWORD k) { fail_read = k; }
static void arm_seek(DWORD k) { fail_seek = k; }
static void arm_short(DWORD k) { short_read = k; }
static void arm_zero(DWORD k) { zero_read = k; }
static void all(DWORD n, DWORD option, int extras, ARM later, DWORD k) {
    void *decoder = NULL, *frame = NULL, *palette = NULL, *got = NULL; HRESULT hr; UINT w = 0, h = 0, count = 0; GUID f; double res[2];
    DWORD stride = files[n].wide * 3; int row[4];
    put("  make:"); hr = CALL4(wic, DECODER_STREAM, &mine, NULL, option, &decoder); done("decoder", hr);
    disarm();
    if (hr != 0) return;
    put("  frame:"); hr = CALL2(decoder, DECODER_FRAME, 0, &frame); done("frame", hr);
    if (hr == 0) {
        put("  size:"); hr = CALL2(frame, GET_SIZE, &w, &h); done("size", hr);
        put("  format:"); hr = CALL1(frame, GET_FORMAT, &f); done("format", hr);
        put("  resolution:"); hr = CALL2(frame, GET_RESOLUTION, res, res + 1); done("resolution", hr);
        if (later) {
            later(k); copy(frame, "copy", NULL, stride); disarm();
            copy(frame, "again", NULL, stride);
        } else {
            if (extras) {
                CALL1(wic, NEW_PALETTE, &palette);
                put("  palette:"); hr = CALL1(frame, COPY_PALETTE, palette); done("palette", hr);
                put("  dpalette:"); hr = CALL1(decoder, DECODER_PALETTE, palette); done("dpalette", hr);
                RELEASE(palette);
                put("  contexts:"); hr = CALL3(frame, FRAME_CONTEXTS, 0, NULL, &count); done("contexts", hr);
                put("  thumbnail:"); got = NULL; hr = CALL1(frame, FRAME_THUMBNAIL, &got); done("thumbnail", hr);
                if (got) RELEASE(got);
                put("  metadata:"); got = NULL; hr = CALL1(frame, FRAME_METADATA, &got); done("metadata", hr);
                if (got) { RELEASE(got); put("  released metadata:"); done("released", 0); }
            }
            row[0] = 0; row[1] = (int)files[n].high - 1; row[2] = (int)files[n].wide; row[3] = 1;
            copy(frame, "last", row, stride);
            row[1] = 0; copy(frame, "first", row, stride);
            row[1] = 1; copy(frame, "second", row, stride);
            copy(frame, "whole", NULL, stride);
        }
        put("  release frame:"); RELEASE(frame); done("released", 0);
    }
    put("  release decoder:"); RELEASE(decoder); done("released", 0);
}
static void head(const char *name, const char *how, DWORD k) { flush(); put(name); put(" "); put(how); if (k) num(k); put("\r\n"); }
static void run(void) {
    DWORD k, n;
    for (n = 0; n < 6; n++) { head(files[n].name, "demand", 0); reset(n); all(n, 0, 0, NULL, 0); }
    for (k = 18; k <= 34; k++) { head(files[0].name, "failseek", k); reset(0); fail_seek = k; all(0, 0, 0, NULL, 0); }
    for (k = 5; k <= 11; k++) { head(files[0].name, "failread", k); reset(0); fail_read = k; all(0, 0, 0, NULL, 0); }
    for (k = 5; k <= 11; k++) { head(files[0].name, "short", k); reset(0); short_read = k; all(0, 0, 0, NULL, 0); }
    for (k = 18; k <= 34; k++) { head(files[1].name, "failseek", k); reset(1); fail_seek = k; all(1, 0, 0, NULL, 0); }
    for (k = 5; k <= 11; k++) { head(files[1].name, "failread", k); reset(1); fail_read = k; all(1, 0, 0, NULL, 0); }
    for (k = 5; k <= 11; k++) { head(files[1].name, "short", k); reset(1); short_read = k; all(1, 0, 0, NULL, 0); }
    for (k = 18; k <= 34; k++) { head(files[4].name, "failseek", k); reset(4); fail_seek = k; all(4, 0, 0, NULL, 0); }
    for (k = 5; k <= 11; k++) { head(files[4].name, "failread", k); reset(4); fail_read = k; all(4, 0, 0, NULL, 0); }
    for (k = 5; k <= 11; k++) { head(files[4].name, "short", k); reset(4); short_read = k; all(4, 0, 0, NULL, 0); }
}
void entry(void) { out = GetStdHandle(STD_OUTPUT_HANDLE); wic = factory(); run(); ExitProcess(42); }
