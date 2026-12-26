/* BMP の流れの呼び順の測定。 */
#include "wic.h"

static const unsigned char small[] = {
    66, 77, 134, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 5, 0, 0, 0, 252, 255,
    255, 255, 1, 0, 32, 0, 0, 0, 0, 0, 80, 0, 0, 0, 19, 11, 0, 0, 19, 11, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 7, 14, 21, 28, 35, 42, 49, 56, 63, 70, 77, 84, 91, 98, 105, 112, 119,
    126, 133, 31, 38, 45, 52, 59, 66, 73, 80, 87, 94, 101, 108, 115, 122, 129, 136, 143, 150, 157, 164, 62, 69,
    76, 83, 90, 97, 104, 111, 118, 125, 132, 139, 146, 153, 160, 167, 174, 181, 188, 195, 93, 100, 107, 114, 121, 128,
    135, 142, 149, 156, 163, 170, 177, 184, 191, 198, 205, 212, 219, 226, 66, 77, 102, 0, 0, 0, 0, 0, 0, 0,
    70, 0, 0, 0, 40, 0, 0, 0, 8, 0, 0, 0, 252, 255, 255, 255, 1, 0, 8, 0, 0, 0, 0, 0,
    32, 0, 0, 0, 19, 11, 0, 0, 19, 11, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    16, 5, 9, 0, 32, 10, 18, 0, 48, 15, 27, 0, 0, 7, 14, 21, 28, 35, 42, 49, 31, 38, 45, 52,
    59, 66, 73, 80, 62, 69, 76, 83, 90, 97, 104, 111, 93, 100, 107, 114, 121, 128, 135, 142, 66, 77, 102, 0,
    0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 4, 0, 0, 0, 252, 255, 255, 255, 1, 0,
    24, 0, 0, 0, 0, 0, 48, 0, 0, 0, 19, 11, 0, 0, 19, 11, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 7, 14, 21, 28, 35, 42, 49, 56, 63, 70, 77, 31, 38, 45, 52, 59, 66, 73, 80, 87, 94,
    101, 108, 62, 69, 76, 83, 90, 97, 104, 111, 118, 125, 132, 139, 93, 100, 107, 114, 121, 128, 135, 142, 149, 156,
    163, 170, 66, 77, 58, 3, 0, 0, 0, 0, 0, 0, 26, 3, 0, 0, 12, 0, 0, 0, 5, 0, 4, 0,
    1, 0, 8, 0, 0, 0, 0, 16, 5, 9, 32, 10, 18, 48, 15, 27, 64, 20, 36, 80, 25, 45, 96, 30,
    54, 112, 35, 63, 128, 40, 72, 144, 45, 81, 160, 50, 90, 176, 55, 99, 192, 60, 108, 208, 65, 117, 224, 70,
    126, 240, 75, 135, 0, 80, 144, 16, 85, 153, 32, 90, 162, 48, 95, 171, 64, 100, 180, 80, 105, 189, 96, 110,
    198, 112, 115, 207, 128, 120, 216, 144, 125, 225, 160, 130, 234, 176, 135, 243, 192, 140, 252, 208, 145, 5, 224, 150,
    14, 240, 155, 23, 0, 160, 32, 16, 165, 41, 32, 170, 50, 48, 175, 59, 64, 180, 68, 80, 185, 77, 96, 190,
    86, 112, 195, 95, 128, 200, 104, 144, 205, 113, 160, 210, 122, 176, 215, 131, 192, 220, 140, 208, 225, 149, 224, 230,
    158, 240, 235, 167, 0, 240, 176, 16, 245, 185, 32, 250, 194, 48, 255, 203, 64, 4, 212, 80, 9, 221, 96, 14,
    230, 112, 19, 239, 128, 24, 248, 144, 29, 1, 160, 34, 10, 176, 39, 19, 192, 44, 28, 208, 49, 37, 224, 54,
    46, 240, 59, 55, 0, 64, 64, 16, 69, 73, 32, 74, 82, 48, 79, 91, 64, 84, 100, 80, 89, 109, 96, 94,
    118, 112, 99, 127, 128, 104, 136, 144, 109, 145, 160, 114, 154, 176, 119, 163, 192, 124, 172, 208, 129, 181, 224, 134,
    190, 240, 139, 199, 0, 144, 208, 16, 149, 217, 32, 154, 226, 48, 159, 235, 64, 164, 244, 80, 169, 253, 96, 174,
    6, 112, 179, 15, 128, 184, 24, 144, 189, 33, 160, 194, 42, 176, 199, 51, 192, 204, 60, 208, 209, 69, 224, 214,
    78, 240, 219, 87, 0, 224, 96, 16, 229, 105, 32, 234, 114, 48, 239, 123, 64, 244, 132, 80, 249, 141, 96, 254,
    150, 112, 3, 159, 128, 8, 168, 144, 13, 177, 160, 18, 186, 176, 23, 195, 192, 28, 204, 208, 33, 213, 224, 38,
    222, 240, 43, 231, 0, 48, 240, 16, 53, 249, 32, 58, 2, 48, 63, 11, 64, 68, 20, 80, 73, 29, 96, 78,
    38, 112, 83, 47, 128, 88, 56, 144, 93, 65, 160, 98, 74, 176, 103, 83, 192, 108, 92, 208, 113, 101, 224, 118,
    110, 240, 123, 119, 0, 128, 128, 16, 133, 137, 32, 138, 146, 48, 143, 155, 64, 148, 164, 80, 153, 173, 96, 158,
    182, 112, 163, 191, 128, 168, 200, 144, 173, 209, 160, 178, 218, 176, 183, 227, 192, 188, 236, 208, 193, 245, 224, 198,
    254, 240, 203, 7, 0, 208, 16, 16, 213, 25, 32, 218, 34, 48, 223, 43, 64, 228, 52, 80, 233, 61, 96, 238,
    70, 112, 243, 79, 128, 248, 88, 144, 253, 97, 160, 2, 106, 176, 7, 115, 192, 12, 124, 208, 17, 133, 224, 22,
    142, 240, 27, 151, 0, 32, 160, 16, 37, 169, 32, 42, 178, 48, 47, 187, 64, 52, 196, 80, 57, 205, 96, 62,
    214, 112, 67, 223, 128, 72, 232, 144, 77, 241, 160, 82, 250, 176, 87, 3, 192, 92, 12, 208, 97, 21, 224, 102,
    30, 240, 107, 39, 0, 112, 48, 16, 117, 57, 32, 122, 66, 48, 127, 75, 64, 132, 84, 80, 137, 93, 96, 142,
    102, 112, 147, 111, 128, 152, 120, 144, 157, 129, 160, 162, 138, 176, 167, 147, 192, 172, 156, 208, 177, 165, 224, 182,
    174, 240, 187, 183, 0, 192, 192, 16, 197, 201, 32, 202, 210, 48, 207, 219, 64, 212, 228, 80, 217, 237, 96, 222,
    246, 112, 227, 255, 128, 232, 8, 144, 237, 17, 160, 242, 26, 176, 247, 35, 192, 252, 44, 208, 1, 53, 224, 6,
    62, 240, 11, 71, 0, 16, 80, 16, 21, 89, 32, 26, 98, 48, 31, 107, 64, 36, 116, 80, 41, 125, 96, 46,
    134, 112, 51, 143, 128, 56, 152, 144, 61, 161, 160, 66, 170, 176, 71, 179, 192, 76, 188, 208, 81, 197, 224, 86,
    206, 240, 91, 215, 0, 96, 224, 16, 101, 233, 32, 106, 242, 48, 111, 251, 64, 116, 4, 80, 121, 13, 96, 126,
    22, 112, 131, 31, 128, 136, 40, 144, 141, 49, 160, 146, 58, 176, 151, 67, 192, 156, 76, 208, 161, 85, 224, 166,
    94, 240, 171, 103, 0, 176, 112, 16, 181, 121, 32, 186, 130, 48, 191, 139, 64, 196, 148, 80, 201, 157, 96, 206,
    166, 112, 211, 175, 128, 216, 184, 144, 221, 193, 160, 226, 202, 176, 231, 211, 192, 236, 220, 208, 241, 229, 224, 246,
    238, 240, 251, 247, 0, 7, 14, 21, 28, 35, 42, 49, 31, 38, 45, 52, 59, 66, 73, 80, 62, 69, 76, 83,
    90, 97, 104, 111, 93, 100, 107, 114, 121, 128, 135, 142, 66, 77, 90, 0, 0, 0, 0, 0, 0, 0, 74, 0,
    0, 0, 12, 0, 0, 0, 5, 0, 4, 0, 1, 0, 4, 0, 0, 0, 0, 16, 5, 9, 32, 10, 18, 48,
    15, 27, 64, 20, 36, 80, 25, 45, 96, 30, 54, 112, 35, 63, 128, 40, 72, 144, 45, 81, 160, 50, 90, 176,
    55, 99, 192, 60, 108, 208, 65, 117, 224, 70, 126, 240, 75, 135, 0, 7, 14, 21, 31, 38, 45, 52, 62, 69,
    76, 83, 93, 100, 107, 114, 66, 77, 118, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0,
    5, 0, 0, 0, 4, 0, 0, 0, 1, 0, 24, 0, 0, 0, 0, 0, 64, 0, 0, 0, 19, 11, 0, 0,
    19, 11, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 14, 21, 28, 35, 42, 49, 56, 63, 70, 77,
    84, 91, 98, 105, 31, 38, 45, 52, 59, 66, 73, 80, 87, 94, 101, 108, 115, 122, 129, 136, 62, 69, 76, 83,
    90, 97, 104, 111, 118, 125, 132, 139, 146, 153, 160, 167, 93, 100, 107, 114, 121, 128, 135, 142, 149, 156, 163, 170,
    177, 184, 191, 198,
};
static const unsigned char heads[] = {0};
static unsigned char data[32768];
static const struct { const char *name; DWORD size; DWORD made; } files[] = {
{"b32top", 134, 0}, {"b8top", 102, 0}, {"b24topq", 102, 0}, {"core8", 826, 0}, {"core4", 90, 0}, {"used24", 118, 0},
};
#define FILES 6

/* IUnknown と IStream の IID。 */
static const GUID unknown = {0x00000000, 0x0000, 0x0000, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID istream = {0x0000000c, 0x0000, 0x0000, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};

typedef struct {
    const void *const *table;
    const unsigned char *data;
    DWORD size, at, refs;
} MINE;

static void *wic;
static MINE mine;
static DWORD load = 1;
/* 何番目の読みと移動を失敗させるか (0 なら失敗させない)。 */
static DWORD fail_read, fail_seek, skip;

static void num(DWORD value) {
    char text[12];
    int at = 11;
    text[at] = 0;
    do {
        text[--at] = (char)('0' + value % 10);
        value /= 10;
    } while (value != 0);
    put(text + at);
}

static int same_iid(const GUID *a, const GUID *b) {
    const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
    int i;
    for (i = 0; i < 16; i++) {
        if (x[i] != y[i]) {
            return 0;
        }
    }
    return 1;
}

static HRESULT WINAPI st_query(MINE *this, const GUID *iid, void **got) {
    put(" q:");
    put_hex(iid->data1);
    if (same_iid(iid, &unknown) || same_iid(iid, &istream)) {
        *got = this;
        this->refs++;
        return 0;
    }
    *got = NULL;
    return (HRESULT)0x80004002u;
}
static DWORD WINAPI st_add(MINE *this) {
    put(" +");
    return ++this->refs;
}
static DWORD WINAPI st_release(MINE *this) {
    put(" -");
    return --this->refs;
}
static HRESULT WINAPI st_read(MINE *this, unsigned char *to, DWORD count, DWORD *done) {
    DWORD left = this->at < this->size ? this->size - this->at : 0, n = count < left ? count : left, i;
    put(" r");
    num(count);
    if (fail_read != 0 && --fail_read == 0) {
        put("!");
        return (HRESULT)0x80041234u;
    }
    for (i = 0; i < n; i++) {
        to[i] = this->data[this->at + i];
    }
    this->at += n;
    if (done != NULL) {
        *done = n;
    }
    return n == count ? 0 : 1;
}
static HRESULT WINAPI st_seek(MINE *this, DWORD low, DWORD high, DWORD origin, DWORD *to) {
    put(" s");
    num(origin);
    put(":");
    num(low);
    if (high != 0) {
        put("/high");
    }
    if (to == NULL) {
        put("n");
    }
    if (fail_seek != 0 && --fail_seek == 0) {
        put("!");
        return (HRESULT)0x80041234u;
    }
    this->at = origin == 0 ? low : origin == 1 ? this->at + low : this->size + low;
    if (to != NULL) {
        to[0] = this->at;
        to[1] = 0;
    }
    return 0;
}
static HRESULT WINAPI st_stat(MINE *this, DWORD *to, DWORD flag) {
    DWORD i;
    put(" stat");
    num(flag);
    for (i = 0; i < 18; i++) {
        to[i] = 0;
    }
    to[1] = 2;
    to[2] = this->size;
    return 0;
}
/* 呼ばれないはずの方法。 */
static HRESULT WINAPI st_other(void) {
    put(" other");
    return (HRESULT)0x80004001u;
}
static const void *const table[] = {st_query, st_add, st_release, st_read, st_other, st_seek, st_other,
                                    st_other, st_other, st_other, st_other, st_other, st_stat, st_other};

static void reset(DWORD n) {
    DWORD i, at = 0, from = 0;
    fail_read = fail_seek = 0;
    for (i = 0; i < n; i++) {
        if (files[i].made == 0) {
            from += files[i].size;
        }
    }
    if (files[n].made == 0) {
        for (at = 0; at < files[n].size; at++) {
            data[at] = small[from + at];
        }
    } else {
        DWORD stride = files[n].made == 1 ? 16 : 5400;
        for (at = 0; at < 54; at++) {
            data[at] = heads[(files[n].made - 1) * 54 + at];
        }
        for (at = 54; at < files[n].size; at++) {
            data[at] = (unsigned char)((at - 54) % stride * 7 + (at - 54) / stride * 31);
        }
    }
    mine.table = table;
    mine.data = data;
    mine.size = files[n].size;
    mine.at = skip;
    mine.refs = 1;
}

static void done(const char *what, HRESULT hr) {
    put("\r\n  ");
    put(what);
    put("=");
    put_hex((DWORD)hr);
    put(" refs=");
    num(mine.refs);
    put(" at=");
    num(mine.at);
    put("\r\n");
}

static void head(const char *name, const char *how, DWORD k) {
    put(name);
    put(" ");
    put(how);
    num(k);
    put("\r\n");
}

static void released(const char *what, void *object) {
    put("  release ");
    put(what);
    put(":");
    put(" left=");
    num(RELEASE(object));
    done("released", 0);
}

/* 絵の中身 (画素のほか)。 */
static void facts(void *frame) {
    DWORD size[2] = {0, 0}, resolution[4] = {0, 0, 0, 0}, colors[16], count = 0, i;
    GUID format;
    void *palette = NULL;
    HRESULT hr;
    hr = CALL2(frame, GET_SIZE, &size[0], &size[1]);
    put("  wide=");
    num(size[0]);
    put(" high=");
    num(size[1]);
    done("size", hr);
    hr = CALL1(frame, GET_FORMAT, &format);
    put("  format=");
    put_hex(((const unsigned char *)&format)[15]);
    done("format", hr);
    hr = CALL2(frame, GET_RESOLUTION, &resolution[0], &resolution[2]);
    for (i = 0; i < 4; i++) {
        put(" ");
        put_hex(resolution[i]);
    }
    done("resolution", hr);
    CALL1(wic, NEW_PALETTE, &palette);
    hr = CALL1(frame, COPY_PALETTE, palette);
    if (hr == 0) {
        CALL3(palette, 9, 16, colors, &count);
        for (i = 0; i < count && i < 4; i++) {
            put(" ");
            put_hex(colors[i]);
        }
    }
    done("palette", hr);
    RELEASE(palette);
}

/* 今の流れの位置からデコーダーを作り、一つ目の絵を書く。`early` ならデコーダーを絵より先に離す。 */
static void copied(void *frame, int x, int y, int w, int h) {
    static unsigned char p[32768];
    int rect[4] = {x, y, w, h};
    DWORD i, sum = 2166136261u;
    HRESULT hr;
    for (i = 0; i < sizeof(p); i++) {
        p[i] = 0xCD;
    }
    put("  copy:");
    hr = CALL4(frame, COPY_PIXELS, rect, (DWORD)w * 4, sizeof(p), p);
    for (i = 0; i < sizeof(p); i++) {
        sum = (sum ^ p[i]) * 16777619u;
    }
    put(" sum=");
    put_hex(sum);
    done("copy", hr);
}

static void made(int early) {
    void *decoder = NULL, *frame = NULL;
    HRESULT hr;
    put("  calls:");
    hr = CALL4(wic, DECODER_STREAM, &mine, NULL, load, &decoder);
    done("decoder", hr);
    if (hr != 0) {
        return;
    }
    put("  frame:");
    hr = CALL2(decoder, DECODER_FRAME, 0, &frame);
    done("frame", hr);
    if (hr == 0) {
        facts(frame);
        DWORD size[2] = {0, 0};
        CALL2(frame, GET_SIZE, &size[0], &size[1]);
        copied(frame, 0, 0, (int)size[0], (int)size[1]);
        copied(frame, 1, 1, 3, 2);
        copied(frame, 0, 0, (int)size[0], 1);
        copied(frame, 0, (int)size[1] - 1, (int)size[0], 1);
    }
    if (early) {
        released("decoder", decoder);
        if (hr == 0) {
            released("frame", frame);
        }
    } else {
        if (hr == 0) {
            released("frame", frame);
        }
        released("decoder", decoder);
    }
}

void entry(void) {
    DWORD n;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    load = 0;
    for (n = 0; n < FILES; n++) {
        head(files[n].name, "made", load);
        reset(n);
        made(0);
    }
    ExitProcess(42);
}
