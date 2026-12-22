#include "wfirst.h"
static void *hold(DWORD n) { void *d = good(n), *f = NULL; unsigned char p[64]; WICRECT r = {0, 0, 1, 1}; CALL2(d, DECODER_FRAME, 0, &f); SetLastError(MARK); show(" copy", CALL4(f, COPY_PIXELS, &r, 16, 64, p)); SetLastError(MARK); RELEASE(d); return f; }
static void run(void) { void *a, *b, *c; DWORD i;
 for (i = 0; i < 3; i++) { a = hold(3); line("left", RELEASE(a)); }
 for (i = 0; i < 2; i++) { a = hold(4); line("left", RELEASE(a)); }
 put("two\r\n"); a = hold(3); b = hold(3); RELEASE(b); c = hold(3); RELEASE(c); c = hold(4); b = hold(4); RELEASE(a); RELEASE(b); RELEASE(c);
 put("three\r\n"); a = hold(3); b = hold(3); c = hold(3); RELEASE(a); RELEASE(b); RELEASE(c); a = hold(3); b = hold(4); c = hold(3); }
