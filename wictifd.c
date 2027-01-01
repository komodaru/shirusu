/* 色のコンテキストの作り方と、絵の持つ色のコンテキストの受け取り。 */
#include "wicmeta.h"

IMPORT BOOL WINAPI WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
static const unsigned char abc[] = {97,98,99};
static const unsigned char f_other[] = {73,73,42,0,60,0,0,0,11,48,85,122,159,196,233,14,51,88,125,162,199,236,17,54,91,128,165,202,239,20,57,94,131,168,205,242,23,60,97,134,171,208,245,26,63,100,137,174,211,248,29,66,103,0,8,0,8,0,8,0,10,0,0,1,3,0,1,0,0,0,5,0,0,0,1,1,3,0,1,0,0,0,3,0,0,0,2,1,3,0,3,0,0,0,54,0,0,0,3,1,3,0,1,0,0,0,1,0,0,0,6,1,3,0,1,0,0,0,2,0,0,0,17,1,4,0,1,0,0,0,8,0,0,0,21,1,3,0,1,0,0,0,3,0,0,0,22,1,3,0,1,0,0,0,3,0,0,0,23,1,4,0,1,0,0,0,45,0,0,0,105,135,4,0,1,0,0,0,186,0,0,0,0,0,0,0,1,0,0,144,7,0,4,0,0,0,48,50,51,48,0,0,0,0};
static const unsigned char f_none[] = {73,73,42,0,60,0,0,0,11,48,85,122,159,196,233,14,51,88,125,162,199,236,17,54,91,128,165,202,239,20,57,94,131,168,205,242,23,60,97,134,171,208,245,26,63,100,137,174,211,248,29,66,103,0,8,0,8,0,8,0,10,0,0,1,3,0,1,0,0,0,5,0,0,0,1,1,3,0,1,0,0,0,3,0,0,0,2,1,3,0,3,0,0,0,54,0,0,0,3,1,3,0,1,0,0,0,1,0,0,0,6,1,3,0,1,0,0,0,2,0,0,0,17,1,4,0,1,0,0,0,8,0,0,0,21,1,3,0,1,0,0,0,3,0,0,0,22,1,3,0,1,0,0,0,3,0,0,0,23,1,4,0,1,0,0,0,45,0,0,0,105,135,4,0,1,0,0,0,186,0,0,0,0,0,0,0,0,0,0,0,0,0};
static const unsigned char f_long1[] = {73,73,42,0,60,0,0,0,11,48,85,122,159,196,233,14,51,88,125,162,199,236,17,54,91,128,165,202,239,20,57,94,131,168,205,242,23,60,97,134,171,208,245,26,63,100,137,174,211,248,29,66,103,0,8,0,8,0,8,0,10,0,0,1,3,0,1,0,0,0,5,0,0,0,1,1,3,0,1,0,0,0,3,0,0,0,2,1,3,0,3,0,0,0,54,0,0,0,3,1,3,0,1,0,0,0,1,0,0,0,6,1,3,0,1,0,0,0,2,0,0,0,17,1,4,0,1,0,0,0,8,0,0,0,21,1,3,0,1,0,0,0,3,0,0,0,22,1,3,0,1,0,0,0,3,0,0,0,23,1,4,0,1,0,0,0,45,0,0,0,105,135,4,0,1,0,0,0,186,0,0,0,0,0,0,0,1,0,1,160,4,0,1,0,0,0,1,0,0,0,0,0,0,0};
static const unsigned char f_longhigh[] = {73,73,42,0,60,0,0,0,11,48,85,122,159,196,233,14,51,88,125,162,199,236,17,54,91,128,165,202,239,20,57,94,131,168,205,242,23,60,97,134,171,208,245,26,63,100,137,174,211,248,29,66,103,0,8,0,8,0,8,0,10,0,0,1,3,0,1,0,0,0,5,0,0,0,1,1,3,0,1,0,0,0,3,0,0,0,2,1,3,0,3,0,0,0,54,0,0,0,3,1,3,0,1,0,0,0,1,0,0,0,6,1,3,0,1,0,0,0,2,0,0,0,17,1,4,0,1,0,0,0,8,0,0,0,21,1,3,0,1,0,0,0,3,0,0,0,22,1,3,0,1,0,0,0,3,0,0,0,23,1,4,0,1,0,0,0,45,0,0,0,105,135,4,0,1,0,0,0,186,0,0,0,0,0,0,0,1,0,1,160,4,0,1,0,0,0,1,0,1,0,0,0,0,0};
static const unsigned char f_byte[] = {73,73,42,0,60,0,0,0,11,48,85,122,159,196,233,14,51,88,125,162,199,236,17,54,91,128,165,202,239,20,57,94,131,168,205,242,23,60,97,134,171,208,245,26,63,100,137,174,211,248,29,66,103,0,8,0,8,0,8,0,10,0,0,1,3,0,1,0,0,0,5,0,0,0,1,1,3,0,1,0,0,0,3,0,0,0,2,1,3,0,3,0,0,0,54,0,0,0,3,1,3,0,1,0,0,0,1,0,0,0,6,1,3,0,1,0,0,0,2,0,0,0,17,1,4,0,1,0,0,0,8,0,0,0,21,1,3,0,1,0,0,0,3,0,0,0,22,1,3,0,1,0,0,0,3,0,0,0,23,1,4,0,1,0,0,0,45,0,0,0,105,135,4,0,1,0,0,0,186,0,0,0,0,0,0,0,1,0,1,160,1,0,1,0,0,0,1,0,0,0,0,0,0,0};
static const unsigned char f_two[] = {73,73,42,0,60,0,0,0,11,48,85,122,159,196,233,14,51,88,125,162,199,236,17,54,91,128,165,202,239,20,57,94,131,168,205,242,23,60,97,134,171,208,245,26,63,100,137,174,211,248,29,66,103,0,8,0,8,0,8,0,10,0,0,1,3,0,1,0,0,0,5,0,0,0,1,1,3,0,1,0,0,0,3,0,0,0,2,1,3,0,3,0,0,0,54,0,0,0,3,1,3,0,1,0,0,0,1,0,0,0,6,1,3,0,1,0,0,0,2,0,0,0,17,1,4,0,1,0,0,0,8,0,0,0,21,1,3,0,1,0,0,0,3,0,0,0,22,1,3,0,1,0,0,0,3,0,0,0,23,1,4,0,1,0,0,0,45,0,0,0,105,135,4,0,1,0,0,0,186,0,0,0,0,0,0,0,1,0,1,160,3,0,2,0,0,0,1,0,1,0,0,0,0,0};
static const unsigned char f_twice[] = {73,73,42,0,60,0,0,0,11,48,85,122,159,196,233,14,51,88,125,162,199,236,17,54,91,128,165,202,239,20,57,94,131,168,205,242,23,60,97,134,171,208,245,26,63,100,137,174,211,248,29,66,103,0,8,0,8,0,8,0,10,0,0,1,3,0,1,0,0,0,5,0,0,0,1,1,3,0,1,0,0,0,3,0,0,0,2,1,3,0,3,0,0,0,54,0,0,0,3,1,3,0,1,0,0,0,1,0,0,0,6,1,3,0,1,0,0,0,2,0,0,0,17,1,4,0,1,0,0,0,8,0,0,0,21,1,3,0,1,0,0,0,3,0,0,0,22,1,3,0,1,0,0,0,3,0,0,0,23,1,4,0,1,0,0,0,45,0,0,0,105,135,4,0,1,0,0,0,186,0,0,0,0,0,0,0,2,0,1,160,3,0,1,0,0,0,255,255,0,0,1,160,3,0,1,0,0,0,1,0,0,0,0,0,0,0};
static const unsigned char f_far[] = {73,73,42,0,60,0,0,0,11,48,85,122,159,196,233,14,51,88,125,162,199,236,17,54,91,128,165,202,239,20,57,94,131,168,205,242,23,60,97,134,171,208,245,26,63,100,137,174,211,248,29,66,103,0,8,0,8,0,8,0,10,0,0,1,3,0,1,0,0,0,5,0,0,0,1,1,3,0,1,0,0,0,3,0,0,0,2,1,3,0,3,0,0,0,54,0,0,0,3,1,3,0,1,0,0,0,1,0,0,0,6,1,3,0,1,0,0,0,2,0,0,0,17,1,4,0,1,0,0,0,8,0,0,0,21,1,3,0,1,0,0,0,3,0,0,0,22,1,3,0,1,0,0,0,3,0,0,0,23,1,4,0,1,0,0,0,45,0,0,0,105,135,4,0,1,0,0,0,160,134,1,0,0,0,0,0,0,0,0,0,0,0};
static const unsigned char f_zero[] = {73,73,42,0,60,0,0,0,11,48,85,122,159,196,233,14,51,88,125,162,199,236,17,54,91,128,165,202,239,20,57,94,131,168,205,242,23,60,97,134,171,208,245,26,63,100,137,174,211,248,29,66,103,0,8,0,8,0,8,0,10,0,0,1,3,0,1,0,0,0,5,0,0,0,1,1,3,0,1,0,0,0,3,0,0,0,2,1,3,0,3,0,0,0,54,0,0,0,3,1,3,0,1,0,0,0,1,0,0,0,6,1,3,0,1,0,0,0,2,0,0,0,17,1,4,0,1,0,0,0,8,0,0,0,21,1,3,0,1,0,0,0,3,0,0,0,22,1,3,0,1,0,0,0,3,0,0,0,23,1,4,0,1,0,0,0,45,0,0,0,105,135,4,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
static const unsigned char f_kind3[] = {73,73,42,0,60,0,0,0,11,48,85,122,159,196,233,14,51,88,125,162,199,236,17,54,91,128,165,202,239,20,57,94,131,168,205,242,23,60,97,134,171,208,245,26,63,100,137,174,211,248,29,66,103,0,8,0,8,0,8,0,10,0,0,1,3,0,1,0,0,0,5,0,0,0,1,1,3,0,1,0,0,0,3,0,0,0,2,1,3,0,3,0,0,0,54,0,0,0,3,1,3,0,1,0,0,0,1,0,0,0,6,1,3,0,1,0,0,0,2,0,0,0,17,1,4,0,1,0,0,0,8,0,0,0,21,1,3,0,1,0,0,0,3,0,0,0,22,1,3,0,1,0,0,0,3,0,0,0,23,1,4,0,1,0,0,0,45,0,0,0,105,135,3,0,1,0,0,0,186,0,0,0,0,0,0,0,1,0,1,160,3,0,1,0,0,0,1,0,0,0,0,0,0,0};
static const unsigned char f_be[] = {77,77,0,42,0,0,0,60,11,48,85,122,159,196,233,14,51,88,125,162,199,236,17,54,91,128,165,202,239,20,57,94,131,168,205,242,23,60,97,134,171,208,245,26,63,100,137,174,211,248,29,66,103,0,0,8,0,8,0,8,0,10,1,0,0,3,0,0,0,1,0,5,0,0,1,1,0,3,0,0,0,1,0,3,0,0,1,2,0,3,0,0,0,3,0,0,0,54,1,3,0,3,0,0,0,1,0,1,0,0,1,6,0,3,0,0,0,1,0,2,0,0,1,17,0,4,0,0,0,1,0,0,0,8,1,21,0,3,0,0,0,1,0,3,0,0,1,22,0,3,0,0,0,1,0,3,0,0,1,23,0,4,0,0,0,1,0,0,0,45,135,105,0,4,0,0,0,1,0,0,0,186,0,0,0,0,0,1,160,1,0,3,0,0,0,1,0,1,0,0,0,0,0,0};
#define NEW_CONTEXT 15
#define FRAME_CONTEXTS 9
#define CC_FILE 3
#define CC_MEMORY 4
#define CC_EXIF 5
#define CC_TYPE 6
#define CC_BYTES 7
#define CC_GET_EXIF 8
#define DECODER_FRAME 13
#define DECODER_STREAM 4
#define NEW_STREAM 14
#define STREAM_FROM_MEMORY 16

static unsigned char room[1024];

static DWORD hashed(const unsigned char *p, DWORD n) {
    DWORD i, h = 2166136261u;
    for (i = 0; i < n; i++) {
        h = (h ^ p[i]) * 16777619u;
    }
    return h;
}

static void sized(void *context, DWORD room_size, int null_room, const char *name) {
    DWORD actual = FILLED, i;
    for (i = 0; i < sizeof room; i++) {
        room[i] = 0xcc;
    }
    put(name);
    put("\r\n");
    SetLastError(MARK);
    show("   bytes", CALL3(context, CC_BYTES, room_size, null_room ? NULL : room, &actual));
    line("   actual", actual);
    line("   hash", hashed(room, sizeof room));
}

static void described(void *context) {
    DWORD type = FILLED, exif_value = FILLED;
    SetLastError(MARK);
    show("  type", CALL1(context, CC_TYPE, &type));
    line("  is", type);
    SetLastError(MARK);
    show("  exif", CALL1(context, CC_GET_EXIF, &exif_value));
    line("  is", exif_value);
    sized(context, 0, 1, "  ask");
    sized(context, 10, 0, "  short");
    sized(context, sizeof room, 0, "  big");
    sized(context, sizeof room, 1, "  nullbig");
    sized(context, 0, 0, "  zeroroom");
    SetLastError(MARK);
}

static void *fresh(void) {
    void *context = FILL;
    SetLastError(MARK);
    CALL1(wic, NEW_CONTEXT, &context);
    return context;
}

static void by_exif(void *context, DWORD value_of, const char *name) {
    put(name);
    line("", value_of);
    SetLastError(MARK);
    show(" exifinit", CALL1(context, CC_EXIF, value_of));
    described(context);
}

static void by_memory(void *context, const void *data, DWORD size, const char *name) {
    put(name);
    put("\r\n");
    SetLastError(MARK);
    show(" meminit", CALL2(context, CC_MEMORY, data, size));
    described(context);
}

static void by_file(void *context, const char *path, const char *name) {
    WCHAR wide[64];
    put(name);
    put("\r\n");
    if (path != NULL) {
        widen(wide, path);
    }
    SetLastError(MARK);
    show(" fileinit", CALL1(context, CC_FILE, path == NULL ? NULL : wide));
    described(context);
}

static void wrote(const char *path, const void *data, DWORD size) {
    DWORD done = 0;
    HANDLE file = CreateFileA(path, 0x40000000u, 0, NULL, 2u, 0x80u, NULL);
    WriteFile(file, data, size, &done, NULL);
    CloseHandle(file);
}

static DWORD which;
static void *frame_of(const void *data, DWORD size) {
    void *stream = NULL, *decoder = NULL, *frame = NULL;
    CALL1(wic, NEW_STREAM, &stream);
    CALL2(stream, STREAM_FROM_MEMORY, data, size);
    CALL4(wic, DECODER_STREAM, stream, NULL, 0, &decoder);
    CALL2(decoder, DECODER_FRAME, which, &frame);
    return frame;
}

enum { PLAIN, NULL_ARRAY, NULL_FIRST, NULL_SECOND, USED };

static void given(const void *data, DWORD size, DWORD count, int shape, const char *name) {
    void *frame = frame_of(data, size);
    void *contexts[4];
    DWORD actual = FILLED, i;
    for (i = 0; i < 4; i++) {
        contexts[i] = fresh();
    }
    if (shape == NULL_FIRST) {
        contexts[0] = NULL;
    }
    if (shape == NULL_SECOND) {
        contexts[1] = NULL;
    }
    if (shape == USED) {
        CALL1(contexts[0], CC_EXIF, 2);
        CALL2(contexts[1], CC_MEMORY, abc, sizeof abc);
    }
    put(name);
    line("", count);
    SetLastError(MARK);
    show(" contexts", CALL3(frame, FRAME_CONTEXTS, count, shape == NULL_ARRAY ? NULL : contexts, &actual));
    line(" actual", actual);
    for (i = 0; i < 3; i++) {
        if (contexts[i] != NULL) {
            line(" context", i);
            described(contexts[i]);
        }
    }
    SetLastError(MARK);
    show(" again", CALL3(frame, FRAME_CONTEXTS, count, shape == NULL_ARRAY ? NULL : contexts, &actual));
    line(" actual", actual);
}

#define GIVEN(f, count, shape) given(f, sizeof f, count, shape, #f " " #shape)

void entry(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    put("other\r\n");
    if (frame_of(f_other, sizeof f_other) != NULL) {
        GIVEN(f_other, 2, PLAIN);
    }
    put("none\r\n");
    if (frame_of(f_none, sizeof f_none) != NULL) {
        GIVEN(f_none, 2, PLAIN);
    }
    put("long1\r\n");
    if (frame_of(f_long1, sizeof f_long1) != NULL) {
        GIVEN(f_long1, 2, PLAIN);
    }
    put("longhigh\r\n");
    if (frame_of(f_longhigh, sizeof f_longhigh) != NULL) {
        GIVEN(f_longhigh, 2, PLAIN);
    }
    put("byte\r\n");
    if (frame_of(f_byte, sizeof f_byte) != NULL) {
        GIVEN(f_byte, 2, PLAIN);
    }
    put("two\r\n");
    if (frame_of(f_two, sizeof f_two) != NULL) {
        GIVEN(f_two, 2, PLAIN);
    }
    put("twice\r\n");
    if (frame_of(f_twice, sizeof f_twice) != NULL) {
        GIVEN(f_twice, 2, PLAIN);
    }
    put("far\r\n");
    if (frame_of(f_far, sizeof f_far) != NULL) {
        GIVEN(f_far, 2, PLAIN);
    }
    put("zero\r\n");
    if (frame_of(f_zero, sizeof f_zero) != NULL) {
        GIVEN(f_zero, 2, PLAIN);
    }
    put("kind3\r\n");
    if (frame_of(f_kind3, sizeof f_kind3) != NULL) {
        GIVEN(f_kind3, 2, PLAIN);
    }
    put("be\r\n");
    if (frame_of(f_be, sizeof f_be) != NULL) {
        GIVEN(f_be, 2, PLAIN);
    }
    ExitProcess(42);
}
