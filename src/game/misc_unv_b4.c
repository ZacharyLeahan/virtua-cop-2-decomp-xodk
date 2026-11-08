/* Lane UNV batch unv-b4: 24 functions that NO recording executes (docs/coverage-gaps.md).  UNVERIFIED C: they cannot be
 * proven by replay, so every function was checked against the disassembly (calling convention, store widths, signedness,
 * x87 order, global addresses).  Their HOOK lines in hooks_misc3.inc are commented out.
 *
 *  - 0x427790, 0x427810: a timed stage object (init + per-tick update driven by the stage timer 0x4db8d8, steps 0x66e..0x6a6).
 *  - 0x428ec0, 0x4290f0: StageObj part-rest-angle setup and a one-shot tilt on hit.
 *  - 0x429df0: draw a 0-terminated string through the sprite cache with a per-char cursor step.
 *  - 0x42ab70..0x42ac20: three timed steps of the PG end card (state 0x4d48b8, countdown 0x4d48bc).
 *  - 0x42c5d0: reset + redraw of the frame state.
 *  - 0x42cdb0..0x42d2c0: DirectPlay netplay helpers (DPCtrl table 0x4d4450..0x4d44c0): send/wait messages, error dialogs.
 *  - 0x430090..0x431410: stage pickup objects (pop, tumble, bounce, fade) and a debris spawn.
 *
 * Skipped: 0x427841 is NOT an entry, it is the jump-table case body of 0x427810 (case 0x691: starts at 0x427837, and
 * 0x427841 is the middle of its `fadd [0x44d7d4]`; Ghidra's "unaff_ESI" body is a split).  All other 24 are real entries.
 * Float constants are read from the .rdata words of the EXE (KF) so the exact original bit patterns are used.
 * Message structs sent over DirectPlay are 0x10 bytes of which the original only initialises the first 2 (or 3) dwords;
 * the trailing stack garbage is replaced by zero. */
#pragma GCC optimize ("excess-precision=standard", "no-optimize-sibling-calls")
#include <windows.h>
#include "sys.h"

#define P8(p, o)   MEM(uint8_t,  (uintptr_t)(p) + (o))
#define PS8(p, o)  MEM(int8_t,   (uintptr_t)(p) + (o))
#define P16(p, o)  MEM(uint16_t, (uintptr_t)(p) + (o))
#define PS16(p, o) MEM(int16_t,  (uintptr_t)(p) + (o))
#define P32(p, o)  MEM(uint32_t, (uintptr_t)(p) + (o))
#define PF(p, o)   MEM(float,    (uintptr_t)(p) + (o))
#define KF(a)      MEM(float, a)
#define M32(a)     MEM(uint32_t, a)
#define IAT(a, T)  ((T)(uintptr_t)M32(a))

#define SND(code)  CALL(void, __cdecl, 0x431ee0, (uint32_t))(code)           /* Snd_PlayCode */
#define OBJ_NEARTEST(p) CALL(uint32_t, __cdecl, 0x41b770, (void *))(p)       /* returns al */

typedef int   (__stdcall *dp_send_t)(void *, int);
typedef int   (__stdcall *dp_recv_t)(HWND, void *);
typedef void  (__stdcall *dp_stop_t)(HWND);
typedef void  (__stdcall *dp_one_t)(uint32_t);
typedef int   (__stdcall *dp_zero_t)(void);
typedef DWORD (__stdcall *u32_v_t)(void);
typedef DWORD (__stdcall *u32_p_t)(uintptr_t);
typedef int   (__stdcall *EndDialog_t)(HWND, int);
typedef HWND  (__stdcall *GetDlgItem_t)(HWND, int);
typedef LRESULT (__stdcall *DefWindowProc_t)(HWND, UINT, WPARAM, LPARAM);
typedef int   (__stdcall *DialogBoxParam_t)(HINSTANCE, const char *, HWND, void *, LPARAM);

/* ---------------------------------------------------------------- timed stage object */

/* 0x427790: init: flags 0x000b1fff, update = 0x427810, sprite/table ptrs +0x54/+0x7c/+0x80, +0x150/+0x154 speeds, y velocity
 * seed +0x184 = -0.8f (0xbf4ccccd), rotation step +0x2f2 = 0x200, then sound 0xa01b01ff. */
void __cdecl re_StageObj_TimedFlyInit(uint8_t *p)
{
    P16(p, 0x2f2) = 0x200;
    P32(p, 0x18)  = 0xb1fff;
    P32(p, 0x184) = 0xbf4ccccd;
    P32(p, 0x38)  = 0x427810;
    P32(p, 0x54)  = 0x659620;
    P32(p, 0x7c)  = 0x656e00;
    P32(p, 0x150) = 0x3fba5e35;
    P32(p, 0x158) = 0;
    P32(p, 0x15c) = 0;
    P32(p, 0x154) = 0xbf010625;
    P32(p, 0x80)  = 0x659630;
    P32(p, 0x160) = 0;
    SND(0xa01b01ff);
}

/* 0x427810: per tick update. Stage timer t (u16 at 0x4db8d8): a jump table on t-0x682 (0..0x24) picks:
 *   t==0x691: y += 0.2 (0x44d7d4), then the 0x6a6 block;      t==0x6a1: sound 0xa01b04ff, then the 0x682 block;
 *   t==0x682: +0x278 = (int16)0xfc72;                            t==0x6a6: +0x278 = 0, y -= 0.1 (0x44d7d8).
 * Then (t<0x6a1): t==0x66e plays 0xa01b01ff; t<0x678: +0x27a -= +0x2f2 (16 bit); +0x184 += 0.012 (stored), z -= +0x184;
 * else z -= 0.07 (0x44d7e0).  Finally x -= 0.3 (0x44d7e4), 0x424450() (rot step on 0x4dd3e4 words), StageObj_Draw 0x4273e0(p). */
void __cdecl re_StageObj_TimedFlyUpdate(uint8_t *p)
{
    uint16_t t = MEM(uint16_t, 0x4db8d8);
    uint32_t k = (uint32_t)t - 0x682u;
    if (k <= 0x24) {
        switch (t) {
        case 0x691:
            PF(p, 0x90) = PF(p, 0x90) + KF(0x44d7d4);
            P16(p, 0x278) = 0;
            PF(p, 0x90) = PF(p, 0x90) - KF(0x44d7d8);
            break;
        case 0x6a1:
            SND(0xa01b04ff);
            P16(p, 0x278) = 0xfc72;
            break;
        case 0x682:
            P16(p, 0x278) = 0xfc72;
            break;
        case 0x6a6:
            P16(p, 0x278) = 0;
            PF(p, 0x90) = PF(p, 0x90) - KF(0x44d7d8);
            break;
        default:
            break;
        }
    }
    if (t < 0x6a1) {
        if (t == 0x66e)
            SND(0xa01b01ff);
        if (t < 0x678)
            P16(p, 0x27a) = (uint16_t)(P16(p, 0x27a) - P16(p, 0x2f2));
        PF(p, 0x184) = PF(p, 0x184) + KF(0x44d7dc);
        PF(p, 0x94) = PF(p, 0x94) - PF(p, 0x184);
    } else {
        PF(p, 0x94) = PF(p, 0x94) - KF(0x44d7e0);
    }
    PF(p, 0x8c) = PF(p, 0x8c) - KF(0x44d7e4);
    CALL(void, __cdecl, 0x424450, (void))();
    CALL(void, __cdecl, 0x4273e0, (void *))(p);
}

/* ---------------------------------------------------------------- StageObj part / hit helpers */

/* 0x428ec0: p = StageObj, kind = signed byte arg. Table 0x486838[kind*8] points to 3 signed part indices; for each part i:
 * (int16)[p+0x2f0+i*6] = (int16)[p+0x278+i*6] / 16 (rounded toward zero: (v + ((v>>31)&15)) >> 4).  Then per-kind state
 * bytes at (p+0x730)+kind+{0x46,0x44,0x48} = 3, 0, 3. */
void __cdecl re_StageObj_SetPartSteps(uint8_t *p, int8_t kind)
{
    int idx = kind;
    const int8_t *parts = (const int8_t *)(uintptr_t)M32(0x486838 + idx * 8);
    for (int n = 0; n < 3; n++) {
        int part = parts[n];
        int v = PS16(p, 0x278 + part * 6);
        P16(p, 0x2f0 + part * 6) = (uint16_t)((v + ((v >> 31) & 0xf)) >> 4);
    }
    uint8_t *st = p + 0x730;
    st[idx + 0x46] = 3;
    st[idx + 0x44] = 0;
    st[idx + 0x48] = 3;
}

/* 0x4290f0: once-flag at +0x77c. First call: set it; flags word at +0x788: bit 0x20 -> +0x29a=0x900,+0x27c=0xfd80;
 * bit 0x100 -> +0x2ac=0xf700,+0x27c=0x280.  Later calls: +0x29a=0x900,+0x2ac=0xf700,+0x27c=0.  Always y -= 0.15 (0x44d820). */
void __cdecl re_StageObj_HitTilt(uint8_t *p)
{
    if (P8(p, 0x77c) != 0) {
        PF(p, 0x90) = PF(p, 0x90) - KF(0x44d820);
        P16(p, 0x29a) = 0x900;
        P16(p, 0x2ac) = 0xf700;
        P16(p, 0x27c) = 0;
        return;
    }
    P8(p, 0x77c) = 1;
    if (P32(p, 0x788) & 0x20) {
        P16(p, 0x29a) = 0x900;
        P16(p, 0x27c) = 0xfd80;
    }
    if (P32(p, 0x788) & 0x100) {
        P16(p, 0x2ac) = 0xf700;
        P16(p, 0x27c) = 0x280;
    }
    PF(p, 0x90) = PF(p, 0x90) - KF(0x44d820);
}

/* ---------------------------------------------------------------- sprite string */

/* 0x429df0: sprite font table t (dword per char, 0 = none), 0-terminated byte string s, step (int16).  For each char c < 0x80
 * with t[c] != 0 draw it (0x429a20(t, c), cdecl); after every char (also non-drawn) the sprite cursor x (int16 0x4db8a4) += step.
 * The cursor is restored afterwards. */
void __cdecl re_SprCache_DrawStringStep(uint32_t *t, const uint8_t *s, int16_t step)
{
    int16_t saved = MEM(int16_t, 0x4db8a4);
    while (*s != 0) {
        uint8_t c = *s;
        if (c < 0x80 && t[c] != 0)
            CALL(void, __cdecl, 0x429a20, (uint32_t *, uint32_t))(t, c);
        MEM(int16_t, 0x4db8a4) = (int16_t)(MEM(int16_t, 0x4db8a4) + step);
        s++;
    }
    MEM(int16_t, 0x4db8a4) = saved;
}

/* ---------------------------------------------------------------- PG end card steps */

#define ENDCARD_STATE 0x4d48b8
#define ENDCARD_CNT   0x4d48bc

/* the shared tail: pad bits 0x1010 skip to state 4 with counter 0x96; else count down and on <=0 go to (cnt, state) */
static void endcard_tail(uint32_t pad, uint32_t nextCnt, uint32_t nextState)
{
    if (pad & 0x1010) {
        M32(ENDCARD_CNT) = 0x96;
        M32(ENDCARD_STATE) = 4;
        return;
    }
    int32_t c = (int32_t)M32(ENDCARD_CNT) - 1;
    M32(ENDCARD_CNT) = (uint32_t)c;
    if (c <= 0) {
        M32(ENDCARD_CNT) = nextCnt;
        M32(ENDCARD_STATE) = nextState;
    }
}

/* 0x42ab70: draw 0x42acf0 + 0x42ad30, then timer; next state 2 (counter 0x1e) */
void __cdecl re_EndCard_Step1(uint32_t pad)
{
    CALL(void, __cdecl, 0x42acf0, (void))();
    CALL(void, __cdecl, 0x42ad30, (void))();
    endcard_tail(pad, 0x1e, 2);
}

/* 0x42abc0: + 0x42ae50; next state 3 (counter 0x1e) */
void __cdecl re_EndCard_Step2(uint32_t pad)
{
    CALL(void, __cdecl, 0x42acf0, (void))();
    CALL(void, __cdecl, 0x42ad30, (void))();
    CALL(void, __cdecl, 0x42ae50, (void))();
    endcard_tail(pad, 0x1e, 3);
}

/* 0x42ac20: + 0x42ae70; next state 4 (counter 0x96) */
void __cdecl re_EndCard_Step3(uint32_t pad)
{
    CALL(void, __cdecl, 0x42acf0, (void))();
    CALL(void, __cdecl, 0x42ad30, (void))();
    CALL(void, __cdecl, 0x42ae50, (void))();
    CALL(void, __cdecl, 0x42ae70, (void))();
    endcard_tail(pad, 0x96, 4);
}

/* ---------------------------------------------------------------- frame state reset */

/* 0x42c5d0: byte 0x4dcdae = 0, dword 0x4d4514 = 0, then 0x42c520, 0x42c110, 0x40eef0, 0x4260b0 and a tail jump to
 * Game_FrameEndHook (0x418ad0). */
void __cdecl re_Game_ResetFrameState(void)
{
    MEM(uint8_t, 0x4dcdae) = 0;
    M32(0x4d4514) = 0;
    CALL(void, __cdecl, 0x42c520, (void))();
    CALL(void, __cdecl, 0x42c110, (void))();
    CALL(void, __cdecl, 0x40eef0, (void))();
    CALL(void, __cdecl, 0x4260b0, (void))();
    CALL(void, __cdecl, 0x418ad0, (void))();
}

/* ---------------------------------------------------------------- DirectPlay netplay helpers */
/* DPCtrl function pointers: 0x4d4450 recv(hwnd, buf) -> nonzero if a message came, 0x4d446c send(buf, len),
 * 0x4d44b4 stop(hwnd), 0x4d4464 one-arg call, 0x4d44c0 poll() -> 1 = disconnected.  All stdcall (callee pops the args).
 * Session state at 0x489d8c (1 = in a session), main window 0x52b87c. */

/* 0x42cdb0: if in a session call DPCtrl[0x4d4464](arg) */
void __cdecl re_Net_CallIfSession(uint32_t arg)
{
    if (M32(0x489d8c) == 1)
        IAT(0x4d4464, dp_one_t)(arg);
}

/* 0x42cdd0: if in a session Gfx_SetSuspend(2) (0x40e7b0) */
void __cdecl re_Net_SuspendGfxIfSession(void)
{
    if (M32(0x489d8c) == 1)
        CALL(void, __cdecl, 0x40e7b0, (uint32_t))(2);
}

/* 0x42cdf0: poll the DPCtrl 0x4d44c0; if it returns 1: Net_Unload (0x42c730) then show the error dialog 0x42d240 (tail jump) */
void __cdecl re_Net_PollDisconnect(void)
{
    int r = IAT(0x4d44c0, dp_zero_t)();
    if (r == 0) return;
    if (r != 1) return;
    CALL(void, __cdecl, 0x42c730, (void))();
    CALL(void, __cdecl, 0x42d240, (void))();
}

/* 0x42cef0 / 0x42cf20: send a 0x10-byte message of type 0x23 / 0x24 (dwords: type, 0x10, then 2 uninitialised stack dwords) */
void __cdecl re_Net_SendMsg23(void)
{
    uint32_t m[4] = { 0x23, 0x10, 0, 0 };
    IAT(0x4d446c, dp_send_t)(m, 0x10);
}

void __cdecl re_Net_SendMsg24(void)
{
    uint32_t m[4] = { 0x24, 0x10, 0, 0 };
    IAT(0x4d446c, dp_send_t)(m, 0x10);
}

/* 0x42cf50: if in a session: send {0x22, 0x10, arg} then wait up to 10 s (timeGetTime = IAT 0x8074ac; the deadline restarts on
 * every received message) for a type 0x23 (return 1) or 0x24 (return 0) message.  Receive buffer == the send buffer (0x40
 * bytes on the stack), type dword zeroed once before the loop.  On timeout: stop DPCtrl, 0x489d8c = 0, show the error dialog
 * 0x42d2c0, return -1.  Not in a session: returns the session state (0x489d8c value). */
int __cdecl re_Net_SendAndWaitAck(uint32_t arg)
{
    uint32_t state = M32(0x489d8c);
    if (state != 1)
        return (int)state;
    uint32_t buf[16];
    uint32_t deadline = IAT(0x8074ac, u32_v_t)() + 10000;
    buf[0] = 0x22; buf[1] = 0x10; buf[2] = arg; buf[3] = 0;
    IAT(0x4d446c, dp_send_t)(buf, 0x10);
    buf[0] = 0;
    for (;;) {
        if (IAT(0x4d4450, dp_recv_t)((HWND)M32(0x52b87c), buf) != 0) {
            if (buf[0] == 0x23) return 1;
            if (buf[0] == 0x24) return 0;
            deadline = IAT(0x8074ac, u32_v_t)() + 10000;
            continue;
        }
        if (IAT(0x8074ac, u32_v_t)() < deadline)
            continue;
        break;
    }
    IAT(0x4d44b4, dp_stop_t)((HWND)M32(0x52b87c));
    M32(0x489d8c) = 0;
    CALL(void, __cdecl, 0x42d2c0, (void))();
    return -1;
}

/* 0x42d020: if in a session wait up to 10 s (restarted on every received message) for a type 0x22 message and return its dword
 * +8.  Timeout: stop DPCtrl, 0x489d8c = 0, dialog 0x42d2c0, return -1.  Not in a session: returns the session state. */
int __cdecl re_Net_WaitMsg22(void)
{
    uint32_t state = M32(0x489d8c);
    if (state != 1)
        return (int)state;
    uint32_t buf[15];
    uint32_t deadline = IAT(0x8074ac, u32_v_t)() + 10000;
    for (;;) {
        if (IAT(0x4d4450, dp_recv_t)((HWND)M32(0x52b87c), buf) != 0) {
            if (buf[0] == 0x22) return (int)buf[2];
            deadline = IAT(0x8074ac, u32_v_t)() + 10000;
            continue;
        }
        if (IAT(0x8074ac, u32_v_t)() < deadline)
            continue;
        break;
    }
    IAT(0x4d44b4, dp_stop_t)((HWND)M32(0x52b87c));
    M32(0x489d8c) = 0;
    CALL(void, __cdecl, 0x42d2c0, (void))();
    return -1;
}

/* 0x42d0c0: the net error dialog proc (stdcall, ret 0x10).  0x48: wp==1 -> -1; 0x110 INITDIALOG: SetFocus(GetDlgItem(dlg,1)),
 * returns 0; 0x111 COMMAND: wp==1 -> EndDialog(dlg,0), 1; 0x112 SYSCOMMAND: wp==0xf140 -> 1 else DefWindowProcA; else 0. */
int __stdcall re_Dlg_NetErrorProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case 0x48:
        if (wp == 1) return -1;
        break;
    case 0x110:
        IAT(0x807444, u32_p_t)((uintptr_t)IAT(0x807428, GetDlgItem_t)(dlg, 1));
        break;
    case 0x111:
        if (wp == 1) {
            IAT(0x807420, EndDialog_t)(dlg, 0);
            return 1;
        }
        break;
    case 0x112:
        if (wp == 0xf140) return 1;
        return (int)IAT(0x8073fc, DefWindowProc_t)(dlg, msg, wp, lp);
    }
    return 0;
}

/* shared body of the two error dialog launchers: SetFocus(hwnd), ShowCursor(1), Gfx_SetSuspend(1), modal dialog (template id
 * from table `tbl`, indexed by the language dword 0x52b8dc), ShowCursor(0), 0x436ec0(), quit if (0x459640==0 || 0x459644!=0) */
static void net_error_dialog(uint32_t tbl)
{
    IAT(0x807444, u32_p_t)(M32(0x52b87c));                 /* SetFocus */
    IAT(0x807410, u32_p_t)(1);                             /* ShowCursor(1) */
    CALL(void, __cdecl, 0x40e7b0, (uint32_t))(1);
    IAT(0x807430, DialogBoxParam_t)((HINSTANCE)M32(0x52b8c0), (const char *)(uintptr_t)((uint32_t *)tbl)[M32(0x52b8dc)],
                                    (HWND)M32(0x52b87c), (void *)0x42d0c0, 0);
    IAT(0x807410, u32_p_t)(0);                             /* ShowCursor(0) */
    CALL(void, __cdecl, 0x436ec0, (void))();
    if (M32(0x459640) == 0 || M32(0x459644) != 0)
        IAT(0x8073e8, u32_p_t)(0);                         /* PostQuitMessage(0) */
}

/* 0x42d240: error dialog, template table 0x489d50 */
void __cdecl re_Dlg_NetErrorShowA(void) { net_error_dialog(0x489d50); }
/* 0x42d2c0: error dialog, template table 0x489d68 */
void __cdecl re_Dlg_NetErrorShowB(void) { net_error_dialog(0x489d68); }

/* ---------------------------------------------------------------- stage pickup objects */

/* 0x4302d0: pop effect: flags(+0x18) = 0xffe, 0x41aba0(p,1,b), 0x41b0e0(p, 0x48af0c, 1, b) with b = (int8)(p[6]-1),
 * 0x412de0(x,y,z,1.0f) at the object position (0x8c,0x90,0x94), sound 0xa01107ff.  The `b` pushes carry stale upper
 * bits of eax (only al is set); callees read the low byte. */
void __cdecl re_StageObj_PopEffect(uint8_t *p)
{
    P32(p, 0x18) = 0xffe;
    uint8_t b = (uint8_t)(P8(p, 6) - 1);
    CALL(void, __cdecl, 0x41aba0, (void *, uint32_t, uint32_t))(p, 1, b);
    b = (uint8_t)(P8(p, 6) - 1);
    CALL(void, __cdecl, 0x41b0e0, (void *, uint32_t, uint32_t, uint32_t))(p, 0x48af0c, 1, b);
    CALL(void, __cdecl, 0x412de0, (uint32_t, uint32_t, uint32_t, uint32_t))(P32(p, 0x8c), P32(p, 0x90), P32(p, 0x94), 0x3f800000);
    SND(0xa01107ff);
}

/* 0x430090: state byte +8, tick byte +9.  If 0x41b770(p) (hit): PopEffect, +8 += 2.  Then +9++ (old<=0x0f: y -= 0.046666667
 * (0x44d9e0), return); otherwise set the fall accel (+0x26c=0xba8eb90c, +0x270=0xbc32674f), copy 3 dwords of velocity from
 * table 0x48adc8[(int8)p[7]*12] into +0x17c..0x184, +8 += 1, +9 = 0. */
void __cdecl re_StageObj_PickupTumble(uint8_t *p)
{
    if (OBJ_NEARTEST(p) & 0xff) {
        re_StageObj_PopEffect(p);
        P8(p, 8) = (uint8_t)(P8(p, 8) + 2);
    }
    uint8_t old = P8(p, 9);
    P8(p, 9) = (uint8_t)(old + 1);
    if (old <= 0x0f) {
        PF(p, 0x90) = PF(p, 0x90) - KF(0x44d9e0);
        return;
    }
    int idx = PS8(p, 7);
    P32(p, 0x270) = 0xbc32674f;
    P32(p, 0x26c) = 0xba8eb90c;
    uint32_t a = M32(0x48adc8 + idx * 12);
    P32(p, 0x17c) = a;
    uint32_t b = M32(0x48adcc + idx * 12);
    P32(p, 0x180) = b;
    uint32_t c = M32(0x48add0 + idx * 12);
    P32(p, 0x184) = c;
    P8(p, 8) = (uint8_t)(P8(p, 8) + 1);
    P8(p, 9) = 0;
}

/* 0x430130: bouncing pickup.  If not already hit (0x41b770): 0x41b640(p, 2.0f, p[0x34], 4.0f) true -> both players collect
 * (0x416820(&player) bit 0 / bit 1 -> byte 0x4cf1f1 / 0x4cf235 = 2, then 0x416840(&player); players 0x4cf1c0, 0x4cf204);
 * false -> skip the pop.  Pop: PopEffect, +8++.  Then +9 > 0x14 clears flag bit 7; integrate x,y,z with the velocity
 * (+0x17c,0x180,0x184); +0x27a += 0x800; if y > floor(+0x24) apply the accel (+0x26c,+0x270) to vx,vy; else bounce:
 * vx*=0.95, vy*=-0.7, vz*=0.95, y = floor, sound 0xa01400ff, +9++. */
void __cdecl re_StageObj_PickupBounce(uint8_t *p)
{
    int pop = 1;
    if (!(OBJ_NEARTEST(p) & 0xff)) {
        uint32_t r = CALL(uint32_t, __cdecl, 0x41b640, (void *, uint32_t, uint32_t, uint32_t))(p, 0x40000000, P32(p, 0x34), 0x40800000);
        if (!(r & 0xff)) {
            pop = 0;
        } else {
            if (CALL(uint32_t, __cdecl, 0x416820, (uint32_t))(0x4cf1c0) & 1) {
                MEM(uint8_t, 0x4cf1f1) = 2;
                CALL(void, __cdecl, 0x416840, (uint32_t))(0x4cf1c0);
            }
            if (CALL(uint32_t, __cdecl, 0x416820, (uint32_t))(0x4cf204) & 2) {
                MEM(uint8_t, 0x4cf235) = 2;
                CALL(void, __cdecl, 0x416840, (uint32_t))(0x4cf204);
            }
        }
    }
    if (pop) {
        re_StageObj_PopEffect(p);
        P8(p, 8) = (uint8_t)(P8(p, 8) + 1);
    }
    if (P8(p, 9) > 0x14)
        P32(p, 0) &= 0xffffff7fu;
    float nx = PF(p, 0x8c) + PF(p, 0x17c);
    float nz = PF(p, 0x94) + PF(p, 0x184);
    float ny = PF(p, 0x90) + PF(p, 0x180);
    PF(p, 0x8c) = nx;
    PF(p, 0x94) = nz;
    PF(p, 0x90) = ny;
    P16(p, 0x27a) = (uint16_t)(P16(p, 0x27a) + 0x800);
    if (PF(p, 0x90) > PF(p, 0x24)) {
        float a = PF(p, 0x26c) + PF(p, 0x17c);
        float b = PF(p, 0x270) + PF(p, 0x180);
        PF(p, 0x17c) = a;
        PF(p, 0x180) = b;
        return;
    }
    float a = PF(p, 0x17c) * KF(0x44d9ec);
    float b = PF(p, 0x180) * KF(0x44d9f0);
    float c = PF(p, 0x184) * KF(0x44d9ec);
    PF(p, 0x17c) = a;
    PF(p, 0x180) = b;
    PF(p, 0x184) = c;
    P32(p, 0x90) = P32(p, 0x24);
    SND(0xa01400ff);
    P8(p, 9) = (uint8_t)(P8(p, 9) + 1);
}

/* 0x4302a0: fade step: 0x41b160(p, 0.9f (0x3f666666), 1, (int8)(p[6]-1)); when the dword at +0x18 is 0, clear flag bit 7. */
void __cdecl re_StageObj_PickupFade(uint8_t *p)
{
    uint8_t b = (uint8_t)(P8(p, 6) - 1);
    CALL(void, __cdecl, 0x41b160, (void *, uint32_t, uint32_t, uint32_t))(p, 0x3f666666, 1, b);
    if (P32(p, 0x18) == 0)
        P32(p, 0) &= 0xffffff7fu;
}

/* 0x431410: debris spawn when hit (0x41b770): n = __ftol(rand(0x4ea200) * 0x44da08) & 7 (64-bit fistp truncation, x87 product
 * not rounded to float); 0x4041b0(p+0x730, p+0x814, p+0x730 + n*12 + 0x84), then 0x41bfa0(). */
void __cdecl re_StageObj_SpawnDebris(uint8_t *p)
{
    if (OBJ_NEARTEST(p) & 0xff) {
        int32_t n = (int32_t)(int64_t)((long double)KF(0x4ea200) * (long double)KF(0x44da08));
        uint8_t *s = p + 0x730;
        CALL(void, __cdecl, 0x4041b0, (void *, void *, void *))(s, p + 0x814, s + (n & 7) * 12 + 0x84);
        CALL(void, __cdecl, 0x41bfa0, (void))();
    }
}
