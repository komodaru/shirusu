/* 書き込みで開いたファイルの流れ (IWICStream::InitializeFromFilename に GENERIC_WRITE)。 */
#include "wicfile.h"

#define FILE_NAME "wicfw.tmp"
IMPORT BOOL WINAPI SetFileAttributesA(const char *name, DWORD attributes);
static const unsigned short name[] = L"wicfw.tmp";
static const unsigned short nowhere[] = L"nodir\\wicfw.tmp";
static unsigned char back[256];

static void on_disk(const char *label) {
    DWORD got = 0, error = GetLastError();
    HANDLE file = CreateFileA(FILE_NAME, 0x80000000u, 7, NULL, 3, 0, NULL);
    put(label);
    if (file == (HANDLE)-1) {
        line(" open error", GetLastError());
    } else {
        ReadFile(file, back, sizeof back, &got, NULL);
        CloseHandle(file);
        line(" size", got);
        bytes(" bytes", back, got > 96 ? 96 : got);
    }
    SetLastError(error);
}

static void called(const char *label, HRESULT hr) {
    DWORD error = GetLastError();
    put(label);
    put(" ");
    put_hex((DWORD)hr);
    put(" error=");
    put_hex(error);
    put("\r\n");
    SetLastError(MARK);
}

static void make(const char *text, DWORD len) {
    DWORD done;
    HANDLE file = CreateFileA(FILE_NAME, 0x40000000u, 0, NULL, 2, 0, NULL);
    WriteFile(file, text, len, &done, NULL);
    CloseHandle(file);
    SetLastError(MARK);
}

static void *fresh(void) {
    void *stream = NULL;
    CALL1(wic, NEW_STREAM, &stream);
    SetLastError(MARK);
    return stream;
}

static void state(void *stream) {
    DWORD stat[18], at[2] = {0xffffffffu, 0}, error = GetLastError();
    HRESULT hr;
    fill(stat, 0xee, sizeof stat);
    hr = CALL2(stream, STREAM_STAT, stat, 1);
    line("  stat", (DWORD)hr);
    if (hr == 0) {
        line("  type", stat[1]);
        line("  size", stat[2]);
        line("  mode", stat[12]);
        line("  locks", stat[13]);
        line("  mtime", stat[4] | stat[5]);
        line("  atime", stat[8] | stat[9]);
    }
    CALL4(stream, STREAM_SEEK, 0, 0, 1, at);
    line("  at", at[0]);
    SetLastError(error);
    on_disk("  disk");
}

static void sharing(void) {
    static const DWORD tries[][2] = {{0x80000000u, 1}, {0x80000000u, 3}, {0x80000000u, 7}, {0x40000000u, 3}, {0x40000000u, 7}, {0, 0}};
    DWORD i;
    for (i = 0; i < sizeof tries / sizeof *tries; i++) {
        HANDLE file;
        SetLastError(MARK);
        file = CreateFileA(FILE_NAME, tries[i][0], tries[i][1], NULL, 3, 0, NULL);
        put("  other access=");
        put_hex(tries[i][0]);
        put(" share=");
        put_hex(tries[i][1]);
        line(" error", GetLastError());
        if (file != (HANDLE)-1) {
            CloseHandle(file);
        }
    }
    SetLastError(MARK);
}

static void put_some(void *stream, const void *data, DWORD count) {
    DWORD done = FILLED;
    called("  write", CALL3(stream, STREAM_WRITE, data, count, &done));
    line("   done", done);
}

static void get_some(void *stream, DWORD count) {
    DWORD done = FILLED;
    unsigned char got[32];
    fill(got, 0xcc, sizeof got);
    called("  read", CALL3(stream, STREAM_READ, got, count, &done));
    line("   done", done);
    bytes("   got", got, 8);
}

static void to(void *stream, int by, DWORD origin) {
    DWORD at[2] = {FILLED, FILLED};
    called("  seek", CALL4(stream, STREAM_SEEK, by, by < 0 ? -1 : 0, origin, at));
    line("   to", at[0]);
}

static void session(const char *label, DWORD access, int existing) {
    void *stream = fresh(), *part, *clone = NULL;
    put(label);
    put("\r\n");
    DeleteFileA(FILE_NAME);
    if (existing) {
        make("abcdefghij", 10);
    }
    called(" open", CALL2(stream, STREAM_FROM_FILE, name, access));
    state(stream);
    sharing();
    get_some(stream, 4);
    put_some(stream, "ABCD", 4);
    state(stream);
    to(stream, 1, 0);
    put_some(stream, "xy", 2);
    to(stream, 0, 0);
    get_some(stream, 6);
    to(stream, 8, 2);
    state(stream);
    put_some(stream, "Z", 0);
    state(stream);
    put_some(stream, "Z", 1);
    state(stream);
    to(stream, -100, 1);
    called("  setsize", CALL2(stream, STREAM_SET_SIZE, 3, 0));
    state(stream);
    called("  setsize", CALL2(stream, STREAM_SET_SIZE, 20, 0));
    state(stream);
    called("  commit", CALL1(stream, STREAM_COMMIT, 0));
    called("  revert", CALL0(stream, STREAM_REVERT));
    called("  clone", CALL1(stream, STREAM_CLONE, &clone));
    part = fresh();
    called("  region", CALL5(part, STREAM_FROM_REGION, stream, 2, 0, 5, 0));
    to(part, 0, 0);
    put_some(part, "123456789", 9);
    state(stream);
    RELEASE(part);
    RELEASE(stream);
    on_disk(" closed");
}

static void failures(void) {
    static const DWORD shares[][2] = {{0x80000000u, 1}, {0x80000000u, 3}, {0x80000000u, 7}, {0x40000000u, 7}};
    void *stream, *other;
    DWORD i;
    stream = fresh();
    called("nowhere", CALL2(stream, STREAM_FROM_FILE, nowhere, 0x40000000u));
    called("null", CALL2(stream, STREAM_FROM_FILE, NULL, 0x40000000u));
    called("after failures", CALL2(stream, STREAM_FROM_FILE, name, 0x40000000u));
    called("twice", CALL2(stream, STREAM_FROM_FILE, name, 0x40000000u));
    other = fresh();
    called("second writer", CALL2(other, STREAM_FROM_FILE, name, 0x40000000u));
    called("reader beside writer", CALL2(other, STREAM_FROM_FILE, name, 0x80000000u));
    RELEASE(other);
    RELEASE(stream);
    for (i = 0; i < sizeof shares / sizeof *shares; i++) {
        HANDLE file;
        make("abcdefghij", 10);
        file = CreateFileA(FILE_NAME, shares[i][0], shares[i][1], NULL, 3, 0, NULL);
        stream = fresh();
        line("held access", shares[i][0]);
        line("held share", shares[i][1]);
        called(" open", CALL2(stream, STREAM_FROM_FILE, name, 0x40000000u));
        RELEASE(stream);
        CloseHandle(file);
        on_disk(" after");
    }
    make("abcdefghij", 10);
    SetFileAttributesA(FILE_NAME, 1);
    stream = fresh();
    called("readonly", CALL2(stream, STREAM_FROM_FILE, name, 0x40000000u));
    RELEASE(stream);
    SetFileAttributesA(FILE_NAME, 0x80);
    stream = fresh();
    called("directory", CALL2(stream, STREAM_FROM_FILE, L".", 0x40000000u));
    RELEASE(stream);
}

void entry(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    session("write new", 0x40000000u, 0);
    session("write existing", 0x40000000u, 1);
    session("both new", 0xc0000000u, 0);
    session("both existing", 0xc0000000u, 1);
    session("generic all", 0x10000000u, 1);
    session("file write data", 2, 1);
    failures();
    DeleteFileA(FILE_NAME);
    ExitProcess(42);
}
