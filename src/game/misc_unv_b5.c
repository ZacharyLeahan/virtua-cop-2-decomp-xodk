/* Lane UNV batch unv-b5: 25 functions that NO recording executes (docs/coverage-gaps.md).  UNVERIFIED C: they cannot be
 * proven by replay, so every function was checked against the disassembly (calling convention, store widths, signedness,
 * x87 order, global addresses).  Their HOOK lines in hooks_misc3.inc are commented out.
 *
 *  - 0x433270, 0x4332c0: DirectInput keyboard / mouse poll (the harness' input.c replaces these two in record/replay mode, so
 *    the game's own bodies are never what runs under the harness; these are the portable versions).
 *  - 0x4354e0, 0x435bd0, 0x436040, 0x4364f0: "is device id c among the first n stored device choices (0x4ced90)" for Device Select.
 *  - 0x436b20..0x436e20: track-script commands (ctx: +4 = command cursor, +0x44 bit 7 = "command started", +0x24/+0x28.. scratch).
 *  - 0x437b20: store a word into 0x4d01fc.
 *  - 0x4389f0..0x438c60: DirectSound duplicate-buffer slot pool (40 slots of 12 bytes at *0x4b40f8: {buffer, tag, unk}).
 *  - 0x43a0b0, 0x43a140: timed stage object (RigidBody at +0x730, stage timer 0xdf8..0xe0b / 0xe92 specific).
 *  - 0x43a570..0x43a6a0: two 15-frame menu sprite slides, 0x43a7c0: pad button word -> direction/button bit set.
 *
 * Float code keeps the x87 grouping of the disassembly: expressions are evaluated in long double (excess-precision=standard)
 * and rounded to float only where the original stores.  Float constants are the exact bit patterns of the .rdata words (bitsf).
 * Raw dwords that the original copies without touching the FPU are copied as uint32.  All 25 are real entries (16-aligned). */
#pragma GCC optimize ("excess-precision=standard", "no-optimize-sibling-calls")
#include "sys.h"

#define P8(p, o)   MEM(uint8_t,  (uintptr_t)(p) + (o))
#define P16(p, o)  MEM(uint16_t, (uintptr_t)(p) + (o))
#define PS16(p, o) MEM(int16_t,  (uintptr_t)(p) + (o))
#define P32(p, o)  MEM(uint32_t, (uintptr_t)(p) + (o))
#define PF(p, o)   MEM(float,    (uintptr_t)(p) + (o))

#define SND(code)  CALL(void, __cdecl, 0x431ee0, (uint32_t))(code)                    /* Snd_PlayCode */
#define MAT_PUSH()  CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_PUSHUNIT() CALL(int, __cdecl, 0x441ac0, (void))()
#define MAT_POP()   CALL(int, __cdecl, 0x441a70, (void))()
#define MAT_ROTX(a) CALL(void, __cdecl, 0x441af0, (uint32_t))(a)
#define MAT_ROTY(a) CALL(void, __cdecl, 0x441c00, (uint32_t))(a)
#define MAT_ROTZ(a) CALL(void, __cdecl, 0x441d00, (uint32_t))(a)
#define MAT_TRANSLATE(a, b, c) CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))((a), (b), (c))
#define MAT_XFORM(x, y, z, out) CALL(void, __cdecl, 0x404ea0, (uint32_t, uint32_t, uint32_t, void *))((x), (y), (z), (out))
#define MAT_GETCUR(dst) CALL(void, __cdecl, 0x4417c0, (void *))(dst)
#define MAT_MULT(m)     CALL(void, __cdecl, 0x4418a0, (void *))(m)
#define DRAW_OBJECT(o)  CALL(void, __cdecl, 0x4421c0, (uint32_t))((uint32_t)(o)) /* R3d_DrawObject */
#define BODY_INIT(o, b, params) CALL(void, __cdecl, 0x404560, (void *, void *, uint32_t))((o), (b), (params))
#define BODY_UPDATE(o, b)       CALL(void, __cdecl, 0x404640, (void *, void *))((o), (b))
#define OBJ_UPDATE_FACING(o)    CALL(void, __cdecl, 0x41b030, (void *))(o)
#define DRAW_WITH_SHADOW(o, b)  CALL(void, __cdecl, 0x41b9e0, (void *, void *))((o), (b))
#define GFX_DRAWSPRITE(pos, spr, z) CALL(void, __cdecl, 0x4459d0, (void *, uint32_t, uint32_t))((pos), (spr), (z))
#define PAD_DRAWHELP() CALL(void, __cdecl, 0x43a870, (void))()                       /* Pk_DrawPadHelp */

static inline float bitsf(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

/* ------------------------------------------------------------------------- DirectInput polling */

#define DIERR_INPUTLOST 0x8007001e
typedef int32_t (__stdcall *com_acquire_t)(void *);
typedef int32_t (__stdcall *com_getstate_t)(void *, uint32_t, void *);
#define COM_VT(obj, off) MEM(uintptr_t, MEM(uintptr_t, (uintptr_t)(obj)) + (off))      /* *(*obj + off) */

/* 0x433270: keyboard: re-acquire when the last result was DIERR_INPUTLOST, then read 256 bytes to g_keyState.  The result
 * of GetDeviceState is stored in 0x4cebe8 unconditionally (unlike the mouse). */
#ifdef VC2_PORT
extern void (*g_port_poll_kb_hook)(void), (*g_port_poll_ms_hook)(void);   /* port-replay: replay layer (src/port/core_replay.c) */
#endif
void __cdecl re_DInput_PollKeyboardNative(void)
{
#ifdef VC2_PORT
    if (g_port_poll_kb_hook) { g_port_poll_kb_hook(); return; }
#endif
    if (MEM(uintptr_t, 0x4cee54) != 0) {
        if (MEM(uint32_t, 0x4cebe8) == DIERR_INPUTLOST) {
            void *kb = (void *)MEM(uintptr_t, 0x4cee54);
            MEM(int32_t, 0x4cebe8) = ((com_acquire_t)COM_VT(kb, 0x1c))(kb);          /* IDirectInputDevice::Acquire */
        }
        {
            void *kb = (void *)MEM(uintptr_t, 0x4cee54);
            MEM(int32_t, 0x4cebe8) = ((com_getstate_t)COM_VT(kb, 0x24))(kb, 0x100, (void *)0x4cee90);   /* GetDeviceState */
        }
    }
}

/* 0x4332c0: mouse: same, but GetDeviceState (16 bytes -> 0x4cedf8) only when the (possibly re-acquired) result is 0. */
void __cdecl re_DInput_PollMouseNative(void)
{
#ifdef VC2_PORT
    if (g_port_poll_ms_hook) { g_port_poll_ms_hook(); return; }
#endif
    if (MEM(uintptr_t, 0x4ced84) != 0) {
        if (MEM(uint32_t, 0x4cee18) == DIERR_INPUTLOST) {
            void *ms = (void *)MEM(uintptr_t, 0x4ced84);
            MEM(int32_t, 0x4cee18) = ((com_acquire_t)COM_VT(ms, 0x1c))(ms);
        }
        if (MEM(int32_t, 0x4cee18) == 0) {
            void *ms = (void *)MEM(uintptr_t, 0x4ced84);
            MEM(int32_t, 0x4cee18) = ((com_getstate_t)COM_VT(ms, 0x24))(ms, 0x10, (void *)0x4cedf8);
        }
    }
}

/* ------------------------------------------------------------------------- Device Select helpers */

/* 0x4354e0 / 0x435bd0 (identical bodies): is the byte c among devChoice[0..n-1] (0x4ced90)?  cdecl (char c, int n); n <= 0 -> 0. */
uint32_t __cdecl re_DevChoice_FindN(int32_t c, int32_t n)
{
    int32_t i;
    for (i = 0; i < n; i++)
        if (MEM(uint8_t, 0x4ced90 + i) == (uint8_t)c) return 1;
    return 0;
}
uint32_t __cdecl re_DevChoice_FindN2(int32_t c, int32_t n)
{
    int32_t i;
    for (i = 0; i < n; i++)
        if (MEM(uint8_t, 0x4ced90 + i) == (uint8_t)c) return 1;
    return 0;
}

/* 0x436040: c among devChoice[0..1];  0x4364f0: c among devChoice[0..2] (do-while, fixed count). */
uint32_t __cdecl re_DevChoice_Find2(int32_t c)
{
    int32_t i = 0;
    do {
        if (MEM(uint8_t, 0x4ced90 + i) == (uint8_t)c) return 1;
        i++;
    } while (i < 2);
    return 0;
}
uint32_t __cdecl re_DevChoice_Find3(int32_t c)
{
    int32_t i = 0;
    do {
        if (MEM(uint8_t, 0x4ced90 + i) == (uint8_t)c) return 1;
        i++;
    } while (i < 3);
    return 0;
}

/* ------------------------------------------------------------------------- track-script commands (obj, ctx) */

#define CMD(ctx) ((uint8_t *)(uintptr_t)P32((ctx), 4))        /* ctx+4 = command cursor */

/* 0x436b20: obj word +0x36c = low 16 bits of command dword +8; next command (16 bytes). */
void __cdecl re_ScriptCmd_SetWord36c(uint8_t *o, uint8_t *c)
{
    P16(o, 0x36c) = (uint16_t)P32(CMD(c), 8);
    P32(c, 4) += 0x10;
}

/* 0x436b40: velocity (x,z) = speed(cmd+0xc) * the unit +Z vector rotated by the object's angles (Y +0x27a, X +0x278, Z +0x27c);
 * +0x270 (y velocity) is left alone; next command (16 bytes).  The angle arguments are the 16-bit words (the original leaves
 * stale upper bits of eax in the push; the callees only use the low word). */
void __cdecl re_ScriptCmd_SetVelFromAngles(uint8_t *o, uint8_t *c)
{
    float out[3];
    MAT_PUSHUNIT();
    MAT_ROTY(P16(o, 0x27a));
    MAT_ROTX(P16(o, 0x278));
    MAT_ROTZ(P16(o, 0x27c));
    MAT_XFORM(0, 0, 0x3f800000, out);
    MAT_POP();
    PF(o, 0x26c) = PF(CMD(c), 0xc) * out[0];
    PF(o, 0x274) = PF(CMD(c), 0xc) * out[2];
    P32(c, 4) = P32(c, 4) + 0x10;
}

/* 0x436bd0: first call: velocity = (dir / sqrt(dir.x^2 + dir.z^2)) * speed, with dir = cmd dwords +8 (x), +0xc (y), +0x10 (z) and
 * speed = cmd+0xc (the y component also serves as the speed multiplier source: both read [cmd+0xc]); start position -> ctx+0x28..0x30,
 * squared limit cmd+0x14^2 -> ctx+0x24.  Every call: when the xz distance moved squared >= the limit, zero the velocity, clear the
 * started bit and advance 0x18 bytes. */
void __cdecl re_ScriptCmd_MoveDirUntilDist(uint8_t *o, uint8_t *c)
{
    if (!(P8(c, 0x44) & 0x80)) {
        float f10 = PF(c, 0x10);
        float f8  = PF(c, 8);
        float fc  = PF(c, 0xc);
        long double s = Math_Sqrtf((float)((long double)f10 * f10 + (long double)f8 * f8));
        PF(o, 0x26c) = (float)((long double)f8 / s * PF(CMD(c), 0xc));
        PF(o, 0x270) = (float)((long double)fc / s * PF(CMD(c), 0xc));
        PF(o, 0x274) = (float)((long double)f10 / s * PF(CMD(c), 0xc));
        P32(c, 0x28) = P32(o, 0x8c);
        P32(c, 0x2c) = P32(o, 0x90);
        P32(c, 0x30) = P32(o, 0x94);
        {
            float *g = &PF(CMD(c), 0x14);
            uint8_t fl = P8(c, 0x44) | 0x80;
            float sq = (float)((long double)*g * *g);
            P8(c, 0x44) = fl;
            PF(c, 0x24) = sq;
        }
    }
    {
        long double dx = (long double)PF(o, 0x8c) - PF(c, 0x28);
        long double dz = (long double)PF(o, 0x94) - PF(c, 0x30);
        long double d2 = dx * dx + dz * dz;
        if (d2 >= (long double)PF(c, 0x24)) {            /* fcomp + test ah,1: skipped when d2 < limit or unordered */
            P32(o, 0x274) = 0;
            P32(o, 0x270) = 0;
            P32(o, 0x26c) = 0;
            P8(c, 0x44) &= 0x7f;
            P32(c, 4) += 0x18;
        }
    }
}

/* 0x436ce0: wait cmd+8 frames (counter in the first int16 of ctx): on start load it, then count down; when it was <= 0 before
 * the decrement, finish (clear started bit, next command 16 bytes). */
void __cdecl re_ScriptCmd_WaitFrames(uint8_t *o, uint8_t *c)
{
    int16_t v;
    (void)o;
    if (!(P8(c, 0x44) & 0x80)) {
        P16(c, 0) = (uint16_t)P32(CMD(c), 8);
        P8(c, 0x44) |= 0x80;
    }
    v = PS16(c, 0);
    PS16(c, 0) = (int16_t)(v - 1);
    if (v <= 0) {
        P8(c, 0x44) &= 0x7f;
        P32(c, 4) += 0x10;
    }
}

/* 0x436d20: wait until the object has moved cmd+0xc away (xz, squared compare) from where it started. */
void __cdecl re_ScriptCmd_WaitDist(uint8_t *o, uint8_t *c)
{
    if (!(P8(c, 0x44) & 0x80)) {
        P32(c, 0x28) = P32(o, 0x8c);
        P32(c, 0x2c) = P32(o, 0x90);
        P32(c, 0x30) = P32(o, 0x94);
        {
            float *g = &PF(CMD(c), 0xc);
            uint8_t fl = P8(c, 0x44) | 0x80;
            float sq = (float)((long double)*g * *g);
            P8(c, 0x44) = fl;
            PF(c, 0x24) = sq;
        }
    }
    {
        long double dx = (long double)PF(o, 0x8c) - PF(c, 0x28);
        long double dz = (long double)PF(o, 0x94) - PF(c, 0x30);
        long double d2 = dx * dx + dz * dz;
        if (d2 >= (long double)PF(c, 0x24)) {
            P8(c, 0x44) &= 0x7f;
            P32(c, 4) += 0x10;
        }
    }
}

/* 0x436da0: wait until the 16-bit stage timer (0x4db8d8) has reached the (int16) cmd+8 value. */
void __cdecl re_ScriptCmd_WaitStageTimer(uint8_t *o, uint8_t *c)
{
    (void)o;
    if (!(P8(c, 0x44) & 0x80)) {
        P16(c, 0) = (uint16_t)P32(CMD(c), 8);
        P8(c, 0x44) |= 0x80;
    }
    if ((int32_t)PS16(c, 0) <= (int32_t)MEM(uint16_t, 0x4db8d8)) {
        P8(c, 0x44) &= 0x7f;
        P32(c, 4) += 0x10;
    }
}

/* 0x436e20: clear bit 7 of the dword at p (flags & 0xffffff7f). */
void __cdecl re_Flag_ClearBit7(uint32_t *p)
{
    *p = *p & 0xffffff7f;
}

/* 0x437b20: cdecl (unused, uint16 v): word at 0x4d01fc = v. */
void __cdecl re_Misc_SetWord4d01fc(uint32_t unused, uint32_t v)
{
    (void)unused;
    MEM(uint16_t, 0x4d01fc) = (uint16_t)v;
}

/* ------------------------------------------------------------------------- DirectSound slot pool */

#define SLOTS ((uint8_t *)MEM(uintptr_t, 0x4b40f8))        /* 40 slots x 12 bytes: +0 IDirectSoundBuffer*, +4 tag, +8 unk */

/* 0x438b60: if DirectSound is up and slot i holds a buffer: IDirectSoundBuffer::Stop (vtbl+0x48), Release (vtbl+8), clear
 * buffer and tag.  cdecl (int i). */
void __cdecl re_Snd_ReleaseSlot(int32_t i)
{
    if (MEM(uintptr_t, 0x4b40f0) != 0) {
        uintptr_t off = (uintptr_t)i * 12;
        void *buf = (void *)MEM(uintptr_t, (uintptr_t)SLOTS + off);
        if (buf != 0) {
            ((int32_t (__stdcall *)(void *))COM_VT(buf, 0x48))(buf);            /* Stop */
            buf = (void *)MEM(uintptr_t, (uintptr_t)SLOTS + off);
            ((int32_t (__stdcall *)(void *))COM_VT(buf, 0x08))(buf);            /* Release */
            MEM(uint32_t, (uintptr_t)SLOTS + off) = 0;
            MEM(uint32_t, (uintptr_t)SLOTS + off + 4) = 0;
        }
    }
}

/* 0x438c20: release every slot (0..39) whose tag == t.  cdecl (int t). */
void __cdecl re_Snd_ReleaseSlotsByTag(int32_t t)
{
    int32_t i = 0;
    if (MEM(uintptr_t, 0x4b40f0) != 0) {
        uint32_t off = 0;
        do {
            if ((int32_t)MEM(uint32_t, (uintptr_t)SLOTS + off + 4) == t) re_Snd_ReleaseSlot(i);
            off += 12;
            i++;
        } while (off < 0x1e0);
    }
}

/* 0x438c60: release every slot whose (tag & 0xff00) == g.  cdecl (uint g). */
void __cdecl re_Snd_ReleaseSlotsByGroup(uint32_t g)
{
    int32_t i = 0;
    if (MEM(uintptr_t, 0x4b40f0) != 0) {
        uint32_t off = 0;
        do {
            if ((MEM(uint32_t, (uintptr_t)SLOTS + off + 4) & 0xff00) == g) re_Snd_ReleaseSlot(i);
            off += 12;
            i++;
        } while (off < 0x1e0);
    }
}

/* 0x4389f0: play a sound by code 0x00BBIIxx: bank B (bits 16..23) indexes the table {ptr, count} at 0x4cfc90 (8 bytes per bank),
 * I (bits 8..15) is the entry (12 bytes: +0 IDirectSoundBuffer*, +4 unk, +8 int16 type).  Type 1 = stop every slot whose tag is
 * (code>>8 & 0xffff) - 1, type 2 = stop every slot of group (code & 0xff0000) >> 8; both return -1.  Otherwise: free a stopped
 * slot (scan the 40 slots until the first empty one or one that is no longer playing -- GetStatus bit 0 -- which is released),
 * DuplicateSoundBuffer (IDirectSound vtbl+0x14) the entry's buffer into it, tag it with (code>>8 & 0xffff), store entry+4 into slot+8
 * and return the slot index; -1 on any failure.  GetStatus result goes to 0x4cef90. */
int32_t __cdecl re_Snd_PlayDupByCode(uint32_t code)
{
    uint32_t idx = (code >> 8) & 0xff;
    int32_t bank = (int32_t)(code & 0xff0000) >> 16;
    uint32_t base = MEM(uint32_t, 0x4cfc90 + bank * 8);
    uint8_t *ent;
    uint32_t off;
    int32_t i;
    if (base == 0) return -1;
    if (!(MEM(int32_t, 0x4cfc94 + bank * 8) > (int32_t)idx)) return -1;
    ent = (uint8_t *)(uintptr_t)(base + idx * 12);
    if (P16(ent, 8) == 1) {
        re_Snd_ReleaseSlotsByTag((int32_t)(((code & 0xffff00) >> 8) - 1));
        return -1;
    }
    if (P16(ent, 8) == 2) {
        re_Snd_ReleaseSlotsByGroup((code & 0xff0000) >> 8);
        return -1;
    }
    if (P32(ent, 0) == 0) return -1;

    off = 0;
    i = 0;
    for (;;) {
        void *buf = (void *)MEM(uintptr_t, (uintptr_t)SLOTS + off);
        if (buf == 0) break;
        ((int32_t (__stdcall *)(void *, void *))COM_VT(buf, 0x24))(buf, (void *)0x4cef90);     /* GetStatus */
        if (MEM(uint32_t, 0x4cef90) & 1) {            /* still playing */
            off += 12;
            i++;
            if ((int32_t)off < 0x1e0) continue;
            break;
        } else {
            void *b2 = (void *)MEM(uintptr_t, (uintptr_t)SLOTS + (uint32_t)i * 12);
            ((int32_t (__stdcall *)(void *))COM_VT(b2, 0x08))(b2);                       /* Release */
            MEM(uint32_t, (uintptr_t)SLOTS + (uint32_t)i * 12) = 0;
            break;
        }
    }
    if (i == 0x28) return -1;
    {
        uintptr_t slot = (uintptr_t)SLOTS + (uint32_t)i * 12;
        void *ds = (void *)MEM(uintptr_t, 0x4b40f0);
        int32_t hr = ((int32_t (__stdcall *)(void *, uint32_t, uintptr_t))COM_VT(ds, 0x14))(ds, P32(ent, 0), slot);   /* DuplicateSoundBuffer */
        if (hr != 0) return -1;
        slot = (uintptr_t)SLOTS + (uint32_t)i * 12;
        if (MEM(uint32_t, slot) == 0) return -1;
        MEM(uint32_t, slot + 8) = P32(ent, 4);
        MEM(uint32_t, (uintptr_t)SLOTS + 4 + (uint32_t)i * 12) = (code & 0xffff00) >> 8;
    }
    return i;
}

/* ------------------------------------------------------------------------- timed stage object 0x43a0b0 / 0x43a140 */

/* 0x43a140: state machine on byte +8 (0: wait for body word +0x852 != 0; 1: body angular velocity {0xbb449ba6, 0x3d0f5c29, 0x3ccccccd}
 * at body+0x60.., split off parts 7..10 (flag bits of +0x1c) with 0x41aba0/0x41b0e0, a 3-dword call 0x4466d0 and sound 0xa01108ff;
 * 2: until stage timer 0xe92: debris falling 0x41b160 and every 4th tick an effect spawn 0x413260 with a random velocity;
 * 3: clear flag 0x80).  Tail: 0x52b468 = 0, 0x41c6d0, body update, flag 0x40 ("hidden") while timer in 0xdf8..0xe0b else facing
 * update, then state 0 draws with shadow, states 1/2 draw in a pushed matrix (Translate to +0x8c.., body matrix, current matrix
 * -> +0x370, object draw 0x4421c0 [+0x3c] when [+0x18]&1, parts 2..6, parts 7..(+6)-1 and 0x41bcb0). */
void __cdecl re_StageObj_TimedFall_Run(uint8_t *o)
{
    uint8_t *body = o + 0x730;
    uint8_t st = P8(o, 8);
    switch (st) {
    case 0:
        if (P16(body, 0x122) != 0) P8(o, 8) = (uint8_t)(st + 1);
        break;
    case 1: {
        uint8_t bl;
        P32(body, 0x60) = 0xbb449ba6;
        P32(body, 0x64) = 0x3d0f5c29;
        P32(body, 0x68) = 0x3ccccccd;
        bl = 7;
        do {
            uint32_t m = 1u << (bl & 31);
            if (P32(o, 0x1c) & m) {
                CALL(void, __cdecl, 0x41aba0, (void *, uint32_t, uint32_t))(o, bl, bl);
                CALL(void, __cdecl, 0x41b0e0, (void *, uint32_t, uint32_t, uint32_t))(o, 0x48afe8 + (uint32_t)bl * 20, bl, bl);
                P32(o, 0x1c) = P32(o, 0x1c) & ~m;
            }
            bl++;
        } while (bl <= 10);
        CALL(void, __cdecl, 0x4466d0, (uint32_t, uint32_t, uint32_t))(P32(o, 0x8c), P32(o, 0x24), P32(o, 0x90));
        SND(0xa01108ff);
        P8(o, 8) = (uint8_t)(P8(o, 8) + 1);
        break;
    }
    case 2: {
        uint8_t t9;
        if (MEM(uint16_t, 0x4db8d8) == 0xe92) P8(o, 8) = (uint8_t)(st + 1);
        CALL(void, __cdecl, 0x41b160, (void *, uint32_t, uint32_t, uint32_t))(o, P32(o, 0x24), 7, 10);
        t9 = P8(o, 9);
        P8(o, 9) = (uint8_t)(t9 + 1);
        if ((t9 & 3) == 0) {
            float v[3];
            v[0] = (float)((long double)MEM(float, 0x4ea200) * bitsf(0x400ccccd) - bitsf(0x3f8ccccd));      /* *2.2f - 1.1f */
            v[1] = (float)((long double)MEM(float, 0x4ea204) * bitsf(0x4019999a));                          /* *2.4f */
            v[2] = (float)((long double)MEM(float, 0x4ea208) * bitsf(0x40d00000) - bitsf(0x40500000));      /* *6.5f - 3.25f */
            CALL(void, __cdecl, 0x413260, (void *, void *, void *, uint32_t))(o, body, v, 0);
        }
        break;
    }
    case 3:
        P32(o, 0) &= 0xffffff7f;
        break;
    default:
        break;
    }
    MEM(uint8_t, 0x52b468) = 0;
    CALL(void, __cdecl, 0x41c6d0, (void *, uint32_t, uint32_t, uint32_t, uint32_t))(o, 3, 4, 5, 6);
    BODY_UPDATE(o, body);
    if (MEM(uint16_t, 0x4db8d8) > 0xdf7 && MEM(uint16_t, 0x4db8d8) < 0xe0c)
        P32(o, 0) |= 0x40;
    else
        OBJ_UPDATE_FACING(o);
    {
        uint32_t s = P8(o, 8);
        if (s == 0) {
            DRAW_WITH_SHADOW(o, body);
            return;
        }
        if (s > 2) return;
    }
    MAT_PUSH();
    MAT_TRANSLATE(P32(o, 0x8c), P32(o, 0x90), P32(o, 0x94));
    MAT_MULT(body);
    MAT_GETCUR(o + 0x370);
    if (!(P32(o, 0) & 0x40)) {
        if (P32(o, 0x18) & 1) DRAW_OBJECT(P32(o, 0x3c));
        CALL(void, __cdecl, 0x41bab0, (void *, uint32_t, uint32_t))(o, 2, 6);
    }
    MAT_POP();
    if (!(P32(o, 0) & 0x40)) {
        uint32_t a = (P32(o, 0) & 0xffffff00u) | (uint8_t)(P8(o, 6) - 1);   /* eax keeps the flag word's upper bytes */
        CALL(void, __cdecl, 0x41bab0, (void *, uint32_t, uint32_t))(o, 7, a);
        CALL(void, __cdecl, 0x41bcb0, (void *, void *, uint32_t))(o, body, 1);
    }
}

/* 0x43a0b0: init: body from params 0x480798, velocity x*1.1f, y*1.3f, z*1.3f, [+0x40] = 0x656a90, state function [+0x38] = 0x43a140,
 * then body update, facing flag, draw with shadow. */
void __cdecl re_StageObj_TimedFall_Init(uint8_t *o)
{
    uint8_t *body = o + 0x730;
    BODY_INIT(o, body, 0x480798);
    {
        long double a = (long double)PF(o, 0x17c) * bitsf(0x3f8ccccd);        /* 1.1f */
        long double b = (long double)PF(o, 0x180) * bitsf(0x3fa66666);        /* 1.3f */
        long double d = (long double)PF(o, 0x184) * bitsf(0x3fa66666);
        PF(o, 0x17c) = (float)a;
        PF(o, 0x180) = (float)b;
        PF(o, 0x184) = (float)d;
    }
    P32(o, 0x40) = 0x656a90;
    P32(o, 0x38) = (uint32_t)(uintptr_t)re_StageObj_TimedFall_Run;
    BODY_UPDATE(o, body);
    OBJ_UPDATE_FACING(o);
    DRAW_WITH_SHADOW(o, body);
}

/* ------------------------------------------------------------------------- menu sprite slides */

#define PAD_FLAG1 (MEM(uint8_t, MEM(uintptr_t, 0x786aa0) + 1))      /* byte +1 of the pointer at 0x786aa0 selects the sprite set */
#define SLIDE_IDX MEM(int32_t, 0x4cfba0)
#define SLIDE_N   MEM(int32_t, 0x4cfbac)
#define SLIDE_MODE MEM(int32_t, 0x4cfba4)

/* 0x43a5a0: one frame of the slide-in: help sprites, the base sprite at the static position 0x4b4c18, then the second sprite at
 * {x + n*40, [0x4b4c1c], n*40 + [0x4b4c20], [0x4b4c24]}; n = ++0x4cfbac; at n >= 15 the mode 0x4cfba4 returns to 0. */
void __cdecl re_Menu_SlideA_Step(void)
{
    uint32_t pos[4];
    uint32_t spr;
    PAD_DRAWHELP();
    spr = MEM(uint32_t, (PAD_FLAG1 == 0 ? 0x4b4bf8 : 0x4b4c00) + SLIDE_IDX * 4);
    GFX_DRAWSPRITE((void *)0x4b4c18, spr, 3);
    {
        long double n40 = (long double)SLIDE_N * bitsf(0x42200000);            /* fild n; * 40.0f */
        float x = (float)((long double)MEM(float, 0x4b4c18) + n40);
        float y = (float)(n40 + MEM(float, 0x4b4c20));
        pos[1] = MEM(uint32_t, 0x4b4c1c);
        pos[3] = MEM(uint32_t, 0x4b4c24);
        memcpy(&pos[0], &x, 4);
        memcpy(&pos[2], &y, 4);
    }
    spr = MEM(uint32_t, (PAD_FLAG1 == 0 ? 0x4b4bfc : 0x4b4c04) + SLIDE_IDX * 4);
    GFX_DRAWSPRITE(pos, spr, 3);
    SLIDE_N = SLIDE_N + 1;
    if (!(SLIDE_N < 0xf)) SLIDE_MODE = 0;
}

/* 0x43a570: start: n = 0, mode = 2, first step, sound 0xa01103ff.  The original passes its own argument on to the step (which ignores it). */
void __cdecl re_Menu_SlideA_Start(uint32_t unused)
{
    (void)unused;
    SLIDE_N = 0;
    SLIDE_MODE = 2;
    re_Menu_SlideA_Step();
    SND(0xa01103ff);
}

/* 0x43a6a0: one frame of the slide-out from the right: base sprite from the table at 0x4b4bf4/0x4b4bfc, second sprite at
 * {x - n*40 + 600, [0x4b4c1c], ([0x4b4c20] - n*40) + 600, [0x4b4c24]}, sprite from 0x4b4bf8/0x4b4c00. */
void __cdecl re_Menu_SlideB_Step(void)
{
    uint32_t pos[4];
    uint32_t spr;
    PAD_DRAWHELP();
    spr = MEM(uint32_t, (PAD_FLAG1 == 0 ? 0x4b4bf4 : 0x4b4bfc) + SLIDE_IDX * 4);
    GFX_DRAWSPRITE((void *)0x4b4c18, spr, 3);
    {
        long double n40 = (long double)SLIDE_N * bitsf(0x42200000);
        float x = (float)(((long double)MEM(float, 0x4b4c18) - n40) + bitsf(0x44160000));    /* + 600.0f */
        float y = (float)(((long double)MEM(float, 0x4b4c20) - n40) + bitsf(0x44160000));
        pos[1] = MEM(uint32_t, 0x4b4c1c);
        pos[3] = MEM(uint32_t, 0x4b4c24);
        memcpy(&pos[0], &x, 4);
        memcpy(&pos[2], &y, 4);
    }
    spr = MEM(uint32_t, (PAD_FLAG1 == 0 ? 0x4b4bf8 : 0x4b4c00) + SLIDE_IDX * 4);
    GFX_DRAWSPRITE(pos, spr, 3);
    SLIDE_N = SLIDE_N + 1;
    if (!(SLIDE_N < 0xf)) SLIDE_MODE = 0;
}

/* 0x43a670: as 0x43a570 with mode 4 and SlideB. */
void __cdecl re_Menu_SlideB_Start(uint32_t unused)
{
    (void)unused;
    SLIDE_N = 0;
    SLIDE_MODE = 4;
    re_Menu_SlideB_Step();
    SND(0xa01103ff);
}

/* ------------------------------------------------------------------------- pad word -> bits */

/* 0x43a7c0: p is a pad record, word +0xe: 0x2000 -> 1, 0x1000 -> 2, 0x8000 -> 4, 0x4000 -> 8 (first match in that order);
 * any of 0xe00 -> result | 0x10 (returned at once); else 0x100 -> result | 0x20. */
uint32_t __cdecl re_Pad_ButtonsToBits(uint8_t *p)
{
    uint32_t r = 0;
    uint16_t w = P16(p, 0xe);
    if (w & 0x2000) r = 1;
    else if (w & 0x1000) r = 2;
    else if (w & 0x8000) r = 4;
    else if (w & 0x4000) r = 8;
    if (w & 0xe00) return r | 0x10;
    if (w & 0x100) r |= 0x20;
    return r;
}
