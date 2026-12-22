/*
 * 最後の CoUninitialize が windowscodecs と oleaut32 を降ろすか、降ろした後で「プロセスで初めて」の最後のエラーがもう一度残るかの測定。
 *
 * 一巡 (round) は、工場を作り、PNG と GIF を二度ずつ開き、名前で覚え書きを探し、全て放して CoUninitialize する。巡りの間で、
 * windowscodecs と oleaut32 を名前で読み込む。kept は工場を放さずに CoUninitialize する。ファイルは wicfiles.h。
 */
#include "wicfile.h"
#include "wicfiles.h"

IMPORT HANDLE WINAPI LoadLibraryA(LPCSTR name);
IMPORT HANDLE WINAPI GetModuleHandleA(LPCSTR name);

static void loaded(void) {
    line("  windowscodecs", GetModuleHandleA("windowscodecs.dll") != NULL);
    line("  oleaut32", GetModuleHandleA("oleaut32.dll") != NULL);
    line("  extension", GetModuleHandleA("windowscodecsext.dll") != NULL);
    SetLastError(MARK);
}

/* ファイル `number` を開き、絵の覚え書きの読み手を作って閉じる。 */
static void opened(DWORD number) {
    DWORD i, at = 0;
    void *decoder, *frame = NULL, *reader = NULL;
    for (i = 0; i < number; i++) {
        at += files[i].size;
    }
    put(files[number].name);
    put("\r\n");
    decoder = decoder_of(small + at, files[number].size);
    show("  frame", CALL2(decoder, DECODER_FRAME, 0, &frame));
    if (show("  metadata", CALL1(frame, FRAME_METADATA, &reader)) == 0) {
        RELEASE(reader);
    }
    RELEASE(frame);
    RELEASE(decoder);
    SetLastError(MARK);
}

static void ink(void) {
    void *bitmap = NULL, *converter = NULL;
    CALL5(wic, NEW_BITMAP, 9, 7, &formats[F_BGR24].guid, 1, &bitmap);
    CALL1(wic, NEW_CONVERTER, &converter);
    SetLastError(MARK);
    show("cmyk", CALL7(converter, INITIALIZE, bitmap, &formats[F_CMYK].guid, 0, NULL, 0, 0, 0));
    RELEASE(converter);
    RELEASE(bitmap);
    SetLastError(MARK);
}

static void round(const char *name, int release, int cmyk) {
    put("round ");
    put(name);
    put("\r\n");
    loaded();
    wic = factory();
    opened(3);
    opened(3);
    opened(2);
    opened(2);
    if (cmyk) {
        ink();
        ink();
    }
    loaded();
    if (release) {
        line("released", RELEASE(wic));
    }
    SetLastError(MARK);
    CoUninitialize();
    line("uninitialized", GetLastError());
    loaded();
}

void entry(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    round("first", 1, 0);
    round("second", 1, 0);
    round("kept", 0, 0);
    round("after kept", 1, 0);
    LoadLibraryA("oleaut32.dll");
    round("oleaut32", 1, 0);
    LoadLibraryA("windowscodecs.dll");
    round("windowscodecs", 1, 0);
    round("ink", 1, 1);
    round("after ink", 1, 1);
    put("wicloaded: end\r\n");
    ExitProcess(42);
}
