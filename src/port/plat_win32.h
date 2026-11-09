/* Minimal Win32 type/prototype shim for the portable (SDL) build.
 *
 * The functions declared here are implemented in src/port/imports_*.c with their real Win32 names and the
 * stdcall convention, so (a) the IAT table in imports_table.c can point the game's import slots at them and
 * (b) src/game C files that call Win32 by name (GetPrivateProfileIntA, CreateFileA, ...) can link directly.
 * Native 32-bit target only (gcc -m32): HANDLE/pointers are 32 bit like in the exe.
 */
#ifndef PLAT_WIN32_H
#define PLAT_WIN32_H

#include <stdint.h>
#include <stddef.h>

/* force_align_arg_pointer: game C is built with -mpreferred-stack-boundary=2, so an import can be entered with a 4-byte aligned stack,
 * but SDL/libc code assumes 16 (movaps). The attribute realigns on entry. */
#define PSTD  __attribute__((stdcall, force_align_arg_pointer))
#define PCDECL __attribute__((cdecl, force_align_arg_pointer))

typedef int32_t  BOOL, INT, LONG, HFILE;
typedef uint32_t DWORD, UINT, ULONG, HRESULT, WPARAM, LPARAM_U;
typedef int32_t  LPARAM, LRESULT;
typedef uint16_t WORD, ATOM;
typedef uint8_t  BYTE;
typedef void    *HANDLE, *HWND, *HINSTANCE, *HMODULE, *HGLOBAL, *HMENU, *HICON, *HCURSOR, *HACCEL, *HBRUSH, *LPVOID;
typedef const void *LPCVOID;
typedef char    *LPSTR;
typedef const char *LPCSTR;
typedef DWORD   *LPDWORD;
typedef void    *FARPROC_T;
typedef int (PSTD *FARPROC)(void);
typedef LRESULT (PSTD *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef int32_t INT_PTR;
typedef INT_PTR (PSTD *DLGPROC)(HWND, UINT, WPARAM, LPARAM);

#define TRUE 1
#define FALSE 0
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define HFILE_ERROR ((HFILE)-1)
#define MAX_PATH 260

#define GENERIC_READ  0x80000000u
#define GENERIC_WRITE 0x40000000u
#define OPEN_EXISTING 3
#define CREATE_ALWAYS 2
#define OPEN_ALWAYS   4
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_INVALID_HANDLE 6
#define ERROR_NO_MORE_FILES  18
#define ERROR_MOD_NOT_FOUND  126

typedef struct { LONG x, y; } POINT;
typedef struct { LONG left, top, right, bottom; } RECT;
typedef struct { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG;

typedef struct { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
typedef struct {
    DWORD dwFileAttributes; FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
    DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1;
    char cFileName[MAX_PATH]; char cAlternateFileName[14];
} WIN32_FIND_DATAA;

typedef struct {
    UINT style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance;
    HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; LPCSTR lpszMenuName, lpszClassName;
} WNDCLASSA;
typedef struct {
    LPVOID lpCreateParams; HINSTANCE hInstance; HMENU hMenu; HWND hwndParent;
    int cy, cx, y, x; LONG style; LPCSTR lpszName, lpszClass; DWORD dwExStyle;
} CREATESTRUCTA;

#define WM_CREATE 0x0001
#define WM_DESTROY 0x0002
#define WM_SIZE 0x0005
#define WM_ACTIVATE 0x0006
#define WM_SETFOCUS 0x0007
#define WM_KILLFOCUS 0x0008
#define WM_PAINT 0x000f
#define WM_CLOSE 0x0010
#define WM_QUIT 0x0012
#define WM_ACTIVATEAPP 0x001c
#define WM_KEYDOWN 0x0100
#define WM_KEYUP 0x0101
#define WM_COMMAND 0x0111
#define WM_TIMER 0x0113
#define WM_MOUSEMOVE 0x0200
#define WM_LBUTTONDOWN 0x0201
#define WM_LBUTTONUP 0x0202
#define PM_REMOVE 1

#define DSBPLAY_LOOPING 1

/* ---- kernel32 ---- */
HANDLE PSTD FindFirstFileA(LPCSTR, WIN32_FIND_DATAA *);
BOOL   PSTD FindNextFileA(HANDLE, WIN32_FIND_DATAA *);
BOOL   PSTD FindClose(HANDLE);
FARPROC PSTD GetProcAddress(HMODULE, LPCSTR);
HMODULE PSTD LoadLibraryA(LPCSTR);
BOOL   PSTD FreeLibrary(HMODULE);
char  *PSTD lstrcpyA(char *, const char *);
char  *PSTD lstrcatA(char *, const char *);
int    PSTD lstrcmpA(const char *, const char *);
int    PSTD lstrcmpiA(const char *, const char *);
int    PSTD lstrlenA(const char *);
BOOL   PSTD CloseHandle(HANDLE);
BOOL   PSTD ReadFile(HANDLE, LPVOID, DWORD, LPDWORD, void *);
BOOL   PSTD WriteFile(HANDLE, LPCVOID, DWORD, LPDWORD, void *);
DWORD  PSTD GetFileSize(HANDLE, LPDWORD);
HANDLE PSTD CreateFileA(LPCSTR, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
HFILE  PSTD _lopen(LPCSTR, int);
HFILE  PSTD _lclose(HFILE);
HGLOBAL PSTD GlobalAlloc(UINT, DWORD);
HGLOBAL PSTD GlobalFree(HGLOBAL);
LPVOID PSTD GlobalLock(HGLOBAL);
BOOL   PSTD GlobalUnlock(HGLOBAL);
HGLOBAL PSTD GlobalHandle(LPCVOID);
LPVOID PSTD VirtualAlloc(LPVOID, DWORD, DWORD, DWORD);
BOOL   PSTD VirtualFree(LPVOID, DWORD, DWORD);
HANDLE PSTD CreateFileMappingA(HANDLE, void *, DWORD, DWORD, DWORD, LPCSTR);
LPVOID PSTD MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, DWORD);
BOOL   PSTD UnmapViewOfFile(LPCVOID);
BOOL   PSTD DeviceIoControl(HANDLE, DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, void *);
DWORD  PSTD GetLastError(void);
DWORD  PSTD GetPrivateProfileIntA(LPCSTR, LPCSTR, int, LPCSTR);
DWORD  PSTD GetPrivateProfileStringA(LPCSTR, LPCSTR, LPCSTR, LPSTR, DWORD, LPCSTR);
BOOL   PSTD WritePrivateProfileStringA(LPCSTR, LPCSTR, LPCSTR, LPCSTR);
DWORD  PSTD GetModuleFileNameA(HMODULE, LPSTR, DWORD);
DWORD  PSTD GetLogicalDrives(void);
UINT   PSTD GetDriveTypeA(LPCSTR);
/* ---- user32 / winmm ---- */
int    PCDECL wsprintfA(char *, const char *, ...);
DWORD  PSTD timeGetTime(void);
int    PSTD ShowCursor(BOOL);
HWND   PSTD SetFocus(HWND);
void   PSTD PostQuitMessage(int);
BOOL   PSTD PeekMessageA(MSG *, HWND, UINT, UINT, UINT);
/* window API used by port-wnd's WinMain (core_main.c). Every stdcall import MUST be declared: an implicit declaration is cdecl and leaks
 * the callee-popped bytes (found as a 4-byte-per-loop stack creep through TranslateMessage). */
BOOL   PSTD TranslateMessage(const MSG *);
ATOM   PSTD RegisterClassA(const WNDCLASSA *);
HWND   PSTD CreateWindowExA(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
BOOL   PSTD DestroyWindow(HWND);
BOOL   PSTD ShowWindow(HWND, int);
BOOL   PSTD UpdateWindow(HWND);
BOOL   PSTD PostMessageA(HWND, UINT, WPARAM, LPARAM);
LRESULT PSTD DispatchMessageA(const MSG *);
LRESULT PSTD DefWindowProcA(HWND, UINT, WPARAM, LPARAM);
int    PSTD MessageBoxA(HWND, LPCSTR, LPCSTR, UINT);

/* ---- DirectInput / DirectSound entry points (COM objects with C vtables) ---- */
HRESULT PSTD DirectInputCreateA(HINSTANCE, DWORD, void **, void *);
HRESULT PSTD DirectSoundCreate(const void *guid, void **out, void *outer);

/* ---- platform hooks used by the imports (implemented in plat_sdl.c) ---- */
/* Window/event state shared with the game side (see docs/port-platform.md). */
typedef struct PlatInput {
    uint8_t  keys[256];      /* DirectInput keyboard state: DIK_* scancode index, 0x80 = down */
    int32_t  mouse_dx, mouse_dy, mouse_dz;   /* accumulated since the last GetDeviceState(mouse) */
    uint8_t  buttons[4];     /* 0x80 = down: left, right, middle, 4th */
    int32_t  mouse_x, mouse_y; /* absolute position in the 640x480 game viewport (gun aim) */
    int      quit;           /* window close requested */
    int      active;         /* window has focus (WM_ACTIVATEAPP state) */
} PlatInput;
extern PlatInput plat_input;

#endif
