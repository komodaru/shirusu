/* Exif を持つ JPEG のメタデータの読み手の中身と、よく使う名前の答え。 */
#include "wicmeta.h"

static const unsigned char small[] = {
    255, 216, 255, 225, 1, 133, 104, 116, 116, 112, 58, 47, 47, 110, 115, 46, 97, 100, 111, 98, 101, 46, 99, 111, 109, 47, 120,
    97, 112, 47, 49, 46, 48, 47, 0, 60, 63, 120, 112, 97, 99, 107, 101, 116, 32, 98, 101, 103, 105, 110, 61, 34, 239, 187, 191,
    34, 32, 105, 100, 61, 34, 87, 53, 77, 48, 77, 112, 67, 101, 104, 105, 72, 122, 114, 101, 83, 122, 78, 84, 99, 122, 107, 99,
    57, 100, 34, 63, 62, 60, 120, 58, 120, 109, 112, 109, 101, 116, 97, 32, 120, 109, 108, 110, 115, 58, 120, 61, 34, 97, 100,
    111, 98, 101, 58, 110, 115, 58, 109, 101, 116, 97, 47, 34, 62, 60, 114, 100, 102, 58, 82, 68, 70, 32, 120, 109, 108, 110, 115,
    58, 114, 100, 102, 61, 34, 104, 116, 116, 112, 58, 47, 47, 119, 119, 119, 46, 119, 51, 46, 111, 114, 103, 47, 49, 57, 57, 57,
    47, 48, 50, 47, 50, 50, 45, 114, 100, 102, 45, 115, 121, 110, 116, 97, 120, 45, 110, 115, 35, 34, 62, 60, 114, 100, 102, 58,
    68, 101, 115, 99, 114, 105, 112, 116, 105, 111, 110, 32, 114, 100, 102, 58, 97, 98, 111, 117, 116, 61, 34, 34, 32, 120, 109,
    108, 110, 115, 58, 120, 109, 112, 61, 34, 104, 116, 116, 112, 58, 47, 47, 110, 115, 46, 97, 100, 111, 98, 101, 46, 99, 111,
    109, 47, 120, 97, 112, 47, 49, 46, 48, 47, 34, 62, 60, 120, 109, 112, 58, 115, 113, 62, 60, 114, 100, 102, 58, 83, 101, 113,
    62, 60, 114, 100, 102, 58, 108, 105, 62, 115, 48, 60, 47, 114, 100, 102, 58, 108, 105, 62, 60, 114, 100, 102, 58, 108, 105,
    62, 115, 49, 60, 47, 114, 100, 102, 58, 108, 105, 62, 60, 47, 114, 100, 102, 58, 83, 101, 113, 62, 60, 47, 120, 109, 112, 58,
    115, 113, 62, 60, 47, 114, 100, 102, 58, 68, 101, 115, 99, 114, 105, 112, 116, 105, 111, 110, 62, 60, 47, 114, 100, 102, 58,
    82, 68, 70, 62, 60, 47, 120, 58, 120, 109, 112, 109, 101, 116, 97, 62, 60, 63, 120, 112, 97, 99, 107, 101, 116, 32, 101, 110,
    100, 61, 34, 119, 34, 63, 62, 255, 224, 0, 16, 74, 70, 73, 70, 0, 1, 1, 0, 0, 1, 0, 1, 0, 0, 255, 219, 0, 67, 0, 3, 2, 2, 3,
    2, 2, 3, 3, 3, 3, 4, 3, 3, 4, 5, 8, 5, 5, 4, 4, 5, 10, 7, 7, 6, 8, 12, 10, 12, 12, 11, 10, 11, 11, 13, 14, 18, 16, 13, 14, 17,
    14, 11, 11, 16, 22, 16, 17, 19, 20, 21, 21, 21, 12, 15, 23, 24, 22, 20, 24, 18, 20, 21, 20, 255, 219, 0, 67, 1, 3, 4, 4, 5, 4,
    5, 9, 5, 5, 9, 20, 13, 11, 13, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20,
    20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 255, 192, 0, 17, 8, 0,
    8, 0, 8, 3, 1, 34, 0, 2, 17, 1, 3, 17, 1, 255, 196, 0, 31, 0, 0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4,
    5, 6, 7, 8, 9, 10, 11, 255, 196, 0, 181, 16, 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 125, 1, 2, 3, 0, 4, 17, 5, 18, 33,
    49, 65, 6, 19, 81, 97, 7, 34, 113, 20, 50, 129, 145, 161, 8, 35, 66, 177, 193, 21, 82, 209, 240, 36, 51, 98, 114, 130, 9, 10,
    22, 23, 24, 25, 26, 37, 38, 39, 40, 41, 42, 52, 53, 54, 55, 56, 57, 58, 67, 68, 69, 70, 71, 72, 73, 74, 83, 84, 85, 86, 87,
    88, 89, 90, 99, 100, 101, 102, 103, 104, 105, 106, 115, 116, 117, 118, 119, 120, 121, 122, 131, 132, 133, 134, 135, 136, 137,
    138, 146, 147, 148, 149, 150, 151, 152, 153, 154, 162, 163, 164, 165, 166, 167, 168, 169, 170, 178, 179, 180, 181, 182, 183,
    184, 185, 186, 194, 195, 196, 197, 198, 199, 200, 201, 202, 210, 211, 212, 213, 214, 215, 216, 217, 218, 225, 226, 227, 228,
    229, 230, 231, 232, 233, 234, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 255, 196, 0, 31, 1, 0, 3, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 255, 196, 0, 181, 17, 0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2,
    119, 0, 1, 2, 3, 17, 4, 5, 33, 49, 6, 18, 65, 81, 7, 97, 113, 19, 34, 50, 129, 8, 20, 66, 145, 161, 177, 193, 9, 35, 51, 82,
    240, 21, 98, 114, 209, 10, 22, 36, 52, 225, 37, 241, 23, 24, 25, 26, 38, 39, 40, 41, 42, 53, 54, 55, 56, 57, 58, 67, 68, 69,
    70, 71, 72, 73, 74, 83, 84, 85, 86, 87, 88, 89, 90, 99, 100, 101, 102, 103, 104, 105, 106, 115, 116, 117, 118, 119, 120, 121,
    122, 130, 131, 132, 133, 134, 135, 136, 137, 138, 146, 147, 148, 149, 150, 151, 152, 153, 154, 162, 163, 164, 165, 166, 167,
    168, 169, 170, 178, 179, 180, 181, 182, 183, 184, 185, 186, 194, 195, 196, 197, 198, 199, 200, 201, 202, 210, 211, 212, 213,
    214, 215, 216, 217, 218, 226, 227, 228, 229, 230, 231, 232, 233, 234, 242, 243, 244, 245, 246, 247, 248, 249, 250, 255, 218,
    0, 12, 3, 1, 0, 2, 17, 3, 17, 0, 63, 0, 242, 170, 40, 162, 191, 167, 79, 229, 163, 255, 217,
};
static const struct { const char *name; DWORD size; } files[] = {
{"t", 1025},
};

static void tree(void *reader, DWORD depth);

static DWORD element(DWORD kind) {
    DWORD type = kind & 0xfffu;
    if (type == 2 || type == 11 || type == 18) {
        return 2;
    }
    if (type == 16 || type == 17) {
        return 1;
    }
    if (type == 5 || type == 20 || type == 21) {
        return 8;
    }
    return 4;
}

static void shown(const DWORD *variant, DWORD depth) {
    DWORD kind = variant[0] & 0xffffu, i;
    put(" vt=");
    put_hex(kind);
    put(" ");
    if (kind == 13) {
        void *reader = NULL;
        HRESULT hr = QUERY((void *)variant[2], &IID_READER, &reader);
        put("reader=");
        put_hex((DWORD)hr);
        put("\r\n");
        if (hr == 0) {
            tree(reader, depth + 1);
            RELEASE(reader);
        }
        return;
    }
    if (kind == 30) {
        const char *text = (const char *)variant[2];
        put_bytes((const unsigned char *)text, length(text));
    } else if (kind == 31) {
        put_wide((const WCHAR *)variant[2]);
    } else if (kind == 65) {
        put_hex(variant[2]);
        put(" ");
        put_bytes((const unsigned char *)variant[3], variant[2]);
    } else if (kind == 0x101e) {
        put_hex(variant[2]);
        for (i = 0; i < variant[2] && i < 8; i++) {
            const char *text = ((const char **)variant[3])[i];
            put(" ");
            put_bytes((const unsigned char *)text, length(text));
            put(";");
        }
    } else if (kind & 0x1000) {
        put_hex(variant[2]);
        put(" ");
        put_bytes((const unsigned char *)variant[3], variant[2] * element(kind));
    } else if (kind == 20 || kind == 21 || kind == 5) {
        put_hex(variant[3]);
        put(":");
        put_hex(variant[2]);
    } else if (kind == 16 || kind == 17) {
        put_hex(variant[2] & 0xffu);
    } else if (kind == 2 || kind == 18) {
        put_hex(variant[2] & 0xffffu);
    } else if (kind != 0) {
        put_hex(variant[2]);
    }
    put("\r\n");
}

static void asking(void *reader, const WCHAR *name, DWORD depth) {
    DWORD variant[4] = {0, 0, 0, 0};
    HRESULT hr = CALL2(reader, READER_GET, name, variant);
    DWORD error = GetLastError();
    pad(depth);
    put_wide(name);
    put("=");
    put_hex((DWORD)hr);
    if (error != MARK) {
        put(" error=");
        put_hex(error);
    }
    if (hr == 0) {
        shown(variant, depth);
    } else {
        put("\r\n");
    }
    SetLastError(MARK);
}

static void tree(void *reader, DWORD depth) {
    void *names = NULL;
    HRESULT hr;
    container_of(reader, depth);
    hr = CALL1(reader, READER_ENUM, &names);
    pad(depth);
    show("names", hr);
    if (hr != 0) {
        return;
    }
    for (;;) {
        WCHAR *name = NULL;
        DWORD got = 0;
        if (CALL3(names, ENUM_NEXT, 1, &name, &got) != 0 || got != 1) {
            break;
        }
        asking(reader, name, depth);
        CoTaskMemFree(name);
    }
    RELEASE(names);
    SetLastError(MARK);
}

static const char *const queries[] = {
    "/app0/{longlong=1}", "/app0/{ulonglong=1}", "/app0/{i8=1}", "/app0/{ui8=1}", "/app0/{int64=1}", "/app0/{uint64=1}", "/app0/{LONGLONG=1}", "/app0/{ULongLong=1}", "/app0/{sbyte=1}", "/app0/{byte=1}", "/app0/{word=1}", "/app0/{dword=1}", "/app0/{bool=1}", "/app0/{ulonglong=4294967296}", "/app0/{ulonglong=70000}", "/app0/{longlong=-1}", "/app0/{ulonglong=-1}", "/app0/{ulonglong=0x1}", "/app0/{ulonglong=18446744073709551616}", "/app0/{longlong=9223372036854775808}", "/app0/{ulonglong= 1}", "/xmp/xmp:sq/{longlong=1}", "/xmp/xmp:sq/{ulonglong=1}",
};

void entry(void) {
    DWORD n, k, at = 0;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (n = 0; n < sizeof files / sizeof *files; n++) {
        void *decoder, *frame = NULL, *reader = NULL;
        put(files[n].name);
        put("\r\n");
        decoder = decoder_of(small + at, files[n].size);
        at += files[n].size;
        CALL2(decoder, DECODER_FRAME, 0, &frame);
        CALL1(frame, FRAME_METADATA, &reader);
        SetLastError(MARK);
        for (k = 0; k < sizeof queries / sizeof *queries; k++) {
            WCHAR name[64];
            DWORD variant[4] = {0, 0, 0, 0};
            HRESULT hr;
            widen(name, queries[k]);
            hr = CALL2(reader, READER_GET, name, variant);
            put("  ");
            put(queries[k]);
            put("=");
            put_hex((DWORD)hr);
            if (hr == 0 && (variant[0] & 0xffffu) != 13) {
                shown(variant, 0);
            } else {
                put(" vt=");
                put_hex(variant[0] & 0xffffu);
                put("\r\n");
            }
            SetLastError(MARK);
        }
        tree(reader, 0);
        RELEASE(reader);
        RELEASE(frame);
        RELEASE(decoder);
        SetLastError(MARK);
    }
    RELEASE(wic);
    ExitProcess(42);
}
