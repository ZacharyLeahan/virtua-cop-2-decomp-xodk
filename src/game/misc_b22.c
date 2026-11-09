/* Lane MISC batch misc-b22 (coverage-driven): the HGL plug-in loader (0x40a0e0-0x40a5d0), the enemy actor pool helpers
 * (clear, bone matrices, anim command tick, draw lists, hit-flash effect, muzzle matrix, gun-pos latch, body copy) at
 * 0x40a960-0x40bbe0, and the port-state init / pad-pair merge (0x40bc10-0x40bce0).
 *
 * Enemy record ("actor", 0x5d0 bytes, g_actors 0x52bbe0 x 10): +0x3c anim script, +0x40/+0x44/+0x48/+0x4a/+0x4c/+0x4e anim
 * state words, +0xa4.. camera copy, +0xd4/+0xd5 anim phase/flag bytes, +0xd8 -> type record {+4 bone map, +8 pose, +0x10 gun},
 * +0xdc.. joint angles, +0x13c + n*0x30 bone matrices, +0x440 mesh pointers, +0x4e7 draw flags, +0x558 muzzle matrix. */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)   (*(int8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define S16(p, o)  (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))

/* SGL matrix stack / render calls, by address (cdecl; angles are 16-bit binary angles, upper halves of the pushed arg ignored). */
#define MAT_PUSH()          CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_POP()           CALL(int, __cdecl, 0x441a70, (void))()
#define MAT_GET(p)          CALL(void, __cdecl, 0x4417c0, (void *))((void *)(p))
#define CAM_COPY(p)         CALL(void, __cdecl, 0x441840, (void *))((void *)(p))
#define MAT_MUL(p)          CALL(void, __cdecl, 0x4418a0, (void *))((void *)(p))
#define MAT_TRANS(x, y, z)  CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))((x), (y), (z))
#define MAT_SCALE(x, y, z)  CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))((x), (y), (z))
#define MAT_ROTX(a)         CALL(void, __cdecl, 0x441af0, (uint32_t))((uint32_t)(int32_t)(int16_t)(a))
#define MAT_ROTY(a)         CALL(void, __cdecl, 0x441c00, (uint32_t))((uint32_t)(int32_t)(int16_t)(a))
#define MAT_ROTZ(a)         CALL(void, __cdecl, 0x441d00, (uint32_t))((uint32_t)(int32_t)(int16_t)(a))
#define DRAW_OBJ(o)         CALL(void, __cdecl, 0x4421c0, (const void *))((const void *)(o))
#define ENEMY_SHADE()       CALL(void, __cdecl, 0x40a960, (void))()

/* ---- HGL plug-in table: g_hglCount (0x5356f4) entries of 0x304 bytes at 0x52f670: +0 dll path[0x100], +0x100 name[0x100],
 * +0x200 device[0x100], +0x300 menu id.  g_hglCurId (0x5356f0) is the id of the loaded one; g_hglModule (0x52b8c4) its HMODULE.
 * The module's function table lives at 0x52b840 (g_hgl = Init, +4 Shutdown, +8 SetDisplayMode, ..., +0x28 UploadTexture),
 * all __stdcall. */
#define HGL_COUNT      MEM(uint32_t, 0x5356f4)
#define HGL_CURID      MEM(uint32_t, 0x5356f0)
#define HGL_ENTRY(i)   ((uint8_t *)(uintptr_t)(0x52f670u + (uint32_t)(i) * 0x304u))
#define HGL_MODULE     MEM(HMODULE, 0x52b8c4)
/* Win32 calls go through the EXE's import table (the harness hooks GetProcAddress there to wrap the plug-in's draw slots; a direct
 * call from this DLL would bypass it). */
typedef HMODULE (WINAPI *LoadLibFn)(LPCSTR);
typedef FARPROC (WINAPI *GetProcFn)(HMODULE, LPCSTR);
typedef BOOL (WINAPI *FreeLibFn)(HMODULE);
typedef int (WINAPI *StrCmpFn)(LPCSTR, LPCSTR);
typedef HWND (WINAPI *SetFocusFn)(HWND);
typedef HMENU (WINAPI *GetMenuFn)(HWND);
typedef DWORD (WINAPI *CheckMenuFn)(HMENU, UINT, UINT);
#define W_LoadLibraryA   MEM(LoadLibFn, 0x8072c4)
#define W_GetProcAddress MEM(GetProcFn, 0x8072c0)
#define W_FreeLibrary    MEM(FreeLibFn, 0x8072d0)
#define W_lstrcmpA       MEM(StrCmpFn, 0x8072d4)
#define W_SetFocus       MEM(SetFocusFn, 0x807444)
#define W_GetMenu        MEM(GetMenuFn, 0x80744c)
#define W_CheckMenuItem  MEM(CheckMenuFn, 0x80745c)

typedef int (__stdcall *HglInitFn)(HMODULE, HWND, const void *, void *);
typedef int (__stdcall *HglVoidFn)(void);
typedef int (__stdcall *HglIntFn)(int);
typedef int (__stdcall *HglPtrFn)(void *);
typedef int (__stdcall *HglUploadFn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
#define HGL_INIT       MEM(HglInitFn, 0x52b840)
#define HGL_SHUTDOWN   MEM(HglVoidFn, 0x52b844)
#define HGL_SETMODE    MEM(HglIntFn, 0x52b848)
#define HGL_GETINFO    MEM(HglPtrFn, 0x52b858)
#define HGL_UPLOAD     MEM(HglUploadFn, 0x52b868)
#define HGL_INFO       ((void *)(uintptr_t)0x52b880)

/* 0x40a4d0 Hgl_Unload: shut the loaded plug-in down and free its DLL.  Always returns 0. */
int __cdecl re_Hgl_Unload(void)
{
    SYS_COV();
    if (HGL_MODULE != NULL) {
        HGL_SHUTDOWN();
        W_FreeLibrary(HGL_MODULE);
    }
    HGL_MODULE = NULL;
    return 0;
}

/* 0x40a580 Menu_CheckHglItems(hWnd): tick the menu item of the currently selected plug-in, untick the others. */
void __cdecl re_Menu_CheckHglItems(HWND hWnd)
{
    uint32_t i;
    SYS_COV();
    for (i = 0; i < HGL_COUNT; i++) {
        uint32_t id = U32(HGL_ENTRY(i), 0x300);
        UINT check = (HGL_CURID == id) ? MF_CHECKED : MF_UNCHECKED;
        W_CheckMenuItem(W_GetMenu(hWnd), id, check);
    }
}

/* One texture re-upload after a plug-in switch: (tex, pal, w, h, fmt, flags) from the cached pack record. */
static void hgl_reupload(uint32_t tex, uint32_t pal, uint32_t base)
{
    HGL_UPLOAD(tex, pal, MEM(uint32_t, base), MEM(uint32_t, base + 4), MEM(uint32_t, base + 8), MEM(uint32_t, base + 12));
}

/* 0x40a0e0 Hgl_SelectPlugin(hWnd, id): load the plug-in whose menu id is `id`, init it with the ini resolution (falling back
 * to 640x480x16 if the display mode is refused), re-upload the cached texture packs and refresh the menu ticks.
 * Returns 1 if the id is unknown or the plug-in fails, 0 on success or when it is already the current one. */
int __cdecl re_Hgl_SelectPlugin(HWND hWnd, uint32_t id)
{
    uint32_t i = 0;
    uint8_t *ent;
    FARPROC hfunc;
    SYS_COV();
    if (HGL_COUNT != 0) {
        do {
            if (U32(HGL_ENTRY(i), 0x300) == id) break;
            i++;
        } while (i < HGL_COUNT);
    }
    if (i == HGL_COUNT)
        return 1;
    if (id == HGL_CURID)
        return 0;
    re_Hgl_Unload();
    ent = HGL_ENTRY(i);
    HGL_MODULE = W_LoadLibraryA((LPCSTR)ent);
    if (HGL_MODULE == NULL)
        return 0;
    hfunc = W_GetProcAddress(HGL_MODULE, (LPCSTR)0x456bf8);        /* "hFunc" */
    MEM(FARPROC, 0x52b8d4) = hfunc;
    if (hfunc == NULL)
        return 0;
    if (((int (__stdcall *)(void *, void *))hfunc)((void *)(uintptr_t)0x52b840, ent + 0x200) != 0)
        return 0;
    MEM(uint32_t, 0x52f604) = (uint32_t)(uintptr_t)(ent + 0x100);
    HGL_CURID = id;
    MEM(uint32_t, 0x52f600) = (uint32_t)(uintptr_t)(ent + 0x200);
    MEM(uint32_t, 0x52b880) = MEM(uint32_t, 0x786a44);            /* width  <- g_cfgWidth */
    MEM(uint32_t, 0x52b884) = MEM(uint32_t, 0x786a40);            /* height <- g_cfgHeight */
    MEM(uint32_t, 0x52b888) = MEM(uint32_t, 0x786a9c);            /* bits   <- g_cfgColorBits */
    MEM(uint32_t, 0x52b8a8) = MEM(uint32_t, 0x786a48);            /* ini path */
    MEM(uint32_t, 0x52b88c) = 0;
    MEM(uint32_t, 0x52b8ac) = 1;
    W_SetFocus(hWnd);
    if (HGL_INIT(HGL_MODULE, hWnd, (const void *)0x459628, HGL_INFO) != 0)
        return 1;
    if (HGL_SETMODE(MEM(int32_t, 0x786ab0)) != 0) {
        MEM(uint32_t, 0x786a44) = 0x280;
        MEM(uint32_t, 0x52b880) = 0x280;
        MEM(uint32_t, 0x786a40) = 0x1e0;
        MEM(uint32_t, 0x52b884) = 0x1e0;
        MEM(uint32_t, 0x786a9c) = 0x10;
        MEM(uint32_t, 0x52b888) = 0x10;
        HGL_SHUTDOWN();
        if (HGL_INIT(HGL_MODULE, hWnd, (const void *)0x459628, HGL_INFO) != 0)
            return 1;
        if (HGL_SETMODE(MEM(int32_t, 0x786ab0)) != 0)
            return 1;
    }
    if (MEM(uint32_t, 0x52f610) != 0) hgl_reupload(MEM(uint32_t, 0x52f610), MEM(uint32_t, 0x52f614), 0x52f620);
    if (MEM(uint32_t, 0x52f618) != 0) hgl_reupload(MEM(uint32_t, 0x52f618), MEM(uint32_t, 0x52f61c), 0x52f620);
    if (MEM(uint32_t, 0x52f650) != 0) hgl_reupload(MEM(uint32_t, 0x52f650), MEM(uint32_t, 0x52f654), 0x52f660);
    if (MEM(uint32_t, 0x52f658) != 0) hgl_reupload(MEM(uint32_t, 0x52f658), MEM(uint32_t, 0x52f65c), 0x52f660);
    if (MEM(uint32_t, 0x52f630) != 0) hgl_reupload(MEM(uint32_t, 0x52f630), MEM(uint32_t, 0x52f634), 0x52f640);
    if (MEM(uint32_t, 0x52f638) != 0) hgl_reupload(MEM(uint32_t, 0x52f638), MEM(uint32_t, 0x52f63c), 0x52f640);
    re_Menu_CheckHglItems(hWnd);
    return 0;
}

/* 0x40a400 Hgl_SelectByName(hWnd, dllName, devName): find the plug-in by ini Dllname/Devicename ("Direct Draw"/"default" picks the
 * first entry whose name is "Direct Draw") and select it.  Returns 1 when none matches. */
int __cdecl re_Hgl_SelectByName(HWND hWnd, LPCSTR dllName, LPCSTR devName)
{
    const char *ddraw = (const char *)0x455d64;                  /* "Direct Draw" */
    uint32_t i = 0;
    SYS_COV();
    if (W_lstrcmpA(dllName, ddraw) == 0 && W_lstrcmpA(devName, (const char *)0x455d44 /* "default" */) == 0) {
        uint8_t *p = HGL_ENTRY(0) + 0x100;
        if (HGL_COUNT == 0)
            return 1;
        do {
            if (W_lstrcmpA(ddraw, (LPCSTR)p) == 0) break;
            p += 0x304;
            i++;
        } while (i < HGL_COUNT);
    } else {
        uint8_t *p = HGL_ENTRY(0) + 0x100;
        if (HGL_COUNT == 0)
            return 1;
        do {
            if (W_lstrcmpA(dllName, (LPCSTR)p) == 0 && W_lstrcmpA(devName, (LPCSTR)(p + 0x100)) == 0) break;
            p += 0x304;
            i++;
        } while (i < HGL_COUNT);
    }
    if (HGL_COUNT == i)
        return 1;
    return re_Hgl_SelectPlugin(hWnd, U32(HGL_ENTRY(i), 0x300));
}

/* 0x40a5d0 Gfx_UpdateViewport: refresh g_hglInfo from the plug-in; on success recompute the float viewport (0x52b8cc/d0 = the
 * info ints at 0x52b890/94) and its half sizes (0x52b8b8/bc), then rebuild the projection. */
void __cdecl re_Gfx_UpdateViewport(void)
{
    SYS_COV();
    if (HGL_GETINFO(HGL_INFO) == 0) {
        MEM(float, 0x52b8cc) = (float)MEM(int32_t, 0x52b890);
        MEM(float, 0x52b8d0) = (float)MEM(int32_t, 0x52b894);
        MEM(float, 0x52b8b8) = MEM(float, 0x52b8cc) * 0.5f;
        MEM(float, 0x52b8bc) = MEM(float, 0x52b8d0) * 0.5f;
        CALL(void, __cdecl, 0x442100, (void))();                 /* Gfx_UpdateProjection */
    }
}

/* ===================================== enemy actor pool ===================================== */

/* 0x40a960 Enemy_ScaleIfFlag: when the global flag byte 0x4db981 is set, scale the current matrix by 1.75 (float 0x3fe00000). */
void __cdecl re_Enemy_ScaleIfFlag(void)
{
    SYS_COV();
    if (MEM(uint8_t, 0x4db981) != 0)
        MAT_SCALE(0x3fe00000u, 0x3fe00000u, 0x3fe00000u);
}

/* 0x40a990 Actors_Clear: zero the whole actor pool (10 x 0x5d0 bytes at g_actors). */
void __cdecl re_Actors_Clear(void)
{
    uint32_t *p = (uint32_t *)(uintptr_t)0x52bbe0;
    int n;
    SYS_COV();
    for (n = 0xe88; n != 0; n--)
        *p++ = 0;
}

/* 0x40ac10 Enemy_AnimTick(e): per-tick animation command handling.  Advances the frame counter (+0x44) unless the hit flag
 * +0xd5 is 1; a new command word (+0x4a) restarts (or repeats) the current anim, command +0x4e starts the anim once
 * (+0xd4 phase 0 -> Anim_Start) and clears itself when the script (+0x3c) ends in phase 1.  Always returns 0. */
int __cdecl re_Enemy_AnimTick(uint8_t *e)
{
    int16_t cmd;
    SYS_COV();
    if (U8(e, 0xd5) != 1)
        S16(e, 0x44) = (int16_t)(S16(e, 0x44) + (int16_t)((int16_t)S8(e, 0x4d9) + 1));
    cmd = S16(e, 0x4a);
    if (cmd != 0) {
        if (S16(e, 0x4c) == cmd)
            S16(e, 0x48)++;
        else
            S16(e, 0x48) = 1;
        U8(e, 0xd4) = 0;
        S16(e, 0x4a) = 0;
        S16(e, 0x4c) = cmd;
        S16(e, 0x4e) = cmd;
    }
    if (S16(e, 0x4e) != 0) {
        uint32_t ph = U8(e, 0xd4);
        if (ph == 0) {
            CALL(void, __cdecl, 0x431a30, (void *, uint32_t))(e, (uint32_t)(int32_t)S16(e, 0x4e));   /* Anim_Start */
            U8(e, 0xd4) = (uint8_t)(U8(e, 0xd4) + 1);
        } else if (ph == 1) {
            if (U32(e, 0x3c) == 0)
                S16(e, 0x4e) = 0;
        }
    }
    U8(e, 0xd5) = 0;
    if (U32(e, 0x3c) != 0)
        CALL(void, __cdecl, 0x431af0, (void *))(e);              /* Anim_Step */
    return 0;
}

/* Set the 3x3 rotation part of a 0x30-byte matrix at e+off to identity (translation untouched). */
#define IDENT3(e, off) do { \
    U32(e, (off) + 0x00) = 0x3f800000u; U32(e, (off) + 0x04) = 0; U32(e, (off) + 0x08) = 0; U32(e, (off) + 0x0c) = 0; \
    U32(e, (off) + 0x14) = 0; U32(e, (off) + 0x18) = 0; U32(e, (off) + 0x10) = 0x3f800000u; \
    U32(e, (off) + 0x20) = 0x3f800000u; U32(e, (off) + 0x1c) = 0; \
} while (0)

/* 0x40acc0 Enemy_BuildBones(e): build the 16 bone matrices at e+0x13c + n*0x30.  Each node: push, (camera copy / parent), translate by
 * the next {x,y,z} of the type record's offset table (*(e+0xd8)->[0], from +0xc), rotate Z/Y/X by the joint angles at e+0xdc.. (3 words
 * per node), Mat_GetCurrent into the slot; the 1.75 shade scale (0x40a960) is applied at the points the original calls it.  Draw
 * flag bits 0..1 of +0x4e7 (1 or 2) add a lean (angles +0x4e8/+0x4ea minus the heading +0x10/+0x12); +0x4e7 != 0 re-seeds the
 * stack from the camera copy mid-way.  The last two slots (+0x37c, +0x40c) end up with identity rotation. */
void __cdecl re_Enemy_BuildBones(uint8_t *e)
{
    uint8_t *sk = *(uint8_t **)(uintptr_t)U32(e, 0xd8);
    uint32_t mode;
    SYS_COV();
    MAT_PUSH();
    CAM_COPY(e + 0xa4);
    mode = U8(e, 0x4e7) & 3;
    if (mode != 0 && mode != 3) {
        MAT_ROTY((int16_t)(S16(e, 0x4ea) - S16(e, 0x12)));
        MAT_ROTX((int16_t)(S16(e, 0x4e8) - S16(e, 0x10)));
    }
    MAT_ROTZ(S16(e, 0xdc));
    MAT_ROTY(S16(e, 0xde));
    MAT_ROTX(S16(e, 0xe0));
    MAT_GET((e + 0x13c));
    MAT_PUSH();
    MAT_TRANS(U32(sk, 0xc), U32(sk, 0x10), U32(sk, 0x14));
    MAT_ROTZ(S16(e, 0xe2));
    MAT_ROTY(S16(e, 0xe4));
    MAT_ROTX(S16(e, 0xe6));
    MAT_GET((e + 0x16c));
    MAT_PUSH();
    MAT_TRANS(U32(sk, 0x18), U32(sk, 0x1c), U32(sk, 0x20));
    MAT_ROTZ(S16(e, 0xe8));
    MAT_ROTY(S16(e, 0xea));
    MAT_ROTX(S16(e, 0xec));
    ENEMY_SHADE();
    MAT_GET((e + 0x19c));
    MAT_POP();
    MAT_PUSH();
    MAT_TRANS(U32(sk, 0x24), U32(sk, 0x28), U32(sk, 0x2c));
    MAT_ROTZ(S16(e, 0xee));
    MAT_ROTY(S16(e, 0xf0));
    MAT_ROTX(S16(e, 0xf2));
    MAT_GET((e + 0x1cc));
    MAT_TRANS(U32(sk, 0x30), U32(sk, 0x34), U32(sk, 0x38));
    MAT_ROTZ(S16(e, 0xf4));
    MAT_GET((e + 0x1fc));
    MAT_TRANS(U32(sk, 0x3c), U32(sk, 0x40), U32(sk, 0x44));
    MAT_ROTZ(S16(e, 0xf6));
    MAT_ROTY(S16(e, 0xf8));
    MAT_ROTX(S16(e, 0xfa));
    ENEMY_SHADE();
    MAT_GET((e + 0x22c));
    MAT_POP();
    MAT_TRANS(U32(sk, 0x48), U32(sk, 0x4c), U32(sk, 0x50));
    MAT_ROTZ(S16(e, 0xfc));
    MAT_ROTY(S16(e, 0xfe));
    MAT_ROTX(S16(e, 0x100));
    MAT_GET((e + 0x25c));
    MAT_TRANS(U32(sk, 0x54), U32(sk, 0x58), U32(sk, 0x5c));
    MAT_ROTZ(S16(e, 0x102));
    MAT_GET((e + 0x28c));
    MAT_TRANS(U32(sk, 0x60), U32(sk, 0x64), U32(sk, 0x68));
    MAT_ROTZ(S16(e, 0x104));
    MAT_ROTY(S16(e, 0x106));
    MAT_ROTX(S16(e, 0x108));
    ENEMY_SHADE();
    MAT_GET((e + 0x2bc));
    MAT_POP();
    if (U8(e, 0x4e7) != 0) {
        CAM_COPY(e + 0xa4);
    MAT_ROTZ(S16(e, 0xdc));
    MAT_ROTY(S16(e, 0xde));
    MAT_ROTX(S16(e, 0xe0));
    }
    MAT_TRANS(U32(sk, 0x6c), U32(sk, 0x70), U32(sk, 0x74));
    MAT_ROTZ(S16(e, 0x10a));
    MAT_ROTY(S16(e, 0x10c));
    MAT_ROTX(S16(e, 0x10e));
    MAT_GET((e + 0x2ec));
    MAT_PUSH();
    MAT_TRANS(U32(sk, 0x78), U32(sk, 0x7c), U32(sk, 0x80));
    MAT_ROTZ(S16(e, 0x110));
    MAT_ROTY(S16(e, 0x112));
    MAT_ROTX(S16(e, 0x114));
    MAT_GET((e + 0x31c));
    MAT_TRANS(U32(sk, 0x84), U32(sk, 0x88), U32(sk, 0x8c));
    MAT_ROTZ(S16(e, 0x116));
    MAT_GET((e + 0x34c));
    MAT_TRANS(U32(sk, 0x90), U32(sk, 0x94), U32(sk, 0x98));
    MAT_GET((e + 0x37c));
    IDENT3(e, 0x37c);
    CAM_COPY((e + 0x37c));
    MAT_ROTY(S16(e, 0x12));
    MAT_ROTX(S16(e, 0x10));
    MAT_ROTZ(S16(e, 0x118));
    MAT_ROTY(S16(e, 0x11a));
    MAT_ROTX(S16(e, 0x11c));
    ENEMY_SHADE();
    MAT_GET((e + 0x37c));
    MAT_POP();
    MAT_TRANS(U32(sk, 0x9c), U32(sk, 0xa0), U32(sk, 0xa4));
    MAT_ROTZ(S16(e, 0x11e));
    MAT_ROTY(S16(e, 0x120));
    MAT_ROTX(S16(e, 0x122));
    MAT_GET((e + 0x3ac));
    MAT_TRANS(U32(sk, 0xa8), U32(sk, 0xac), U32(sk, 0xb0));
    MAT_ROTZ(S16(e, 0x124));
    MAT_GET((e + 0x3dc));
    MAT_TRANS(U32(sk, 0xb4), U32(sk, 0xb8), U32(sk, 0xbc));
    ENEMY_SHADE();
    MAT_GET((e + 0x40c));
    IDENT3(e, 0x40c);
    CAM_COPY((e + 0x40c));
    MAT_ROTY(S16(e, 0x12));
    MAT_ROTX(S16(e, 0x10));
    MAT_ROTZ(S16(e, 0x126));
    MAT_ROTY(S16(e, 0x128));
    MAT_ROTX(S16(e, 0x12a));
    MAT_GET((e + 0x40c));
    MAT_POP();
}

/* 0x40b3a0 Enemy_DrawBones15(e): draw the 15 mesh pointers at e+0x440 each with its own bone matrix (e+0x16c + n*0x30): save the
 * current matrix, then per mesh reload it (Camera_CopyToRender), multiply by the bone and Draw. */
void __cdecl re_Enemy_DrawBones15(uint8_t *e)
{
    uint8_t *bone = e + 0x16c;
    uint32_t *mesh = (uint32_t *)(e + 0x440);
    uint8_t saved[48];
    int n = 0xf;
    SYS_COV();
    MAT_PUSH();
    MAT_GET(saved);
    do {
        uint32_t m;
        CAM_COPY(saved);
        MAT_MUL(bone);
        m = *mesh;
        bone += 0x30;
        mesh++;
        DRAW_OBJ(m);
    } while (--n != 0);
    MAT_POP();
}

/* 0x40b470 Enemy_DrawParts(e): draw the mesh list of the current body kind (e+0x554, signed): table at 0x4594b0 {count, int16 *idx}
 * per kind; each part idx uses bone matrix e+0x13c + idx*0x30 and mesh pointer e+0x43c + idx*4. */
void __cdecl re_Enemy_DrawParts(uint8_t *e)
{
    uint32_t i = 0;
    int16_t *idx = MEM(int16_t *, 0x4594b4 + (int32_t)S8(e, 0x554) * 8);
    uint8_t saved[48];
    SYS_COV();
    MAT_PUSH();
    MAT_GET(saved);
    if (MEM(uint32_t, 0x4594b0 + (int32_t)S8(e, 0x554) * 8) != 0) {
        do {
            i++;
            CAM_COPY(saved);
            MAT_MUL(e + (int32_t)*idx * 0x30 + 0x13c);
            DRAW_OBJ(U32(e, 0x43c + (int32_t)*idx * 4));
            idx++;
        } while (i < MEM(uint32_t, 0x4594b0 + (int32_t)S8(e, 0x554) * 8));
    }
    MAT_POP();
}

/* 0x40b510 Enemy_DrawAll: for each of the 10 actors that is active (+0) and visible (+0xa0): body (0x40b350), hit flashes (0x40b830),
 * and the muzzle flash (0x40bb00) when +0x51c is set.  Returns 0. */
int __cdecl re_Enemy_DrawAll(void)
{
    uint8_t *a = (uint8_t *)(uintptr_t)0x52bbe0;
    int n = 10;
    SYS_COV();
    do {
        if (a[0] != 0 && a[0xa0] != 0) {
            CALL(void, __cdecl, 0x40b350, (void *))(a);
            CALL(void, __cdecl, 0x40b830, (void *))(a);
            if (a[0x51c] != 0)
                CALL(void, __cdecl, 0x40bb00, (void *))(a);
        }
        a += 0x5d0;
        n--;
    } while (n != 0);
    return 0;
}

/* 0x40b830 Enemy_DrawHitFlashes(e): unless the hit-ignore bits (+0x4ce & 0xc0) are set, draw a flash sprite object at each of the 21
 * hit points whose bit is set in e+0x548: bone matrix of that point (bone map byte, 0x14-byte stride), translate by the offset table
 * at 0x459238 (12 bytes each), 0x40e9e0, rotate X 0x1800, scale by the ramp 0x459338[age], object 0x459368/0x459370 (lit by +0x588).
 * Age (+0x51e + n) steps once per tick (not while 0x4dcdae is set) and clears the bit after age 10. */
void __cdecl re_Enemy_DrawHitFlashes(uint8_t *e)
{
    uint32_t bit;
    int16_t j;
    int8_t *bone;
    SYS_COV();
    if ((U8(e, 0x4ce) & 0xc0) != 0)
        return;
    bit = 1;
    j = 0;
    bone = *(int8_t **)(uintptr_t)(U32(e, 0xd8) + 4);
    do {
        if ((bit & U32(e, 0x548)) != 0) {
            uint32_t s, lit, obj;
            MAT_PUSH();
            MAT_MUL(e + (int32_t)*bone * 0x30 + 0x13c);
            MAT_TRANS(MEM(uint32_t, 0x459238 + (int32_t)j * 12), MEM(uint32_t, 0x45923c + (int32_t)j * 12),
                      MEM(uint32_t, 0x459240 + (int32_t)j * 12));
            CALL(void, __cdecl, 0x40e9e0, (void))();
            MAT_ROTX(0x1800);
            s = MEM(uint32_t, 0x459338 + (int32_t)S8(e, 0x51e + j) * 4);
            MAT_SCALE(s, s, s);
            lit = (U32(e, 0x588) & bit) != 0 ? 1u : 0u;
            if (U8(MEM(uint32_t, 0x786aa0), 7) != 0)
                obj = MEM(uint32_t, 0x459370 + lit * 4);
            else
                obj = MEM(uint32_t, 0x459368 + lit * 4);
            DRAW_OBJ(obj);
            MAT_POP();
            if (MEM(uint8_t, 0x4dcdae) == 0)
                S8(e, 0x51e + j)++;
            if (S8(e, 0x51e + j) >= 0xb)
                U32(e, 0x548) = U32(e, 0x548) & ~bit;
        }
        bit += bit;
        j++;
        bone += 0x14;
    } while (j < 0x15);
}

/* 0x40b970 Enemy_ScriptOp: execute one op of the actor's event script (e+0x40 = byte pointer, ops {frame, opcode, arg}; runs when the
 * frame counter +0x44 equals the op's frame byte, 0xff ends).  1: start sound table0x46cb88[arg]; 2/4: start sound
 * 0x46c600[0x46c9d8[type][arg]] when the repeat counter +0x48 < 2 (op 4 also needs +0x4ce & 0xc0); 3: latch the muzzle matrix
 * (+0x558) from bone 5 (owner kind 1) or 8 (kind 2), with offset by +0x4f2, sets +0x51c = 4.  For any other +0x4f1 the original
 * reads an uninitialised local (dword at entry esp - 4) as the bone index; the naked entry hands that slot in. */
__attribute__((used)) void __cdecl re_Enemy_ScriptOp_body(uint8_t *e, uint32_t staleIdx)
{
    uint8_t *s = (uint8_t *)(uintptr_t)U32(e, 0x40);
    uint32_t v;
    if (s == NULL || s[0] == 0xff)
        return;
    if ((int32_t)S16(e, 0x44) != (int32_t)(uint32_t)s[0])
        return;
    {
        uint32_t op = (uint32_t)s[1] - 1u;
        s += 2;
        if (op > 3u)
            return;
        switch (op) {
        case 0:
            v = MEM(uint32_t, 0x46cb88 + (uint32_t)s[0] * 4);
            s++;
            CALL(void, __cdecl, 0x431ee0, (uint32_t))(v);
            U32(e, 0x40) = (uint32_t)(uintptr_t)s;
            return;
        case 1:
            v = MEM(uint32_t, 0x46c600 + (uint32_t)(*(uint8_t *)(uintptr_t)(MEM(uint32_t, 0x46c9d8 + (uint32_t)U8(U32(e, 0x4c4), 4) * 4) + s[0])) * 4);
            s++;
            U32(e, 0x40) = (uint32_t)(uintptr_t)s;
            if (U16(e, 0x48) <= 1)
                CALL(void, __cdecl, 0x431ee0, (uint32_t))(v);
            return;
        case 2: {
            uint32_t idx, flag = U8(e, 0x4f1);
            U32(e, 0x40) = (uint32_t)(uintptr_t)s;
            U8(e, 0x51c) = 4;
            if (flag == 1)
                idx = 5;
            else if (flag == 2)
                idx = 8;
            else
                idx = staleIdx;
            MAT_PUSH();
            CAM_COPY(e + idx * 0x30 + 0x13c);
            if (U8(e, 0x4f2) == 2)
                MAT_TRANS(0x3f3126e9u, 0x3df3b646u, 0);
            else
                MAT_TRANS(0x3e9c28f6u, 0x3d916873u, 0);
            MAT_GET(e + 0x558);
            MAT_POP();
            return;
        }
        default:
            v = MEM(uint32_t, 0x46c600 + (uint32_t)(*(uint8_t *)(uintptr_t)(MEM(uint32_t, 0x46c9d8 + (uint32_t)U8(U32(e, 0x4c4), 4) * 4) + s[0])) * 4);
            s++;
            U32(e, 0x40) = (uint32_t)(uintptr_t)s;
            if (U16(e, 0x48) <= 1 && (U8(e, 0x4ce) & 0xc0) != 0)
                CALL(void, __cdecl, 0x431ee0, (uint32_t))(v);
            return;
        }
    }
}

#ifdef VC2_WASM
void re_Enemy_ScriptOp(void *a0)
{
    re_Enemy_ScriptOp_body(a0, 0);
}
#else
__attribute__((naked)) void re_Enemy_ScriptOp(void)
{
    __asm__ volatile(
        "movl -4(%esp), %ecx\n\t"
        "pushl %ecx\n\t"
        "pushl 8(%esp)\n\t"
        "call _re_Enemy_ScriptOp_body\n\t"
        "addl $8, %esp\n\t"
        "ret\n\t");
}
#endif

/* 0x40bb00 Enemy_DrawMuzzle(e): unless the stage record's word +0x18 (g_stage 0x4cf164) is 4, draw the muzzle-flash object
 * 0x4594e8[+0x51c] with the matrix at e+0x558. */
void __cdecl re_Enemy_DrawMuzzle(uint8_t *e)
{
    SYS_COV();
    if (S16(MEM(uint32_t, 0x4cf164), 0x18) != 4) {
        MAT_PUSH();
        MAT_MUL(e + 0x558);
        DRAW_OBJ(MEM(uint32_t, 0x4594e8 + (int32_t)S8(e, 0x51c) * 4));
        MAT_POP();
    }
}

/* 0x40bb50 Enemy_LatchGunSource(e): copy the gun anchor pair (e+0x450, e+0x45c) from the type's pose/gun records, selected by the
 * owner kind e+0x4f1 (0: pose+0x10/+0x1c, 1: gun+4 / pose+0x1c, 2: pose+0x10 / gun+8, 3: gun+4 / gun+8).  Returns the first value
 * stored (eax), or 0 without a gun record; for any other kind the original returns the kind byte merged into the pose pointer. */
uint32_t __cdecl re_Enemy_LatchGunSource(uint8_t *e)
{
    uint8_t *type = (uint8_t *)(uintptr_t)U32(e, 0xd8);
    uint8_t *gun = (uint8_t *)(uintptr_t)U32(type, 0x10);
    uint8_t *poseTbl, *pose;
    uint8_t kind;
    uint32_t r;
    SYS_COV();
    if (gun == NULL)
        return 0;
    poseTbl = (uint8_t *)(uintptr_t)U32(type, 8);
    pose = (uint8_t *)(uintptr_t)U32(poseTbl, 0);
    kind = U8(e, 0x4f1);
    r = (uint32_t)(uintptr_t)poseTbl;
    if (kind == 1) {
        r = U32(gun, 4);
        U32(e, 0x450) = r;
        U32(e, 0x45c) = U32(pose, 0x1c);
        return r;
    }
    if (kind == 2) {
        r = U32(pose, 0x10);
        U32(e, 0x450) = r;
        U32(e, 0x45c) = U32(gun, 8);
        return r;
    }
    if (kind == 3) {
        r = U32(gun, 4);
        U32(e, 0x450) = r;
        U32(e, 0x45c) = U32(gun, 8);
        return r;
    }
    if (kind == 0) {
        r = U32(pose, 0x10);
        U32(e, 0x450) = r;
        U32(e, 0x45c) = U32(pose, 0x1c);
        return r;
    }
    return (r & ~0xffu) | kind;
}

/* 0x40bbe0 Enemy_CopyPoseBlock(e): copy 0x3c bytes from the first pose record of e's type into e+0x440 (Mem_CopyStruct src, dst, n). */
void __cdecl re_Enemy_CopyPoseBlock(uint8_t *e)
{
    uint8_t *type = (uint8_t *)(uintptr_t)U32(e, 0xd8);
    SYS_COV();
    CALL(void, __cdecl, 0x418af0, (const void *, void *, int))(
        (const void *)(uintptr_t)U32((uint8_t *)(uintptr_t)U32(type, 8), 0), e + 0x440, 0x3c);
}

/* ===================================== input ports ===================================== */

/* 0x40bc80 Port_ResetPad(port): clear the two pad-state bytes (+0x4d, +0x4e) and set the peripheral id (+0x4c) to 0x25 (none). */
void __cdecl re_Port_ResetPad(uint8_t *port)
{
    SYS_COV();
    U8(port, 0x4d) = 0;
    U8(port, 0x4e) = 0;
    U8(port, 0x4c) = 0x25;
}

/* 0x40bc10 Ports_Init: clear both port records (0x28 dwords from g_port1 0x52b8f0), mark them 1 and 2, point their data cursors at
 * the pad buffers 0x52b490 / 0x52b5f8, reset both pads, set 0x536018 = 0x200 and poll the devices once. */
void __cdecl re_Ports_Init(void)
{
    uint32_t *p = (uint32_t *)(uintptr_t)0x52b8f0;
    int n;
    SYS_COV();
    for (n = 0x28; n != 0; n--)
        *p++ = 0;
    MEM(uint8_t, 0x52b8f0) = 1;
    MEM(uint8_t, 0x52b8e5) = 0;
    MEM(uint8_t, 0x52b990) = 0;
    MEM(uint8_t, 0x52b8e4) = 0;
    MEM(uint8_t, 0x52b940) = 2;
    MEM(uint32_t, 0x52b8f8) = 0x52b490;
    MEM(uint32_t, 0x52b948) = 0x52b5f8;
    re_Port_ResetPad((uint8_t *)(uintptr_t)0x52b8f0);
    re_Port_ResetPad((uint8_t *)(uintptr_t)0x52b940);
    MEM(uint16_t, 0x536018) = 0x200;
    Input_PollDevices();
}

/* 0x40bce0 Input_MergePads: per port whose cursor record (0x52b8f8 / 0x52b948) is a pad record ('%' = 0x25): read both Saturn pad
 * halves (0x426ac0/0x426ae0 and 0x426ad0/0x426af0 with selectors 0x40 and 0), merge them with 0x40bca0, and when the merge is not
 * 0xa reset the port's ready byte and run 0x426b70; when it is 0xa and the pad has the 0x400 bit clear (or the port's mode byte
 * is 1) set its trigger byte (and the global 0x806aec for port 1).  Always ends with 0x403720.  If 0x53601a is set, only the
 * port-2 trigger byte == 2 sets 0x806aec. */
void __cdecl re_Input_MergePads(void)
{
    SYS_COV();
    if (MEM(uint8_t, 0x53601a) == 0) {
        uint8_t *rec = MEM(uint8_t *, 0x52b8f8);
        if (*rec == 0x25) {
            uint8_t a;
            uint32_t b;
            uint8_t r;
            CALL(void, __cdecl, 0x426ac0, (uint32_t))(0x40);
            a = CALL(uint8_t, __cdecl, 0x426ae0, (void))();
            CALL(void, __cdecl, 0x426ac0, (uint32_t))(0);
            b = CALL(uint32_t, __cdecl, 0x426ae0, (void))();
            r = CALL(uint8_t, __cdecl, 0x40bca0, (uint32_t, uint32_t))(a, b);
            if (r == 0xa) {
                if ((uint16_t)~U16(rec, 4) & 0x400 || MEM(uint8_t, 0x52b934) == 1) {
                    MEM(uint8_t, 0x52b93d) = 1;
                    MEM(uint32_t, 0x806aec) = 1;
                }
            } else {
                MEM(uint8_t, 0x52b93e) = 0;
                CALL(void, __cdecl, 0x426b70, (void))();
            }
        }
        rec = MEM(uint8_t *, 0x52b948);
        if (*rec == 0x25) {
            uint8_t a;
            uint32_t b;
            uint8_t r;
            CALL(void, __cdecl, 0x426ad0, (uint32_t))(0x40);
            a = CALL(uint8_t, __cdecl, 0x426af0, (void))();
            CALL(void, __cdecl, 0x426ad0, (uint32_t))(0);
            b = CALL(uint32_t, __cdecl, 0x426af0, (void))();
            r = CALL(uint8_t, __cdecl, 0x40bca0, (uint32_t, uint32_t))(a, b);
            if (r != 0xa) {
                MEM(uint8_t, 0x52b98e) = 0;
                CALL(void, __cdecl, 0x426b70, (void))();
                CALL(void, __cdecl, 0x403720, (void))();
                return;
            }
            if ((uint16_t)~U16(rec, 4) & 0x400 || MEM(uint8_t, 0x52b984) == 1) {
                MEM(uint8_t, 0x52b98d) = 1;
                CALL(void, __cdecl, 0x403720, (void))();
                return;
            }
        }
    } else if (MEM(uint8_t, 0x52b98d) == 2) {
        MEM(uint32_t, 0x806aec) = 1;
    }
    CALL(void, __cdecl, 0x403720, (void))();
}
