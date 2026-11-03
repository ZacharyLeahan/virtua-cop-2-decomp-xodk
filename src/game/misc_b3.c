/* Lane MISC batch misc-b3 (coverage-driven): render-camera matrix helpers (0x40e9b0-0x40ea40), the
 * 16-bit light fade (0x40ece0-0x40edf0, state at 0x45fb70-0x45fb84), small HUD/object helpers in
 * 0x40c790-0x40f740 and the CD-disc check (0x40e4b0).  See docs/harness.md section 2. */
#include "sys.h"
#include "act.h"

/* ---------------------------------------------------------------------------------------------------
 * 0x40e9b0 Matrix_GetCol2: copy dwords +0x24/+0x28/+0x2c of the current matrix (*g_matTop, 0x4cf24c)
 * to three out-pointers; the global is re-read before each copy, as in the original. */
void __cdecl re_Matrix_GetCol2(uint32_t *x, uint32_t *y, uint32_t *z)
{
    SYS_COV();
    *x = MEM(uint32_t *, 0x4cf24c)[0x24 / 4];
    *y = MEM(uint32_t *, 0x4cf24c)[0x28 / 4];
    *z = MEM(uint32_t *, 0x4cf24c)[0x2c / 4];
}

/* 0x40e9e0 Matrix_SetDiagDefault: zero the current matrix except the diagonal (0x0, 0x10, 0x20)
 * = (-176.0, -160.0, 160.0) (0xc3300000, 0xc3200000, 0x43200000). */
void __cdecl re_Matrix_SetDiagDefault(void)
{
    SYS_COV();
    MEM(uint32_t *, 0x4cf24c)[0] = 0xc3300000u;
    MEM(uint32_t *, 0x4cf24c)[3] = 0;
    MEM(uint32_t *, 0x4cf24c)[6] = 0;
    MEM(uint32_t *, 0x4cf24c)[1] = 0;
    MEM(uint32_t *, 0x4cf24c)[4] = 0xc3200000u;
    MEM(uint32_t *, 0x4cf24c)[7] = 0;
    MEM(uint32_t *, 0x4cf24c)[2] = 0;
    MEM(uint32_t *, 0x4cf24c)[5] = 0;
    MEM(uint32_t *, 0x4cf24c)[8] = 0x43200000u;
}

/* 0x40ea40 Matrix_SetDiag(a, b, c): same as above with the diagonal given (raw float bits). */
void __cdecl re_Matrix_SetDiag(uint32_t a, uint32_t b, uint32_t c)
{
    SYS_COV();
    MEM(uint32_t *, 0x4cf24c)[0] = a;
    MEM(uint32_t *, 0x4cf24c)[3] = 0;
    MEM(uint32_t *, 0x4cf24c)[6] = 0;
    MEM(uint32_t *, 0x4cf24c)[1] = 0;
    MEM(uint32_t *, 0x4cf24c)[4] = b;
    MEM(uint32_t *, 0x4cf24c)[7] = 0;
    MEM(uint32_t *, 0x4cf24c)[2] = 0;
    MEM(uint32_t *, 0x4cf24c)[5] = 0;
    MEM(uint32_t *, 0x4cf24c)[8] = c;
}

/* ---------------------------------------------------------------------------------------------------
 * Light fade (16-bit RGB level at 0x45fb78/7c/80, frames left 0x45fb74, direction byte 0x45fb70,
 * per-frame step 0x45fb84 = 256 / frames).  The four starters differ only in direction and start level;
 * a frame count of 0 divides by zero exactly like the original idiv. */
#define LF_DIR   M8(0x45fb70)
#define LF_LEFT  M16(0x45fb74)
#define LF_R     MEM(int16_t, 0x45fb78)
#define LF_G     MEM(int16_t, 0x45fb7c)
#define LF_B     MEM(int16_t, 0x45fb80)
#define LF_STEP  MEM(int16_t, 0x45fb84)

/* 0x40ece0: fade down from 0x100 on all channels over n frames. */
void __cdecl re_LightFade_StartDown100(uint16_t n)
{
    SYS_COV();
    LF_R = 0x100;
    LF_DIR = 0;
    LF_G = 0x100;
    LF_B = 0x100;
    LF_LEFT = n;
    LF_STEP = (int16_t)(0x100 / (int)n);
}

/* 0x40ed30: fade up from 0xffff (-1) over n frames. */
void __cdecl re_LightFade_StartUpFFFF(uint16_t n)
{
    SYS_COV();
    LF_LEFT = n;
    LF_STEP = (int16_t)(0x100 / (int)n);
    LF_DIR = 1;
    LF_R = (int16_t)0xffff;
    LF_G = (int16_t)0xffff;
    LF_B = (int16_t)0xffff;
}

/* 0x40ed70: fade up from 0xff00 over n frames. */
void __cdecl re_LightFade_StartUpFF00(uint16_t n)
{
    SYS_COV();
    LF_LEFT = n;
    LF_STEP = (int16_t)(0x100 / (int)n);
    LF_DIR = 1;
    LF_R = (int16_t)0xff00;
    LF_G = (int16_t)0xff00;
    LF_B = (int16_t)0xff00;
}

/* 0x40edb0: fade down from 1 over n frames. */
void __cdecl re_LightFade_StartDown1(uint16_t n)
{
    SYS_COV();
    LF_LEFT = n;
    LF_STEP = (int16_t)(0x100 / (int)n);
    LF_DIR = 0;
    LF_R = 1;
    LF_G = 1;
    LF_B = 1;
}

/* 0x40edf0 LightFade_Step: per-frame; while frames remain, add/subtract the step on r/g/b (16-bit
 * wrap), count down, and push the level to the renderer with Gfx_SetLight. */
void __cdecl re_LightFade_Step(void)
{
    SYS_COV();
    uint16_t left = LF_LEFT;
    if (left != 0) {
        int16_t step = LF_STEP;
        int16_t r, g, b;
        if (LF_DIR == 0) {
            r = (int16_t)(LF_R - step);
            g = (int16_t)(LF_G - step);
            b = (int16_t)(LF_B - step);
        } else {
            r = (int16_t)(LF_R + step);
            g = (int16_t)(LF_G + step);
            b = (int16_t)(LF_B + step);
        }
        LF_R = r;
        LF_G = g;
        LF_B = b;
        LF_LEFT = (uint16_t)(left - 1);
        Gfx_SetLight(r, g, b);
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x40e870 Camera_SetDefaultOrient: FUN_00424140(-0.0066.., 0.1150.., 0.1078.., 10, 10) with the
 * float bits pushed raw (0xbbda76d9, 0x3debbf51, 0x3ddcbab6). */
void __cdecl re_Camera_SetDefaultOrient(void)
{
    SYS_COV();
    CALL(void, __cdecl, 0x424140, (uint32_t, uint32_t, uint32_t, int, int))(0xbbda76d9u, 0x3debbf51u, 0x3ddcbab6u, 10, 10);
}

/* 0x40e8d0 Camera_PlaceByTimer: pick player-block index 2 (timer < 60), 0 (60..119 -> 1, else 0) from
 * 0x4db984, then set the two position floats 0x4db8b8/0x4db8c0 from the 0x5d0-byte block at 0x52bc50
 * (+0 and +8) offset by -1.63 / +0.94, and tail-call 0x424380 (its return value is passed on). */
uint32_t __cdecl re_Camera_PlaceByTimer(void)
{
    SYS_COV();
    int32_t t = MEM(int32_t, 0x4db984);
    uint32_t i = 2;
    if (t >= 0x3c)
        i = (t < 0x78);
    float x = MEM(float, 0x52bc50 + i * 0x5d0) - MEM(float, 0x44d238);
    float z = MEM(float, 0x52bc58 + i * 0x5d0) + MEM(float, 0x44d23c);
    MEM(float, 0x4db8b8) = x;
    MEM(float, 0x4db8c0) = z;
    return FUN_00424380();
}

/* ---------------------------------------------------------------------------------------------------
 * 0x40c790 Obj_SetSlotPos: unless the linked record (+0x3c) has byte[1] == 1, store into the linked
 * block (+0xc): +0x10 = slot*22 - 11, +0x14 = (+0x10)*8 - 176 (int16 each). */
void __cdecl re_Obj_SetSlotPos(uint8_t *o)
{
    SYS_COV();
    if (MEM(uint8_t *, o + 0x3c)[1] != 1) {
        MEM(int16_t, MEM(uint32_t, o + 0xc) + 0x10) = (int16_t)((int8_t)o[0] * 0x16 - 0xb);
        MEM(int16_t, MEM(uint32_t, o + 0xc) + 0x14) = (int16_t)(MEM(int16_t, MEM(uint32_t, o + 0xc) + 0x10) * 8 - 0xb0);
    }
}

/* 0x40d3e0 Hud_SpawnSlot: find the first free slot (+0x18 == 0) among 20 28-byte records at 0x52b9a0
 * and fill it from the player record `o` (o[0] = side, o[0x3a] = row) and the tables 0x459538
 * (dword), 0x459556 / 0x459578 (int16), 0x45958c (dword), 0x459587 (int8). */
void __cdecl re_Hud_SpawnSlot(int8_t *o)
{
    SYS_COV();
    uint8_t *s = (uint8_t *)0x52b9a0;
    uint8_t n = 0;
    do {
        if (MEM(uint32_t, s + 0x18) == 0) {
            int row = o[0x3a];
            MEM(uint32_t, s + 0x18) = MEM(uint32_t, 0x459538 + row * 4);
            int xi = MEM(int16_t, 0x459556 + (o[0] + o[0x3a] * 2) * 2) - 0xb0;
            MEM(float, s) = (float)xi;
            int yi = MEM(int16_t, 0x459578 + o[0x3a] * 2) * 8 - 0x78;
            MEM(float, s + 4) = (float)yi;
            MEM(uint32_t, s + 8) = MEM(uint32_t, 0x45958c + o[0] * 4);
            MEM(uint32_t, s + 0xc) = 0xc1960000u;
            MEM(uint32_t, s + 0x10) = 0x3ff00000u;
            MEM(int16_t, s + 0x14) = (int16_t)((o[0] + 1) * 0x8000);
            MEM(int16_t, s + 0x16) = (int16_t)(MEM(int8_t, 0x459587 + o[0]) * 0x1800);
            return;
        }
        n++;
        s += 0x1c;
    } while ((int8_t)n < 0x14);
}

/* ---------------------------------------------------------------------------------------------------
 * 0x40efc0 Sfx_PlayPairSeries(flag): five calls to 0x429900(id, 0x19, 1) + 0x429ac0(): ids 7,9,..15
 * (flag == 0) or 35,33,..27 (flag != 0). */
void __cdecl re_Sfx_PlayPairSeries(int8_t flag)
{
    SYS_COV();
    uint8_t i = 1;
    if (flag == 0) {
        do {
            uint16_t id = (uint16_t)(i * 2 + 5);
            i++;
            FUN_00429900(id, 0x19, 1);
            FUN_00429ac0();
        } while (i < 6);
        return;
    }
    do {
        uint16_t id = (uint16_t)(0x25 - i * 2);
        i++;
        FUN_00429900(id, 0x19, 1);
        FUN_00429ac0();
    } while (i < 6);
}

/* 0x40f410 Sfx_PlayStartA: 0x429900(5, 0xc, 1) then 0x429a20(0x457898, 0). */
void __cdecl re_Sfx_PlayStartA(void)
{
    SYS_COV();
    FUN_00429900(5, 0xc, 1);
    FUN_00429a20(0x457898, 0);
}

/* 0x40f740 Sfx_PlayPlayerCue(o): 0x429900(o[0]*37 - 36, 0x14, 1) then 0x429ac0() (tail call in the
 * original; here a normal call, the return value is unused). */
void __cdecl re_Sfx_PlayPlayerCue(int8_t *o)
{
    SYS_COV();
    FUN_00429900((uint16_t)(o[0] * 0x25 - 0x24), 0x14, 1);
    FUN_00429ac0();
}

/* ---------------------------------------------------------------------------------------------------
 * 0x40e4b0 Cd_CheckDisc: loop Cd_FindDrive (result in 0x52b8d8); while no game disc is found show the
 * "insert CD" dialog (template id table 0x4595b8[*0x52b8dc], dialog proc 0x40e520).  Returns 1 when a
 * drive was found, -1 when the dialog was cancelled (result 0), 0 when result != 0 and the dialog
 * set 0x459648 == 2 (continue without disc; 0x52b8d8 = 0).  The DialogBoxParamA IAT pointer is loaded
 * once (0x807430) before the loop. */
int __cdecl re_Cd_CheckDisc(void)
{
    SYS_COV();
    INT_PTR (WINAPI *dlg)(HINSTANCE, LPCSTR, HWND, DLGPROC, LPARAM) = MEM(void *, 0x807430);
    for (;;) {
        int d = Cd_FindDrive();
        HINSTANCE hi = MEM(HINSTANCE, 0x52b8c0);
        HWND wnd = MEM(HWND, 0x52b87c);
        MEM(int32_t, 0x52b8d8) = d;
        if (d != -1)
            return 1;
        INT_PTR r = dlg(hi, MEM(LPCSTR, 0x4595b8 + MEM(int32_t, 0x52b8dc) * 4), wnd, (DLGPROC)(uintptr_t)0x40e520, 0);
        int32_t flag = MEM(int32_t, 0x459648);
        if (r != 0 && flag == 2) {
            MEM(int32_t, 0x52b8d8) = 0;
            return 0;
        }
        if (r == 0)
            return -1;
    }
}
