#include "wicfile.h"
#include "wicfiles.h"
static DWORD offset(DWORD n) { DWORD i, at = 0; for (i = 0; i < n; i++) at += files[i].size; return at; }
static void *open(const char *name, const void *data, DWORD size) {
    void *stream = NULL, *decoder = FILL; HRESULT hr;
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, data, size);
    SetLastError(MARK);
    hr = show(name, CALL4(wic, DECODER_STREAM, stream, NULL, 0, &decoder));
    RELEASE(stream);
    SetLastError(MARK);
    return hr == 0 ? decoder : NULL;
}
static void *good(DWORD n) { return open(files[n].name, small + offset(n), files[n].size); }
static void can(void) {
    void *c = NULL; int yes = 0; CALL1(wic, NEW_CONVERTER, &c); SetLastError(MARK);
    show("can", CALL3(c, CAN_CONVERT, &formats[F_BGR24].guid, &formats[F_BGRA].guid, &yes)); SetLastError(MARK);
    show("can again", CALL3(c, CAN_CONVERT, &formats[F_BGR24].guid, &formats[F_BGRA].guid, &yes)); SetLastError(MARK);
}
static void unknown(void) {
    void *b = NULL; SetLastError(MARK);
    show("unknown", CALL5(wic, NEW_BITMAP, 1, 1, &IID_LOCK, 1, &b)); SetLastError(MARK);
    show("unknown again", CALL5(wic, NEW_BITMAP, 1, 1, &IID_LOCK, 1, &b)); SetLastError(MARK);
}
static void pixel(void *decoder, const char *name) {
    void *frame = NULL; unsigned char p[64]; WICRECT r = {0, 0, 1, 1};
    show(name, CALL2(decoder, DECODER_FRAME, 0, &frame));
    show("copy", CALL4(frame, COPY_PIXELS, &r, 16, 64, p)); SetLastError(MARK);
    show("copy again", CALL4(frame, COPY_PIXELS, &r, 16, 64, p)); SetLastError(MARK);
}
static void run(void);
void entry(void) { out = GetStdHandle(STD_OUTPUT_HANDLE); wic = factory(); SetLastError(MARK); run(); ExitProcess(42); }
