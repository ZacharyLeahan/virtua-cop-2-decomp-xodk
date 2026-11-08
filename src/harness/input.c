/* Input record / replay at the DirectInput read.
 *
 * Everything PC-side that feeds the game's input layer goes through two tiny functions, called
 * once per tick from Input_PollDevices (0x426a50) before Input_ReadPort converts devices into
 * Saturn peripheral blocks:
 *   DInput_PollKeyboard 0x433270: GetDeviceState(256) -> g_keyState, HRESULT -> g_diKeyboardHr
 *   DInput_PollMouse    0x4332c0: GetDeviceState(16)  -> g_mouseState (DIMOUSESTATE), HRESULT -> g_diMouseHr
 * Plus two flags WndProc sets from menu/accelerator commands (0x459620/0x459624) that
 * Input_ReadPort consumes. We replace both poll functions with C:
 *   record: do exactly what the original does, then append the result to the input file;
 *   replay: write the recorded result into the same globals, never touching DirectInput.
 * Joysticks (joyGetPosEx) are not recorded: there is no joystick under Wine on the droplet.
 *
 * File format (little endian): "VC2I" u32 version=1, then records:
 *   u32 tick, u8 kind (1 = keyboard, 2 = mouse), u8 present, i32 hr, then
 *   kind 1: i32 flag9c51, i32 flag9c42, u16 n, n x {u8 dik, u8 value}   (non-zero keys only)
 *   kind 2: u8 state[16]
 */
#include "vc2re.h"
#include "../generated/symbols.h"
#include <string.h>

#pragma pack(push, 1)
typedef struct { uint32_t tick; uint8_t kind, present; int32_t hr; } RecHdr;
#pragma pack(pop)

typedef HRESULT (__stdcall *PFN_Acquire)(void *self);
typedef HRESULT (__stdcall *PFN_GetDeviceState)(void *self, DWORD cb, void *data);
#define VTBL(obj, off) (*(void **)(*(uint8_t **)(obj) + (off)))
#define DIERR_INPUTLOST_ ((int32_t)0x8007001e)

static HANDLE g_out = INVALID_HANDLE_VALUE;
static uint8_t *g_in, *g_inEnd, *g_inPos;
static int g_exhausted, g_desyncWarn;

static void put(const void *p, DWORD n)
{
    DWORD w;
    WriteFile(g_out, p, n, &w, NULL);
}

/* returns pointer to the payload of the next record of 'kind' or NULL at end of file */
static uint8_t *take(uint8_t kind, RecHdr *h)
{
    if (g_inPos + sizeof(RecHdr) > g_inEnd) { g_exhausted = 1; return NULL; }
    memcpy(h, g_inPos, sizeof *h);
    if (h->kind != kind) re_fatal("input file desync: expected kind %d got %d", kind, h->kind);
    if (h->tick != g_reTick && g_desyncWarn++ < 5)
        re_log("input record tick %u replayed at tick %u", h->tick, g_reTick);
    g_inPos += sizeof *h;
    return g_inPos;
}

static void __cdecl re_DInput_PollKeyboard(void)
{
    RecHdr h = { g_reTick, 1, 0, 0 };
    if (g_re.mode == MODE_REPLAY) {
        re_poke_apply();
        uint8_t *p = take(1, &h);
        if (!p) { memset(g_keyState, 0, 256); return; }
        int32_t f1, f2; uint16_t n;
        if (p + 10 > g_inEnd) { g_exhausted = 1; return; }
        memcpy(&f1, p, 4); memcpy(&f2, p + 4, 4); memcpy(&n, p + 8, 2);
        p += 10;
        if (p + 2 * n > g_inEnd) { g_exhausted = 1; return; }
        g_menuReq9c51 = f1;
        g_menuReq9c42 = f2;
        if (h.present) {
            g_diKeyboardHr = h.hr;
            memset(g_keyState, 0, 256);
            for (unsigned i = 0; i < n; i++, p += 2) g_keyState[p[0]] = p[1];
        } else {
            p += 2 * n;
        }
        g_inPos = p;
        return;
    }
    /* original behaviour (decompiled 0x433270) */
    void *dev = g_diKeyboard;
    if (dev) {
        if (g_diKeyboardHr == DIERR_INPUTLOST_)
            g_diKeyboardHr = ((PFN_Acquire)VTBL(dev, 0x1c))(dev);
        g_diKeyboardHr = ((PFN_GetDeviceState)VTBL(dev, 0x24))(dev, 0x100, g_keyState);
    }
    if (g_re.mode == MODE_RECORD) {
        uint8_t buf[10 + 512];
        uint16_t n = 0;
        int32_t f1 = g_menuReq9c51, f2 = g_menuReq9c42;
        h.present = dev != NULL;
        h.hr = g_diKeyboardHr;
        memcpy(buf, &f1, 4); memcpy(buf + 4, &f2, 4);
        if (dev)
            for (int i = 0; i < 256; i++)
                if (g_keyState[i]) { buf[10 + 2 * n] = (uint8_t)i; buf[11 + 2 * n] = g_keyState[i]; n++; }
        memcpy(buf + 8, &n, 2);
        put(&h, sizeof h);
        put(buf, 10 + 2 * n);
    }
}

static void __cdecl re_DInput_PollMouse(void)
{
    RecHdr h = { g_reTick, 2, 0, 0 };
    if (g_re.mode == MODE_REPLAY) {
        uint8_t *p = take(2, &h);
        if (!p) { memset(g_mouseState, 0, 16); return; }
        if (p + 16 > g_inEnd) { g_exhausted = 1; return; }
        if (h.present) {
            g_diMouseHr = h.hr;
            memcpy(g_mouseState, p, 16);
        }
        g_inPos = p + 16;
        return;
    }
    /* original behaviour (decompiled 0x4332c0) */
    void *dev = g_diMouse;
    if (dev) {
        if (g_diMouseHr == DIERR_INPUTLOST_)
            g_diMouseHr = ((PFN_Acquire)VTBL(dev, 0x1c))(dev);
        if (g_diMouseHr == 0)
            g_diMouseHr = ((PFN_GetDeviceState)VTBL(dev, 0x24))(dev, 0x10, g_mouseState);
    }
    if (g_re.mode == MODE_RECORD) {
        h.present = dev != NULL;
        h.hr = g_diMouseHr;
        put(&h, sizeof h);
        put(g_mouseState, 16);
    }
}

void re_input_init(void)
{
    if (g_re.mode == MODE_RECORD) {
        g_out = CreateFileA(g_re.input, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
        if (g_out == INVALID_HANDLE_VALUE) re_fatal("cannot create input file %s", g_re.input);
        put("VC2I\1\0\0\0", 8);
        re_log("recording input to %s", g_re.input);
    } else if (g_re.mode == MODE_REPLAY) {
        HANDLE f = CreateFileA(g_re.input, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (f == INVALID_HANDLE_VALUE) re_fatal("cannot open input file %s", g_re.input);
        DWORD sz = GetFileSize(f, NULL), rd;
        g_in = VirtualAlloc(NULL, sz + 16, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        ReadFile(f, g_in, sz, &rd, NULL);
        CloseHandle(f);
        if (rd < 8 || memcmp(g_in, "VC2I", 4)) re_fatal("bad input file %s", g_re.input);
        g_inPos = g_in + 8;
        g_inEnd = g_in + rd;
        re_log("replaying input from %s (%u bytes)", g_re.input, rd);
    }
}

int re_input_exhausted(void) { return g_exhausted; }

void re_input_close(void)
{
    if (g_out != INVALID_HANDLE_VALUE) CloseHandle(g_out);
    g_out = INVALID_HANDLE_VALUE;
}

/* harness-owned hooks: installed in record and replay mode, never in 'off' mode */
void re_hooks_install_internal(void)
{
    if (g_re.mode == MODE_OFF) return;
    re_write_jmp(VA_DInput_PollKeyboard, (void *)re_DInput_PollKeyboard, NULL);
    re_write_jmp(VA_DInput_PollMouse, (void *)re_DInput_PollMouse, NULL);
    re_log("input layer hooked (DInput_PollKeyboard/DInput_PollMouse)");
}
