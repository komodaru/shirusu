/*
 * WIC の工場を作った後と、絵を読んだ後に読み込まれている DLL。
 *
 * factory と factory2 は、CoInitialize の後に CoCreateInstance で CLSID_WICImagingFactory1 と CLSID_WICImagingFactory2 の IUnknown を作るだけ。
 * held は、工場を一つ余分に参照したままにする。gif-decoder・gif-frame・gif-pixels は GIF をデコーダー・絵・画素まで読む。他は、その工場で guest/wicfiles.h の絵を一つ読み (形式の変換とパレットを含む)、読んだ物を全て放す。proxy は CoInitialize せずに、名前で
 * 読み込んだ windowscodecs の WICCreateImagingFactory_Proxy で作る。released の行は、工場を放して CoUninitialize もした後 (guest/madeset.h)。
 */
#include "wicfile.h"
#include "wicfiles.h"

IMPORT HANDLE WINAPI LoadLibraryA(LPCSTR name);
IMPORT void *WINAPI GetProcAddress(HANDLE module, LPCSTR name);
IMPORT HANDLE WINAPI CreateFileA(LPCSTR name, DWORD access, DWORD share, void *security, DWORD how, DWORD flags, HANDLE template);
IMPORT BOOL WINAPI DeleteFileA(LPCSTR name);

typedef unsigned short WCHAR;
typedef HRESULT(WINAPI *CREATE)(DWORD, void **);

#define COUNT_OF(list) (sizeof(list) / sizeof(list)[0])

static const GUID UNKNOWN = {0x00000000, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const GUID FACTORY = {0xcacaf262, 0x9370, 0x4615, {0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a}};
static const GUID FACTORY2 = {0x317d06e8, 0x5f24, 0x433d, {0xbd, 0xf7, 0x79, 0xce, 0x68, 0xd8, 0xab, 0xc2}};

enum { MADE, MADE2, PROXY, HELD, CMYK, SCALED, NAMED, GIF_DECODER, GIF_FRAME, GIF_PIXELS, PICTURES };
static const char *const LABELS[] = {"factory", "factory2", "proxy", "held", "cmyk", "scaler", "filename", "gif-decoder", "gif-frame", "gif-pixels", "bmp", "bmp8", "gif", "png", "png-plain", "jpeg", "jpeg-gray"};
#define RELEASES(which) 1
#define ENDING "wicmods: end\r\n"

static const char *const NAMES[] = {
    "advapi32.dll", "avrt.dll", "bcrypt.dll", "bcryptprimitives.dll", "cfgmgr32.dll", "clbcatq.dll", "coloradapterclient.dll",
    "combase.dll", "coremessaging.dll", "crypt32.dll", "cryptbase.dll", "d2d1.dll", "d3d11.dll", "devobj.dll", "dwmapi.dll", "dwrite.dll",
    "dxcore.dll", "dxgi.dll", "gdi32.dll", "gdi32full.dll", "imm32.dll", "kernel.appcore.dll", "ksuser.dll", "mscms.dll", "msctf.dll",
    "msvcp_win.dll", "msvcrt.dll", "ole32.dll", "oleaut32.dll", "olepro32.dll", "powrprof.dll", "profapi.dll", "propsys.dll", "psapi.dll",
    "rpcrt4.dll", "sechost.dll", "setupapi.dll", "shcore.dll", "shell32.dll", "shlwapi.dll", "ucrtbase.dll", "umpdc.dll", "user32.dll",
    "uxtheme.dll", "version.dll", "win32u.dll", "windows.storage.dll", "windowscodecs.dll", "windowscodecsext.dll", "winmm.dll",
    "wintrust.dll", "wldp.dll",
};

static __declspec(align(4)) unsigned char pixels[9 * 7 * 4];

/* 源を形式 `format` にして全て写す。 */
static HRESULT converted(void *source, const GUID *format) {
    void *converter = NULL;
    HRESULT hr;
    CALL1(wic, NEW_CONVERTER, &converter);
    CALL7(converter, INITIALIZE, source, format, 0, NULL, 0, 0, 0);
    hr = CALL4(converter, COPY_PIXELS, NULL, 9 * 4, sizeof pixels, pixels);
    RELEASE(converter);
    return hr;
}

/* 源を半分の大きさにして写す。 */
static HRESULT scaled(void *source) {
    void *scaler = NULL;
    HRESULT hr;
    CALL1(wic, NEW_SCALER, &scaler);
    CALL4(scaler, INITIALIZE, source, 4, 3, 3);
    hr = CALL4(scaler, COPY_PIXELS, NULL, 9 * 4, sizeof pixels, pixels);
    RELEASE(scaler);
    return hr;
}

/* 絵の読み方のどこまでを行うか。 */
enum { DECODER_ONLY, FRAME_ONLY, PIXELS_ONLY, WHOLE };

/* 絵 `number` のファイルをメモリから `depth` まで読む (WHOLE は、覚え書きの読み手とパレットを作って画素を写す)。 */
static HRESULT picture(DWORD number, int depth) {
    void *stream = NULL, *decoder = NULL, *frame = NULL, *reader = NULL, *palette = NULL;
    HRESULT hr;
    DWORD i, at = 0;
    for (i = 0; i < number; i++) {
        at += files[i].size;
    }
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, small + at, files[number].size);
    hr = CALL4(wic, DECODER_STREAM, stream, NULL, 0, &decoder);
    if (depth != DECODER_ONLY) {
        hr = CALL2(decoder, DECODER_FRAME, 0, &frame);
        if (depth == WHOLE) {
            if (CALL1(frame, FRAME_METADATA, &reader) == 0) {
                RELEASE(reader);
            }
            CALL1(wic, NEW_PALETTE, &palette);
            CALL1(frame, COPY_PALETTE, palette);
            RELEASE(palette);
        }
        if (depth != FRAME_ONLY) {
            hr = converted(frame, &formats[F_PBGRA].guid);
        }
        RELEASE(frame);
    }
    RELEASE(decoder);
    RELEASE(stream);
    return hr;
}

/* 絵のファイルを名前で読む。 */
static HRESULT named(void) {
    static const WCHAR path[] = {'w', 'i', 'c', 'm', 'o', 'd', 's', '.', 't', 'm', 'p', 0};
    void *decoder = NULL;
    HRESULT hr;
    DWORD done = 0;
    HANDLE file = CreateFileA("wicmods.tmp", 0x40000000u, 0, NULL, 2, 0x80, NULL);
    WriteFile(file, small, files[0].size, &done, NULL);
    CloseHandle(file);
    hr = CALL5(wic, DECODER_FILE, path, NULL, 0x80000000u, 0, &decoder);
    if (decoder != NULL) {
        RELEASE(decoder);
    }
    DeleteFileA("wicmods.tmp");
    return hr;
}

static HRESULT make(DWORD which, void **object) {
    void *bitmap = NULL;
    HRESULT hr;
    if (which == PROXY) {
        hr = ((CREATE)GetProcAddress(LoadLibraryA("windowscodecs.dll"), "WICCreateImagingFactory_Proxy"))(0x236, object);
    } else {
        CoInitialize(NULL);
        hr = CoCreateInstance(which == MADE2 ? &FACTORY2 : &FACTORY, NULL, 1, which >= CMYK ? &IID_FACTORY : &UNKNOWN, object);
    }
    if (which == HELD) {
        ADDREF(*object);
    }
    if (which < CMYK) {
        return hr;
    }
    wic = *object;
    if (which == NAMED) {
        return named();
    }
    if (which >= PICTURES) {
        return picture(which - PICTURES, WHOLE);
    }
    if (which >= GIF_DECODER) {
        return picture(2, (int)(which - GIF_DECODER));
    }
    CALL5(wic, NEW_BITMAP, 9, 7, &formats[F_BGR24].guid, 1, &bitmap);
    hr = which == CMYK ? converted(bitmap, &formats[F_CMYK].guid) : scaled(bitmap);
    RELEASE(bitmap);
    return hr;
}

static void finish(void) {
    CoUninitialize();
}

#include "madeset.h"
