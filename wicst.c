#include "wic.h"
static const unsigned char small[] = {
    66,77,118,0,0,0,0,0,0,0,54,0,0,0,40,0,0,0,5,0,0,0,4,0,0,0,1,0,24,0,0,0,0,0,64,0,0,0,196,14,
    0,0,196,14,0,0,0,0,0,0,0,0,0,0,0,11,22,33,44,55,66,77,88,99,110,121,132,143,154,0,40,51,62,73,84,95,106,117,128,139,
    150,161,172,183,194,0,80,91,102,113,124,135,146,157,168,179,190,201,212,223,234,0,120,131,142,153,164,175,186,197,208,219,230,241,252,7,18,0,66,77,
    102,0,0,0,0,0,0,0,70,0,0,0,40,0,0,0,5,0,0,0,4,0,0,0,1,0,8,0,0,0,0,0,32,0,0,0,196,14,0,0,
    196,14,0,0,4,0,0,0,0,0,0,0,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,0,1,2,3,0,0,0,0,1,2,3,0,
    1,0,0,0,2,3,0,1,2,0,0,0,3,0,1,2,3,0,0,0,71,73,70,56,57,97,7,0,6,0,241,2,49,20,21,22,23,24,25,26,
    27,28,29,30,31,33,255,11,78,69,84,83,67,65,80,69,50,46,48,3,1,5,0,0,33,254,5,104,101,108,108,111,0,33,249,4,9,25,0,3,
    0,44,0,0,0,0,7,0,6,0,0,2,32,4,67,113,4,67,49,20,71,48,20,71,113,4,67,113,4,71,48,20,71,48,4,67,113,4,67,49,
    20,71,48,20,87,0,33,249,4,6,7,0,0,0,44,2,0,1,0,5,0,4,0,193,100,101,102,103,104,105,106,107,108,109,110,111,2,16,4,65,
    16,4,193,80,28,65,80,4,69,16,28,197,16,5,0,44,1,0,2,0,3,0,2,0,0,2,5,12,197,17,12,85,0,59,137,80,78,71,13,10,
    26,10,0,0,0,13,73,72,68,82,0,0,0,5,0,0,0,4,8,2,0,0,0,201,81,98,23,0,0,0,1,115,82,71,66,1,217,201,44,127,
    0,0,0,4,103,65,77,65,0,0,177,143,11,252,97,5,0,0,0,32,99,72,82,77,0,0,122,38,0,0,128,132,0,0,250,0,0,0,128,232,
    0,0,117,48,0,0,234,96,0,0,58,152,0,0,23,112,156,186,81,60,0,0,0,9,112,72,89,115,0,0,14,196,0,0,7,208,1,180,84,226,
    193,0,0,0,14,116,69,88,116,83,111,102,116,119,97,114,101,0,112,97,105,110,116,57,10,105,136,0,0,0,9,116,69,88,116,84,105,116,108,101,
    0,111,110,101,179,210,190,222,0,0,0,6,98,75,71,68,0,1,0,2,0,3,94,174,23,27,0,0,0,7,116,73,77,69,7,228,3,4,5,6,
    7,71,54,238,125,0,0,0,26,105,84,88,116,65,117,116,104,111,114,0,0,0,106,97,0,83,97,107,117,115,104,97,0,228,189,156,232,128,133,72,
    208,0,72,0,0,0,23,122,84,88,116,67,111,109,109,101,110,116,0,0,120,156,43,72,76,206,78,77,1,0,8,134,2,105,81,136,245,180,0,0,
    0,73,73,68,65,84,120,156,99,96,96,231,19,149,81,214,50,180,176,119,243,13,137,78,98,144,87,211,53,177,118,242,12,8,143,75,205,41,174,106,
    100,176,115,245,9,142,74,204,200,47,171,109,233,158,52,115,1,67,108,74,118,81,101,67,123,223,212,57,139,87,109,220,177,31,0,28,174,22,99,186,
    75,87,96,0,0,0,10,116,69,88,116,65,102,116,101,114,0,108,97,116,101,81,71,110,121,0,0,0,9,116,69,88,116,84,105,116,108,101,0,116,
    119,111,216,116,178,73,0,0,0,0,73,69,78,68,174,66,96,130,137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,5,0,0,
    0,4,8,2,0,0,0,201,81,98,23,0,0,0,73,73,68,65,84,120,156,99,96,96,231,19,149,81,214,50,180,176,119,243,13,137,78,98,144,87,
    211,53,177,118,242,12,8,143,75,205,41,174,106,100,176,115,245,9,142,74,204,200,47,171,109,233,158,52,115,1,67,108,74,118,81,101,67,123,223,212,
    57,139,87,109,220,177,31,0,28,174,22,99,186,75,87,96,0,0,0,0,73,69,78,68,174,66,96,130,255,216,255,224,0,16,74,70,73,70,0,1,
    1,1,0,72,0,144,0,0,255,254,0,6,109,97,100,101,255,219,0,67,0,6,4,5,6,5,4,6,6,5,6,7,7,6,8,10,16,10,10,9,
    9,10,20,14,15,12,16,23,20,24,24,23,20,22,22,26,29,37,31,26,27,35,28,22,22,32,44,32,35,38,39,41,42,41,25,31,45,48,45,40,
    48,37,40,41,40,255,219,0,67,1,7,7,7,10,8,10,19,10,10,19,40,26,22,26,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,
    40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,40,255,192,0,17,8,0,
    7,0,9,3,1,34,0,2,17,1,3,17,1,255,196,0,31,0,0,1,5,1,1,1,1,1,1,0,0,0,0,0,0,0,0,1,2,3,4,5,
    6,7,8,9,10,11,255,196,0,181,16,0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,125,1,2,3,0,4,17,5,18,33,49,65,6,19,
    81,97,7,34,113,20,50,129,145,161,8,35,66,177,193,21,82,209,240,36,51,98,114,130,9,10,22,23,24,25,26,37,38,39,40,41,42,52,53,54,
    55,56,57,58,67,68,69,70,71,72,73,74,83,84,85,86,87,88,89,90,99,100,101,102,103,104,105,106,115,116,117,118,119,120,121,122,131,132,133,134,
    135,136,137,138,146,147,148,149,150,151,152,153,154,162,163,164,165,166,167,168,169,170,178,179,180,181,182,183,184,185,186,194,195,196,197,198,199,200,201,202,
    210,211,212,213,214,215,216,217,218,225,226,227,228,229,230,231,232,233,234,241,242,243,244,245,246,247,248,249,250,255,196,0,31,1,0,3,1,1,1,1,
    1,1,1,1,1,0,0,0,0,0,0,1,2,3,4,5,6,7,8,9,10,11,255,196,0,181,17,0,2,1,2,4,4,3,4,7,5,4,4,0,
    1,2,119,0,1,2,3,17,4,5,33,49,6,18,65,81,7,97,113,19,34,50,129,8,20,66,145,161,177,193,9,35,51,82,240,21,98,114,209,10,
    22,36,52,225,37,241,23,24,25,26,38,39,40,41,42,53,54,55,56,57,58,67,68,69,70,71,72,73,74,83,84,85,86,87,88,89,90,99,100,101,
    102,103,104,105,106,115,116,117,118,119,120,121,122,130,131,132,133,134,135,136,137,138,146,147,148,149,150,151,152,153,154,162,163,164,165,166,167,168,169,170,
    178,179,180,181,182,183,184,185,186,194,195,196,197,198,199,200,201,202,210,211,212,213,214,215,216,217,218,226,227,228,229,230,231,232,233,234,242,243,244,245,
    246,247,248,249,250,255,218,0,12,3,1,0,2,17,3,17,0,63,0,195,240,135,195,24,164,217,242,39,230,43,190,255,0,133,83,15,247,35,253,40,
    162,188,220,174,148,113,84,125,165,93,88,184,115,136,49,209,194,36,166,127,255,217,255,216,255,224,0,16,74,70,73,70,0,1,1,0,0,1,0,1,
    0,0,255,219,0,67,0,6,4,5,6,5,4,6,6,5,6,7,7,6,8,10,16,10,10,9,9,10,20,14,15,12,16,23,20,24,24,23,20,22,
    22,26,29,37,31,26,27,35,28,22,22,32,44,32,35,38,39,41,42,41,25,31,45,48,45,40,48,37,40,41,40,255,192,0,11,8,0,7,0,9,
    1,1,17,0,255,196,0,31,0,0,1,5,1,1,1,1,1,1,0,0,0,0,0,0,0,0,1,2,3,4,5,6,7,8,9,10,11,255,196,0,
    181,16,0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,125,1,2,3,0,4,17,5,18,33,49,65,6,19,81,97,7,34,113,20,50,129,145,
    161,8,35,66,177,193,21,82,209,240,36,51,98,114,130,9,10,22,23,24,25,26,37,38,39,40,41,42,52,53,54,55,56,57,58,67,68,69,70,71,
    72,73,74,83,84,85,86,87,88,89,90,99,100,101,102,103,104,105,106,115,116,117,118,119,120,121,122,131,132,133,134,135,136,137,138,146,147,148,149,150,
    151,152,153,154,162,163,164,165,166,167,168,169,170,178,179,180,181,182,183,184,185,186,194,195,196,197,198,199,200,201,202,210,211,212,213,214,215,216,217,218,
    225,226,227,228,229,230,231,232,233,234,241,242,243,244,245,246,247,248,249,250,255,218,0,8,1,1,0,0,63,0,195,240,135,195,24,164,217,242,39,230,
    43,190,255,0,133,83,15,247,35,253,43,255,217,
};
static const struct {
    const char *name;
    DWORD size;
} files[] = {
    {"bmp", 118},
    {"bmp8", 102},
    {"gif", 174},
    {"png", 424},
    {"png-plain", 130},
    {"jpeg", 674},
    {"jpeg-gray", 351},
};
static const GUID IID_STREAM = {0x0000000c, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
typedef unsigned long long ULONGLONG;
typedef struct { void *name; DWORD type; ULONGLONG size; DWORD rest[14]; } STAT;
_Static_assert(sizeof(STAT) == 72, "STATSTG");
static void *wic;
static inline void line(const char *name, DWORD k) { put(name); if (k) put(" again"); put("\r\n"); }
typedef struct { const void *const *table; const unsigned char *data; DWORD size, at, refs; } MINE;
static MINE mine;
static DWORD fail_read, fail_seek, fail_stat, short_read, quiet;
static void num(DWORD value) {
    char text[12]; int at = 11; text[at] = 0;
    do { text[--at] = (char)('0' + value % 10); value /= 10; } while (value != 0);
    put(text + at);
}
static void say(const char *name) { if (!quiet) { put(" "); put(name); } }
static void says(const char *name, DWORD value) { if (!quiet) { put(" "); put(name); num(value); } }
static HRESULT WINAPI st_query(MINE *this, const GUID *iid, void **got) {
    say("q:"); if (!quiet) put_hex(iid->data1);
    if (same_guid(iid, &IID_UNKNOWN) || same_guid(iid, &IID_STREAM)) { *got = this; this->refs++; return 0; }
    *got = NULL; return (HRESULT)0x80004002u;
}
static DWORD WINAPI st_add(MINE *this) { say("+"); return ++this->refs; }
static DWORD WINAPI st_release(MINE *this) { say("-"); return --this->refs; }
static HRESULT WINAPI st_read(MINE *this, unsigned char *to, DWORD count, DWORD *done) {
    DWORD left = this->at < this->size ? this->size - this->at : 0, n = count < left ? count : left, i;
    says("r", count); if (done == NULL) say("nodone");
    if (fail_read != 0) { fail_read--; if (fail_read == 0) { say("fail"); return (HRESULT)0x80041234u; } }
    if (short_read != 0 && n > short_read) n = short_read;
    for (i = 0; i < n; i++) to[i] = this->data[this->at + i];
    this->at += n; if (done != NULL) *done = n;
    return n == count ? 0 : 1;
}
static HRESULT WINAPI st_write(MINE *this, const void *from, DWORD count, DWORD *done) { (void)this; (void)from; (void)done; says("w", count); return (HRESULT)0x80004001u; }
static HRESULT WINAPI st_seek(MINE *this, DWORD low, DWORD high, DWORD origin, ULONGLONG *out) {
    say("s"); if (!quiet) { num(origin); put(":"); if (high == 0xffffffffu) { put("-"); num(0u - low); } else num(low); }
    if (out == NULL) say("noout");
    if (fail_seek != 0) { fail_seek--; if (fail_seek == 0) { say("fail"); return (HRESULT)0x80041234u; } }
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
    says("stat", flag);
    if (fail_stat != 0) { say("fail"); return (HRESULT)0x80041234u; }
    for (i = 0; i < sizeof(STAT); i++) p[i] = 0;
    to->type = 2; to->size = this->size; return 0;
}
static HRESULT WINAPI st_clone(MINE *this, void **got) { (void)this; say("clone"); *got = NULL; return (HRESULT)0x80004001u; }
static const void *const st_table[] = {st_query, st_add, st_release, st_read, st_write, st_seek, st_set_size, st_copy_to, st_commit, st_revert, st_lock, st_lock, st_stat, st_clone};

static DWORD offset(DWORD n) { DWORD i, at = 0; for (i = 0; i < n; i++) at += files[i].size; return at; }
static void reset(DWORD n) {
    mine.table = st_table; mine.data = small + offset(n); mine.size = files[n].size; mine.at = 0; mine.refs = 1;
    fail_read = fail_seek = fail_stat = short_read = 0;
}
static void done(const char *what, HRESULT hr) {
    put(" -> "); put(what); put("="); put_hex((DWORD)hr); says("refs", mine.refs); says("at", mine.at); put("\r\n");
}
static void all(DWORD option) {
    void *decoder = NULL, *frame = NULL; HRESULT hr; UINT w = 0, h = 0, count = 0; GUID f; static unsigned char p[65536]; DWORD res[4];
    put("  make:"); hr = CALL4(wic, DECODER_STREAM, &mine, NULL, option, &decoder); done("decoder", hr);
    if (hr != 0) return;
    put("  count:"); hr = CALL1(decoder, DECODER_COUNT, &count); done("count", hr);
    put("  frame:"); hr = CALL2(decoder, DECODER_FRAME, 0, &frame); done("frame", hr);
    if (hr == 0) {
        put("  size:"); hr = CALL2(frame, GET_SIZE, &w, &h); done("size", hr);
        put("  format:"); hr = CALL1(frame, GET_PIXEL_FORMAT, &f); done("format", hr);
        put("  resolution:"); hr = CALL2(frame, GET_RESOLUTION, res, res + 2); done("resolution", hr);
        put("  copy:"); hr = CALL4(frame, COPY_PIXELS, NULL, 1024, 65536, p); done("copy", hr);
        put("  again:"); hr = CALL4(frame, COPY_PIXELS, NULL, 1024, 65536, p); done("again", hr);
        put("  release frame:"); RELEASE(frame); done("released", 0);
    }
    put("  release decoder:"); RELEASE(decoder); done("released", 0);
}
static void run(void) {
    DWORD n, k;
    for (n = 0; n < 7; n++) {
        line(files[n].name, 0);
        reset(n); all(0);
        put(" load\r\n"); reset(n); all(1);
    }
    for (n = 0; n < 7; n += 2) {
        line(files[n].name, 1);
        put(" from 7\r\n"); reset(n); mine.at = 7; all(0);
        put(" short 5\r\n"); reset(n); short_read = 5; all(0);
        put(" no stat\r\n"); reset(n); fail_stat = 1; all(0);
        for (k = 1; k <= 4; k++) { put(" fail read "); num(k); put("\r\n"); reset(n); fail_read = k; all(0); }
        for (k = 1; k <= 3; k++) { put(" fail seek "); num(k); put("\r\n"); reset(n); fail_seek = k; all(0); }
    }
}
void entry(void) { out = GetStdHandle(STD_OUTPUT_HANDLE); wic = factory(); run(); ExitProcess(42); }
