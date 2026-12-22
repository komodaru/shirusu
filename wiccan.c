/*
 * CanConvert が残す最後のエラーと、その後の「プロセスで初めて」の最後のエラーの測定。初めに CMYK でない形式、次に CMYK を二度ずつ尋ねる。
 * 手順は wicloaded.h。
 */
#include "wicloaded.h"

static void can(const char *name, DWORD from, DWORD to) {
    void *converter = NULL;
    BOOL answer = 2;
    CALL1(wic, NEW_CONVERTER, &converter);
    SetLastError(MARK);
    show(name, CALL3(converter, CAN_CONVERT, &formats[from].guid, &formats[to].guid, &answer));
    line("  can", (DWORD)answer);
    RELEASE(converter);
    SetLastError(MARK);
}

void entry(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    can("bgra", F_BGR24, F_BGRA);
    can("bgra", F_BGR24, F_BGRA);
    can("cmyk", F_BGR24, F_CMYK);
    can("cmyk", F_BGR24, F_CMYK);
    loaded();
    opened(3);
    opened(2);
    noted("/iTXt/xmp");
    noted("none");
    ink();
    loaded();
    put("wiccan: end\r\n");
    ExitProcess(42);
}
