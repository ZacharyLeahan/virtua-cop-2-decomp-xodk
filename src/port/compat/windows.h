/* VC2_PORT: minimal <windows.h> stand-in for the Linux i386 build (types, constants, the handful of Win32 calls
 * src/game uses; implemented over libc in src/port/core_win32.c). Not a general Win32 emulation. */
#ifndef VC2_PORT_WINDOWS_H
#define VC2_PORT_WINDOWS_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#ifdef VC2_WASM
void port_naked_todo(const char *name);   /* core_wasm.c: a naked-asm function without a portable C body yet (logs once, returns 0) */
#endif

#ifdef VC2_WASM
#define __cdecl    /* wasm has one calling convention; the x86 attributes crash clang on indirect calls */
#define __stdcall
#else
#define __cdecl    __attribute__((cdecl))
#define __stdcall  __attribute__((stdcall))
#endif
#define WINAPI     __stdcall
#define CALLBACK   __stdcall
#define APIENTRY   __stdcall
#define __declspec(x)
#define MAX_PATH 260
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif

typedef int BOOL; typedef unsigned char BYTE; typedef uint16_t WORD; typedef uint32_t DWORD; typedef int32_t LONG;
typedef unsigned int UINT; typedef int32_t HRESULT; typedef void *HANDLE, *HWND, *HINSTANCE, *HMODULE, *HGLOBAL, *HDC, *LPVOID;
typedef const void *LPCVOID; typedef const char *LPCSTR; typedef char *LPSTR; typedef DWORD *LPDWORD; typedef uint32_t WPARAM; typedef int32_t LPARAM, LRESULT;
typedef int (WINAPI *FARPROC)(void);
typedef struct _OVERLAPPED OVERLAPPED;
typedef struct _WIN32_FIND_DATAA WIN32_FIND_DATAA_;
typedef struct { DWORD nLength; void *lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES;
typedef struct { DWORD LowPart; LONG HighPart; } LARGE_INTEGER_;

#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1
#define OPEN_EXISTING 3
#define CREATE_ALWAYS 2
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_MAP_READ 4
#define PAGE_READONLY 2
#define PAGE_READWRITE 4
#define PAGE_EXECUTE_READWRITE 0x40
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define SW_HIDE 0
#define WM_COMMAND 0x111
#define WM_INITDIALOG 0x110
#define WM_NOTIFY 0x4e
#define WM_SYSCOMMAND 0x112
#define WM_COPYGLOBALDATA 0x49
#define MB_OK 0
#define MF_CHECKED 8
#define MF_UNCHECKED 0
#define MCI_OPEN 0x803
#define MCI_PLAY 0x806
#define MCI_PAUSE 0x809
#define MCI_STATUS 0x814
#define MCI_SET 0x80d
#define MCI_FROM 4
#define MCI_TO 8
#define MCI_OPEN_TYPE 0x2000
#define MCI_STATUS_ITEM 0x100
#define MCI_STATUS_MODE 4
typedef uintptr_t SIZE_T, DWORD_PTR, UINT_PTR; typedef intptr_t INT_PTR;
#define HFILE_ERROR ((HFILE)-1)
typedef int HFILE; typedef void *HMENU; typedef INT_PTR (CALLBACK *DLGPROC)(HWND, UINT, WPARAM, LPARAM); typedef void (CALLBACK *TIMERPROC)(HWND, UINT, UINT_PTR, DWORD);
typedef SECURITY_ATTRIBUTES *LPSECURITY_ATTRIBUTES;
typedef struct { DWORD_PTR dwCallback; UINT wDeviceID; LPCSTR lpstrDeviceType, lpstrElementName, lpstrAlias; } MCI_OPEN_PARMSA;
typedef struct { DWORD_PTR dwCallback, dwFrom, dwTo; } MCI_PLAY_PARMS;
typedef struct { DWORD_PTR dwCallback, dwReturn, dwItem, dwTrack; } MCI_STATUS_PARMS;
typedef struct { DWORD_PTR dwCallback, dwTimeFormat, dwAudio; } MCI_SET_PARMS;
DWORD WINAPI mciSendCommandA(UINT, UINT, DWORD_PTR, DWORD_PTR);

typedef struct {
    DWORD dwFileAttributes; DWORD ftCreationTime[2], ftLastAccessTime[2], ftLastWriteTime[2];
    DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1; char cFileName[MAX_PATH]; char cAlternateFileName[14];
} WIN32_FIND_DATAA, *LPWIN32_FIND_DATAA;

HANDLE WINAPI CreateFileA(LPCSTR, DWORD, DWORD, SECURITY_ATTRIBUTES *, DWORD, DWORD, HANDLE);
BOOL WINAPI ReadFile(HANDLE, LPVOID, DWORD, LPDWORD, OVERLAPPED *);
BOOL WINAPI WriteFile(HANDLE, LPCVOID, DWORD, LPDWORD, OVERLAPPED *);
BOOL WINAPI CloseHandle(HANDLE);
DWORD WINAPI GetFileSize(HANDLE, LPDWORD);
HANDLE WINAPI CreateFileMappingA(HANDLE, SECURITY_ATTRIBUTES *, DWORD, DWORD, DWORD, LPCSTR);
HANDLE WINAPI FindFirstFileA(LPCSTR, WIN32_FIND_DATAA *);
BOOL WINAPI FindNextFileA(HANDLE, WIN32_FIND_DATAA *);
BOOL WINAPI FindClose(HANDLE);
LPVOID WINAPI VirtualAlloc(LPVOID, size_t, DWORD, DWORD);
BOOL WINAPI VirtualProtect(LPVOID, size_t, DWORD, DWORD *);
HGLOBAL WINAPI GlobalHandle(LPCVOID);
BOOL WINAPI GlobalUnlock(HGLOBAL);
HGLOBAL WINAPI GlobalFree(HGLOBAL);
DWORD WINAPI GetPrivateProfileIntA(LPCSTR, LPCSTR, int, LPCSTR);
DWORD WINAPI GetPrivateProfileStringA(LPCSTR, LPCSTR, LPCSTR, LPSTR, DWORD, LPCSTR);
DWORD WINAPI GetLastError(void);
int WINAPI ShowCursor(BOOL);
HWND WINAPI SetFocus(HWND);
void WINAPI PostQuitMessage(int);
int WINAPI MessageBoxA(HWND, LPCSTR, LPCSTR, UINT);
HMODULE WINAPI LoadLibraryA(LPCSTR);
FARPROC WINAPI GetProcAddress(HMODULE, LPCSTR);
HWND WINAPI GetDlgItem(HWND, int);
LPVOID WINAPI MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, size_t);
BOOL WINAPI UnmapViewOfFile(LPCVOID);
HFILE WINAPI _lopen(LPCSTR, int);
HFILE WINAPI _lclose(HFILE);
DWORD WINAPI GetLogicalDrives(void);
UINT WINAPI GetDriveTypeA(LPCSTR);
HGLOBAL WINAPI GlobalAlloc(UINT, SIZE_T);
LPVOID WINAPI GlobalLock(HGLOBAL);
HGLOBAL WINAPI LocalAlloc(UINT, SIZE_T);
HGLOBAL WINAPI LocalFree(HGLOBAL);
BOOL WINAPI VirtualFree(LPVOID, size_t, DWORD);
LPSTR WINAPI lstrcpyA(LPSTR, LPCSTR);
LPSTR WINAPI lstrcatA(LPSTR, LPCSTR);
int WINAPI lstrlenA(LPCSTR);
int WINAPI lstrcmpA(LPCSTR, LPCSTR);
int WINAPI lstrcmpiA(LPCSTR, LPCSTR);
int __cdecl wsprintfA(char *, const char *, ...);
BOOL WINAPI WritePrivateProfileStringA(LPCSTR, LPCSTR, LPCSTR, LPCSTR);
HANDLE WINAPI CreateMutexA(SECURITY_ATTRIBUTES *, BOOL, LPCSTR);
DWORD WINAPI WaitForSingleObject(HANDLE, DWORD);
BOOL WINAPI ReleaseMutex(HANDLE);
DWORD WINAPI GetModuleFileNameA(HMODULE, LPSTR, DWORD);
HMODULE WINAPI GetModuleHandleA(LPCSTR);
DWORD WINAPI timeGetTime(void);
DWORD WINAPI GetTickCount(void);
BOOL WINAPI FreeLibrary(HMODULE);
#define GetPrivateProfileInt GetPrivateProfileIntA
#endif
