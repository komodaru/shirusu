typedef unsigned long DWORD;
__declspec(dllimport) void *__stdcall GetProcessHeap(void);
__declspec(dllimport) void *__stdcall HeapAlloc(void *, DWORD, unsigned long);
__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned);
void entry(void) {
    volatile unsigned char *p = HeapAlloc(GetProcessHeap(), 0, 152);
    int i;
    for (i = 152; i < 157; i++) {
        p[i] = 1;
    }
    ExitProcess(42);
}
