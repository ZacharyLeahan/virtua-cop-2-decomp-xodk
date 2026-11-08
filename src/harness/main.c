/* vc2re.dll entry: reads the config and installs everything from DllMain, i.e. after the loader has
 * resolved PPJ2DD.EXE's imports but before the EXE's CRT entry point runs. */
#include "vc2re.h"
#include "../generated/symbols.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Vc2Config g_re;
void re_wmcmd_init(void);   /* wmcmd.c: window-message injection (replay only) */
void re_wmcmd_tick(void);
uint32_t g_reTick;

static HANDLE g_logFile = INVALID_HANDLE_VALUE;
static char g_iniPath[MAX_PATH];

void re_log(const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    int n = snprintf(buf, sizeof buf, "[vc2re t=%u] ", g_reTick);
    va_start(ap, fmt);
    n += vsnprintf(buf + n, sizeof buf - n - 2, fmt, ap);
    va_end(ap);
    if (n > (int)sizeof buf - 2) n = sizeof buf - 2;
    buf[n++] = '\n';
    DWORD w;
    if (g_logFile != INVALID_HANDLE_VALUE) WriteFile(g_logFile, buf, n, &w, NULL);
    OutputDebugStringA(buf);
}

void re_fatal(const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    re_log("FATAL: %s", buf);
    re_exit(3);
}

void re_exit(int code)
{
    re_input_close();
    re_hash_close();
    re_draw_close();
    re_cov_flush();
    if (g_re.det_heap) re_arena_stats();
    re_log("exit(%d) after %u ticks", code, g_reTick);
    if (g_logFile != INVALID_HANDLE_VALUE) CloseHandle(g_logFile);
    /* TerminateProcess skips DLL detach and the game's own shutdown (ini save etc.), which keeps
     * runs side-effect free and avoids hangs in Wine's ddraw teardown. */
    TerminateProcess(GetCurrentProcess(), code);
}

/* ---- config ---- */
static void cfg_str(const char *key, const char *def, char *out, DWORD n)
{
    char env[64];
    snprintf(env, sizeof env, "VC2RE_%s", key);
    if (GetEnvironmentVariableA(env, out, n) > 0) return;
    GetPrivateProfileStringA("vc2re", key, def, out, n, g_iniPath);
}

static uint32_t cfg_int(const char *key, uint32_t def)
{
    char b[64], d[32];
    snprintf(d, sizeof d, "%u", def);
    cfg_str(key, d, b, sizeof b);
    return (uint32_t)strtoul(b, NULL, 0);
}

static void load_config(void)
{
    char exe[MAX_PATH], *p, b[64];
    GetModuleFileNameA(NULL, exe, sizeof exe);
    p = strrchr(exe, '\\');
    if (p) p[1] = 0;
    snprintf(g_iniPath, sizeof g_iniPath, "%svc2re.ini", exe);

    cfg_str("MODE", "off", b, sizeof b);
    g_re.mode = !_stricmp(b, "record") ? MODE_RECORD : !_stricmp(b, "replay") ? MODE_REPLAY : MODE_OFF;
    int on = g_re.mode != MODE_OFF;
    g_re.fixed_step = cfg_int("FIXEDSTEP", on);
    g_re.realtime = cfg_int("REALTIME", g_re.mode == MODE_RECORD);
    g_re.det_heap = cfg_int("DETHEAP", on);
    g_re.hash = cfg_int("HASH", on);
    g_re.draw_hash = cfg_int("DRAWHASH", 0);
    g_re.draw_dump = cfg_int("DRAWDUMP", 0);
    g_re.max_ticks = cfg_int("MAXTICKS", 0);
    g_re.dump_tick = cfg_int("DUMPTICK", 0);
    cfg_str("COVERAGE", "", g_re.coverage, sizeof g_re.coverage);
    if (!strcmp(g_re.coverage, "1")) strcpy(g_re.coverage, "covlist.txt");
    cfg_str("HOOKS", "none", g_re.hooks, sizeof g_re.hooks);
    if (g_re.hooks[0] == '@') {
        /* HOOKS=@name: read the list from <exe dir>\name (newlines act as commas). Keeps vc2re.ini identical
         * between runs with different hook sets: a long HOOKS= line changes Wine's heap layout, which shifts
         * where LoadLibrary maps the PG_STG DLLs and the CRT heap, and that is visible in the state hash. */
        static char buf[sizeof g_re.hooks];
        char path[MAX_PATH];
        DWORD got = 0;
        snprintf(path, sizeof path, "%s%s", exe, g_re.hooks + 1);
        HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE || !ReadFile(h, buf, sizeof buf - 1, &got, NULL)) got = 0;
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        buf[got] = 0;
        for (char *q = buf; *q; q++) if (*q == '\r' || *q == '\n') *q = ',';
        memcpy(g_re.hooks, buf, got + 1);
    }
    cfg_str("POKES", "", g_re.pokes, sizeof g_re.pokes);
    cfg_str("OUT", exe, g_re.out_dir, sizeof g_re.out_dir);
    char def[MAX_PATH];
    snprintf(def, sizeof def, "%s\\input.vc2i", g_re.out_dir);
    cfg_str("INPUT", def, g_re.input, sizeof g_re.input);
    snprintf(def, sizeof def, "%svc2re_exclude.txt", exe);
    cfg_str("EXCLUDE", def, g_re.exclude, sizeof g_re.exclude);
}

/* Log crashes with the tick and exit, instead of hanging in winedbg / the Windows error dialog. */
static LONG WINAPI crash_filter(EXCEPTION_POINTERS *ep)
{
    EXCEPTION_RECORD *r = ep->ExceptionRecord;
    re_log("CRASH: exception %08lx at %p during tick %u (access %lx addr %08lx)", r->ExceptionCode,
           r->ExceptionAddress, g_reTick, r->NumberParameters > 0 ? r->ExceptionInformation[0] : 0,
           r->NumberParameters > 1 ? r->ExceptionInformation[1] : 0);
    re_exit(4);
    return EXCEPTION_EXECUTE_HANDLER;
}

static void init(void)
{
    load_config();
    CreateDirectoryA(g_re.out_dir, NULL);
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s\\vc2re.log", g_re.out_dir);
    g_logFile = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    re_log("vc2re loaded: mode=%d fixed_step=%d realtime=%d det_heap=%d hash=%d draw_hash=%d max_ticks=%u dump_tick=%u hooks=%s",
           g_re.mode, g_re.fixed_step, g_re.realtime, g_re.det_heap, g_re.hash, g_re.draw_hash, g_re.max_ticks,
           g_re.dump_tick, g_re.hooks);

    /* sanity: is this the EXE we were built for? (.text size + entry point) */
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)((uint8_t *)dos + dos->e_lfanew);
    if ((uintptr_t)dos != 0x400000 || nt->OptionalHeader.AddressOfEntryPoint != 0x48ae0) {
        re_log("not PPJ2DD.EXE (base %p entry %lx): harness disabled", dos,
               nt->OptionalHeader.AddressOfEntryPoint);
        return;
    }
    if (g_re.mode != MODE_OFF) SetUnhandledExceptionFilter(crash_filter);
    if (g_re.det_heap) re_arena_init();
    if (g_re.fixed_step) re_clock_init();
    if (g_re.mode != MODE_OFF) re_input_init();
    re_wmcmd_init();
    re_poke_init();
    if (g_re.hash) re_hash_init();
    if (g_re.draw_hash) re_draw_init();
    else if (g_re.hash) {
        /* DRAWHASH opens draw.bin here. Win32 handle values are stored in the EXE's .data (e.g. 0x459638 and the
         * asset file handles) and the Wine server hands them out sequentially, so open one dummy handle to keep
         * the state hash comparable with and without DRAWHASH. */
        CreateFileA("NUL", GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    }
    re_hooks_install_internal();
    re_hooks_install();
    if (g_re.coverage[0]) re_cov_init(g_re.coverage);   /* after the hooks; use HOOKS=none */
}

void re_on_tick_end(void)
{
    g_reTick++;
    if (g_re.mode == MODE_REPLAY && re_input_exhausted()) {
        /* the last tick consumed input past the end of the recording: it is not comparable */
        g_reTick--;
        re_log("input exhausted");
        re_exit(0);
    }
    if (g_re.hash) re_hash_tick();
    if (g_re.draw_hash) re_draw_tick();
    re_cov_tick();
    re_wmcmd_tick();   /* replay-only; no wmcmd.txt = no-op */
    {   /* live mode timeline in vc2re.log (handy while recording) */
        static int lastMode = -1;
        if (g_gameMode != lastMode) { lastMode = g_gameMode; re_log("game mode %#x at tick %u", g_gameMode, g_reTick); }
    }
    if (g_re.max_ticks && g_reTick >= g_re.max_ticks) re_exit(0);
}

/* exported so the dinput.dll proxy has a load-time dependency on us */
__declspec(dllexport) int vc2re_version(void) { return 1; }

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        init();
    }
    return TRUE;
}
