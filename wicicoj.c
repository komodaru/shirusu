/* アイコンの二枚の絵の並び。 */
#include "wicmeta.h"

static unsigned char buf[1 << 16];
static unsigned char got[1 << 16];

static DWORD dib_size(int w, int h) { return 40 + (DWORD)w * 4 * h + (DWORD)((w + 31) / 32 * 4) * h; }

static void le(unsigned char *p, DWORD v, int n) {
    int i;
    for (i = 0; i < n; i++)
        p[i] = (unsigned char)(v >> (8 * i));
}

static DWORD build(const int (*s)[2], int n) {
    DWORD at = 6 + 16 * n, i, k;
    for (i = 0; i < at + 32768; i++)
        buf[i] = 0;
    le(buf + 2, 1, 2);
    le(buf + 4, n, 2);
    for (i = 0; i < (DWORD)n; i++) {
        unsigned char *d = buf + 6 + 16 * i, *b = buf + at;
        int w = s[i][0], h = s[i][1];
        d[0] = (unsigned char)w;
        d[1] = (unsigned char)h;
        le(d + 4, 1, 2);
        le(d + 6, 32, 2);
        le(d + 8, dib_size(w, h), 4);
        le(d + 12, at, 4);
        le(b, 40, 4);
        le(b + 4, w, 4);
        le(b + 8, 2 * h, 4);
        le(b + 12, 1, 2);
        le(b + 14, 32, 2);
        for (k = 0; k < (DWORD)(w * h); k++) {
            b[40 + 4 * k] = (unsigned char)i;
            b[40 + 4 * k + 3] = 255;
        }
        at += dib_size(w, h);
    }
    return at;
}

/* 並び順を、ファイルの番目の文字にする。 */
static void order(const int (*s)[2], int n, char *text) {
    DWORD size = build(s, n);
    void *stream = NULL, *decoder = NULL;
    int i;
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, buf, size);
    CALL4(wic, DECODER_STREAM, stream, NULL, 0, &decoder);
    RELEASE(stream);
    for (i = 0; i < n; i++) {
        void *frame = NULL;
        text[i] = '?';
        if (decoder == NULL)
            continue;
        CALL2(decoder, 13, i, &frame);
        if (frame == NULL)
            continue;
        got[0] = 99;
        CALL4(frame, COPY_PIXELS, NULL, 256, sizeof got, got);
        text[i] = (char)(got[0] < 10 ? '0' + got[0] : 'a' + got[0] - 10);
        RELEASE(frame);
    }
    text[n] = 0;
    if (decoder != NULL)
        RELEASE(decoder);
}

static const int fixed[][2] = {{12, 12}, {24, 6}};

void entry(void) {
    char text[64], row[61];
    int k, i, j;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (k = 0; k < 2; k++) {
        for (i = 1; i <= 60; i++) {
            for (j = 1; j <= 60; j++) {
                int pair[2][2] = {{i, j}, {fixed[k][0], fixed[k][1]}};
                int back[2][2] = {{fixed[k][0], fixed[k][1]}, {i, j}};
                char first, second;
                order((const int (*)[2])pair, 2, text);
                first = text[0];
                order((const int (*)[2])back, 2, text);
                second = text[0];
                row[j - 1] = first == '0' ? '>' : second == '0' ? '<' : '=';
            }
            row[60] = 0;
            put(row);
            put("\n");
        }
    }
    ExitProcess(42);
}
