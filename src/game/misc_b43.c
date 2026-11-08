/* Lane MISC batch misc-b43 (proving-ground coverage): 19 functions that only run in the Proving Ground recording (game modes 0xb/0xc).
 *
 *  - 0x401000..0x4014f0: HUD helpers drawn through Gfx_DrawSprite (0x4459d0, (rect*, attr*, 2)) / Gfx_DrawSaturnRect (0x445820):
 *    life icons, life gauges, the mm:ss style digit counter, flash overlay, target marker and the corner frame.
 *  - 0x409500, 0x416a40, 0x416bb0, 0x417a20, 0x417a50: Proving Ground mode / setup code. 0x417a50 increments an uninitialised stack slot
 *    ([esp+0x1c] of its frame) and passes it to 0x42c470, and all of these call into code whose own frames read stale stack, so
 *    they are verbatim naked-asm ports (calls through a memory table so no register is disturbed); 0x409500 and 0x416bb0 end
 *    with a tail `jmp 0x418ad0` which is kept as such.
 *  - x87: 0x401420 and 0x4110b0 keep the intermediate sums in long double (the originals never round them before the store). */
#pragma GCC optimize ("excess-precision=standard")
#include <windows.h>
#include "sys.h"

#define MEM32(a)  MEM(int32_t, a)
#define SPR(d, s) Gfx_DrawSprite((const float *)(uintptr_t)(d), (const uint16_t *)(uintptr_t)(s), 2)
#define KF(a)     MEM(float, a)
#define TICK      MEM(uint32_t, 0x4dcdb4)

/* 0x401000 Pg_DrawLivesIcons: up to 5 life icons per player (0x44f020.. for player 1 from 0x4d4564, 0x44f130.. for player 2 from
 * 0x4d458c), 16 bytes apart. Player 1's icon blinks (0x4861b0 / 0x4861c0 every other tick) in mode 0xb when 0x4d45e4 is set. */
void __cdecl re_Pg_DrawLivesIcons(void)
{
    int32_t n = MEM32(0x4d4564);
    uint32_t src, dst;
    if (n >= 5) n = 5;
    if (MEM32(0x4d45e4) == 0 || MEM(uint16_t, 0x4cf120) != 0xb)
        src = 0x4861b0;
    else
        src = (TICK & 1) ? 0x4861b0 : 0x4861c0;
    for (dst = 0x44f020; n > 0; n--, dst += 0x10) SPR(dst, src);

    n = MEM32(0x4d458c);
    if (n >= 5) n = 5;
    for (dst = 0x44f130; n > 0; n--, dst += 0x10) SPR(dst, 0x4861b0);
}

/* one life gauge: `cur` full cells (0x4860f0), up to `max` empty ones (0x486100), then a half/partial cell for kind 1 / 2 */
static void life_gauge(int32_t max, int32_t cur, int32_t kind, uint32_t base)
{
    int32_t full = 0, n;
    uint32_t dst;
    if (max >= 10) max = 10;
    if (cur >= 10) cur = 10;
    if (cur > 0) {
        for (dst = base, n = cur; n != 0; n--, dst += 0x10) SPR(dst, 0x4860f0);
        full = cur;
    }
    if (full < max) {
        n = max - full;
        dst = base + full * 0x10;
        full += n;
        for (; n != 0; n--, dst += 0x10) SPR(dst, 0x486100);
    }
    if (kind == 1)
        SPR(base + full * 0x10, 0x486110);
    else if (kind == 2)
        SPR(base + full * 0x10, 0x486120);
}

/* 0x4010d0 Pg_DrawLifeGauges: player 1 (only when 0x489d8c, i.e. two-player layout: 0x4d4568 max, 0x4d456c cur, 0x4d4570 kind, row at
 * 0x44f070) and player 2 (0x4d4590/0x4d4594/0x4d4598, row at 0x44f180) */
void __cdecl re_Pg_DrawLifeGauges(void)
{
    if (MEM32(0x489d8c) != 0) life_gauge(MEM32(0x4d4568), MEM32(0x4d456c), MEM32(0x4d4570), 0x44f070);
    life_gauge(MEM32(0x4d4590), MEM32(0x4d4594), MEM32(0x4d4598), 0x44f180);
}

/* 0x401240 Pg_DrawTimeDigits(t): t in hundredths; digit sprites from the table of pointers at 0x44f2a0 (index 10 = separator) for
 * "TT:TT" at 0x44f240..0x44f280 (the tens digit of the first pair is omitted when 0), then the status icon at 0x44f290 */
void __cdecl re_Pg_DrawTimeDigits(int32_t t)
{
    int32_t h = t / 100;
    int32_t r = t % 100;
    if (h / 10 != 0) SPR(0x44f240, MEM(uint32_t, 0x44f2a0 + ((h / 10) % 10) * 4));
    SPR(0x44f250, MEM(uint32_t, 0x44f2a0 + (h % 10) * 4));
    SPR(0x44f260, MEM(uint32_t, 0x44f2c8));
    SPR(0x44f270, MEM(uint32_t, 0x44f2a0 + (r / 10) * 4));
    SPR(0x44f280, MEM(uint32_t, 0x44f2a0 + (r % 10) * 4));
    if (MEM(uint8_t, MEM(uint32_t, 0x786aa0) + 1) == 0)
        SPR(0x44f290, 0x486180);
    else
        SPR(0x44f290, 0x486190);
}

/* 0x401340 Pg_DrawFlash: while 0x4d4548 is set, odd value: draw the flash rect (192,112)-(448,368) and clear the light; even: dim it */
void __cdecl re_Pg_DrawFlash(void)
{
    uint32_t r[4] = { 0x43400000, 0x42e00000, 0x43e00000, 0x43b80000 };
    uint32_t f = MEM(uint32_t, 0x4d4548);
    if (f != 0) {
        if (f & 1) {
            SPR(r, 0x461f50);
            Gfx_SetLight(0, 0, 0);
            return;
        }
        Gfx_SetLight(0x40, -0x40, -0x40);
    }
}

/* 0x4013b0 Pg_DrawBackdrop: the fixed rect (192,112)-(448,368) with attr 0x461f50 */
void __cdecl re_Pg_DrawBackdrop(void)
{
    uint32_t r[4] = { 0x43400000, 0x42e00000, 0x43e00000, 0x43b80000 };
    SPR(r, 0x461f50);
}

/* 0x4013f0 Pg_DrawTimeFromTicks: ticks (0x4d453c) at 30/s -> hundredths -> Pg_DrawTimeDigits */
void __cdecl re_Pg_DrawTimeFromTicks(void)
{
    re_Pg_DrawTimeDigits((MEM32(0x4d453c) * 100) / 0x1e);
}

/* 0x401420 Pg_DrawTargetMarker: clear 0x4d45f8; find the first live object (0x52bbe0 + n*0x5d0, 10 slots; +0 set, +0x4ce == 7, +0xa0 set)
 * and, on odd ticks, draw a box around its screen position (+0x98,+0x9c) with Gfx_DrawSaturnRect; 0x4d45f8 = 1 when found. */
void __cdecl re_Pg_DrawTargetMarker(void)
{
    uint8_t *p;
    float rect[4];
    MEM32(0x4d45f8) = 0;
    for (p = (uint8_t *)0x52bbe0; p < (uint8_t *)0x52f600; p += 0x5d0) {
        if (p[0] != 0 && p[0x4ce] == 7 && p[0xa0] != 0) {
            long double a = (long double)*(float *)(p + 0x98) + KF(0x44d010);
            long double b = (long double)*(float *)(p + 0x9c) + KF(0x44d014);
            rect[0] = (float)(a - KF(0x44d018));
            rect[2] = (float)(a + KF(0x44d018));
            rect[1] = (float)(b - KF(0x44d01c));
            rect[3] = (float)(b - KF(0x44d018));
            if (TICK & 1) Gfx_DrawSaturnRect(rect, (const uint16_t *)0x486270, 2);
            MEM32(0x4d45f8) = 1;
            return;
        }
    }
}

/* 0x4014f0 Pg_DrawCornerFrame: while 0x4d45e4 is set, four 60x60 corner sprites of the 640x480 screen (attr tables 0x4861d0.. on odd
 * ticks, 0x486210.. on even ones) and a sound cue (0xa02902ff) every 16th call of the counter at 0x44f2cc; counter reset otherwise */
void __cdecl re_Pg_DrawCornerFrame(void)
{
    static const uint32_t init[16] = {
        0, 0, 0x42700000, 0x42700000,   0x44110000, 0, 0x44200000, 0x42700000,
        0, 0x43d20000, 0x42700000, 0x43f00000,   0x44110000, 0x43d20000, 0x44200000, 0x43f00000 };
    uint32_t v[16];
    uint32_t odd, n;
    memcpy(v, init, sizeof v);
    if (MEM32(0x4d45e4) == 0) {
        MEM32(0x44f2cc) = 0;
        return;
    }
    odd = TICK & 1;
    SPR(&v[0], odd ? 0x4861f0 : 0x486230);
    SPR(&v[4], odd ? 0x4861d0 : 0x486210);
    SPR(&v[8], odd ? 0x486200 : 0x486240);
    SPR(&v[12], odd ? 0x4861e0 : 0x486220);
    n = MEM(uint32_t, 0x44f2cc);
    if ((n & 0xf) == 0) {
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa02902ff);
        n = MEM(uint32_t, 0x44f2cc);
    }
    MEM(uint32_t, 0x44f2cc) = n + 1;
}

/* 0x40a8c0 Tex_UploadFromMemory(a1..a5, slot): release the slot's two GlobalAlloc'd blocks (slot * 32 + 0x52f610 / +4, through the
 * EXE's IAT GlobalFree), call the HGL upload slot (0x52b868, stdcall) and remember the six arguments in the slot record. Returns a3
 * (eax is left holding it). */
uint32_t __cdecl re_Tex_UploadFromMemory(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t slot)
{
    uint8_t *ent = (uint8_t *)(uintptr_t)(0x52f610 + (slot << 5));
    BOOL (__stdcall *gfree)(void *) = (BOOL (__stdcall *)(void *))(uintptr_t)MEM(uint32_t, 0x8072f4);
    if (*(void **)(ent + 0)) { gfree(*(void **)(ent + 0)); *(void **)(ent + 0) = 0; }
    if (*(void **)(ent + 4)) { gfree(*(void **)(ent + 4)); *(void **)(ent + 4) = 0; }
    ((void (__stdcall *)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))(uintptr_t)MEM(uint32_t, 0x52b868))(a1, a2, a3, a4, a5, slot);
    *(uint32_t *)(ent + 8) = a1;
    *(uint32_t *)(ent + 0xc) = a2;
    *(uint32_t *)(ent + 0x10) = a3;
    *(uint32_t *)(ent + 0x14) = a4;
    *(uint32_t *)(ent + 0x18) = a5;
    *(uint32_t *)(ent + 0x1c) = slot;
    return a3;
}

/* 0x4110b0 Menu_DrawCursorPair: two sprites whose rects are computed from the selection index 0x4cebc8 (rows 4 - sel and sel + 4):
 * A = K0*i + K1, B = i*K2 + K3, rect = { K5 - K4*A, K6/K7 - K4*B, A + rect.x, B + rect.y } with the constants at 0x44d2b8..0x44d2d4.
 * A and B stay unrounded (long double) until the stores, like the original's x87 stack. */
static void cursor_rect(int32_t i, float k6, uint32_t attr)
{
    float r[4];
    long double fi = (long double)i;
    long double A = (long double)KF(0x44d2b8) * fi + KF(0x44d2bc);
    long double B = fi * KF(0x44d2c0) + KF(0x44d2c4);
    r[0] = (float)(KF(0x44d2cc) - (long double)KF(0x44d2c8) * A);
    r[1] = (float)(k6 - (long double)KF(0x44d2c8) * B);
    r[2] = (float)(A + r[0]);
    r[3] = (float)(B + r[1]);
    Gfx_DrawSprite(r, (const uint16_t *)(uintptr_t)attr, 0);
}
void __cdecl re_Menu_DrawCursorPair(void)
{
    cursor_rect(4 - MEM32(0x4cebc8), KF(0x44d2d0), 0x46f788);
    cursor_rect(MEM32(0x4cebc8) + 4, KF(0x44d2d4), 0x46f7a8);
}

/* 0x411310 Mode_ExitToTitle: player 1 state 2, flag 1, 0x4cf1b4 = 0xb, mode 0 */
void __cdecl re_Mode_ExitToTitle(void)
{
    MEM(uint8_t, 0x4cf1c1) = 2;
    MEM(uint8_t, 0x4cf205) = 1;
    MEM(uint16_t, 0x4cf1b4) = 0xb;
    MEM(uint16_t, 0x4cf120) = 0;
}

/* 0x41bfd0 Stage_CopySeed: 0x4ea1f8 = 0x4d4554 (value also left in eax) */
uint32_t __cdecl re_Stage_CopySeed(void)
{
    uint32_t v = MEM(uint32_t, 0x4d4554);
    MEM(uint32_t, 0x4ea1f8) = v;
    return v;
}

/* 0x417d70 Pg_CheckAllDone: counts the entries (8 bytes apart from 0x52b330, int16 count at 0x52b43e) whose first byte is 1;
 * with none left sets 0x4d4510 */
void __cdecl re_Pg_CheckAllDone(void)
{
    int32_t n = MEM(int16_t, 0x52b43e), live = 0;
    const uint8_t *e = (const uint8_t *)0x52b330;
    for (; n > 0; n--, e += 8)
        if (*e == 1) live++;
    if (live == 0) MEM32(0x4d4510) = 1;
}

/* 0x41e230 Net_SyncWord(a): net-play stage-sync check. With 0x489d8c clear returns a. Otherwise builds
 * (a & 0xff) << 12 | mode | 0x80000100 into 0x4dd158 and compares the two peer words 0x4dd150 / 0x4dd154 (low 12 bits and bit 31)
 * with it; any mismatch returns 0 (the first one also wsprintfA's a debug line into a local buffer), a match returns the merged
 * ((peer150 & 0xff000) >> 8 | peer154 & 0xff000) >> 4. */
uint32_t __cdecl re_Net_SyncWord(uint32_t a)
{
    char buf[0x50];
    uint32_t mode, mine, other, peer;
    if (MEM32(0x489d8c) == 0) return a;
    mode = MEM(uint16_t, 0x4cf120) & 0xff;
    peer = MEM(uint32_t, 0x4dd154) & 0x80000fff;
    mine = ((a & 0xff) << 12) | mode | 0x80000100;
    mode |= 0x80000100;
    MEM(uint32_t, 0x4dd158) = mine;
    other = MEM(uint32_t, 0x4dd150) & 0x80000fff;
    if (peer != other) {
        ((int (__cdecl *)(char *, const char *, ...))(uintptr_t)MEM(uint32_t, 0x807458))(buf, (const char *)0x475cf4, MEM(uint32_t, 0x4dd150), MEM(uint32_t, 0x4dd154));
        return 0;
    }
    if (mode != other) return 0;
    if (mode != peer) return 0;
    return (((MEM(uint32_t, 0x4dd150) & 0xff000) >> 8) | (MEM(uint32_t, 0x4dd154) & 0xff000)) >> 4;
}


/* 0x417a50 Pg_SpawnTargets(n): verbatim naked port (see header): shuffles the target slot order with rand (0x4050b0), picks per-slot sprites, sorts by distance (sqrt 0x4050f0) and fills the 0x52b330 target table (8 bytes/entry) and 0x52b1a0 records, then 0x42c470 / 0x42c480. */
uint32_t re_b43_a50_tbl[] = { 0x4050b0, 0x4050f0, 0x42c470, 0x42c480 };
__attribute__((naked)) void __cdecl re_Pg_SpawnTargets(void)
{
    __asm__ volatile (
            ".intel_syntax noprefix\n"
            "sub esp,0x88\n"
            "xor ecx,ecx\n"
            "mov WORD PTR [esp+0x2],cx\n"
            "push ebx\n"
            "mov DWORD PTR [esp+0x10],ecx\n"
            "push esi\n"
            "push edi\n"
            "mov esi,DWORD PTR ds:0x4d460c\n"
            "push ebp\n"
            "dec esi\n"
            "mov eax,ds:0x4d460c\n"
            "mov edi,0x64\n"
            "shl eax,0x2\n"
            "mov DWORD PTR [esp+0x20],ecx\n"
            "lea edx,[eax+eax*2]\n"
            "lea eax,[edx+edx*4]\n"
            "cdq\n"
            "idiv edi\n"
            "xor di,di\n"
            "mov ebp,eax\n"
            "mov eax,ds:0x4d45b4\n"
            "mov edx,DWORD PTR ds:0x4d4654\n"
            "mov ebx,DWORD PTR [edx+eax*4]\n"
            "mov eax,ds:0x4d460c\n"
            "mov DWORD PTR [esp+0x24],ebx\n"
            "cmp eax,ecx\n"
            "jle .Lb43_a50_417ac9\n"
            ".Lb43_a50_417aa6:\n"
            "movsx eax,di\n"
            "cmp DWORD PTR ds:0x4d4540,eax\n"
            "je .Lb43_a50_417aba\n"
            "movsx edx,cx\n"
            "inc cx\n"
            "mov DWORD PTR [esp+edx*4+0x5c],eax\n"
            ".Lb43_a50_417aba:\n"
            "inc di\n"
            "mov edx,DWORD PTR ds:0x4d460c\n"
            "movsx eax,di\n"
            "cmp eax,edx\n"
            "jl .Lb43_a50_417aa6\n"
            ".Lb43_a50_417ac9:\n"
            "xor di,di\n"
            "test esi,esi\n"
            "jle .Lb43_a50_417af8\n"
            ".Lb43_a50_417ad0:\n"
            "call dword ptr [_re_b43_a50_tbl+0]\n"
            "cdq\n"
            "idiv esi\n"
            "movsx eax,di\n"
            "inc di\n"
            "mov ebx,DWORD PTR [esp+edx*4+0x5c]\n"
            "mov ecx,DWORD PTR [esp+eax*4+0x5c]\n"
            "mov DWORD PTR [esp+eax*4+0x5c],ebx\n"
            "lea eax,[esp+eax*4+0x5c]\n"
            "movsx eax,di\n"
            "mov DWORD PTR [esp+edx*4+0x5c],ecx\n"
            "cmp eax,esi\n"
            "jl .Lb43_a50_417ad0\n"
            ".Lb43_a50_417af8:\n"
            "mov ecx,DWORD PTR ds:0x4d45b8\n"
            "mov eax,ds:0x4d4600\n"
            "lea ecx,[ecx+ecx*2]\n"
            "mov edx,DWORD PTR [eax+ecx*4]\n"
            "lea ecx,[eax+ecx*4]\n"
            "mov DWORD PTR [esp+0x14],edx\n"
            "nop\n"
            "mov eax,DWORD PTR [ecx+0x4]\n"
            "mov ecx,DWORD PTR [ecx+0x8]\n"
            "xor si,si\n"
            "mov DWORD PTR [esp+0x28],eax\n"
            "mov DWORD PTR [esp+0x2c],ecx\n"
            "call dword ptr [_re_b43_a50_tbl+0]\n"
            "cdq\n"
            "idiv ebp\n"
            "mov DWORD PTR [esp+0x18],edx\n"
            "test ebp,ebp\n"
            "jle .Lb43_a50_417b91\n"
            ".Lb43_a50_417b32:\n"
            "mov edx,DWORD PTR [esp+0x24]\n"
            "mov ecx,DWORD PTR [esp+0x18]\n"
            "movsx edi,si\n"
            "cmp ecx,edi\n"
            "mov eax,DWORD PTR [esp+edi*4+0x5c]\n"
            "mov ebx,DWORD PTR [edx+eax*4]\n"
            "jne .Lb43_a50_417b66\n"
            "mov eax,DWORD PTR [esp+0x9c]\n"
            "cmp eax,0x1\n"
            "jle .Lb43_a50_417b66\n"
            "add ebx,0x6c\n"
            "mov eax,DWORD PTR [esp+0x20]\n"
            "inc eax\n"
            "mov DWORD PTR [esp+edi*4+0x30],ebx\n"
            "mov DWORD PTR [esp+0x20],eax\n"
            "jmp .Lb43_a50_417b88\n"
            ".Lb43_a50_417b66:\n"
            "call dword ptr [_re_b43_a50_tbl+0]\n"
            "cdq\n"
            "mov ecx,0x3\n"
            "idiv ecx\n"
            "shl edx,0x2\n"
            "mov ecx,DWORD PTR [esp+0x1c]\n"
            "inc ecx\n"
            "mov DWORD PTR [esp+0x1c],ecx\n"
            "lea eax,[edx+edx*8]\n"
            "add eax,ebx\n"
            "mov DWORD PTR [esp+edi*4+0x30],eax\n"
            ".Lb43_a50_417b88:\n"
            "inc si\n"
            "movsx eax,si\n"
            "cmp eax,ebp\n"
            "jl .Lb43_a50_417b32\n"
            ".Lb43_a50_417b91:\n"
            "mov edx,DWORD PTR [esp+0x24]\n"
            "mov ecx,DWORD PTR ds:0x4d4540\n"
            "shl ecx,0x2\n"
            "movsx eax,si\n"
            "xor si,si\n"
            "lea ecx,[ecx+ecx*8]\n"
            "add ecx,DWORD PTR [edx+0x2c]\n"
            "inc ebp\n"
            "mov DWORD PTR [esp+eax*4+0x30],ecx\n"
            "xor eax,eax\n"
            "mov al,BYTE PTR [ecx+0x4]\n"
            "test ebp,ebp\n"
            "mov DWORD PTR [esp+0x18],eax\n"
            "jle .Lb43_a50_417c0c\n"
            ".Lb43_a50_417bbc:\n"
            "fld DWORD PTR [esp+0x14]\n"
            "fld DWORD PTR [esp+0x28]\n"
            "fld DWORD PTR [esp+0x2c]\n"
            "movsx eax,si\n"
            "inc si\n"
            "sub esp,0x4\n"
            "lea edi,[eax*4+0x0]\n"
            "mov eax,DWORD PTR [esp+eax*4+0x34]\n"
            "fsub DWORD PTR [eax+0x14]\n"
            "fxch st(2)\n"
            "fsub DWORD PTR [eax+0xc]\n"
            "fxch st(1)\n"
            "fsub DWORD PTR [eax+0x10]\n"
            "fxch st(2)\n"
            "fmul st(0),st\n"
            "fxch st(2)\n"
            "fmul st(0),st\n"
            "faddp st(2),st\n"
            "fmul st(0),st\n"
            "faddp st(1),st\n"
            "fstp DWORD PTR [esp]\n"
            "call dword ptr [_re_b43_a50_tbl+4]\n"
            "fstp DWORD PTR [esp+edi*1+0x60]\n"
            "movsx eax,si\n"
            "add esp,0x4\n"
            "cmp eax,ebp\n"
            "jl .Lb43_a50_417bbc\n"
            ".Lb43_a50_417c0c:\n"
            "mov WORD PTR [esp+0x14],0x0\n"
            "test ebp,ebp\n"
            "jle .Lb43_a50_417c73\n"
            ".Lb43_a50_417c17:\n"
            "mov cx,WORD PTR [esp+0x14]\n"
            "movsx edx,cx\n"
            "cmp edx,ebp\n"
            "jge .Lb43_a50_417c65\n"
            ".Lb43_a50_417c23:\n"
            "movsx eax,cx\n"
            "fld DWORD PTR [esp+eax*4+0x5c]\n"
            "fcomp DWORD PTR [esp+edx*4+0x5c]\n"
            "lea edi,[eax*4+0x0]\n"
            "fnstsw ax\n"
            "test ah,0x1\n"
            "je .Lb43_a50_417c5c\n"
            "mov eax,DWORD PTR [esp+edx*4+0x30]\n"
            "mov ebx,DWORD PTR [esp+edx*4+0x5c]\n"
            "mov esi,DWORD PTR [esp+edi*1+0x30]\n"
            "mov DWORD PTR [esp+edx*4+0x30],esi\n"
            "mov esi,DWORD PTR [esp+edi*1+0x5c]\n"
            "mov DWORD PTR [esp+edx*4+0x5c],esi\n"
            "mov DWORD PTR [esp+edi*1+0x30],eax\n"
            "mov DWORD PTR [esp+edi*1+0x5c],ebx\n"
            ".Lb43_a50_417c5c:\n"
            "inc cx\n"
            "movsx eax,cx\n"
            "cmp eax,ebp\n"
            "jl .Lb43_a50_417c23\n"
            ".Lb43_a50_417c65:\n"
            "inc WORD PTR [esp+0x14]\n"
            "movsx eax,WORD PTR [esp+0x14]\n"
            "cmp eax,ebp\n"
            "jl .Lb43_a50_417c17\n"
            ".Lb43_a50_417c73:\n"
            "xor dx,dx\n"
            "mov eax,0x52b330\n"
            "test ebp,ebp\n"
            "jle .Lb43_a50_417cf5\n"
            ".Lb43_a50_417c7f:\n"
            "movsx esi,dx\n"
            "mov BYTE PTR [eax],0x1\n"
            "mov BYTE PTR [eax+0x1],0xff\n"
            "lea ecx,[esi*4+0x0]\n"
            "mov esi,DWORD PTR [esp+esi*4+0x30]\n"
            "mov BYTE PTR [eax+0x2],0x0\n"
            "lea edi,[ecx+ecx*8+0x52b1a0]\n"
            "lea ebx,[ecx+ecx*8]\n"
            "mov ecx,0x9\n"
            "rep movsd\n"
            "mov esi,DWORD PTR ds:0x489d8c\n"
            "test esi,esi\n"
            "je .Lb43_a50_417cdb\n"
            "xor ecx,ecx\n"
            "mov esi,DWORD PTR [esp+0x18]\n"
            "mov cl,BYTE PTR [ebx+0x52b1a4]\n"
            "cmp ecx,esi\n"
            "jne .Lb43_a50_417cdb\n"
            "mov BYTE PTR [ebx+0x52b1a4],0x35\n"
            "mov ecx,DWORD PTR ds:0x489d88\n"
            "test ecx,ecx\n"
            "jne .Lb43_a50_417cdb\n"
            "mov BYTE PTR [ebx+0x52b1a4],0x34\n"
            ".Lb43_a50_417cdb:\n"
            "inc dx\n"
            "add ebx,0x52b1a0\n"
            "inc WORD PTR [esp+0x12]\n"
            "mov DWORD PTR [eax+0x4],ebx\n"
            "movsx ecx,dx\n"
            "add eax,0x8\n"
            "cmp ecx,ebp\n"
            "jl .Lb43_a50_417c7f\n"
            ".Lb43_a50_417cf5:\n"
            "mov BYTE PTR ds:0x52b1a3,0x14\n"
            "mov eax,DWORD PTR [esp+0x1c]\n"
            "push eax\n"
            "call dword ptr [_re_b43_a50_tbl+8]\n"
            "mov eax,DWORD PTR [esp+0x24]\n"
            "add esp,0x4\n"
            "push eax\n"
            "call dword ptr [_re_b43_a50_tbl+12]\n"
            "mov ax,WORD PTR [esp+0x16]\n"
            "add esp,0x4\n"
            "mov ds:0x52b43e,ax\n"
            "mov edx,DWORD PTR ds:0x4cf164\n"
            "xor ecx,ecx\n"
            "mov BYTE PTR [edx],cl\n"
            "mov edx,DWORD PTR ds:0x4cf164\n"
            "mov ax,0xa\n"
            "mov WORD PTR [edx+0x12],cx\n"
            "mov edx,DWORD PTR ds:0x4cf164\n"
            "mov WORD PTR [edx+0x14],cx\n"
            "mov edx,DWORD PTR ds:0x4cf164\n"
            "mov WORD PTR [edx+0x10],cx\n"
            "mov ecx,0x52bbe0\n"
            ".Lb43_a50_417d52:\n"
            "mov BYTE PTR [ecx],0x0\n"
            "add ecx,0x5d0\n"
            "dec ax\n"
            "jne .Lb43_a50_417d52\n"
            "pop ebp\n"
            "pop edi\n"
            "pop esi\n"
            "pop ebx\n"
            "add esp,0x88\n"
            "ret\n"
            ".att_syntax prefix");
}

/* 0x417a20 Pg_StageSetup2(n): Pg_SpawnTargets(n), then stage ctx +0x1e = 0, +0x10 = 0xa, clears bytes 0x52b32c / 0x52b199 */
uint32_t re_b43_a20_tbl[] = { 0x417a50 };
__attribute__((naked)) void __cdecl re_Pg_StageSetup2(void)
{
    __asm__ volatile (
            ".intel_syntax noprefix\n"
            "mov eax,DWORD PTR [esp+0x4]\n"
            "push eax\n"
            "call dword ptr [_re_b43_a20_tbl+0]\n"
            "add esp,0x4\n"
            "mov eax,ds:0x4cf164\n"
            "xor ecx,ecx\n"
            "mov WORD PTR [eax+0x1e],cx\n"
            "mov eax,ds:0x4cf164\n"
            "mov WORD PTR [eax+0x10],0xa\n"
            "mov BYTE PTR ds:0x52b32c,cl\n"
            "mov BYTE PTR ds:0x52b199,cl\n"
            "ret\n"
            ".att_syntax prefix");
}

/* 0x409500 (mode handler, verbatim naked, tail-jumps to Game_FrameEndHook 0x418ad0) */
uint32_t re_b43_m500_tbl[] = { 0x437bc0, 0x410720, 0x431ee0, 0x40c7d0, 0x42c190, 0x4013b0, 0x41e410, 0x410770, 0x418ad0 };
__attribute__((naked)) void __cdecl re_Pg_Mode_Countdown(void)
{
    __asm__ volatile (
            ".intel_syntax noprefix\n"
            "push 0xffffffe0\n"
            "push 0xffffffe0\n"
            "push 0x20\n"
            "call dword ptr [_re_b43_m500_tbl+0]\n"
            "mov ax,ds:0x4db8dc\n"
            "add esp,0xc\n"
            "mov DWORD PTR ds:0x4d4640,0x32\n"
            "mov DWORD PTR ds:0x4d4548,0x0\n"
            "mov DWORD PTR ds:0x4d4610,0x489c50\n"
            "mov cx,WORD PTR ds:0x4db8de\n"
            "mov dx,WORD PTR ds:0x4db8c6\n"
            "mov ds:0x4db8b2,ax\n"
            "mov WORD PTR ds:0x4db8b4,cx\n"
            "mov WORD PTR ds:0x4db8c4,dx\n"
            "call dword ptr [_re_b43_m500_tbl+4]\n"
            "mov WORD PTR ds:0x4cf120,0x11\n"
            "mov ecx,DWORD PTR ds:0x489d8c\n"
            "test ecx,ecx\n"
            "je .Lb43_m500_409599\n"
            "mov eax,ds:0x489d88\n"
            "test eax,eax\n"
            "je .Lb43_m500_409587\n"
            "push 0xa02901ff\n"
            "call dword ptr [_re_b43_m500_tbl+8]\n"
            "add esp,0x4\n"
            "jmp .Lb43_m500_4095b0\n"
            ".Lb43_m500_409587:\n"
            "push 0xa02903ff\n"
            "call dword ptr [_re_b43_m500_tbl+8]\n"
            "add esp,0x4\n"
            "jmp .Lb43_m500_4095b0\n"
            ".Lb43_m500_409599:\n"
            "push 0xa02901ff\n"
            "call dword ptr [_re_b43_m500_tbl+8]\n"
            "add esp,0x4\n"
            "jmp .Lb43_m500_4095b0\n"
            ".Lb43_m500_4095b0:\n"
            "inc DWORD PTR ds:0x4dcdb4\n"
            "call dword ptr [_re_b43_m500_tbl+12]\n"
            "mov eax,ds:0x4d4648\n"
            "test eax,eax\n"
            "je .Lb43_m500_4095cd\n"
            "mov eax,ds:0x4dcdb4\n"
            "test al,0x1\n"
            "je .Lb43_m500_4095f7\n"
            ".Lb43_m500_4095cd:\n"
            "mov eax,ds:0x4d4610\n"
            "mov ecx,DWORD PTR ds:0x4d4610\n"
            "mov ax,WORD PTR [eax]\n"
            "add ecx,0x2\n"
            "mov ds:0x4db8b2,ax\n"
            "mov edx,DWORD PTR ds:0x4d4640\n"
            "dec edx\n"
            "mov DWORD PTR ds:0x4d4610,ecx\n"
            "mov DWORD PTR ds:0x4d4640,edx\n"
            ".Lb43_m500_4095f7:\n"
            "call dword ptr [_re_b43_m500_tbl+16]\n"
            "call dword ptr [_re_b43_m500_tbl+20]\n"
            "call dword ptr [_re_b43_m500_tbl+24]\n"
            "mov eax,ds:0x4d4640\n"
            "test eax,eax\n"
            "jg .Lb43_m500_409644\n"
            "mov WORD PTR ds:0x4db8b2,0xc0b7\n"
            "call dword ptr [_re_b43_m500_tbl+28]\n"
            "mov BYTE PTR ds:0x4cf90f,0x0\n"
            "mov eax,ds:0x4d4648\n"
            "test eax,eax\n"
            "je .Lb43_m500_40963b\n"
            "mov WORD PTR ds:0x4cf120,0x14\n"
            "jmp dword ptr [_re_b43_m500_tbl+32]\n"
            ".Lb43_m500_40963b:\n"
            "mov WORD PTR ds:0x4cf120,0x12\n"
            ".Lb43_m500_409644:\n"
            "jmp dword ptr [_re_b43_m500_tbl+32]\n"
            ".att_syntax prefix");
}

/* 0x416a40 Pg_Start: Proving Ground start-up (verbatim naked) */
uint32_t re_b43_s40_tbl[] = { 0x437bc0, 0x43cd40, 0x429180, 0x40c700, 0x4252e0, 0x425350, 0x425450, 0x4254b0, 0x4253d0, 0x440f70, 0x41bfd0, 0x42a9b0, 0x431ee0, 0x412690, 0x416bb0 };
__attribute__((naked)) void __cdecl re_Pg_Start(void)
{
    __asm__ volatile (
            ".intel_syntax noprefix\n"
            "push ebx\n"
            "push esi\n"
            "push 0xff\n"
            "push 0xff\n"
            "push 0xff\n"
            "call dword ptr [_re_b43_s40_tbl+0]\n"
            "add esp,0xc\n"
            "call dword ptr [_re_b43_s40_tbl+4]\n"
            "call dword ptr [_re_b43_s40_tbl+8]\n"
            "call dword ptr [_re_b43_s40_tbl+12]\n"
            "call dword ptr [_re_b43_s40_tbl+16]\n"
            "call dword ptr [_re_b43_s40_tbl+20]\n"
            "call dword ptr [_re_b43_s40_tbl+24]\n"
            "call dword ptr [_re_b43_s40_tbl+28]\n"
            "call dword ptr [_re_b43_s40_tbl+32]\n"
            "mov eax,ds:0x4cf164\n"
            "mov WORD PTR [eax+0x18],0x7\n"
            "mov ecx,DWORD PTR ds:0x4d45b4\n"
            "mov edx,DWORD PTR ds:0x4d4604\n"
            "mov ecx,DWORD PTR [edx+ecx*4]\n"
            "lea edx,[ecx+0xc]\n"
            "mov eax,DWORD PTR [ecx]\n"
            "mov ds:0x4db8b8,eax\n"
            "mov ebx,DWORD PTR [ecx+0x4]\n"
            "mov DWORD PTR ds:0x4db8bc,ebx\n"
            "mov ecx,DWORD PTR [ecx+0x8]\n"
            "mov DWORD PTR ds:0x4db8c0,ecx\n"
            "mov ax,WORD PTR [edx]\n"
            "mov ds:0x4db8b4,ax\n"
            "mov bx,WORD PTR [edx+0x2]\n"
            "mov WORD PTR ds:0x4db8b2,bx\n"
            "mov cx,WORD PTR [edx+0x4]\n"
            "mov WORD PTR ds:0x4db8c4,cx\n"
            "mov ds:0x4db8de,ax\n"
            "mov WORD PTR ds:0x4db8dc,bx\n"
            "mov WORD PTR ds:0x4db8c6,cx\n"
            "call dword ptr [_re_b43_s40_tbl+36]\n"
            "call dword ptr [_re_b43_s40_tbl+40]\n"
            "mov ecx,DWORD PTR ds:0x4d45b4\n"
            "mov eax,ds:0x4d454c\n"
            "mov edx,DWORD PTR [eax+ecx*4]\n"
            "push edx\n"
            "call dword ptr [_re_b43_s40_tbl+44]\n"
            "add esp,0x4\n"
            "xor ecx,ecx\n"
            "mov eax,ds:0x4d45c0\n"
            "mov esi,0x5\n"
            "inc eax\n"
            "mov DWORD PTR ds:0x4d4558,ecx\n"
            "mov DWORD PTR ds:0x4d45cc,ecx\n"
            "mov ds:0x4d45c0,eax\n"
            "mov eax,0x9\n"
            "mov DWORD PTR ds:0x4d4564,esi\n"
            "mov ds:0x4d4568,eax\n"
            "mov DWORD PTR ds:0x4d456c,esi\n"
            "mov DWORD PTR ds:0x4d458c,esi\n"
            "mov ds:0x4d4590,eax\n"
            "mov DWORD PTR ds:0x4d4570,0x1\n"
            "mov DWORD PTR ds:0x4d4594,0x3\n"
            "mov DWORD PTR ds:0x4d4598,0x2\n"
            "mov DWORD PTR ds:0x4d4548,ecx\n"
            "mov WORD PTR ds:0x4dcdb2,cx\n"
            "push 0xa00003ff\n"
            "mov DWORD PTR ds:0x52b458,0x1e\n"
            "mov BYTE PTR ds:0x4cf90f,cl\n"
            "call dword ptr [_re_b43_s40_tbl+48]\n"
            "add esp,0x4\n"
            "push 0xf\n"
            "push 0x2d\n"
            "call dword ptr [_re_b43_s40_tbl+52]\n"
            "mov WORD PTR ds:0x4cf120,si\n"
            "add esp,0x8\n"
            "call dword ptr [_re_b43_s40_tbl+56]\n"
            "pop esi\n"
            "pop ebx\n"
            "ret\n"
            ".att_syntax prefix");
}

/* 0x416bb0 Pg_Mode_Intro: fade-in countdown (0x52b458), tail-jumps to 0x418ad0 (verbatim naked) */
uint32_t re_b43_s20_tbl[] = { 0x41e230, 0x437bc0, 0x442060, 0x4084b0, 0x440cd0, 0x41ad60, 0x41af70, 0x401f10, 0x418ad0 };
__attribute__((naked)) void __cdecl re_Pg_Mode_Intro(void)
{
    __asm__ volatile (
            ".intel_syntax noprefix\n"
            "push 0x0\n"
            "call dword ptr [_re_b43_s20_tbl+0]\n"
            "add esp,0x4\n"
            "mov eax,ds:0x52b458\n"
            "shl eax,0x8\n"
            "mov ecx,0x1e\n"
            "cdq\n"
            "idiv ecx\n"
            "push eax\n"
            "push eax\n"
            "push eax\n"
            "call dword ptr [_re_b43_s20_tbl+4]\n"
            "mov cx,WORD PTR ds:0x4db8c4\n"
            "add esp,0xc\n"
            "push ecx\n"
            "call dword ptr [_re_b43_s20_tbl+8]\n"
            "add esp,0x4\n"
            "push 0x4db8b0\n"
            "call dword ptr [_re_b43_s20_tbl+12]\n"
            "add esp,0x4\n"
            "call dword ptr [_re_b43_s20_tbl+16]\n"
            "call dword ptr [_re_b43_s20_tbl+20]\n"
            "call dword ptr [_re_b43_s20_tbl+24]\n"
            "call dword ptr [_re_b43_s20_tbl+28]\n"
            "mov eax,ds:0x52b458\n"
            "dec eax\n"
            "mov ds:0x52b458,eax\n"
            "test eax,eax\n"
            "jg .Lb43_s20_416c1e\n"
            "mov WORD PTR ds:0x4cf120,0x6\n"
            ".Lb43_s20_416c1e:\n"
            "jmp dword ptr [_re_b43_s20_tbl+32]\n"
            ".att_syntax prefix");
}
