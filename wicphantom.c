/*
 * 絵の数を数える前に、無い番目の絵を探した GIF のデコーダーの測定: 終わりの印のある GIF は中身の無い絵を一つ答えるので、その絵の
 * メソッドの答え、参照の数、前後の流れの位置を書く。
 */
#include "wicmade.h"

static void *stream, *decoder;

/* 絵が shots 枚の GIF。mark は絵の後のバイトで、負なら絵の後で終わる。 */
static void open(DWORD shots, int mark, DWORD tail) {
    DWORD size, i;
    const unsigned char *from = base(2, &size);
    unsigned char last = (unsigned char)mark;
    len = 0;
    add(from, 25);
    for (i = 0; i < shots; i++) {
        add(shot, sizeof shot);
    }
    if (mark >= 0) {
        add(&last, 1);
    }
    for (i = 0; i < tail; i++) {
        made[len + i] = 0;
    }
    len += tail;
    put("open shots=");
    put_hex(shots);
    put(" mark=");
    put_hex((DWORD)mark);
    put(" tail=");
    put_hex(tail);
    put("\r\n");
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, made, len);
    SetLastError(MARK);
    at(stream, "decoder", CALL4(wic, DECODER_STREAM, stream, NULL, 0, &decoder));
}

static void counted(void) {
    DWORD count = FILLED;
    at(stream, "count", CALL1(decoder, DECODER_COUNT, &count));
    line("    count", count);
}

static void *got(DWORD number) {
    void *frame = FILL;
    line("  number", number);
    at(stream, "frame", CALL2(decoder, DECODER_FRAME, number, &frame));
    line("    out", placed(frame));
    if (placed(frame) != 1) {
        return NULL;
    }
    line("    references", references(frame));
    SetLastError(MARK);
    return frame;
}

/* 絵のメソッドを一つ呼ぶ。 */
static void method(void *frame, DWORD what) {
    static const char *const names[] = {"size", "format", "resolution", "palette", "pixels", "metadata", "contexts", "thumbnail", "query"};
    DWORD room[4] = {FILLED, FILLED, FILLED, FILLED}, count = FILLED;
    void *object = FILL, *palette = NULL;
    HRESULT hr;
    if (what == 0) {
        hr = CALL2(frame, GET_SIZE, room, room + 1);
    } else if (what == 1) {
        hr = CALL1(frame, GET_FORMAT, room);
    } else if (what == 2) {
        hr = CALL2(frame, GET_RESOLUTION, room, room + 2);
    } else if (what == 3) {
        CALL1(wic, NEW_PALETTE, &palette);
        SetLastError(MARK);
        hr = CALL1(frame, COPY_PALETTE, palette);
        RELEASE(palette);
    } else if (what == 4) {
        hr = CALL4(frame, COPY_PIXELS, NULL, 4, 4, room);
    } else if (what == 5) {
        hr = CALL1(frame, FRAME_METADATA, &object);
    } else if (what == 6) {
        hr = CALL3(frame, FRAME_CONTEXTS, 0, NULL, &count);
    } else if (what == 7) {
        hr = CALL1(frame, FRAME_THUMBNAIL, &object);
    } else {
        hr = QUERY(frame, &IID_SOURCE, &object);
    }
    at(stream, names[what], hr);
    bytes("    room", room, 16);
    line("    count", count);
    line("    out", placed(object));
    if (placed(object) == 1) {
        if (what == 5) {
            static const WCHAR name[] = {'/', 'i', 'm', 'g', 'd', 'e', 's', 'c', '/', 'W', 'i', 'd', 't', 'h', 0};
            void *names = FILL;
            WCHAR *one = NULL;
            DWORD value[4] = {0, 0, 0, 0};
            at(stream, "get", CALL2(object, READER_GET, name, value));
            bytes("    value", value, 16);
            at(stream, "names", CALL1(object, READER_ENUM, &names));
            if (placed(names) == 1) {
                at(stream, "next", CALL3(names, ENUM_NEXT, 1, &one, NULL));
                if (one != NULL) {
                    put("    ");
                    put_wide(one);
                    put("\r\n");
                    CoTaskMemFree(one);
                }
                RELEASE(names);
            }
        }
        RELEASE(object);
    }
    SetLastError(MARK);
}

static void closed(void *frame) {
    if (frame != NULL) {
        line("  release frame", RELEASE(frame));
    }
    line("  release decoder", RELEASE(decoder));
    RELEASE(stream);
}

void entry(void) {
    static const int marks[] = {0x3b, 0x77, -1};
    DWORD k, i, n;
    void *frame, *other;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    /* 初めに呼ぶメソッドごと。 */
    for (i = 0; i < 9; i++) {
        open(1, 0x3b, 9000);
        frame = got(5);
        if (frame != NULL) {
            method(frame, i);
            method(frame, i);
            for (n = 0; n < 9; n++) {
                method(frame, n);
            }
        }
        closed(frame);
    }
    /* 印と、後のバイトと、絵の数と、探す番目ごと。 */
    for (k = 0; k < 3; k++) {
        for (i = 0; i < 8; i++) {
            open(1 + (i & 1), marks[k], (i & 2) != 0 ? 9000 : 0);
            frame = got((i & 4) != 0 ? 9 : 1 + (i & 1));
            other = got(1 + (i & 1));
            line("  same", other == frame);
            if (other != NULL) {
                RELEASE(other);
            }
            other = got(9);
            if (other != NULL) {
                RELEASE(other);
            }
            other = got(0);
            if (other != NULL) {
                method(other, 4);
                method(other, 0);
                RELEASE(other);
            }
            counted();
            other = got(1 + (i & 1));
            line("  same", other == frame);
            if (other != NULL) {
                method(other, 0);
                RELEASE(other);
            }
            other = got(2 + (i & 1));
            if (other != NULL) {
                RELEASE(other);
            }
            closed(frame);
        }
    }
    /* 数えた後と、NULL の出力先の後。 */
    open(1, 0x3b, 0);
    at(stream, "nothing", CALL2(decoder, DECODER_FRAME, 1, NULL));
    counted();
    frame = got(1);
    closed(frame);
    RELEASE(wic);
    ExitProcess(42);
}
