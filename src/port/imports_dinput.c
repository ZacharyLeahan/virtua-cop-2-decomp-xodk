/* DirectInput (DX5 COM vtables) over the SDL input state in plat_input. The game only uses IDirectInput::CreateDevice and, on the
 * two devices, SetDataFormat / SetCooperativeLevel / Acquire / Unacquire / GetDeviceState / Release (see misc_b32.c, misc_unv_b5.c,
 * misc_b49.c). Keyboard = 256 bytes (DIK index, 0x80 down); mouse = DIMOUSESTATE {lX,lY,lZ,rgbButtons[4]} with relative motion. */
#include <stdlib.h>
#include <string.h>
#include "plat.h"

#define DI_OK 0
#define DIERR_NOTACQUIRED 0x8007000cu
#define E_NOINTERFACE 0x80004002u
#define E_NOTIMPL 0x80004001u

typedef struct { void **vtbl; int refs; int kind; int acquired; } DiObj;      /* kind: 0 IDirectInput, 1 keyboard, 2 mouse */

static HRESULT PSTD di_qi(DiObj *o, const void *iid, void **out) { (void)iid; o->refs++; *out = o; return DI_OK; }
static ULONG PSTD di_addref(DiObj *o) { return (ULONG)++o->refs; }
static ULONG PSTD di_release(DiObj *o)
{
    int r = --o->refs;
    if (r <= 0) { if (o->kind == 2) plat_mouse_capture(0); free(o); return 0; }
    return (ULONG)r;
}

/* --- IDirectInputDevice --- */
static HRESULT PSTD dev_nop(DiObj *o) { (void)o; return DI_OK; }
static HRESULT PSTD dev_notimpl(DiObj *o) { (void)o; return E_NOTIMPL; }
static HRESULT PSTD dev_setfmt(DiObj *o, const void *fmt) { (void)o; (void)fmt; return DI_OK; }
static HRESULT PSTD dev_setcoop(DiObj *o, HWND w, DWORD flags) { (void)o; (void)w; (void)flags; return DI_OK; }
static HRESULT PSTD dev_acquire(DiObj *o) { o->acquired = 1; if (o->kind == 2) plat_mouse_capture(1); return DI_OK; }
static HRESULT PSTD dev_unacquire(DiObj *o) { o->acquired = 0; if (o->kind == 2) plat_mouse_capture(0); return DI_OK; }
static HRESULT PSTD dev_getstate(DiObj *o, DWORD cb, void *data)
{
    if (!o->acquired) return DIERR_NOTACQUIRED;
    plat_pump();
    if (o->kind == 1) {
        memset(data, 0, cb);
        memcpy(data, plat_input.keys, cb < 256 ? cb : 256);
    } else {
        int32_t *d = (int32_t *)data;
        memset(data, 0, cb);
        if (cb >= 12) { d[0] = plat_input.mouse_dx; d[1] = plat_input.mouse_dy; d[2] = plat_input.mouse_dz; }
        if (cb >= 16) memcpy((uint8_t *)data + 12, plat_input.buttons, 4);
        plat_input.mouse_dx = plat_input.mouse_dy = plat_input.mouse_dz = 0;
    }
    return DI_OK;
}

static void *g_dev_vtbl[18] = {
    (void *)di_qi, (void *)di_addref, (void *)di_release,
    (void *)dev_notimpl /* GetCapabilities */, (void *)dev_notimpl /* EnumObjects */, (void *)dev_notimpl /* GetProperty */,
    (void *)dev_nop /* SetProperty */, (void *)dev_acquire, (void *)dev_unacquire, (void *)dev_getstate,
    (void *)dev_notimpl /* GetDeviceData */, (void *)dev_setfmt, (void *)dev_nop /* SetEventNotification */,
    (void *)dev_setcoop, (void *)dev_notimpl, (void *)dev_notimpl, (void *)dev_nop, (void *)dev_nop
};

/* --- IDirectInput --- */
static HRESULT PSTD di_createdevice(DiObj *o, const uint32_t *guid, void **out, void *outer)
{
    DiObj *d;
    (void)o; (void)outer;
    if (!guid) return E_NOINTERFACE;
    d = (DiObj *)calloc(1, sizeof *d);
    d->vtbl = g_dev_vtbl; d->refs = 1;
    /* The GUIDs live in the exe image (0x44ded0 keyboard, 0x44dee0 mouse); accept those addresses without dereferencing, else compare Data1. */
    if ((uintptr_t)guid == 0x44ded0u || ((uintptr_t)guid != 0x44dee0u && guid[0] == 0x6f1d2b61u)) d->kind = 1;   /* GUID_SysKeyboard */
    else if ((uintptr_t)guid == 0x44dee0u || guid[0] == 0x6f1d2b60u) d->kind = 2;                                /* GUID_SysMouse */
    else { free(d); return E_NOINTERFACE; }              /* joysticks etc. */
    *out = d;
    return DI_OK;
}
static void *g_di_vtbl[8] = {
    (void *)di_qi, (void *)di_addref, (void *)di_release, (void *)di_createdevice,
    (void *)dev_notimpl /* EnumDevices */, (void *)dev_notimpl /* GetDeviceStatus */, (void *)dev_nop, (void *)dev_nop
};

HRESULT PSTD DirectInputCreateA(HINSTANCE inst, DWORD ver, void **out, void *outer)
{
    DiObj *o;
    (void)inst; (void)ver; (void)outer;
    plat_init();
    o = (DiObj *)calloc(1, sizeof *o);
    o->vtbl = g_di_vtbl; o->refs = 1; o->kind = 0;
    *out = o;
    return DI_OK;
}
