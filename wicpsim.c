#include "wic.h"
static const unsigned char small[] = {
137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,5,0,0,0,4,8,2,0,0,0,201,81,98,23,0,0,0,37,73,68,65,
84,120,156,99,96,224,102,103,230,227,98,99,226,229,100,101,228,225,96,97,64,229,113,51,160,240,216,153,25,80,120,124,92,0,53,21,1,165,188,225,
230,250,0,0,0,0,73,69,78,68,174,66,96,130,137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,5,0,0,0,4,8,2,
0,0,0,201,81,98,23,0,0,0,9,116,69,88,116,84,105,116,108,101,0,97,98,99,252,154,121,237,0,0,0,37,73,68,65,84,120,156,99,96,
224,102,103,230,227,98,99,226,229,100,101,228,225,96,97,64,229,113,51,160,240,216,153,25,80,120,124,92,0,53,21,1,165,188,225,230,250,0,0,0,
0,73,69,78,68,174,66,96,130,137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,5,0,0,0,4,8,3,0,0,0,113,237,
5,114,0,0,0,27,73,68,65,84,120,156,99,96,224,102,103,230,99,0,98,46,54,6,32,102,226,101,0,98,78,86,0,7,57,0,156,231,101,65,
217,0,0,0,48,80,76,84,69,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,
31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,173,151,142,239,0,0,0,0,73,69,78,68,174,66,96,130,137,80,78,71,13,10,26,
10,0,0,0,13,73,72,68,82,0,0,0,5,0,0,0,4,8,3,0,0,0,113,237,5,114,0,0,0,27,73,68,65,84,120,156,99,96,224,102,
103,230,99,0,98,46,54,6,32,102,226,101,0,98,78,86,0,7,57,0,156,231,101,65,217,0,0,0,0,73,69,78,68,174,66,96,130,137,80,78,
71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,5,0,0,0,4,8,3,0,0,0,113,237,5,114,0,0,0,48,80,76,84,69,0,1,
2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,
42,43,44,45,46,47,173,151,142,239,0,0,0,27,73,68,65,84,120,156,99,96,224,102,103,230,99,0,98,46,54,6,32,102,226,101,0,98,78,86,
0,7,57,0,156,231,101,65,217,0,0,0,0,73,69,78,68,174,66,96,130,66,77,66,0,0,0,0,0,0,0,54,0,0,0,40,0,0,0,2,
0,0,0,2,0,0,0,1,0,24,0,0,0,0,0,16,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,2,3,4,
5,6,7,8,9,10,11,12,13,14,15,71,73,70,56,57,97,2,0,2,0,128,0,0,0,0,0,255,255,255,33,254,3,97,98,99,0,44,0,0,
0,0,2,0,2,0,0,2,3,12,16,5,0,59,137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,5,0,0,0,4,8,3,
0,0,0,113,237,5,114,0,0,0,27,73,68,65,84,120,156,99,96,224,102,103,230,99,0,98,46,54,6,32,102,226,101,0,98,78,86,0,7,57,
0,156,231,101,65,217,0,0,0,9,116,69,88,116,84,105,116,108,101,0,97,98,99,252,154,121,237,0,0,0,48,80,76,84,69,0,1,2,3,4,
5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,
45,46,47,173,151,142,239,0,0,0,0,73,69,78,68,174,66,96,130,137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,5,0,
0,0,4,8,3,0,0,0,113,237,5,114,0,0,0,5,73,68,65,84,120,156,99,96,224,253,222,80,125,0,0,0,22,73,68,65,84,102,103,230,
99,0,98,46,54,6,32,102,226,101,0,98,78,86,0,7,57,0,156,161,233,78,197,0,0,0,48,80,76,84,69,0,1,2,3,4,5,6,7,8,
9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,173,
151,142,239,0,0,0,2,116,82,78,83,0,128,155,43,78,24,0,0,0,0,73,69,78,68,174,66,96,130,
};
static const struct { const char *name; DWORD size, wide, high; } files[] = {
{"plain", 94, 5, 4},
{"text", 115, 5, 4},
{"plteafter", 144, 5, 4},
{"noplte", 84, 5, 4},
{"pltefirst", 144, 5, 4},
{"bmp", 70, 2, 2},
{"gif", 43, 2, 2},
{"between", 165, 5, 4},
{"splitafter", 170, 5, 4},
};
#define FILES 9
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
static unsigned char p[4096];
static void memory(DWORD n, DWORD option, int meta, int pixels, const char *what) {
    void *s = NULL, *decoder = NULL, *frame = NULL, *reader = NULL, *palette = NULL; HRESULT hr;
    put(what); put(" mem "); put(files[n].name);
    CALL1(wic, NEW_STREAM, &s); CALL2(s, 16, small + offset(n), files[n].size);
    hr = CALL4(wic, DECODER_STREAM, s, NULL, option, &decoder); put(" make="); put_hex((DWORD)hr);
    if (hr == 0) {
        hr = CALL2(decoder, DECODER_FRAME, 0, &frame); put(" frame="); put_hex((DWORD)hr);
        if (hr == 0) {
            if (meta) { hr = CALL1(frame, FRAME_METADATA, &reader); put(" meta="); put_hex((DWORD)hr); if (reader) RELEASE(reader); }
            if (pixels) {
                DWORD i; for (i = 0; i < sizeof(p); i++) p[i] = 0xCD;
                CALL1(wic, NEW_PALETTE, &palette); hr = CALL1(frame, COPY_PALETTE, palette); put(" palette="); put_hex((DWORD)hr); RELEASE(palette);
                hr = CALL4(frame, COPY_PIXELS, NULL, 16, sizeof(p), p); put(" copy="); put_hex((DWORD)hr); put(" sum="); put_hex(check(p, 64));
            }
            RELEASE(frame);
        }
        RELEASE(decoder);
    }
    RELEASE(s); put("\r\n");
}
static void guest(DWORD n, DWORD option, const char *what) {
    void *decoder = NULL, *frame = NULL, *palette = NULL; HRESULT hr; DWORD i;
    put(what); put(" guest "); put(files[n].name); put("\r\n ");
    reset(n); ref_log = 1; hr = CALL4(wic, DECODER_STREAM, &mine, NULL, option, &decoder); done("make", hr); ref_log = 0;
    if (hr != 0) return;
    hr = CALL2(decoder, DECODER_FRAME, 0, &frame); done("frame", hr);
    if (hr == 0) {
        for (i = 0; i < sizeof(p); i++) p[i] = 0xCD;
        CALL1(wic, NEW_PALETTE, &palette); hr = CALL1(frame, COPY_PALETTE, palette); done("palette", hr); RELEASE(palette);
        hr = CALL4(frame, COPY_PIXELS, NULL, 16, sizeof(p), p); flush(); put(" sum="); put_hex(check(p, 64)); done("copy", hr);
        RELEASE(frame);
    }
    RELEASE(decoder); done("released", 0);
}

static const unsigned short title[] = L"/tEXt/{str=Title}";
static void query(DWORD n, int how, const char *what) {
    void *s = NULL, *decoder = NULL, *frame = NULL, *reader = NULL, *got = NULL; HRESULT hr; DWORD value[4] = {0, 0, 0, 0};
    static const GUID blocks = {0xFEAA2A8D, 0xB3F3, 0x43E4, {0xB2, 0x5C, 0xD1, 0xDE, 0x99, 0x0A, 0x1A, 0xE1}};
    put(what); put(" "); put(files[n].name);
    CALL1(wic, NEW_STREAM, &s); CALL2(s, 16, small + offset(n), files[n].size);
    hr = CALL4(wic, DECODER_STREAM, s, NULL, 0, &decoder); put(" make="); put_hex((DWORD)hr);
    if (hr == 0) {
        hr = CALL2(decoder, DECODER_FRAME, 0, &frame);
        if (hr == 0) {
            hr = CALL1(frame, FRAME_METADATA, &reader); put(" reader="); put_hex((DWORD)hr);
            if (hr == 0 && how == 1) { hr = CALL2(reader, 5, title, value); put(" name="); put_hex((DWORD)hr); }
            if (hr == 0 && how == 2) { hr = CALL1(reader, 6, &got); put(" enum="); put_hex((DWORD)hr); if (got) { void *first = NULL; DWORD count = 0; hr = CALL3(got, 3, 1, &first, &count); put(" next="); put_hex((DWORD)hr); RELEASE(got); } }
            if (reader) RELEASE(reader);
            if (how == 3) { got = NULL; hr = CALL2(frame, 0, &blocks, &got); put(" qi="); put_hex((DWORD)hr); if (got) { DWORD c = 0; hr = CALL1(got, 4, &c); put(" count="); put_hex(c); if (c) { void *one = NULL; hr = CALL2(got, 5, 0, &one); put(" at="); put_hex((DWORD)hr); if (one) RELEASE(one); } RELEASE(got); } }
            RELEASE(frame);
        }
        RELEASE(decoder);
    }
    RELEASE(s); put("\r\n");
}
void entry(void) { out = GetStdHandle(STD_OUTPUT_HANDLE); wic = factory(); guest(7,0,"x"); guest(8,0,"x"); memory(7,0,0,1,"y"); memory(8,0,0,1,"y"); ExitProcess(42); }
