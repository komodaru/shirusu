typedef unsigned long DWORD; typedef void *HANDLE;
#define IMP __declspec(dllimport)
IMP void __stdcall ExitProcess(DWORD);
IMP HANDLE __stdcall GetStdHandle(DWORD);
IMP int __stdcall WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
IMP HANDLE __stdcall GetCurrentProcess(void);
IMP DWORD __stdcall GetModuleFileNameA(HANDLE, char *, DWORD);
IMP int __stdcall EnumProcessModules(HANDLE, HANDLE *, DWORD, DWORD *);
static void put(const char *s, DWORD n) { DWORD w; WriteFile(GetStdHandle((DWORD)-11), s, n, &w, 0); }
static void __stdcall leave(DWORD code) {
    static HANDLE m[400]; DWORD need = 0, i;
    EnumProcessModules(GetCurrentProcess(), m, sizeof m, &need);
    put("MODULES", 7);
    for (i = 1; i < need / 4; i++) {
        char name[300]; DWORD n = GetModuleFileNameA(m[i], name, 300), k = n;
        while (k && name[k - 1] != '\\') k--;
        put(" ", 1); put(name + k, n - k);
    }
    put("\r\n", 2);
    ExitProcess(code);
}
void (__stdcall *const imp_leave)(DWORD) __asm__("__imp__sake_leave@4") = leave;
