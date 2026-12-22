/*
 * WIC に登録された部品の表 (IWICImagingFactory::CreateComponentEnumerator) の、部品の種類と CLSID の測定。CreateComponentInfo が答える
 * GUID を決めるために使う。
 */
#include "wicfile.h"

#define NEW_ENUMERATOR 23

void entry(void) {
    static const GUID IID_INFO = {0x23bc3f0a, 0x698b, 0x4357, {0x88, 0x6b, 0xf2, 0x4d, 0x50, 0x67, 0x13, 0x34}};
    DWORD bit, option;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    wic = factory();
    for (bit = 0; bit < 8; bit++) {
        for (option = 0; option < 2; option++) {
            void *names = NULL, *one = NULL;
            line("types", 1u << bit);
            line("  options", option == 0 ? 0 : 0x80000000u);
            if (show("  enumerator", CALL3(wic, NEW_ENUMERATOR, 1u << bit, option == 0 ? 0 : 0x80000000u, &names)) != 0) {
                continue;
            }
            while (CALL3(names, 3, 1, &one, NULL) == 0) {
                void *info = NULL, *again = NULL;
                GUID guid;
                QUERY(one, &IID_INFO, &info);
                CALL1(info, 4, &guid);
                bytes("  clsid", &guid, 16);
                line("    info", CALL2(wic, NEW_COMPONENT_INFO, &guid, &again));
                line("    same", again == info);
                if (again != NULL) {
                    RELEASE(again);
                }
                RELEASE(info);
                RELEASE(one);
                one = NULL;
            }
            RELEASE(names);
        }
    }
    RELEASE(wic);
    ExitProcess(42);
}
