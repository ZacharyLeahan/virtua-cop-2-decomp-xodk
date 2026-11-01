/* Central BIN file loader and the {name, dest} table loaders (MOT / P_ / CAMMOV / SCENE).
 * The Win32 file API calls stay calls to the same imports; everything else is plain C. */
#include "sys.h"

/* Path resolution (File_OpenBin 0x426b90): "..\BIN\<name>" relative to PROJECT\, then
 * "<cdroot>BIN\<name>" where g_cdRoot is "X:\vcop2\" (filled in by Cd_FindDrive).
 * Returns the open handle, or NULL after a "not found" message box naming the CD path. */
void *__cdecl re_File_OpenBin(const char *name)
{
    char path[256];
    SYS_COV();
    wsprintfA(path, "%s%s", "..\\BIN\\", name);
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        wsprintfA(path, "%sBIN\\%s", (const char *)(uintptr_t)VA_g_cdRoot, name);
        h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE) {
            h = NULL;
            MessageBoxA(MEM(HWND, VA_g_hWnd), path, "not found", 0);
        }
    }
    return h;
}

/* Read the whole file into every buffer of the request list (Saturn GFS_Fread leftover), then
 * close the handle.  Returns 0, or -1 if any ReadFile failed. */
int __cdecl re_File_ReadRequests(void *hFile, GfsReq *req)
{
    int result = 0;
    SYS_COV();
    if (req->head != 2) {
        GfsReqEntry *e = req->e;
        for (;; e++) {
            if (e->dest != NULL && e->count != 0) {
                DWORD got;
                DWORD size = GetFileSize(hFile, NULL);
                if (!ReadFile(hFile, e->dest, size, &got, NULL)) {
                    result = -1;
                    GetLastError();
                }
            }
            if (e->endFlag == 2) break;
        }
    }
    CloseHandle(hFile);
    return result;
}

/* Asset_Init (0x41a400): reset the GFS request/handle state, then open the CD audio device. */
void __cdecl re_Asset_Init(void)
{
    SYS_COV();
    g_assetFile = 0;
    g_assetFileKept = 0;
    g_gfsInitResult = CALL(int, __cdecl, 0x426b80, (int, void *))(0x9a, (void *)0x4ea270);  /* GFS_Init stub, returns 1 */
    g_gfsReq[0] = 0;
    g_gfsOpenParam[2] = 0xffff;
    GFS_REQ->e[0].dest = NULL;
    GFS_REQ->e[0].unk4 = 0x800;
    GFS_REQ->e[0].count = 0x200;
    g_gfsOpenParam[1] = 0xffff;
    g_gfsStatus = 0;
    g_gfsOpenParam[0] = 0xffff;
    g_assetFlags = 0;
    GFS_REQ->e[0].endFlag = 2;
    g_gfsOpenParam[3] = 0xfffe;
    g_assetLoaded = 0;
    CdAudio_Open();
}

/* Poll the (stubbed) GFS handle: the stub always answers 0x100 = "transfer done". */
int __cdecl re_Gfs_PollStatus(void)
{
    char out[8];
    SYS_COV();
    int st = CALL(int, __cdecl, 0x426cc0, (int, void *))(-3, 0);   /* Saturn_GfsStatusStub; 6 / -0x17 would call a no-op error handler */
    (void)st;
    if (g_assetFile == 0) return 0;
    g_gfsStatus = CALL(int, __cdecl, 0x426cc0, (int, void *))(g_assetFile, out);
    if (g_gfsStatus == 0x100) g_assetFile = 0;
    return g_gfsStatus;
}

/* Keep the file handle after a load when g_assetFlags bit 1 is set (so a later load with bit 2
 * can reuse it), and mark the load as consumed. */
void __cdecl re_Asset_RememberHandle(void)
{
    SYS_COV();
    if (g_assetLoaded != 0) {
        if (g_assetFlags & 2) g_assetFileKept = g_assetFile;
        g_assetLoaded = 0;
    }
}

/* Load BIN file `name` into the fixed buffer `dest`.  The original retries forever on failure
 * (its error handler, FUN_0041a5d0, is an empty function), so a missing file shows the message
 * box again and again. */
void __cdecl re_Asset_LoadFile(const char *name, void *dest)
{
    SYS_COV();
    if (!(g_assetFlags & 4)) {
        do {
            g_assetFile = (int32_t)(intptr_t)File_OpenBin(name);
        } while (g_assetFile == 0);
    } else {
        g_assetFile = g_assetFileKept;
    }
    GFS_REQ->e[0].count = 0x200;
    GFS_REQ->e[0].dest = dest;
    while (File_ReadRequests((void *)(intptr_t)g_assetFile, GFS_REQ) != 0) {}
    g_assetLoaded = 1;
    if (!(g_assetFlags & 1)) Asset_RememberHandle();
}

/* MOTxxx.BIN: motion packs.  Table 0x472e90, 0x14-byte entries. */
void __cdecl re_Asset_LoadMot(uint8_t index)
{
    SYS_COV();
    AssetFileEntry *e = &ASSET_TABLE(VA_g_motFileTable)[index];
    Asset_LoadFile(e->name, e->dest);
    Mot_SelectTable(index);
}

/* P_xxx.BIN: model packs (relocated in place).  Table 0x472f20. */
void __cdecl re_Asset_LoadModelPack(uint8_t index)
{
    SYS_COV();
    AssetFileEntry *e = &ASSET_TABLE(VA_g_modelFileTable)[index];
    Asset_LoadFile(e->name, e->dest);
    Model_RelocatePack((int32_t *)e->dest);
}

void __cdecl re_Asset_LoadTexPack(int index)
{
    SYS_COV();
    Tex_LoadPack(index);
}

/* CAMMOVn.BIN: three camera-move indices share one file (index / 3).  Table 0x4733c0. */
void __cdecl re_Asset_LoadCamMov(uint8_t index)
{
    SYS_COV();
    AssetFileEntry *e = &ASSET_TABLE(VA_g_camMovFileTable)[index / 3];
    Asset_LoadFile(e->name, e->dest);
}

void __cdecl re_Asset_LoadSoundSet(int set)
{
    SYS_COV();
    Snd_LoadSet(set);
}

/* SCENExx.BIN: stage scripts, then Scene_Relocate turns the offsets into pointers.  Table 0x473430. */
void __cdecl re_Asset_LoadScene(uint8_t index)
{
    SYS_COV();
    sys_selftest_run();       /* no-op unless vc2re.ini has SYSTEST=1; needs the renderer up, so not at boot */
    AssetFileEntry *e = &ASSET_TABLE(VA_g_sceneFileTable)[index];
    Asset_LoadFile(e->name, e->dest);
    Scene_Relocate();
}

/* Common assets for boot: MOTCMN + MOT 3, T_/L_COMMON, P_COMMON.
 * (The original also calls three empty functions at 0x41a700 / 0x41a740 here.) */
void __cdecl re_Asset_LoadCommon(void)
{
    SYS_COV();
    Asset_LoadMot(0);
    Asset_LoadMot(3);
    Asset_LoadTexPack(0);
    Asset_LoadModelPack(0);
}

/* Run a loader with "remember the file handle" set. */
void __cdecl re_Asset_LoadWithRemember(void (__cdecl *loader)(int), int8_t arg)
{
    SYS_COV();
    g_assetFlags = 2;
    loader((int)arg);
    g_assetFlags = 0;
}

/* Loader ring queue: 10 slots of {fn, arg}; at most 9 queued.  The slot after the write position
 * is always cleared (fn = 0). */
void __cdecl re_Asset_QueuePush(void (__cdecl *loader)(int), int8_t arg)
{
    SYS_COV();
    if (g_assetQueueCount < 9) {
        int h = g_assetQueueHead;
        ASSET_QUEUE[h].fn = loader;
        ASSET_QUEUE[h].arg = arg;
        g_assetQueueHead++;
        if (g_assetQueueHead >= 10) g_assetQueueHead = 0;
        int n = g_assetQueueCount + 1;
        ASSET_QUEUE[g_assetQueueHead].fn = NULL;
        g_assetQueueCount = n;
    }
}

/* Pump the queue once per call: run the loader at the tail (once), and when the GFS stub reports
 * done advance the tail.  Returns the number of entries still queued. */
int __cdecl re_Asset_QueuePump(void)
{
    SYS_COV();
    if (g_assetQueueCount == 0) return 0;
    AssetQueueEntry *q = &ASSET_QUEUE[g_assetQueueTail];
    if (q->fn != NULL) {
        g_assetFlags = 1;
        q->fn((int)q->arg);
        g_assetFlags = 0;
        q->fn = NULL;
        Gfs_PollStatus();
    }
    if (g_gfsStatus == 0x100) {
        g_assetQueueTail++;
        if (g_assetQueueTail >= 10) g_assetQueueTail = 0;
        int n = g_assetQueueCount - 1;
        g_assetQueueCount = n;
        if (g_assetLoaded == 0) CALL(void, __cdecl, 0x418b30, (void))();
        g_assetLoaded = 0;
    }
    return g_assetQueueCount;
}

/* ---------------------------------------------------------------------------------------------
 * Texture pack loader (Tex_LoadPack 0x40a630)
 *
 * T_xxx.BIN is the raw 8-bit pixel data of every texture in the pack, laid out back to back in
 * the order of the pack's descriptor table (EXE .data, TexPackEntry.table: u16 w, u16 h, ... per
 * texture, 16 bytes each); L_xxx.BIN is the palette (the plug-in reads 0x400 bytes: 256 x 4-byte colours).  The
 * loader only reads both files whole and hands them to the HGL plug-in (slot 10), which slices
 * them; the previous pack in the same bank is freed first.  Missing files leave the bank empty.
 * ------------------------------------------------------------------------------------------- */
static HANDLE open_bin_quiet(const char *name)
{
    char path[256];
    wsprintfA(path, "..\\BIN\\%s", name);
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        wsprintfA(path, "%sBIN\\%s", (const char *)(uintptr_t)VA_g_cdRoot, name);
        h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    }
    return h;
}

void __cdecl re_Tex_LoadPack(int8_t index)
{
    const TexPackEntry *pack = &TEX_PACK_TABLE[index];
    TexSlot *slot = &TEX_SLOTS[pack->bank];
    DWORD got;
    SYS_COV();
    if (slot->pix) re_bulk_free(slot->pix);
    slot->pix = NULL;
    slot->z8 = 0;
    if (slot->pal) re_bulk_free(slot->pal);
    slot->pal = NULL;
    slot->zc = 0;

    HANDLE h = open_bin_quiet(pack->texName);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD size = GetFileSize(h, NULL);
    slot->pix = re_bulk_alloc(size);
    if (slot->pix && ReadFile(h, slot->pix, size, &got, NULL)) {
        CloseHandle(h);
        h = open_bin_quiet(pack->palName);
        if (h != INVALID_HANDLE_VALUE) {   /* (the original closes the invalid handle on failure) */
            size = GetFileSize(h, NULL);
            slot->pal = re_bulk_alloc(size);
            if (slot->pal && ReadFile(h, slot->pal, size, &got, NULL)) {
                CloseHandle(h);
                ((HglUploadTextureFn)(uintptr_t)MEM(uint32_t, VA_g_hgl_UploadTexture))(
                    slot->pix, slot->pal, pack->table, pack->first, *pack->pCount, pack->bank);
                slot->table = pack->table;
                slot->first = pack->first;
                slot->count = *pack->pCount;
                slot->bank = pack->bank;
                return;
            }
        }
    }
    CloseHandle(h);
}
