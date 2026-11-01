/* PG_STG*.DLL playfield data DLLs: discovery and the playfield list (see PgStgInfo in sys.h). */
#include "sys.h"

#define PG_INFO ((PgStgInfo *)(uintptr_t)VA_g_pgStgInfo)
#define PG_LIST ((PgStgInfo **)(uintptr_t)VA_g_pgStgList)
#define PG_MODULES ((HMODULE *)(uintptr_t)VA_g_pgStgModules)
#define PG_LIST_COUNT MEM(uint32_t, 0x4d4688)

typedef void (__cdecl *GetPGDLLInfoFn)(PgStgInfo *);

/* Load one PG_STG DLL and let it fill the next record.  Returns 1 if added, 0 otherwise. */
int __cdecl re_PgStg_LoadDll(const char *dllName)
{
    SYS_COV();
    HMODULE m = LoadLibraryA(dllName);
    if (m == NULL) return 0;
    GetPGDLLInfoFn info = (GetPGDLLInfoFn)(uintptr_t)GetProcAddress(m, "GetPGDLLInfo");
    if (info == NULL) {
        FreeLibrary(m);
        return 0;
    }
    info(&PG_INFO[g_pgStgCount]);
    PG_MODULES[g_pgStgCount] = m;
    return 1;
}

/* Enumerate PG_STG*.DLL in the current directory.  Returns true if none could be loaded. */
int __cdecl re_PgStg_LoadAll(void)
{
    WIN32_FIND_DATAA fd;
    SYS_COV();
    g_pgStgCount = 0;
    HANDLE h = FindFirstFileA("PG_STG*.DLL", &fd);
    if (h == INVALID_HANDLE_VALUE) return 1;
    g_pgStgCount += PgStg_LoadDll(fd.cFileName);
    while (FindNextFileA(h, &fd)) g_pgStgCount += PgStg_LoadDll(fd.cFileName);
    FindClose(h);
    return g_pgStgCount == 0;
}

void __cdecl re_PgStg_FreeAll(void)
{
    SYS_COV();
    for (uint32_t i = 0; i < g_pgStgCount; ) {
        HMODULE m = PG_MODULES[i++];
        FreeLibrary(m);
    }
}

/* Build g_pgStgList (the playfields selectable in the menu).  Standalone: all of them.  Netplay:
 * only those both machines have: the host asks the peer about each id (Net_PgNext / Net_PgFound /
 * Net_PgMiss), the client answers for every record it has (Net_PgHave); ids 0x7fffffff / -1 end it. */
void __cdecl re_PgStg_BuildList(void)
{
    SYS_COV();
    if (g_netMode == 0) {
        for (uint32_t i = 0; i < g_pgStgCount; i++) PG_LIST[i] = &PG_INFO[i];
        PG_LIST_COUNT = g_pgStgCount;
        return;
    }
    PG_LIST_COUNT = 0;
    if (g_netIsClient != 0) {
        for (uint32_t i = 0; i < g_pgStgCount; i++) {
            int have = CALL(int, __cdecl, 0x42cf50, (uint32_t))(PG_INFO[i].id);
            if (have == 1) PG_LIST[PG_LIST_COUNT++] = &PG_INFO[i];
        }
        CALL(int, __cdecl, 0x42cf50, (uint32_t))(0x7fffffff);
        return;
    }
    for (;;) {
        int id = CALL(int, __cdecl, 0x42d020, (void))();
        if (id == -1 || id == 0x7fffffff) {
            CALL(void, __cdecl, 0x42cef0, (void))();
            return;
        }
        uint32_t i;
        for (i = 0; i < g_pgStgCount; i++) {
            if (PG_INFO[i].id == (uint32_t)id) {
                CALL(void, __cdecl, 0x42cef0, (void))();
                PG_LIST_COUNT++;
                PG_LIST[PG_LIST_COUNT - 1] = &PG_INFO[i];
                break;
            }
        }
        if (i == g_pgStgCount) CALL(void, __cdecl, 0x42cf20, (void))();
    }
}
