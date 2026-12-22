/*
 * GIF と JPEG のデコーダーが、見出しを読むために流れのどこまでを読むかの測定。見出しの終わりが 4096 バイトの塊の境の前後に来るように、
 * 注釈を足したファイルをゲストの中で作り、作った後と絵を取った後の流れの位置を書く。元のファイルは wicstepfiles.h。
 */
#include "wicmeta.h"
#include "wicstepfiles.h"

/* 後に付ける、読まれないはずのバイトの数。 */
#define TAIL 9000

static unsigned char made[40000];
static DWORD len;

static void add(const unsigned char *from, DWORD count) {
    DWORD i;
    for (i = 0; i < count; i++) {
        made[len + i] = from[i];
    }
    len += count;
}

/* 合わせて total バイトの、一つ most バイトまでの JPEG の注釈。 */
static void add_marks(DWORD total, DWORD most) {
    while (total != 0) {
        DWORD size = total <= most ? total : total - most < 4 ? most - 4 : most, i;
        made[len] = 0xff;
        made[len + 1] = 0xfe;
        made[len + 2] = (unsigned char)((size - 2) >> 8);
        made[len + 3] = (unsigned char)(size - 2);
        for (i = 4; i < size; i++) {
            made[len + i] = 0x7a;
        }
        len += size;
        total -= size;
    }
}

/* 合わせて total バイトの、一つ 200 バイトまでの GIF の注釈。 */
static void add_notes(DWORD total) {
    while (total != 0) {
        DWORD size = total <= 200 ? total : total - 200 < 5 ? 195 : 200, i;
        made[len] = 0x21;
        made[len + 1] = 0xfe;
        made[len + 2] = (unsigned char)(size - 4);
        for (i = 3; i + 1 < size; i++) {
            made[len + i] = 0x7a;
        }
        made[len + size - 1] = 0;
        len += size;
        total -= size;
    }
}

static void at(void *stream, const char *what, HRESULT hr) {
    DWORD error = GetLastError(), place[2] = {FILLED, FILLED};
    put("  ");
    put(what);
    put("=");
    put_hex((DWORD)hr);
    if (error != MARK) {
        put(" error=");
        put_hex(error);
    }
    CALL4(stream, STREAM_SEEK, 0, 0, 1, place);
    put(" at=");
    put_hex(place[0]);
    put("\r\n");
    SetLastError(MARK);
}

static void tried(const char *name, DWORD edge) {
    void *stream = NULL, *decoder = NULL, *frame = NULL, *reader = NULL;
    DWORD count = 0, i, end = len;
    for (i = 0; i < TAIL; i++) {
        made[len + i] = 0;
    }
    len += TAIL;
    put(name);
    put(" edge=");
    put_hex(edge);
    put(" end=");
    put_hex(end);
    put("\r\n");
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, made, len);
    SetLastError(MARK);
    at(stream, "decoder", CALL4(wic, DECODER_STREAM, stream, NULL, 0, &decoder));
    at(stream, "count", CALL1(decoder, DECODER_COUNT, &count));
    line("   count", count);
    at(stream, "frame", CALL2(decoder, DECODER_FRAME, 0, &frame));
    at(stream, "reader", CALL1(frame, FRAME_METADATA, &reader));
    RELEASE(reader);
    RELEASE(frame);
    RELEASE(decoder);
    RELEASE(stream);
}

static const unsigned char *base(DWORD number, DWORD *size) {
    DWORD i, start = 0;
    for (i = 0; i < number; i++) {
        start += files[i].size;
    }
    *size = files[number].size;
    return small + start;
}

/* 走査の見出しの終わりを edge に置いた JPEG。 */
static void jpeg(DWORD edge, DWORD most) {
    DWORD size, scan = 2;
    const unsigned char *from = base(1, &size);
    while (from[scan + 1] != 0xda) {
        scan += 2 + ((DWORD)from[scan + 2] << 8 | from[scan + 3]);
    }
    scan += 2 + ((DWORD)from[scan + 2] << 8 | from[scan + 3]);
    len = 0;
    add(from, 20);
    add_marks(edge - scan, most);
    add(from + 20, size - 20);
    tried(most == 1000 ? "jpeg-many" : "jpeg-one", edge);
}

/* 一つの絵。中身は一画素。 */
static const unsigned char shot[] = {0x2c, 0, 0, 0, 0, 1, 0, 1, 0, 0, 2, 2, 0x44, 1, 0};

/* 絵の見出しの終わりを edge に置いた GIF。second なら、一つ目の絵の後の注釈で二つ目の絵の見出しを置く。 */
static void gif(DWORD edge, int second) {
    static const unsigned char trailer[] = {0x3b};
    DWORD size;
    const unsigned char *from = base(2, &size);
    len = 0;
    add(from, 25);
    if (second) {
        add(shot, sizeof shot);
    }
    add_notes(edge - 10 - len);
    add(shot, sizeof shot);
    add(trailer, 1);
    tried(second ? "gif-second" : "gif-first", edge);
}

void entry(void) {
    static const signed char near[] = {-40, -11, -10, -9, -1, 0, 1, 2, 4, 5, 6, 40};
    DWORD k, i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (k = 1; k < 4; k++) {
        for (i = 0; i < sizeof near; i++) {
            DWORD edge = k * 4096 + (DWORD)(int)near[i];
            jpeg(edge, 1000);
            jpeg(edge, 60000);
            gif(edge, 0);
            gif(edge, 1);
        }
    }
    RELEASE(wic);
    ExitProcess(42);
}
