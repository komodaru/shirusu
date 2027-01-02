/* WIC の InitializeFromBlockReader の書く中身。 */
#include "wicfile.h"

IMPORT HRESULT WINAPI CreateStreamOnHGlobal(HANDLE memory, int delete_on_release, void **stream);

#define ENCODER 8
#define ENC_INITIALIZE 3
#define ENC_CONTAINER 4
#define ENC_CONTEXTS 6
#define ENC_PALETTE 7
#define ENC_THUMBNAIL 8
#define ENC_PREVIEW 9
#define ENC_FRAME 10
#define ENC_COMMIT 11
#define ENC_METADATA 12
#define F_INITIALIZE 3
#define F_SIZE 4
#define F_RESOLUTION 5
#define F_FORMAT 6
#define F_CONTEXTS 7
#define F_PALETTE 8
#define F_THUMBNAIL 9
#define F_PIXELS 10
#define F_SOURCE 11
#define F_COMMIT 12
#define F_METADATA 13
#define NEW_PALETTE_SLOT 9

static const GUID JPEG = {0x19e4a5aa, 0x5662, 0x4fc5, {0xa0, 0xc0, 0x17, 0x58, 0x02, 0x8e, 0x10, 0x57}};
int _fltused;
static unsigned char target[65536];
#define IBITMAP_PALETTE 9
static void *stream, *encoder, *frame, *bag;

static DWORD position(void) {
    DWORD at[2] = {0xffffffffu, 0};
    if (stream != NULL) {
        CALL4(stream, STREAM_SEEK, 0, 0, 1, at);
    }
    return at[0];
}

static void called(const char *label, HRESULT hr) {
    DWORD error = GetLastError();
    put(label);
    put(" ");
    put_hex((DWORD)hr);
    if (error != MARK) {
        put(" error=");
        put_hex(error);
    }
    put(" at=");
    put_hex(position());
    put("\r\n");
    SetLastError(MARK);
}

static GUID format_of_code(DWORD code) {
    GUID format = WIC_FORMAT(0);
    format.data4[7] = (BYTE)code;
    return format;
}

static const GUID *container = &JPEG;

static void clear(void) {
    fill(target, 0xee, sizeof target);
}

/* 流れ・エンコーダー・枠を作る。枠は初期化の前。 */
static void opened(void) {
    stream = encoder = frame = bag = NULL;
    clear();
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, target, sizeof target);
    CALL3(wic, ENCODER, container, NULL, &encoder);
    CALL2(encoder, ENC_INITIALIZE, stream, 2);
    CALL2(encoder, ENC_FRAME, &frame, &bag);
    SetLastError(MARK);
}

static void closed(void) {
    if (bag != NULL) {
        RELEASE(bag);
    }
    if (frame != NULL) {
        RELEASE(frame);
    }
    if (encoder != NULL) {
        RELEASE(encoder);
    }
    if (stream != NULL) {
        RELEASE(stream);
    }
    stream = encoder = frame = bag = NULL;
}

static void start(const char *name) {
    put(name);
    put("\r\n");
}

typedef unsigned short wchar_t;
typedef struct { DWORD type; unsigned short vt, cf; DWORD hint; wchar_t *name; BYTE clsid[16]; } OPTION;
IMPORT void WINAPI CoTaskMemFree(void *memory);

static unsigned char wide[8192];

typedef unsigned short WCHAR;
typedef struct { unsigned short vt, r1, r2, r3; DWORD lo, hi; } VAR;

static void set(void *writer, const char *label, const WCHAR *name, unsigned short vt, DWORD lo, DWORD hi) {
    VAR v = {0};
    v.vt = vt;
    v.lo = lo;
    v.hi = hi;
    called(label, CALL2(writer, 7, name, &v));
}

static const GUID BLOCK_READER = {0xfeaa2a8d, 0xb3f3, 0x43e4, {0xb2, 0x5c, 0xd1, 0xde, 0x99, 0x0a, 0x1a, 0xe1}};
static const GUID BLOCK_WRITER = {0x08fb9676, 0xb444, 0x41e8, {0x8d, 0xbe, 0x6a, 0x53, 0xa5, 0x42, 0xbf, 0xf1}};
static unsigned char base[4096], made[8192];
static DWORD base_size, made_size;
static void *source_stream, *decoder, *decoded, *reader;

static void head_only(void) {
    DWORD end, i;
    called(" framecommit", CALL0(frame, F_COMMIT));
    called(" commit", CALL0(encoder, ENC_COMMIT));
    end = position();
    for (i = 2; i + 1 < end && i < 2000; i++) {
        if (target[i] == 0xff && target[i + 1] == 0xdb) {
            break;
        }
    }
    bytes(" head", target, i < end ? i : 0);
    closed();
}

static void pixels(void) {
    GUID bgr = format_of_code(0x0c);
    CALL2(frame, F_SIZE, 2, 2);
    CALL1(frame, F_FORMAT, &bgr);
    called(" pixels", CALL4(frame, 10, 2, 6, 12, wide));
}

static void append(const void *data, DWORD size) {
    DWORD i;
    for (i = 0; i < size; i++) {
        made[made_size + i] = ((const unsigned char *)data)[i];
    }
    made_size += size;
}

static void segment(unsigned char marker, const void *data, DWORD size) {
    unsigned char top[4] = {0xff, marker, (unsigned char)((size + 2) >> 8), (unsigned char)(size + 2)};
    append(top, 4);
    append(data, size);
}

static const unsigned char T_THUMB[] = {69,120,105,102,0,0,73,73,42,0,8,0,0,0,1,0,18,1,3,0,1,0,0,0,1,0,0,0,26,0,0,0,3,0,3,1,3,0,1,0,0,0,6,0,0,0,1,2,4,0,1,0,0,0,68,0,0,0,2,2,4,0,1,0,0,0,7,0,0,0,0,0,0,0,255,216,1,2,3,255,217};
static const unsigned char T_TYPES[] = {69,120,105,102,0,0,73,73,42,0,8,0,0,0,12,0,15,1,2,0,3,0,0,0,97,98,99,0,49,1,2,0,8,0,0,0,158,0,0,0,59,1,7,0,6,0,0,0,166,0,0,0,60,1,6,0,1,0,0,0,254,0,0,0,61,1,8,0,2,0,0,0,254,255,2,0,62,1,9,0,1,0,0,0,254,255,255,255,63,1,10,0,1,0,0,0,172,0,0,0,64,1,11,0,1,0,0,0,0,0,192,63,65,1,12,0,1,0,0,0,180,0,0,0,66,1,1,0,3,0,0,0,1,2,3,0,67,1,4,0,2,0,0,0,188,0,0,0,37,136,4,0,1,0,0,0,196,0,0,0,0,0,0,0,110,111,116,101,114,109,33,33,1,2,3,4,5,6,1,0,0,0,2,0,0,0,0,0,0,0,0,0,4,64,5,0,0,0,6,0,0,0,2,0,0,0,1,0,4,0,0,0,2,3,0,0,2,0,5,0,3,0,0,0,226,0,0,0,0,0,0,0,35,0,0,0,1,0,0,0,40,0,0,0,1,0,0,0,0,0,0,0,1,0,0,0};
static const unsigned char T_UNSORTED[] = {69,120,105,102,0,0,73,73,42,0,8,0,0,0,3,0,50,1,2,0,2,0,0,0,98,0,0,0,15,1,2,0,2,0,0,0,97,0,0,0,15,1,2,0,2,0,0,0,122,0,0,0,0,0,0,0};
static const unsigned char T_PAD[] = {69,120,105,102,0,0,73,73,42,0,8,0,0,0,2,0,18,1,3,0,1,0,0,0,1,0,0,0,28,234,7,0,40,0,0,0,38,0,0,0,0,0,0,0,28,234,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
static const char XMP[] = "http://ns.adobe.com/xap/1.0/\0<x:xmpmeta xmlns:x=\"adobe:ns:meta/\"><rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\"><rdf:Description rdf:about=\"\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\"><dc:format>image/jpeg</dc:format></rdf:Description></rdf:RDF></x:xmpmeta>";
static const unsigned char UNKNOWN[] = {'a', 'b', 'c', 0, 1, 2};
static const unsigned char IPTC[] = {'P', 'h', 'o', 't', 'o', 's', 'h', 'o', 'p', ' ', '3', '.', '0', 0,
    '8', 'B', 'I', 'M', 4, 4, 0, 0, 0, 0, 0, 12, 0x1c, 2, 0x50, 0, 7, 'a', 'u', 't', 'h', 'o', 'r', 's'};
static const unsigned char ICC_HEAD[] = {'I', 'C', 'C', '_', 'P', 'R', 'O', 'F', 'I', 'L', 'E', 0, 1, 1, 1, 2, 3, 4};

static void encode_base(void) {
    DWORD i;
    GUID bgr = format_of_code(0x0c);
    opened();
    CALL1(frame, F_INITIALIZE, bag);
    CALL2(frame, F_SIZE, 2, 2);
    CALL1(frame, F_FORMAT, &bgr);
    CALL4(frame, 10, 2, 6, 12, wide);
    CALL0(frame, F_COMMIT);
    CALL0(encoder, ENC_COMMIT);
    base_size = position();
    for (i = 0; i < base_size; i++) {
        base[i] = target[i];
    }
    closed();
}

/* SOI と APP0 の後に `which` の区切りを足した JPEG を読む。 */
static void source(const char *which) {
    DWORD at[2] = {0, 0};
    DWORD i;
    made_size = 0;
    if (which[0] == 'J') {
        append(base, 2);
        segment(0xe0, "JFIF\0\1\2\1\1\x2c\1\x2c\0\0", 14);
    } else {
        append(base, 20);
    }
    for (i = 0; which[i] != 0; i++) {
        switch (which[i]) {
        case 't': segment(0xe1, T_THUMB, sizeof T_THUMB); break;
        case 'y': segment(0xe1, T_TYPES, sizeof T_TYPES); break;
        case 'n': segment(0xe1, T_UNSORTED, sizeof T_UNSORTED); break;
        case 'a': segment(0xe1, T_PAD, sizeof T_PAD); break;
        case 'j': segment(0xe0, "JFIF\0\1\2\1\1\x2c\1\x2c\0\0", 14); break;
        case 'q': segment(0xe0, "JFXX\0\x10" "abc", 9); break;
        case 'c': segment(0xfe, "note", 5); break;
        case 'd': segment(0xfe, "two", 3); break;
        case 'x': segment(0xe1, XMP, sizeof XMP - 1); break;
        case 'u': segment(0xe7, UNKNOWN, sizeof UNKNOWN); break;
        case 'p': segment(0xed, IPTC, sizeof IPTC); break;
        case 'i': segment(0xe2, ICC_HEAD, sizeof ICC_HEAD); break;
        }
    }
    append(base + 20, base_size - 20);
    CreateStreamOnHGlobal(NULL, 1, &source_stream);
    CALL3(source_stream, 4, made, made_size, NULL);
    CALL4(source_stream, 5, 0, 0, 0, NULL);
    decoder = decoded = reader = NULL;
    called(" decoder", CALL4(wic, 4, source_stream, NULL, 0, &decoder));
    called(" frame", CALL2(decoder, 13, 0, &decoded));
    called(" reader", CALL2(decoded, 0, &BLOCK_READER, &reader));
}

static void released(void) {
    if (reader != NULL) {
        RELEASE(reader);
    }
    if (decoded != NULL) {
        RELEASE(decoded);
    }
    if (decoder != NULL) {
        RELEASE(decoder);
    }
    RELEASE(source_stream);
}

static void blocks(const char *label, void *holder) {
    UINT count = 0, i;
    called(label, CALL1(holder, 4, &count));
    line(" count", count);
    for (i = 0; i < count && i < 12; i++) {
        void *one = NULL;
        BYTE guid[16] = {0};
        called(" by", CALL2(holder, 5, i, &one));
        if (one != NULL) {
            CALL1(one, 3, guid);
            bytes(" format", guid, 16);
            RELEASE(one);
        }
    }
}

static void plan(const char *name, const char *which, int mode) {
    void *writer = NULL, *block = NULL;
    start(name);
    source(which);
    if (reader != NULL) {
        blocks(" source", reader);
    }
    opened();
    if (mode == 1) {
        called(" qi", CALL2(frame, 0, &BLOCK_WRITER, &block));
        if (block != NULL) {
            called(" early", CALL1(block, 7, reader));
        }
    }
    called(" initialize", CALL1(frame, F_INITIALIZE, bag));
    if (block == NULL) {
        called(" qi", CALL2(frame, 0, &BLOCK_WRITER, &block));
    }
    if (mode == 7) {
        SetLastError(MARK);
    }
    if (mode == 2) {
        CALL1(frame, 13, &writer);
        set(writer, " before", L"/app1/ifd/{ushort=315}", 30, (DWORD)"me", 0);
    }
    if (block != NULL) {
        if (mode == 3) {
            called(" null", CALL1(block, 7, NULL));
        }
        if (mode == 5) {
            pixels();
        }
        called(" init", CALL1(block, 7, reader));
        if (mode == 4) {
            called(" again", CALL1(block, 7, reader));
        }
        blocks(" dest", block);
    }
    if (mode == 6) {
        CALL1(frame, 13, &writer);
        set(writer, " over", L"/app1/ifd/{ushort=274}", 18, 1, 0);
        set(writer, " add", L"/app1/ifd/{ushort=315}", 30, (DWORD)"me", 0);
        set(writer, " com", L"/com/TextEntry", 30, (DWORD)"new", 0);
    }
    if (mode == 7) {
        double x = 72.0, y = 72.0;
        called(" resolution", CALL4(frame, F_RESOLUTION, ((DWORD *)&x)[0], ((DWORD *)&x)[1], ((DWORD *)&y)[0], ((DWORD *)&y)[1]));
    }
    if (mode != 5) {
        pixels();
    }
    head_only();
    if (writer != NULL) {
        RELEASE(writer);
    }
    if (block != NULL) {
        RELEASE(block);
    }
    released();
}

void entry(void) {
    DWORD i;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    container = &JPEG;
    for (i = 0; i < sizeof wide; i++) {
        wide[i] = (unsigned char)(i * 20);
    }
    encode_base();
    plan("thumb", "t", 0);
    plan("types", "y", 0);
    plan("unsorted", "n", 0);
    plan("pad", "a", 0);
    plan("density", "J", 0);
    plan("jfxx", "q", 0);
    plan("density-res", "J", 7);
    plan("two-exif", "nt", 0);
    plan("no-app0-init", "c", 8);
    ExitProcess(42);
}
