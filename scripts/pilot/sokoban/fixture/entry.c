#define TERMINAL_IMPLEMENTATION
#include "lib/base.h"
int sokoban_main(void);
#ifdef _WIN32
/* The pinned maps use four non-negative decimal fields on each header.
   Leave the newline for the original map parser's skip_line/fgets call. */
int read_board_header(FILE *f, const char *fmt, int *a, int *b, int *c, int *d) {
    (void)fmt;
    int *out[4] = {a,b,c,d};
    int n = 0;
    while (n < 4) {
        int ch = fgetc(f), value = 0;
        while (ch == ' ' || ch == '\r' || ch == '\n' || ch == '\t') ch = fgetc(f);
        if (ch < '0' || ch > '9') return n;
        do {
            value = value * 10 + ch - '0';
            ch = fgetc(f);
        } while (ch >= '0' && ch <= '9');
        if (ch != EOF) ungetc(ch, f);
        *out[n++] = value;
    }
    return n;
}

/* Render the existing terminal transcript without invoking general-purpose
   msvcrt printf for each map cell. Flush before each scripted input. */
static unsigned char buffer[4096];
static unsigned int used;
static HANDLE display;
static void flush_render(void) {
    if (!used) return;
    DWORD wrote = 0;
    if (!WriteFile(display, buffer, used, &wrote, NULL) || wrote != used) ExitProcess(92);
    used = 0;
}
static void octet(char c) {
    if (used == sizeof(buffer)) flush_render();
    buffer[used++] = (unsigned char)c;
}
static void append_char(char c) {
    if (c == '\n') octet('\r');
    octet(c);
}
static void append_int(int v) {
    char digits[12];
    unsigned int u = (unsigned int)v;
    unsigned int n = 0;
    if (v < 0) { append_char('-'); u = 0u - u; }
    do { digits[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (n) append_char(digits[--n]);
}
int bench_printf(const char *fmt, ...) {
    __builtin_va_list args;
    __builtin_va_start(args, fmt);
    for (; *fmt; fmt++) {
        if (*fmt != '%') append_char(*fmt);
        else if (*++fmt == 's') {
            const char *s = __builtin_va_arg(args, const char *);
            while (*s) append_char(*s++);
        } else if (*fmt == 'd') append_int(__builtin_va_arg(args, int));
        else if (*fmt == 'c') append_char((char)__builtin_va_arg(args, int));
        else ExitProcess(93);
    }
    __builtin_va_end(args);
    return 0; /* Existing callers do not consume the printf return value. */
}
int bench_getchar(void) {
    flush_render();
    return getchar();
}
void entry(void) {
    display = GetStdHandle(STD_OUTPUT_HANDLE);

    if (!freopen("moves.txt","rb",stdin)) ExitProcess(90);
    const int result = sokoban_main();
    flush_render();
    ExitProcess(result);
}
#else
int main(void) {
    if (!freopen("moves.txt","rb",stdin)) return 90;
    return sokoban_main();
}
#endif
