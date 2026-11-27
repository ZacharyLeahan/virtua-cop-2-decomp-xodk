/* Input decode: DirectInput / joystick / Saturn-pad state -> Saturn-style peripheral blocks
 * (Input_ReadPort), peripheral blocks -> per-player cursor ports (Input_Update / Input_DecodePort and
 * the per-device decoders), and the cursor movement handlers.  The DInput COM calls themselves live
 * in DInput_PollKeyboard / DInput_PollMouse (not replaced).  Button words are active-low Saturn
 * bits, see PadRaw in sys.h. */
#include "sys.h"

_Static_assert(sizeof(InputPort) == 0x50, "InputPort size");

/* Saturn pad button bits as used by Input_ReadPort (cleared = pressed) */
enum {
    PAD_A = 0xfbff,        /* fire */
    PAD_B = 0xfdff,        /* reload */
    PAD_C = 0xfeff,
    PAD_START = 0xf7ff,
    PAD_UP = 0xefff,
    PAD_DOWN = 0xdfff,
    PAD_LEFT = 0xbfff,
    PAD_RIGHT = 0x7fff,
};

#define JOY_POS(id, info) ((int)((int (__stdcall *)(UINT, void *))(uintptr_t)MEM(uint32_t, 0x8074a4))((id), (info)))

static inline int16_t clamp_axis(int16_t v)   /* -0x7f..0x80 */
{
    if (v > 0x80) return 0x80;
    if (v < -0x7f) return -0x7f;
    return v;
}

/* Joystick/Saturn-pad analog scaling selector (ini "sensitivity"): 0 = /3, 1 = /2, 2 = x1, 3 = x2, 4 = x3 */
static inline int scale_axis(int v, unsigned sel)
{
    switch (sel) {
    case 0: return v / 3;
    case 1: return v / 2;
    case 3: return v * 2;
    case 4: return v * 3;
    default: return v;
    }
}

/* Reads the PC device assigned to `player` (g_padDevice) and writes the Saturn peripheral block `raw`.
 * Mouse -> id 0xe3, keyboard / joystick-as-pad / Saturn pad -> id 0x02, analog stick -> id 0x16.
 * raw->edge = ~previous held | held (a 0 bit is a fresh press).  Afterwards the in-game menu
 * request flags from WndProc (g_menuReq9c51 / 9c42) mask the Start / button bits. */
void __cdecl re_Input_ReadPort(PadRaw *raw, int player)
{
    uint16_t *prev = &g_padPrevHeld[player];
    SYS_COV();
    g_ssPortSel = 1;
    g_joyIndex = 1;
    switch (g_padDevice[player]) {
    case 0:  /* mouse (+ wheel-less 3 buttons) */
        if (g_diMouseHr == 0) {
            raw->id = 0xe3;
            raw->held = 0xffff;
            if (g_mouseButtons[2]) raw->held = PAD_START;
            if (g_mouseButtons[g_cfgMouse[0]]) raw->held &= PAD_A;
            if (g_mouseButtons[g_cfgMouse[1]]) raw->held &= PAD_B;
            raw->x = (int16_t)((g_cfgMouse[2] + 1) * MEM(uint16_t, 0x4cedf8));
            raw->y = (int16_t)((g_cfgMouse[2] + 1) * MEM(uint16_t, 0x4cedfc));
            raw->edge = (uint16_t)(~*prev | raw->held);
        }
        break;
    case 1:
    case 2: {  /* keyboard: 8 scan codes per player in port order */
        const uint8_t *k = &g_cfgKeys[(g_padDevice[player] - 1) * 8];   /* device 1 = key set 1, device 2 = key set 2 */
        raw->id = 2;
        raw->held = 0xffff;
        if (g_keyState[k[4]] & 0x80) raw->held = PAD_A;       /* first test assigns, the rest AND */
        if (g_keyState[k[5]] & 0x80) raw->held &= PAD_C;
        if (g_keyState[k[6]] & 0x80) raw->held &= PAD_B;
        if (g_keyState[k[2]] & 0x80) raw->held &= PAD_LEFT;
        if (g_keyState[k[3]] & 0x80) raw->held &= PAD_RIGHT;
        if (g_keyState[k[0]] & 0x80) raw->held &= PAD_UP;
        if (g_keyState[k[1]] & 0x80) raw->held &= PAD_DOWN;
        if (g_keyState[k[7]] & 0x80) raw->held &= PAD_START;
        raw->edge = (uint16_t)(~*prev | raw->held);
        break;
    }
    case 3:
    case 4: {  /* analog joystick (case 3 = joystick 0, case 4 = joystick 1) */
        if (g_padDevice[player] == 3) g_joyIndex = 0;
        g_joyInfo[0] = 0x34;
        g_joyInfo[1] = 0xff;
        (void)JOY_POS(g_joyIndex, g_joyInfo);
        int16_t sx = (int16_t)((g_joyInfo[2] - g_joyCenterX[g_joyIndex]) >> 8);
        int16_t sy = (int16_t)((g_joyInfo[3] - g_joyCenterY[g_joyIndex]) >> 8);
        if (sx < 0x10 && sx > -0x10) sx = 0;
        if (sy < 0x10 && sy > -0x10) sy = 0;
        unsigned sel = g_cfgJoyStick[player * 4 + 3];
        sx = (int16_t)scale_axis(sx, sel);
        sy = (int16_t)scale_axis(sy, sel);
        sx = (int16_t)(clamp_axis(sx) + 0x7f);
        sy = (int16_t)(clamp_axis(sy) + 0x7f);
        raw->x = (int16_t)((uint16_t)((uint16_t)sy << 8) | (uint16_t)sx);   /* both axes packed in the X word */
        raw->id = 0x16;
        raw->held = 0xffff;
        if (g_joyInfo[8] & (1u << (g_cfgJoyStick[player * 4 + 0] & 0x1f))) raw->held = PAD_A;
        if (g_joyInfo[8] & (1u << (g_cfgJoyStick[player * 4 + 1] & 0x1f))) raw->held &= PAD_B;
        if (g_joyInfo[8] & (1u << (g_cfgJoyStick[player * 4 + 2] & 0x1f))) raw->held &= PAD_START;
        raw->edge = (uint16_t)(~*prev | raw->held);
        break;
    }
    case 5:
    case 6: {  /* joystick as digital pad */
        if (g_padDevice[player] == 5) g_joyIndex = 0;
        g_joyInfo[0] = 0x34;
        g_joyInfo[1] = 0xff;
        (void)JOY_POS(g_joyIndex, g_joyInfo);
        raw->id = 2;
        raw->held = 0xffff;
        if (g_joyInfo[8] & (1u << (g_cfgJoyPad[player * 4 + 0] & 0x1f))) raw->held = PAD_A;
        if (g_joyInfo[8] & (1u << (g_cfgJoyPad[player * 4 + 2] & 0x1f))) raw->held &= PAD_C;
        if (g_joyInfo[8] & (1u << (g_cfgJoyPad[player * 4 + 1] & 0x1f))) raw->held &= PAD_B;
        if (g_joyInfo[8] & (1u << (g_cfgJoyPad[player * 4 + 3] & 0x1f))) raw->held &= PAD_START;
        if (g_joyInfo[2] < 0x5556) raw->held &= PAD_LEFT;
        if (g_joyInfo[2] > 0xaaaa) raw->held &= PAD_RIGHT;
        if (g_joyInfo[3] < 0x5556) raw->held &= PAD_UP;
        if (g_joyInfo[3] > 0xaaaa) raw->held &= PAD_DOWN;
        raw->edge = (uint16_t)(~*prev | raw->held);
        break;
    }
    case 7:
    case 8: {  /* real Saturn pad through segajoy.vxd (port 0 / 1) */
        if (g_padDevice[player] == 7) g_ssPortSel = 0;
        if (g_segaJoyHandle != 0)
            DeviceIoControl((HANDLE)(intptr_t)g_segaJoyHandle, 0x1001, &g_ssPortSel, 4, NULL, 0, NULL, NULL);
        if (g_ssPortSel != 0) {
            int type = g_ssPadType, sub = g_ssPadSub;
            int mouseLike = (type == 3 && sub == 0) || (type == 5 && sub == 0xe);
            if (mouseLike) {                                 /* Saturn mouse */
                raw->id = 0xe3;
                raw->held = 0xffff;
                if (g_ssPadButtons & 0x100) raw->held = PAD_START;
                if (g_ssPadButtons & (1u << (g_cfgSsMouse[player * 3 + 0] & 0x1f))) raw->held &= PAD_A;
                if (g_ssPadButtons & (1u << (g_cfgSsMouse[player * 3 + 1] & 0x1f))) raw->held &= PAD_B;
                uint16_t ax = (uint16_t)g_ssPadX, ay = (uint16_t)g_ssPadY;
                raw->edge = (uint16_t)(~*prev | raw->held);
                raw->x = (int16_t)((g_cfgSsMouse[player * 3 + 2] + 1) * (uint16_t)(ax - 0x80));
                raw->y = (int16_t)((g_cfgSsMouse[player * 3 + 2] + 1) * (uint16_t)(ay - 0x80));
            } else if (type == 5 && sub == 1) {              /* Saturn 3D (analog) pad */
                raw->id = 0x16;
                raw->held = 0xffff;
                if (g_ssPadButtons & 0x100) raw->held = PAD_START;
                if (g_ssPadButtons & (1u << (g_cfgSsPad[player * 4 + 0] & 0x1f))) raw->held &= PAD_A;
                if (g_ssPadButtons & (1u << (g_cfgSsPad[player * 4 + 1] & 0x1f))) raw->held &= PAD_B;
                raw->edge = (uint16_t)(~*prev | raw->held);
                int ax = (int)g_ssPadX - 0x80, ay = (int)g_ssPadY - 0x80;
                unsigned sel = g_cfgSsPad[player * 4 + 3];
                ax = scale_axis(ax, sel);
                ay = scale_axis(ay, sel);
                if (sel == 3 || sel == 4) {
                    if (ax > 0x7f) ax = 0x7f; else if (ax < -0x80) ax = -0x80;
                    if (ay > 0x7f) ay = 0x7f; else if (ay < -0x80) ay = -0x80;
                }
                raw->x = (int16_t)((uint16_t)((uint16_t)(ay + 0x80) << 8) | (uint16_t)(ax + 0x80));
                goto tail;
            } else if ((type == 5 && sub == 0) || (type == 0xb && sub == 0)) {   /* Saturn digital pad */
                raw->id = 2;
                raw->held = 0xffff;
                if (g_ssPadButtons & (1u << (g_cfgSsPad[player * 4 + 0] & 0x1f))) raw->held = PAD_A;
                if (g_ssPadButtons & (1u << (g_cfgSsPad[player * 4 + 2] & 0x1f))) raw->held &= PAD_C;
                if (g_ssPadButtons & (1u << (g_cfgSsPad[player * 4 + 1] & 0x1f))) raw->held &= PAD_B;
                if (g_ssPadButtons & 0x100) raw->held &= PAD_START;
                if (g_ssPadX < 0x80) raw->held &= PAD_LEFT;
                if (g_ssPadX > 0x80) raw->held &= PAD_RIGHT;
                if (g_ssPadY < 0x80) raw->held &= PAD_UP;
                if (g_ssPadY > 0x80) raw->held &= PAD_DOWN;
                raw->edge = (uint16_t)(~*prev | raw->held);
            } else {
                raw->id = 0xff;
            }
        }
        break;
    }
    default:
        break;
    }
tail:
    /* In-game menu request from WndProc: suppress Start for players that may not use it. */
    if (g_menuReq9c51 != 0) {
        const uint8_t *pl = NULL;
        int allowed = 0;
        if (g_netMode == 0) {
            pl = &MEM(uint8_t, 0x4cf1c0 + player * 0x44);
            allowed = 1;
        } else if ((uint16_t)g_gameMode == 0xc) {
            if (player == 0) { pl = &MEM(uint8_t, 0x4cf1c0); allowed = 1; }
        } else if (player == 0) {
            pl = &MEM(uint8_t, 0x4cf1c0 + (g_netIsClient ^ 1) * 0x44);
            allowed = 1;
        }
        if (allowed && pl[1] == 2 && pl[2] != 0 && (g_gunLockMask == 0 || (g_gunLockMask & pl[0]) != 0)) {
            raw->edge &= 0xf7ff;
            raw->held &= 0xf7ff;
        }
    }
    if (g_menuReq9c42 != 0) {
        raw->edge &= 0xf7ff;
        raw->held &= 0xf0ff;
    }
    *prev = PADRAW(player)->held;
}

/* ---------------------------------------------------------------------------------------------
 * Peripheral block -> port
 * ------------------------------------------------------------------------------------------- */

/* The Saturn SMPC peripheral poll shell: every helper it calls is an empty stub on the PC, and
 * Smpc_Busy always says "not busy", so this only ends up in Input_PollDevices. */
void __cdecl re_Input_PollHw(void)
{
    SYS_COV();
    if (Smpc_Busy() != 0) {
        if (*(uint8_t *)MEM(uint32_t, 0x52b8f8) == 0xfa) {
            MEM(uint8_t, 0x52b93e) = 1;
            CALL(int, __cdecl, 0x426b70, (void))();
        }
        if (*(uint8_t *)MEM(uint32_t, 0x52b948) == 0xfa) {
            MEM(uint8_t, 0x52b98e) = 1;
            CALL(int, __cdecl, 0x426b70, (void))();
        }
        return;
    }
    /* (stubs 0x426ac0 .. 0x426b50, all no-ops, are called here in the original depending on
       the two flags at 0x52b93e / 0x52b98e) */
    Input_PollDevices();
}

/* DInput keyboard + mouse, then both players' raw blocks. */
int __cdecl re_Input_PollDevices(void)
{
    SYS_COV();
    DInput_PollKeyboard();
    DInput_PollMouse();
    Input_ReadPort((PadRaw *)PADRAW(0), 0);
    Input_ReadPort((PadRaw *)PADRAW(1), 1);
    g_menuReq9c42 = 0;
    g_menuReq9c51 = 0;
    return 0;
}

/* Per-tick input: poll, (netplay) exchange raw blocks, decode both ports, then manage the 2P
 * button-mask merge flag (g_p2MergeFlag). */
void __cdecl re_Input_Update(void)
{
    SYS_COV();
    Input_PollHw();
    uint16_t mode = (uint16_t)g_gameMode;
    if (mode == 0xb || mode == 0xc) {
        if (g_netMode != 0) {
            MEM(uint32_t, 0x52b4a0) = MEM(uint32_t, 0x4dd158);
            Net_SyncInput(PADRAW(0), PADRAW(1));
            MEM(uint32_t, 0x4dd150) = MEM(uint32_t, 0x52b4a0);
            MEM(uint32_t, 0x4dd154) = MEM(uint32_t, 0x52b608);
            if (g_netIsClient == 0) {          /* host: swap the first 24 bytes of the two blocks */
                uint32_t tmp[6];
                memcpy(tmp, PADRAW(1), 24);
                memcpy(PADRAW(1), PADRAW(0), 24);
                memcpy(PADRAW(0), tmp, 24);
            }
        }
    } else {
        Net_SyncInput(PADRAW(0), PADRAW(1));
    }
    Input_DecodePort(INPUT_PORT(0));
    Input_DecodePort(INPUT_PORT(1));
    InputPort *p1 = INPUT_PORT(0), *p2 = INPUT_PORT(1);
    if (g_p2MergeFlag == 0) {
        if ((p1->w34 & p1->edge) != 0 && (p2->w34 & p2->edge) != 0) {
            g_p2MergeFlag = 1;
            p2->edge &= ~p2->w34;
            p2->held &= ~p2->w34;
        }
    } else {
        g_p2MergeFlag = 0;
        p2->edge |= p2->w34;
        p2->held |= p2->w34;
    }
}

/* Decode the peripheral block of one port by id and select the cursor handler. */
void __cdecl re_Input_DecodePort(InputPort *port)
{
    PadRaw *raw = port->raw;
    SYS_COV();
    port->edge = 0;
    port->held = 0;
    port->b2c = 0;
    port->periph = raw->id;
    if (port->cooldown > 0) port->cooldown--;
    Input_PortLazyInit(port);
    switch (port->periph) {
    case 0x02: Input_DecPad(port, raw); break;
    case 0x16: Input_DecAnalog(port, raw); break;
    case 0x25: Input_DecGun(port, raw); break;
    case 0xe3: Input_DecMouse(port, raw); break;
    case 0xff:
        port->update = (void (__cdecl *)(InputPort *))(uintptr_t)VA_Cursor_UpdateNone;
        port->needInit = 1;
        break;
    default:
        port->update = NULL;
        break;
    }
}

/* One-shot refresh after a device change (needInit set when the port had no device). */
void __cdecl re_Input_PortLazyInit(InputPort *port)
{
    SYS_COV();
    if (port->needInit != 0) {
        CALL(void, __cdecl, 0x43cdb0, (InputPort *))(port);
        port->needInit = 0;
        port->rawX = port->raw->x;
        port->rawY = port->raw->y;
    }
}

/* id 0x02: digital pad -> d-pad driven cursor */
void __cdecl re_Input_DecPad(InputPort *port, PadRaw *raw)
{
    SYS_COV();
    port->edge = ~raw->edge;
    uint16_t h = raw->held;
    port->update = (void (__cdecl *)(InputPort *))(uintptr_t)VA_Cursor_UpdatePad;
    port->held = ~h;
}

/* id 0xe3: mouse -> relative movement */
void __cdecl re_Input_DecMouse(InputPort *port, PadRaw *raw)
{
    SYS_COV();
    port->edge = ~raw->edge;
    port->held = ~raw->held;
    port->dX = raw->x;
    int16_t y = raw->y;
    port->update = (void (__cdecl *)(InputPort *))(uintptr_t)VA_Cursor_UpdateMouse;
    port->dY = y;
}

/* id 0x16: analog pad -> relative movement, halved, centre 0x80 */
void __cdecl re_Input_DecAnalog(InputPort *port, PadRaw *raw)
{
    SYS_COV();
    const uint8_t *r = (const uint8_t *)raw;
    port->edge = ~raw->edge;
    port->held = ~raw->held;
    int16_t dx = (int16_t)(r[8] - 0x80);
    port->dX = dx;
    uint8_t by = r[9];
    port->dX = (int16_t)(dx >> 1);
    int16_t dy = (int16_t)(by - 0x80);
    port->update = (void (__cdecl *)(InputPort *))(uintptr_t)VA_Cursor_UpdateMouse;
    port->dY = dy;
    port->dY = (int16_t)(dy >> 1);
}

/* id 0x25: light gun.  gunState: 2 = first sample after a gun swap, 1 = report "button released". */
void __cdecl re_Input_DecGun(InputPort *port, PadRaw *raw)
{
    SYS_COV();
    uint16_t edge = (uint16_t)~raw->edge;
    port->edge = edge;
    uint16_t held = raw->held;
    port->update = (void (__cdecl *)(InputPort *))(uintptr_t)VA_Cursor_UpdateGun;
    port->held = (uint16_t)~held;
    if (port->gunState == 2) {
        uint16_t gx = (uint16_t)((uint16_t)raw->x >> 1);
        port->curX = (int16_t)gx;
        int16_t gy = raw->y;
        port->curY = gy;
        if (gx == 0 && gy == 0) {
            port->b2c = 1;
            edge &= 0xfbff;
        } else {
            edge |= 0x400;
            port->curX = (int16_t)((gx - port->offX) - (int16_t)g_winHalfW);
            port->curY = (int16_t)((gy - port->offY) - (int16_t)g_winHalfH);
        }
        port->gunState = 0;
        port->edge = edge;
    }
    if (port->gunState == 1) {
        port->edge &= 0xfbff;
        port->gunState = 2;
    }
}

/* ---------------------------------------------------------------------------------------------
 * Cursor movement.  The cursor lives on a grid of 8x8 pixel cells (cellX 0..41, cellY 1..26) plus a
 * sub-cell offset subX / subY (0..7); curX / curY are the same position in pixels relative to the
 * screen centre.  FUN_0040eb20 (Cursor_Draw, HUD code) draws it.
 * ------------------------------------------------------------------------------------------- */
#define CURSOR_HIDE() CALL(void, __cdecl, 0x40ebc0, (InputPort *))
#define Cursor_Draw(p) CALL(void, __cdecl, 0x40eb20, (InputPort *))(p)

/* id 0x02: d-pad moves the cursor 10 (or 20 with the fast button) sixteenth-cells per tick. */
void __cdecl re_Cursor_UpdatePad(InputPort *p)
{
    uint16_t b = p->held;
    SYS_COV();
    CURSOR_HIDE()(p);
    int16_t step = 10;
    if ((p->w38 & b) != 0) step = 20;
    if ((b & 0x1000) && p->cellY > 1) {                      /* up */
        int16_t s = (int16_t)(p->subY - step);
        p->subY = s;
        if (s < 0) {
            uint16_t d = (uint16_t)(7U - (uint32_t)(int32_t)s) >> 3;
            p->cellY = (int16_t)(p->cellY - d);
            p->subY = (int16_t)(s + d * 8);
        }
        if (p->cellY < 1) p->cellY = 1;
    }
    if ((b & 0x2000) && p->cellY < 0x1a) {                   /* down */
        uint16_t s = (uint16_t)(p->subY + step);
        p->subY = (int16_t)s;
        if ((int16_t)s > 7) {
            p->cellY = (int16_t)(p->cellY + (s >> 3));
            p->subY = (int16_t)(s + (s >> 3) * -8);
        }
        if (p->cellY > 0x1a) p->cellY = 0x1a;
    }
    if ((b & 0x4000) && p->cellX > 0) {                      /* left */
        int16_t s = (int16_t)(p->subX - step);
        p->subX = s;
        if (s < 0) {
            uint16_t d = (uint16_t)(7U - (uint32_t)(int32_t)s) >> 3;
            p->cellX = (int16_t)(p->cellX - d);
            p->subX = (int16_t)(s + d * 8);
        }
        if (p->cellX < 0) p->cellX = 0;
    }
    if (b & 0x8000) {                                        /* right */
        if (p->cellX < 0x29) {
            uint16_t s = (uint16_t)(p->subX + step);
            p->subX = (int16_t)s;
            if ((int16_t)s > 7) {
                p->cellX = (int16_t)(p->cellX + (s >> 3));
                p->subX = (int16_t)(s + (s >> 3) * -8);
            }
        }
        if (p->cellX > 0x29) p->cellX = 0x29;
    }
    Cursor_Draw(p);
    p->curX = (int16_t)(p->cellX * 8 - 0xa8 + p->subX);
    p->active = 1;
    p->curY = (int16_t)(p->cellY * 8 - 0x70 + p->subY);
}

/* ids 0x16 / 0xe3: relative movement.  dX / dY (already scaled) are divided by a per-port
 * divisor table and accumulated into the sub-cell offset; carries move the cell. */
void __cdecl re_Cursor_UpdateMouse(InputPort *p)
{
    SYS_COV();
    CURSOR_HIDE()(p);
    uint32_t div = MEM(uint8_t, 0x52bbcf + (int8_t)p->player);
    int16_t mx = (int16_t)((int32_t)p->dX / (int32_t)div);
    int16_t my = (int16_t)((int32_t)p->dY / (int32_t)div);
    if (mx != 0) {
        int16_t s = (int16_t)(p->subX + mx);
        p->subX = s;
        if (s >= 8) {
            uint16_t n = (uint16_t)s >> 3;
            p->subX = (int16_t)(s - n * 8);
            do {
                p->cellX = (int16_t)(p->cellX + 1);
                if (p->cellX > 0x29) p->cellX = 0x29;
                n--;
            } while (n != 0);
        }
        s = p->subX;
        if (s < 0) {
            uint16_t n = (uint16_t)(7U - (uint32_t)(int32_t)s) >> 3;
            p->subX = (int16_t)(s + n * 8);
            do {
                p->cellX = (int16_t)(p->cellX - 1);
                if (p->cellX < 0) p->cellX = 0;
                n--;
            } while (n != 0);
        }
        p->curX = (int16_t)(p->cellX * 8 - 0xa8 + p->subX);
    }
    if (my != 0) {
        int16_t s = (int16_t)(my + p->subY);
        p->subY = s;
        if (s >= 8) {
            uint16_t n = (uint16_t)s >> 3;
            p->subY = (int16_t)(s - n * 8);
            do {
                p->cellY = (int16_t)(p->cellY + 1);
                if (p->cellY > 0x1a) p->cellY = 0x1a;
                n--;
            } while (n != 0);
        }
        s = p->subY;
        if (s < 0) {
            uint16_t n = (uint16_t)(7U - (uint32_t)(int32_t)s) >> 3;
            p->subY = (int16_t)(s + n * 8);
            do {
                p->cellY = (int16_t)(p->cellY - 1);
                if (p->cellY < 1) p->cellY = 1;
                n--;
            } while (n != 0);
        }
        p->curY = (int16_t)(p->cellY * 8 - 0x70 + p->subY);
    }
#ifdef VC2_PORT
    {   /* port: player 1's crosshair follows the OS cursor (plat_sdl.c plat_abs_mouse); cursor px = cell*8 + sub - (0xa8 | 0x70), 2 screen px per unit */
        extern int plat_abs_mouse(int *gx, int *gy);
        int gx, gy;
        if ((int8_t)p->player == 0 && plat_abs_mouse(&gx, &gy)) {
            int ux = gx / 2 + 8, uy = gy / 2 - 8;       /* -> cursor units + 0xa8 / + 0x70 (screen centre 160,120 -> curX/curY 0) */
            if (ux < 0) ux = 0; if (ux > 0x29 * 8 + 7) ux = 0x29 * 8 + 7;
            if (uy < 8) uy = 8; if (uy > 0x1a * 8 + 7) uy = 0x1a * 8 + 7;
            p->cellX = (int16_t)(ux >> 3); p->subX = (int16_t)(ux & 7);
            p->cellY = (int16_t)(uy >> 3); p->subY = (int16_t)(uy & 7);
            p->curX = (int16_t)(p->cellX * 8 - 0xa8 + p->subX);
            p->curY = (int16_t)(p->cellY * 8 - 0x70 + p->subY);
        }
    }
#endif
    Cursor_Draw(p);
    p->active = 1;
}

/* id 0x25: light gun gives an absolute position (x is halved: 2 px per unit). */
void __cdecl re_Cursor_UpdateGun(InputPort *p)
{
    SYS_COV();
    if (p->active == 0) return;
    PadRaw *r = p->raw;
    if ((uint16_t)r->x == 0 && r->y == 0) {      /* off screen */
        if (p->b2c == 0) {
            p->dX = p->curX;
            p->dY = p->curY;
        }
        CURSOR_HIDE()(p);
        return;
    }
    int16_t sx = (int16_t)(((uint16_t)r->x >> 1) - p->offX);
    int16_t sy = (int16_t)(r->y - p->offY);
    p->dX = (int16_t)((sx - p->curX) - (int16_t)g_winHalfW);
    p->dY = (int16_t)((sy - p->curY) - (int16_t)g_winHalfH);
    uint16_t ux = (uint16_t)(sx - 4);
    p->curX = (int16_t)(sx - (int16_t)g_winHalfW);
    uint16_t uy = (uint16_t)(sy - 4);
    p->curY = (int16_t)(sy - (int16_t)g_winHalfH);
    CURSOR_HIDE()(p);
    p->cellX = (int16_t)(((int32_t)(int16_t)ux + (((int32_t)(int16_t)ux >> 31) & 7)) >> 3);
    p->cellY = (int16_t)(((int32_t)(int16_t)uy + (((int32_t)(int16_t)uy >> 31) & 7)) >> 3);
    uint16_t m = (uint16_t)((int16_t)ux >> 15);
    p->subX = (int16_t)(((((ux ^ m) - m) & 7) ^ m) - m);
    m = (uint16_t)((int16_t)uy >> 15);
    p->subY = (int16_t)(((((uy ^ m) - m) & 7) ^ m) - m);
    Cursor_Draw(p);
}

/* no device */
void __cdecl re_Cursor_UpdateNone(InputPort *p)
{
    SYS_COV();
    if (p->active != 0) {
        CURSOR_HIDE()(p);
        p->active = 0;
    }
}

/* Reset one port's cursor to its start position (cell 22,15; 4,4 px) and pick its style. */
void __cdecl re_Input_ResetPort(InputPort *p)
{
    SYS_COV();
    p->cellX = 0x16;
    p->b2 = 0;
    p->b2a = 0;
    p->subX = 0;
    p->b2b = 0;
    p->subY = 0;
    p->curX = 4;
    p->b2c = 0;
    p->cellY = 0xf;
    p->curY = 4;
    p->rawX = p->raw->x;
    p->rawY = p->raw->y;
    p->active = 0;
    p->dX = 0;
    p->devType = 0;
    p->dY = 0;
    Input_InitCursorStyle(p);
}

void __cdecl re_Input_ResetPorts(void)
{
    SYS_COV();
    Input_ResetPort(INPUT_PORT(0));
    Input_ResetPort(INPUT_PORT(1));
    Input_ClearTable();
}

/* 20 records of 0x1c bytes at 0x52b9b8: clear the first dword of each. */
void __cdecl re_Input_ClearTable(void)
{
    SYS_COV();
    for (int8_t i = 0; i < 20; i++) MEM(uint32_t, 0x52b9b8 + i * 0x1c) = 0;
}

/* Select the on-screen cursor style for the port's device type (0..6) and set its parameters. */
void __cdecl re_Input_InitCursorStyle(InputPort *p)
{
    SYS_COV();
    int8_t t = (int8_t)p->devType;
    p->w28 = (int16_t)MEM(int8_t, 0x459500 + t);
    p->b2e = 0;
    p->b2f = 0;
    p->d40 = MEM(uint32_t, 0x459508 + t * 4);
    p->b2a = 0;
    p->cooldown = 0;
    p->b2d = 5;
    CALL(void, __cdecl, 0x410230, (int))((int8_t)p->player);
    CALL(void, __cdecl, 0x4101a0, (InputPort *))(p);
    uint8_t v = MEM(uint8_t, MEM(uint32_t, 0x786aa4 + (int8_t)p->player * 4) + 2);
    p->f30 = (float)v;
    switch ((int8_t)p->devType) {
    case 0: p->cursorFn = (void (__cdecl *)(InputPort *))0x40cd10; break;
    case 1: p->cursorFn = (void (__cdecl *)(InputPort *))0x40cd50; break;
    case 2: p->cursorFn = (void (__cdecl *)(InputPort *))0x40cf10; break;
    case 3: p->cursorFn = (void (__cdecl *)(InputPort *))0x40cde0; break;
    case 4: p->cursorFn = (void (__cdecl *)(InputPort *))0x40d090; p->f30 = p->f30 + 7.0f; break;
    case 5: p->cursorFn = (void (__cdecl *)(InputPort *))0x40d030; break;
    case 6: p->cursorFn = (void (__cdecl *)(InputPort *))0x40d0f0; break;
    default: break;
    }
}

/* ---------------------------------------------------------------------------------------------
 * Per-tick player glue
 * ------------------------------------------------------------------------------------------- */

/* Run one player's cursor update.  In course 7 with the demo-shake counter 0x4d4548 > 0 the mouse delta is replaced by random
 * jitter (+-15), otherwise the handler chosen by Input_DecodePort runs; then the style handler (draws the cursor) runs.
 * b2 is set by the style handler when the player fired; it counts shots in 0x4d4614. */
void __cdecl re_Input_PortStep(InputPort *port)
{
    SYS_COV();
    if (*(int16_t *)(M32(0x4cf164) + 0x18) == 7 && (int32_t)M32(0x4d4548) > 0) {
        port->dX = (int16_t)((int32_t)CALL(uint32_t, __cdecl, 0x4050b0, (void))() % 0x1f - 0xf);
        port->dY = (int16_t)((int32_t)CALL(uint32_t, __cdecl, 0x4050b0, (void))() % 0x1f - 0xf);
        Cursor_UpdateMouse(port);
    } else if (port->update != NULL) {
        port->update(port);
    }
    port->b2 = 0;
    port->cursorFn(port);
    if (port->b2 != 0) {
        M32(0x4d463c) = 1;
        M32(0x4d4614)++;
    }
}

/* Both players: step the ports of players in state 2, set the 2P-shared flag 0x52b8e5, then 0x40d4a0 */
void __cdecl re_Input_PlayersUpdate(void)
{
    SYS_COV();
    M32(0x4d463c) = 0;
    if (M8(0x4cf1c1) == 2) Input_PortStep(INPUT_PORT(0));
    if (M8(0x4cf205) == 2) Input_PortStep(INPUT_PORT(1));
    M8(0x52b8e5) = (M8(0x52b943) & M8(0x52b8f3)) != 0;
    CALL(void, __cdecl, 0x40d4a0, (void))();
}

/* Player record -> its port: decide cursor visibility from the peripheral and let the Start/A button on the cursor port
 * cycle the cursor style (outside the intro countdown); then run the style handler. */
void __cdecl re_Input_PortAttract(const uint8_t *player)
{
    SYS_COV();
    if (player[1] != 2) return;
    InputPort *port = *(InputPort **)(player + 0xc);
    switch (port->periph) {
    case 0x02: case 0x13: case 0x15: case 0xe3: port->active = 1; break;
    case 0xff: port->needInit = 1; port->active = 0; break;
    default: port->active = 0; break;
    }
    if (*(uint8_t *)(M32(0x4cf164) + 6) == 0) return;
    if (*(uint8_t *)(M32(0x786aa0) + 5) == 1 && M32(0x455760) == 0) {
        int16_t t = (int16_t)M16(0x4dcdb2);
        if (t > 0 && t != 0x96) return;
        if ((port->edge & port->w36) != 0 || port->b2c != 0) {
            CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa01103ff);
            port->devType++;
            uint32_t limit = (M32(0x45575c) == 0) ? 6 : 5;
            if (limit < (uint32_t)(int32_t)(int8_t)port->devType) port->devType = 0;
            Input_InitCursorStyle(port);
            port->edge = 0;
            port->held = 0;
            port->b2 = 0;
            port->b2c = 0;
        }
    }
    if (port->cursorFn != NULL) port->cursorFn(port);
}

/* ---- cursor sprite helpers (callee-less drawing code) ---- */
typedef void (__cdecl *SpriteDrawFn)(float *v, uint32_t tex, uint32_t angle);
#define SPRITE_DRAW ((SpriteDrawFn)(uintptr_t)0x444360)

/* 0x40d330: draw one player's cursor sprite at (x, y) = words at +0x14/+0x16, depth = camera value + const */
void __cdecl re_Cursor_DrawSprite(uint8_t *p)
{
    SYS_COV();
    if (p[2] == 0) return;
    float v[4];
    int16_t x = *(int16_t *)(p + 0x14), y = *(int16_t *)(p + 0x16);
    float depth = MEM(float, 0x4cf260) + MEM(float, 0x44d20c);
    uint8_t style = p[0x3a];
    v[0] = (float)x;
    v[1] = (float)y;
    v[2] = depth;
    v[3] = 1.0f;
#ifdef VC2_PORT
    {   /* port: tag the gun-sight quads (1 + player) so the presentation can move them to the live pointer (render.h r_quad_tag; drawing only, never hashed) */
        extern int r_quad_tag, r_sight_xy[3];
        r_quad_tag = 1 + p[0];
        if (p[0] == 0) { r_sight_xy[0] = x; r_sight_xy[1] = y; r_sight_xy[2]++; }
        if (style == 4) SPRITE_DRAW(v, M32(0x459528), 0);
        else SPRITE_DRAW(v, M32(0x459528 + (uint32_t)(int32_t)(int8_t)p[0] * 4), 0);
        r_quad_tag = 0;
    }
#else
    if (style == 4) SPRITE_DRAW(v, M32(0x459528), 0);
    else SPRITE_DRAW(v, M32(0x459528 + (uint32_t)(int32_t)(int8_t)p[0] * 4), 0);
#endif
}

/* 0x40d300: draw the cursor sprite for each player whose cursor mode (byte +1) is 2 */
void __cdecl re_Cursor_DrawBoth(void)
{
    SYS_COV();
    if (M8(0x4cf1c1) == 2) CALL(void, __cdecl, 0x40d330, (uint32_t))(M32(0x4cf1cc));
    if (M8(0x4cf205) == 2) CALL(void, __cdecl, 0x40d330, (uint32_t))(M32(0x4cf210));
}

/* 20 sprite slots of 0x1c bytes at 0x52b9a0: x y vx vy ay(float) angle(u16) spin(s16) tex(ptr) */
#define SPR_SLOT(i) ((uint8_t *)(uintptr_t)(0x52b9a0 + (i) * 0x1c))

/* 0x40d4a0: advance the flying sprites (gravity, spin); free one when it falls below y = 120 */
void __cdecl re_Cursor_SpritesStep(void)
{
    SYS_COV();
    for (int i = 0; i < 20; i++) {
        uint8_t *s = SPR_SLOT(i);
        if (*(uint32_t *)(s + 0x18) == 0) continue;
        volatile float *f = (volatile float *)s;   /* each result is rounded to float in memory, as fstp does */
        f[3] = f[4] + f[3];
        f[0] = f[2] + f[0];
        f[1] = f[1] + f[3];
        *(uint16_t *)(s + 0x14) += *(uint16_t *)(s + 0x16);
        if ((int32_t)*(uint32_t *)(s + 4) >= 0x42f00000) {
            *(uint32_t *)(s + 0x18) = 0;
            continue;
        }
        float v[4];
        v[0] = f[0];
        v[1] = f[1];
        v[2] = MEM(float, 0x4cf260) - MEM(float, 0x44d21c);
        v[3] = 1.0f;
        SPRITE_DRAW(v, *(uint32_t *)(s + 0x18), *(uint16_t *)(s + 0x14));
    }
}

/* 0x40d540: draw the flying sprites */
void __cdecl re_Cursor_SpritesDraw(void)
{
    SYS_COV();
    for (int i = 0; i < 20; i++) {
        uint8_t *s = SPR_SLOT(i);
        if (*(uint32_t *)(s + 0x18) == 0) continue;
        float v[4];
        v[0] = *(float *)s;
        v[1] = *(float *)(s + 4);
        v[2] = MEM(float, 0x4cf260);
        v[3] = 1.0f;
        /* the original passes eax with the high half left over from loading x */
        SPRITE_DRAW(v, *(uint32_t *)(s + 0x18), (*(uint32_t *)s & 0xffff0000u) | *(uint16_t *)(s + 0x14));
    }
}

/* 0x40ebe0 / 0x40ec60: HUD frame box, 16x16 at (a+2, b+2), animated style by tick & 7 (table at 0x4618d0 / 0x4618f0) */
static void hud_box(int16_t a, int16_t b, uint32_t table)
{
    float r[4];
    r[0] = (float)(a + 2);
    r[1] = (float)(b + 2);
    r[2] = (float)(a + 0x12);
    r[3] = (float)(b + 0x12);
    int32_t t = (int32_t)M32(0x4cf168);
    int32_t s = t >> 31;
    int32_t idx = ((((t ^ s) - s) & 7) ^ s) - s;
    CALL(void, __cdecl, 0x445820, (float *, uint32_t, uint32_t))(r, M32(table + (uint32_t)idx * 4), 0);
}
void __cdecl re_Hud_Box0(int16_t a, int16_t b) { SYS_COV(); hud_box(a, b, 0x4618d0); }
void __cdecl re_Hud_Box1(int16_t a, int16_t b) { SYS_COV(); hud_box(a, b, 0x4618f0); }
