#define entry guest_entry
/* PNG・JPEG・GIF のうち jpeg から始める、メタデータの読み手の一歩ごとの測定 (wicstep.h)。 */
#include "wicstep.h"

void entry(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    stepped(1, sizeof files / sizeof *files + 1);
}
#undef entry
void hook_start(void (*)(int, const char *));
static void module_told(int reason, const char *name) { put(reason == 1 ? "\n@LOAD " : "\n@FREE "); put(name); put("\n"); }
void entry(void) { hook_start(module_told); guest_entry(); }
