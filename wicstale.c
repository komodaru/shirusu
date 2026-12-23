/*
 * 面積の平均の縮小 (Fant) が、読んだ行の右の、書いていない置き場の画素を答えに混ぜる矩形の測定。一行の gray8 の源の幅と答えの幅の組ごとに、
 * 右の端まで届く矩形を全て写す。プロセスのヒープの空きを 0x00 と 0xFF で汚してから写し、答えが違うか、汚さない計算と違えば行に書く。
 */
#include "wic.h"

IMPORT HANDLE WINAPI GetProcessHeap(void);
IMPORT void *WINAPI HeapAlloc(HANDLE heap, DWORD flags, SIZE_T size);
IMPORT BOOL WINAPI HeapFree(HANDLE heap, DWORD flags, void *block);

static void put_number(DWORD value) {
    char text[12];
    int at = 11;
    text[at] = 0;
    do {
        text[--at] = (char)('0' + value % 10);
        value /= 10;
    } while (value != 0);
    put(text + at);
}

/* 大きさごとの空きのブロックを `with` で汚す。 */
static void dirty(DWORD with) {
    static void *blocks[64][6];
    HANDLE heap = GetProcessHeap();
    DWORD i, k;
    for (i = 0; i < 64; i++) {
        for (k = 0; k < 6; k++) {
            blocks[i][k] = HeapAlloc(heap, 0, 8 + i * 8);
            fill(blocks[i][k], (int)with, 8 + i * 8);
        }
    }
    for (i = 0; i < 64; i++) {
        for (k = 0; k < 6; k++) {
            HeapFree(heap, 0, blocks[i][k]);
        }
    }
}

static void memory_copy(unsigned char *to, const unsigned char *from, DWORD count) {
    DWORD i;
    for (i = 0; i < count; i++) {
        to[i] = from[i];
    }
}

void entry(void) {
    DWORD from, to, x, i, seen = 0;
    unsigned char row[64], shown[2][64], whole[64];
    void *wic, *bitmap, *scaler;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (i = 0; i < sizeof row; i++) {
        row[i] = (unsigned char)(100 + i);
    }
    for (from = 1; from <= 20; from++) {
        for (to = 1; to <= from; to++) {
            for (x = 0; x < to; x++) {
                WICRECT rect = {(int)x, 0, (int)(to - x), 1};
                for (i = 0; i < 2; i++) {
                    CALL7(wic, NEW_BITMAP_MEMORY, from, 1, &formats[F_GRAY8].guid, 64, 64, row, &bitmap);
                    CALL1(wic, NEW_SCALER, &scaler);
                    CALL4(scaler, INITIALIZE, bitmap, to, 1, 3);
                    fill(shown[i], 0xcc, 64);
                    dirty(i ? 0xff : 0);
                    CALL4(scaler, COPY_PIXELS, &rect, 64, 64, shown[i]);
                    RELEASE(scaler);
                    RELEASE(bitmap);
                }
                if (x == 0) {
                    memory_copy(whole, shown[0], to);
                }
                for (i = 0; i < to - x && shown[0][i] == shown[1][i] && shown[0][i] == whole[x + i]; i++) {
                }
                if (i < to - x) {
                    seen++;
                    put_number(from);
                    put(" to ");
                    put_number(to);
                    put(" at ");
                    put_number(x);
                    put(" pixel ");
                    put_number(x + i);
                    put("=");
                    put_number(whole[x + i]);
                    put(",");
                    put_number(shown[0][i]);
                    put(",");
                    put_number(shown[1][i]);
                    put("\r\n");
                }
            }
        }
    }
    RELEASE(wic);
    line("rectangles", seen);
    ExitProcess(42);
}
