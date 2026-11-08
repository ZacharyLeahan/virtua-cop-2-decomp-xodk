/* Lane MISC batch misc-b56 (rec7-a / rec7-b / rec7-d pokes): 19 functions reached only by the unused stage spawn lists and
 * the Device Select pages.
 *
 *  - 0x435160..0x436450: the other Device Select pages (siblings of misc_b55's 0x434b80 Saturn page).  Each page has a
 *    load function (copies the stored choices of the current player from its byte table into 0x4ced90..93), a fill
 *    function (fills the combos 0x41e/0x41f/0x425/0x426 with the device names and selects the current choice), a combo
 *    helper (0x4354a0) and a dialog proc that keeps the combos distinct and writes the choices back on OK:
 *      0x435160/0x4351a0           Saturn page helpers (table 0x4d4278 stride 4, 4 combos; proc is misc_b55's 0x434b80)
 *      0x435a10/0x435a40/0x435510  game pad page: 3 combos + slider 0x46d, table 0x4d4280 stride 4
 *      0x435f90/0x435fc0/0x435c00  joystick page: 2 combos + slider, table 0x4d4270 stride 3
 *      0x436420/0x436450/0x436060  3-combo page + slider, table 0x4d4260 stride 4, 8 devices
 *  - 0x436790/0x436800/0x436af0/0x436de0: a stage object that rolls along a spline-ish list (0x436800 pushes its velocity
 *    around with the Body state functions at 0x4afc88 and draws two parts), a path-point step and a timed path advance.
 *  - 0x438e90/0x438ea0/0x43f160: tiny object init / forwarders.
 * Float expressions keep the x87 grouping of the disassembly (long double temporaries, rounded when stored).  All clean C. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"

#define U8(p, o)  (*(uint8_t *)((uint8_t *)(p) + (o)))
#define S8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define S16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o) (*(uint32_t *)((uint8_t *)(p) + (o)))
#define F32(p, o) (*(float *)((uint8_t *)(p) + (o)))

#define STAGE_TIMER   MEM(uint16_t, 0x4db8d8)

/* ---------------------------------------------------------------- Device Select pages */

typedef int  (__cdecl   *dp_wsprintf_t)(char *, const char *, ...);
typedef int  (__stdcall *dp_settext_t)(void *, int, const char *);
typedef int  (__stdcall *dp_enddlg_t)(void *, int);
typedef int  (__stdcall *dp_sendmsg_t)(void *, uint32_t, uint32_t, uint32_t);
typedef void *(__stdcall *dp_getitem_t)(void *, int);
#define DP_IAT(a, T)  ((T)(uintptr_t)MEM(uint32_t, a))
#define DP_SEND(h, m, w, l)  DP_IAT(0x807424, dp_sendmsg_t)((h), (m), (w), (l))
#define DP_ITEM(h, id)       DP_IAT(0x807428, dp_getitem_t)((h), (id))
#define DP_ENDDLG(h, r)      DP_IAT(0x807420, dp_enddlg_t)((h), (r))

#define DP_SEL(i)     MEM(uint8_t, 0x4ced90 + (i))     /* chosen device per combo 0..3 */
#define DP_PLAYER     MEM(int32_t, 0x4cee58)
#define DP_LANG       MEM(int32_t, 0x52b8dc)           /* language index into the string tables */
#define DP_NDEV       MEM(int32_t, 0x4cee60)           /* number of devices of the game pad page */
#define DP_TRACK      0x46d                            /* slider control */

#define COMBO_FILL(h, p)  CALL(void, __cdecl, 0x434b40, (void *, const void *))((h), (p))       /* fill with the whole list */
#define COMBO_FILLN(h, p, n) CALL(void, __cdecl, 0x4354a0, (void *, const void *, int))((h), (p), (n))

/* 0x4354a0 Dlg_ComboFillN: reset the combo (CB_RESETCONTENT) and add n strings (CB_ADDSTRING) from the pointer list */
void __cdecl re_Dlg_ComboFillN(void *combo, const uint32_t *strs, int n)
{
    DP_SEND(combo, 0x14b, 0, 0);
    for (; n > 0; n--)
        DP_SEND(combo, 0x143, 0, *strs++);
}

/* title "Player n" */
static void dp_title(void *dlg)
{
    char buf[256];
    DP_IAT(0x807458, dp_wsprintf_t)(buf, (const char *)(uintptr_t)MEM(uint32_t, 0x48f820 + DP_LANG * 4), DP_PLAYER + 1);
    DP_IAT(0x807454, dp_settext_t)(dlg, 0x473, buf);
}

static void dp_select(void *dlg, int id, uint8_t sel)
{
    DP_SEND(DP_ITEM(dlg, id), 0x14e, sel, 0);   /* CB_SETCURSEL */
}

/* combo `which` was changed to `sel`: any other combo holding the same device moves on to the next free one (wrapping at
 * `wrap`; `chk` tells whether a device is taken), then the combo itself is re-selected */
typedef int (*dp_chk_t)(uint8_t b, int lim);
static int dp_chk_gp(uint8_t b, int lim)  { return CALL(int, __cdecl, 0x435bd0, (uint32_t, int))(b, lim); }
static int dp_chk_joy(uint8_t b, int lim) { (void)lim; return CALL(int, __cdecl, 0x436040, (uint32_t))(b); }
static int dp_chk_3(uint8_t b, int lim)   { (void)lim; return CALL(int, __cdecl, 0x4364f0, (uint32_t))(b); }

static void dp_resolve(void *dlg, void *combo, int which, uint16_t sel, int ncombos, const int *ids, int wrap, dp_chk_t chk,
                       int lim)
{
    DP_SEL(which) = (uint8_t)sel;
    for (int i = 0; i < ncombos; i++) {
        if (DP_SEL(i) == (uint8_t)sel && which != i) {
            uint8_t b = (uint8_t)sel;
            do {
                b = (uint8_t)(b + 1);
                if ((int)b >= wrap) b = 0;
            } while (chk(b, lim) != 0);
            DP_SEL(i) = b;
            dp_select(dlg, ids[i], b);
        }
    }
    DP_SEND(combo, 0x14e, sel, 0);
}

/* 0x435160 Dlg_PadLoad4: load the four stored choices of the current player (table 0x4d4278) */
void __cdecl re_Dlg_PadLoad4(void)
{
    for (int i = 0; i < 4; i++)
        DP_SEL(i) = MEM(uint8_t, 0x4d4278 + DP_PLAYER * 4 + i);
}

/* 0x4351a0 Dlg_PadFill4: fill the four combos for the device count of the page (2: two lists + two on/off lists,
 * 3: three lists + one on/off list, else four lists) and select the current choices */
void __cdecl re_Dlg_PadFill4(void *dlg)
{
    int n = (DP_PLAYER == 0 || MEM(int32_t, 0x48f8bc) != 6) ? MEM(int32_t, 0x4ced88) : MEM(int32_t, 0x4ced8c);
    uint32_t list = 0x48f718 + DP_LANG * 40;     /* list of device names */
    uint32_t onoff = 0x48f7f8 + DP_LANG * 8;     /* list of the 2 on/off strings */
    static const int ids[4] = { 0x41e, 0x41f, 0x425, 0x426 };
    for (int i = 0; i < 4; i++) {
        void *h = DP_ITEM(dlg, ids[i]);
        int plain = (n == 2) ? (i < 2) : (n == 3) ? (i < 3) : 1;
        if (plain) COMBO_FILLN(h, (void *)(uintptr_t)list, n);
        else       COMBO_FILL(h, (void *)(uintptr_t)onoff);
        DP_SEND(h, 0x14e, plain ? DP_SEL(i) : 0, 0);
    }
}

/* 0x435a10 Dlg_PadLoad3: load three choices (table 0x4d4280, stride 4) */
void __cdecl re_Dlg_PadLoad3(void)
{
    for (int i = 0; i < 3; i++)
        DP_SEL(i) = MEM(uint8_t, 0x4d4280 + DP_PLAYER * 4 + i);
}

/* 0x435a40 Dlg_PadFill3: combos 0x41e/0x41f (+ 0x426 as the third) */
void __cdecl re_Dlg_PadFill3(void *dlg)
{
    int n = (DP_PLAYER == 0 || MEM(int32_t, 0x48f8bc) != 4) ? MEM(int32_t, 0x4ced88) : MEM(int32_t, 0x4ced8c);
    uint32_t list = 0x48f718 + DP_LANG * 40;
    void *h;
    if (n == 2) {
        h = DP_ITEM(dlg, 0x41e); COMBO_FILLN(h, (void *)(uintptr_t)list, 2); DP_SEND(h, 0x14e, DP_SEL(0), 0);
        h = DP_ITEM(dlg, 0x41f); COMBO_FILLN(h, (void *)(uintptr_t)list, 2); DP_SEND(h, 0x14e, DP_SEL(1), 0);
        h = DP_ITEM(dlg, 0x426); COMBO_FILL(h, (void *)(uintptr_t)(0x48f7f8 + DP_LANG * 8)); DP_SEND(h, 0x14e, 0, 0);
        return;
    }
    h = DP_ITEM(dlg, 0x41e); COMBO_FILL(h, (void *)(uintptr_t)list); DP_SEND(h, 0x14e, DP_SEL(0), 0);
    h = DP_ITEM(dlg, 0x41f); COMBO_FILL(h, (void *)(uintptr_t)list); DP_SEND(h, 0x14e, DP_SEL(1), 0);
    h = DP_ITEM(dlg, 0x426); COMBO_FILL(h, (void *)(uintptr_t)list); DP_SEND(h, 0x14e, DP_SEL(2), 0);
}

/* 0x435510 Dlg_PadProc3 (stdcall 4): the game pad page with a slider.  WM_INITDIALOG titles it, sets the slider range and
 * position (byte 3 of the stored row), loads/fills the combos and takes the device count; 0x417 resets the choices; OK
 * stores the choices (+ slider position) into the row at 0x4d4280; the combos keep their devices distinct. */
int __stdcall re_Dlg_PadProc3(void *dlg, uint32_t msg, uint32_t wp, uint32_t lp)
{
    int p = DP_PLAYER;
    void *h;
    switch (msg) {
    case 0x48:
        return wp == 1 ? -1 : 1;
    case 0x110:
        dp_title(dlg);
        h = DP_ITEM(dlg, DP_TRACK);
        DP_SEND(h, 0x406, 1, 0x40000);
        DP_SEND(h, 0x405, 1, MEM(uint8_t, 0x4d4283 + p * 4));
        CALL(void, __cdecl, 0x435a10, (void))();
        CALL(void, __cdecl, 0x435a40, (void *))(dlg);
        DP_NDEV = (p == 0 || MEM(int32_t, 0x48f8bc) != 4) ? MEM(int32_t, 0x4ced88) : MEM(int32_t, 0x4ced8c);
        return 1;
    case 0x111: {
        uint32_t id = wp & 0xffff;
        int which = 0;
        if (id < 0x418) {
            if (id == 0x417) {
                DP_SEL(2) = (DP_NDEV == 2) ? 0 : (uint8_t)(DP_NDEV - 1);
                DP_SEL(1) = 1;
                DP_SEL(0) = 0;
                h = DP_ITEM(dlg, DP_TRACK);
                DP_SEND(h, 0x405, 1, 2);
                CALL(void, __cdecl, 0x434ab0, (void *))(dlg);
                CALL(void, __cdecl, 0x435a40, (void *))(dlg);
            } else if (id == 1) {
                MEM(uint8_t, 0x4d4282 + p * 4) = (DP_NDEV == 2) ? 0xff : DP_SEL(2);
                MEM(uint8_t, 0x4d4280 + p * 4) = DP_SEL(0);
                MEM(uint8_t, 0x4d4281 + p * 4) = DP_SEL(1);
                h = DP_ITEM(dlg, DP_TRACK);
                MEM(uint8_t, 0x4d4283 + p * 4) = (uint8_t)DP_SEND(h, 0x400, 0, 0);
                DP_ENDDLG(dlg, 1);
            } else if (id == 2) {
                DP_ENDDLG(dlg, 0);
            }
            return 1;
        }
        if (id == 0x41e) which = 0;
        else if (id == 0x41f) which = 1;
        else if (id == 0x426) which = 2;
        else return 1;
        if ((wp >> 16) == 8 || (wp >> 16) == 10) {
            void *combo = (void *)(uintptr_t)lp;
            uint16_t sel = (uint16_t)DP_SEND(combo, 0x147, 0, 0);   /* CB_GETCURSEL */
            if (DP_NDEV < 3) {
                if (which != 2) {
                    static const int ids[2] = { 0x41e, 0x41f };
                    dp_resolve(dlg, combo, which, sel, 2, ids, 2, dp_chk_gp, 2);
                }
            } else {
                static const int ids[3] = { 0x41e, 0x41f, 0x426 };
                dp_resolve(dlg, combo, which, sel, 3, ids, DP_NDEV, dp_chk_gp, DP_NDEV);
            }
        }
        return 1;
    }
    case 0x112:
        return 1;
    }
    return 0;
}

/* 0x435f90 Dlg_JoyLoad2: two choices from table 0x4d4270 (stride 3) */
void __cdecl re_Dlg_JoyLoad2(void)
{
    DP_SEL(0) = MEM(uint8_t, 0x4d4270 + DP_PLAYER * 3);
    DP_SEL(1) = MEM(uint8_t, 0x4d4271 + DP_PLAYER * 3);
}

/* 0x435fc0 Dlg_JoyFill2 */
void __cdecl re_Dlg_JoyFill2(void *dlg)
{
    uint32_t list = 0x48f868 + DP_LANG * 16;
    void *h = DP_ITEM(dlg, 0x41e);
    COMBO_FILL(h, (void *)(uintptr_t)list);
    DP_SEND(h, 0x14e, DP_SEL(0), 0);
    h = DP_ITEM(dlg, 0x41f);
    COMBO_FILL(h, (void *)(uintptr_t)list);
    DP_SEND(h, 0x14e, DP_SEL(1), 0);
}

/* 0x435c00 Dlg_JoyProc2 (stdcall 4): two-combo page with a slider, row at 0x4d4270 (stride 3) */
int __stdcall re_Dlg_JoyProc2(void *dlg, uint32_t msg, uint32_t wp, uint32_t lp)
{
    int p = DP_PLAYER;
    void *h;
    uint32_t pos;
    switch (msg) {
    case 0x48:
        return wp == 1 ? -1 : 1;
    case 0x110:
        dp_title(dlg);
        CALL(void, __cdecl, 0x435f90, (void))();
        h = DP_ITEM(dlg, DP_TRACK);
        DP_SEND(h, 0x406, 1, 0x40000);
        pos = MEM(uint8_t, 0x4d4272 + p * 3);
        break;
    case 0x111: {
        uint32_t id = wp & 0xffff;
        int which = 0;
        if (id > 0x417) {
            if (id == 0x41e) which = 0;
            else if (id == 0x41f) which = 1;
            else return 1;
            if ((wp >> 16) != 8 && (wp >> 16) != 10) return 1;
            void *combo = (void *)(uintptr_t)lp;
            uint16_t sel = (uint16_t)DP_SEND(combo, 0x147, 0, 0);
            static const int ids[2] = { 0x41e, 0x41f };
            dp_resolve(dlg, combo, which, sel, 2, ids, 2, dp_chk_joy, 2);
            return 1;
        }
        if (id != 0x417) {
            if (id == 1) {
                MEM(uint8_t, 0x4d4270 + p * 3) = DP_SEL(0);
                MEM(uint8_t, 0x4d4271 + p * 3) = DP_SEL(1);
                h = DP_ITEM(dlg, DP_TRACK);
                MEM(uint8_t, 0x4d4272 + p * 3) = (uint8_t)DP_SEND(h, 0x400, 0, 0);
                DP_ENDDLG(dlg, 1);
            } else if (id == 2) {
                DP_ENDDLG(dlg, 0);
            }
            return 1;
        }
        DP_SEL(0) = 0;
        DP_SEL(1) = 1;
        h = DP_ITEM(dlg, DP_TRACK);
        pos = 2;
        break;
    }
    case 0x112:
        return 1;
    default:
        return 0;
    }
    DP_SEND(h, 0x405, 1, pos);
    CALL(void, __cdecl, 0x435fc0, (void *))(dlg);
    return 1;
}

/* 0x436420 Dlg_Joy3Load: three choices from table 0x4d4260 (stride 4) */
void __cdecl re_Dlg_Joy3Load(void)
{
    for (int i = 0; i < 3; i++)
        DP_SEL(i) = MEM(uint8_t, 0x4d4260 + DP_PLAYER * 4 + i);
}

/* 0x436450 Dlg_Joy3Fill: combos 0x41e/0x41f/0x425 with the list at 0x48fb18 */
void __cdecl re_Dlg_Joy3Fill(void *dlg)
{
    static const int ids[3] = { 0x41e, 0x41f, 0x425 };
    for (int i = 0; i < 3; i++) {
        void *h = DP_ITEM(dlg, ids[i]);
        COMBO_FILL(h, (void *)(uintptr_t)0x48fb18);
        DP_SEND(h, 0x14e, DP_SEL(i), 0);
    }
}

/* 0x436060 Dlg_Joy3Proc (stdcall 4): three-combo page with a slider, row at 0x4d4260 (stride 4), 8 devices */
int __stdcall re_Dlg_Joy3Proc(void *dlg, uint32_t msg, uint32_t wp, uint32_t lp)
{
    int p = DP_PLAYER;
    void *h;
    uint32_t pos;
    switch (msg) {
    case 0x48:
        return wp == 1 ? -1 : 1;
    case 0x110:
        dp_title(dlg);
        CALL(void, __cdecl, 0x436420, (void))();
        h = DP_ITEM(dlg, DP_TRACK);
        DP_SEND(h, 0x406, 1, 0x40000);
        pos = MEM(uint8_t, 0x4d4263 + p * 4);
        break;
    case 0x111: {
        uint32_t id = wp & 0xffff;
        int which = 0;
        if (id > 0x417) {
            if (id == 0x41e) which = 0;
            else if (id == 0x41f) which = 1;
            else if (id == 0x425) which = 2;
            else return 1;
            if ((wp >> 16) != 8 && (wp >> 16) != 10) return 1;
            void *combo = (void *)(uintptr_t)lp;
            uint16_t sel = (uint16_t)DP_SEND(combo, 0x147, 0, 0);
            static const int ids[3] = { 0x41e, 0x41f, 0x425 };
            dp_resolve(dlg, combo, which, sel, 3, ids, 8, dp_chk_3, 8);
            return 1;
        }
        if (id != 0x417) {
            if (id == 1) {
                MEM(uint8_t, 0x4d4260 + p * 4) = DP_SEL(0);
                MEM(uint8_t, 0x4d4261 + p * 4) = DP_SEL(1);
                MEM(uint8_t, 0x4d4262 + p * 4) = DP_SEL(2);
                h = DP_ITEM(dlg, DP_TRACK);
                MEM(uint8_t, 0x4d4263 + p * 4) = (uint8_t)DP_SEND(h, 0x400, 0, 0);
                DP_ENDDLG(dlg, 1);
            } else if (id == 2) {
                DP_ENDDLG(dlg, 0);
            }
            return 1;
        }
        DP_SEL(0) = 0;
        DP_SEL(1) = 2;
        DP_SEL(2) = 1;
        h = DP_ITEM(dlg, DP_TRACK);
        pos = 2;
        break;
    }
    case 0x112:
        return 1;
    default:
        return 0;
    }
    DP_SEND(h, 0x405, 1, pos);
    CALL(void, __cdecl, 0x436450, (void *))(dlg);
    return 1;
}

/* ---------------------------------------------------------------- objects */

/* 0x436790 Obj_Init436790: pick the body pointer table entry and part id by e[7], install the state 0x436800, hidden flag */
void __cdecl re_Obj_Init436790(uint8_t *e)
{
    static const uint8_t part[3] = { 0x16, 0x17, 0x15 };
    static const uint32_t body[3] = { 0x475e40, 0x475f10, 0x4760e8 };
    U8(e, 0x730) = 0;
    U8(e, 0x774) = 0;
    U32(e, 0x734) = body[S8(e, 7)];
    U32(e, 0x1c) = U32(e, 0x18);
    U32(e, 0x38) = 0x436800;
    U32(e, 0) |= 0x40;
    U8(e, 0xb) = part[S8(e, 7)];
}

/* 0x436800 Obj_Tick436800 */
#define LUT_4000(a)   CALL(long double, __cdecl, 0x405110, (int16_t))(a)
#define SQRT_F(x)     CALL(long double, __cdecl, 0x4050f0, (float))(x)
#define ATAN2_F(a, b) ((int16_t)CALL(int32_t, __cdecl, 0x404e60, (float, float))((a), (b)))
void __cdecl re_Obj_Tick436800(uint8_t *e)
{
    uint8_t *body = e + 0x730;
    typedef void (__cdecl *state_fn)(void *, void *);

    if (CALL(uint8_t, __cdecl, 0x41b770, (void *))(e))
        U32(e, 0x38) = 0x41dcf0;
    ((state_fn)(uintptr_t)MEM(uint32_t, 0x4afc88 + *(int32_t *)(uintptr_t)U32(body, 4) * 4))(e, body);

    int16_t a = (int16_t)(S16(e, 0x36c) + S16(e, 0x2f4));
    S16(e, 0x2f4) = a;
    a = (int16_t)(a + S16(e, 0x27c));
    S16(e, 0x27c) = a;

    static const float k = 0.0108888885f;
    long double s = LUT_4000(a) * k;
    float m = (float)-s;
    float len = (float)SQRT_F((float)((long double)F32(e, 0x17c) * F32(e, 0x17c) + (long double)F32(e, 0x184) * F32(e, 0x184)));
    if (len == 0.0f) {
        F32(body, 0x14) = 0.0f;
        F32(body, 0x1c) = 0.0f;
    } else {
        F32(body, 0x14) = F32(e, 0x184) / len;
        F32(body, 0x1c) = -F32(e, 0x17c) / len;
    }
    F32(e, 0x17c) = (float)((long double)F32(body, 0x14) * m + F32(e, 0x17c));
    {
        float nx = (float)((long double)F32(e, 0x17c) + F32(e, 0x26c));
        float nz = (float)((long double)F32(body, 0x1c) * m + F32(e, 0x184));
        F32(e, 0x17c) = nx;
        F32(e, 0x184) = nz;
    }
    {
        float nz = (float)((long double)F32(e, 0x184) + F32(e, 0x274));
        float px = (float)((long double)F32(e, 0x17c) + F32(e, 0x8c));
        F32(e, 0x184) = nz;
        F32(e, 0x8c) = px;
    }
    F32(e, 0x94) = (float)((long double)F32(e, 0x184) + F32(e, 0x94));

    if ((U32(e, 0x17c) & 0x7fffffff) || (U32(e, 0x180) & 0x7fffffff) || (U32(e, 0x184) & 0x7fffffff)) {
        U32(body, 8) = U32(e, 0x17c);
        U32(body, 0xc) = U32(e, 0x180);
        U32(body, 0x10) = U32(e, 0x184);
    }
    S16(e, 0x27a) = CALL(int16_t, __cdecl, 0x404e60, (uint32_t, uint32_t))(U32(body, 0x10), U32(body, 8));
    {
        float hyp = (float)SQRT_F((float)((long double)F32(body, 8) * F32(body, 8) + (long double)F32(body, 0x10) * F32(body, 0x10)));
        S16(e, 0x278) = (int16_t)-CALL(int16_t, __cdecl, 0x404e60, (float, uint32_t))(hyp, U32(body, 0xc));
    }
    CALL(void, __cdecl, 0x41c410, (void *))(e);
    CALL(void, __cdecl, 0x41b030, (void *))(e);
    U32(e, 0) |= U8(body, 0x44) & 0x40;
    CALL(int, __cdecl, 0x441a90, (void))();
    CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(U32(e, 0x8c), U32(e, 0x90), U32(e, 0x94));
    CALL(void, __cdecl, 0x441c00, (int16_t))(S16(e, 0x27a));
    CALL(int, __cdecl, 0x441a90, (void))();
    CALL(void, __cdecl, 0x441d00, (int16_t))(S16(e, 0x27c));
    CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(0, 0x3f000000, 0);
    CALL(void, __cdecl, 0x4417c0, (void *))(e + 0x370);
    if (!(U32(e, 0) & 0x40)) {
        if (U32(e, 0x18) & 1)
            CALL(void, __cdecl, 0x4421c0, (uint32_t))(U32(e, 0x3c));
        CALL(void, __cdecl, 0x41bab0, (void *, uint32_t, uint32_t))(e, 2, (uint8_t)(U8(e, 6) - 1));
    }
    CALL(int, __cdecl, 0x441a70, (void))();
    if (!(U32(e, 0) & 0x40)) {
        CALL(void, __cdecl, 0x441e00, (uint32_t, uint32_t, uint32_t))(0x3f800000, 0x3dcccccd, 0x3f800000);
        CALL(void, __cdecl, 0x441d00, (int16_t))(S16(e, 0x27c));
        CALL(void, __cdecl, 0x441e70, (uint32_t, uint32_t, uint32_t))(0, 0x3f000000, 0);
        CALL(void, __cdecl, 0x4417c0, (void *))(e + 0x3a0);
        CALL(void, __cdecl, 0x4421c0, (uint32_t))(U32(e, 0x40));
    }
    CALL(int, __cdecl, 0x441a70, (void))();
}

/* 0x436af0 Path_Step (cdecl 2): copy x/y/z of the path point (words 3, 5, 7 of the 8-word record) into the object and advance */
void __cdecl re_Path_Step436af0(void *unused, uint8_t *e)
{
    (void)unused;
    uint8_t *pt = (uint8_t *)(uintptr_t)U32(e, 4);
    U32(e, 8) = U32(pt, 0xc);
    U32(e, 0xc) = U32(pt, 0x14);
    U32(e, 0x10) = U32(pt, 0x1c);
    U32(e, 4) = (uint32_t)(uintptr_t)(pt + 0x20);
}

/* 0x436de0 Path_TimedAdvance (cdecl 2): on first call take the wake time from the current path record (+8) and set
 * flags 0xc0; once the stage timer reaches it clear the 0xc0 bits and move to the next record (0x10 bytes) */
void __cdecl re_Path_TimedAdvance(void *unused, uint8_t *e)
{
    (void)unused;
    if (!(U8(e, 0x44) & 0x80)) {
        S16(e, 0) = (int16_t)*(int32_t *)(uintptr_t)(U32(e, 4) + 8);
        U8(e, 0x44) |= 0xc0;
    }
    if ((int)S16(e, 0) <= (int)STAGE_TIMER) {
        U8(e, 0x44) &= 0x3f;
        U32(e, 4) += 0x10;
    }
}

/* 0x438e90 Obj_Fwd438e90 */
void __cdecl re_Obj_Fwd438e90(void *e)
{
    CALL(void, __cdecl, 0x438db0, (void *))(e);
}

/* 0x438ea0 Obj_Init438ea0: install 0x438e90 as the state and run it */
void __cdecl re_Obj_Init438ea0(uint8_t *e)
{
    U32(e, 0x38) = 0x438e90;
    CALL(void, __cdecl, 0x438e90, (void *))(e);
}

/* 0x43f160 Obj_Init43f160: body descriptor 0x46f700, a per-variant record from 0x471f08 and part id from 0x46f750 */
void __cdecl re_Obj_Init43f160(uint8_t *e)
{
    uint8_t *body = e + 0x730;
    U8(e, 0x77f) = 2;
    U32(body, 0) = 0x46f700;
    U32(e, 0x778) = MEM(uint32_t, 0x471f08 + S8(e, 7) * 4);
    U8(e, 0xb) = MEM(uint8_t, 0x46f750 + S8(e, 7));
    CALL(void, __cdecl, 0x43f1a0, (void *, void *))(e, body);
}
