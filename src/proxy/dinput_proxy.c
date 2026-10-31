/* dinput.dll proxy: the injection vehicle for vc2re.dll.
 *
 * PPJ2DD.EXE imports exactly one function from DINPUT.DLL (DirectInputCreateA). Placed next to the
 * EXE (and, under Wine, enabled with WINEDLLOVERRIDES=dinput=n,b), this proxy is loaded by the
 * Windows loader while it resolves the EXE's imports. It has a static import on vc2re.dll, so
 * vc2re.dll's DllMain runs during process initialisation: before the CRT entry point and WinMain.
 * DirectInputCreateA is forwarded to the system dinput.dll, loaded by full path.
 */
#include <windows.h>

__declspec(dllimport) int vc2re_version(void);

typedef HRESULT (WINAPI *PFN_DirectInputCreate)(HINSTANCE, DWORD, void **, void *);
static HMODULE g_real;

static FARPROC real_proc(const char *name)
{
    if (!g_real) {
        char path[MAX_PATH];
        UINT n = GetSystemDirectoryA(path, MAX_PATH - 16);
        lstrcpyA(path + n, "\\dinput.dll");
        g_real = LoadLibraryA(path);
        if (!g_real) {
            MessageBoxA(NULL, path, "vc2re dinput proxy: cannot load the system dinput.dll", MB_OK);
            ExitProcess(2);
        }
    }
    return GetProcAddress(g_real, name);
}

HRESULT WINAPI DirectInputCreateA(HINSTANCE inst, DWORD ver, void **out, void *outer)
{
    return ((PFN_DirectInputCreate)real_proc("DirectInputCreateA"))(inst, ver, out, outer);
}

HRESULT WINAPI DirectInputCreateW(HINSTANCE inst, DWORD ver, void **out, void *outer)
{
    return ((PFN_DirectInputCreate)real_proc("DirectInputCreateW"))(inst, ver, out, outer);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)inst; (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) vc2re_version();  /* load-time dependency on vc2re.dll */
    return TRUE;
}
