#include "wfirst.h"
static void run(void) { void *a = good(3), *b; void *f; pixel(a, "png"); RELEASE(a); CALL2(a, DECODER_FRAME, 0, &f); RELEASE(f); RELEASE(f); RELEASE(f); b = good(4); pixel(b, "plain"); pixel(good(3), "png"); }
