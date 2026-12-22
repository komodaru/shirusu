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
typedef struct { DWORD a, b, c, d; } G;
IMP HANDLE __stdcall LoadLibraryA(const char *);
static long __stdcall co_init(void *r) { return 0; }
static void __stdcall co_un(void) {}
static long __stdcall co_make(const G *c, void *o, DWORD x, const G *iid, void **out) {
    void *f = 0; long hr = ((long(__stdcall *)(DWORD, void **))GetProcAddress(LoadLibraryA("windowscodecs.dll"), "WICCreateImagingFactory_Proxy"))(0x237, &f);
    *out = 0; if (hr) return hr;
    hr = ((long(__stdcall *)(void *, const G *, void **))(*(void ***)f)[0])(f, iid, out);
    ((DWORD(__stdcall *)(void *))(*(void ***)f)[2])(f); return hr;
}
static void __stdcall co_free(void *p) { ((void(__stdcall *)(void *))GetProcAddress(GetModuleHandleA("combase.dll"), "CoTaskMemFree"))(p); }
void *const i1 __asm__("__imp__CoInitialize@4") = (void *)co_init;
void *const i2 __asm__("__imp__CoUninitialize@0") = (void *)co_un;
void *const i3 __asm__("__imp__CoCreateInstance@20") = (void *)co_make;
void *const i4 __asm__("__imp__CoTaskMemFree@4") = (void *)co_free;
