typedef unsigned long DWORD; typedef void *HANDLE; typedef unsigned short W;
#define IMP __declspec(dllimport)
IMP HANDLE __stdcall GetModuleHandleA(const char *);
IMP void *__stdcall GetProcAddress(HANDLE, const char *);
IMP DWORD __stdcall GetLastError(void);
IMP void __stdcall SetLastError(DWORD);
typedef struct { unsigned short length, max; W *text; } U;
typedef struct { DWORD flags; const U *full, *base; void *at; DWORD size; } N;
typedef void (*TOLD)(int, const char *);
static TOLD told;
static void __stdcall note(DWORD reason, const N *data, void *context) {
    char name[80]; DWORD i, e = GetLastError();
    for (i = 0; i < data->base->length / 2u && i < 79; i++) name[i] = (char)data->base->text[i];
    name[i] = 0; told((int)reason, name); SetLastError(e);
}
void hook_start(TOLD f) {
    static void *cookie;
    told = f;
    ((long(__stdcall *)(DWORD, void *, void *, void **))GetProcAddress(GetModuleHandleA("ntdll.dll"), "LdrRegisterDllNotification"))(0, (void *)note, 0, &cookie);
}
