#ifndef SOKOBAN_WIN32_ABI_H
#define SOKOBAN_WIN32_ABI_H
typedef unsigned int DWORD;
typedef int BOOL;
typedef void *HANDLE;
#define NULL ((void *)0)
#define IMPORT __declspec(dllimport)
#define STD_OUTPUT_HANDLE ((DWORD)-11)
IMPORT HANDLE __stdcall GetStdHandle(DWORD id);
IMPORT BOOL __stdcall WriteFile(HANDLE file, const void *buffer, DWORD len, DWORD *written, void *overlapped);
IMPORT void __stdcall ExitProcess(DWORD code);
#endif
