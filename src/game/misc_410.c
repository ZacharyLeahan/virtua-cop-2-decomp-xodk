/* Lane MISC batch misc-b1: HUD text, spring state, PC menu input decode, hit-marker event,
 * CD-audio open, secret button codes, actor burst effects and the enemy shot reaction.
 * Address range 0x410660-0x413960 (see docs/re-notes.md section 4: HUD/player HUD 0x40ea00-0x412680,
 * CD audio 0x412680-0x412d00, players/shots/effects 0x412d00-0x418000). */
#include "sys.h"

/* Originals we call but do not own; plain cdecl, arguments exactly as MSVC pushes them. */
#define Dbg_PrintAt(x, y, s, c) CALL(void, __cdecl, 0x436720, (int, int, const char *, int))(x, y, s, c)
#define Sound_Play(id)          CALL(void, __cdecl, 0x431ee0, (uint32_t))(id)
#define Shot_HitSphere(port, p) CALL(uint8_t, __cdecl, 0x431df0, (const uint8_t *, const void *))(port, p)

/* ---------------------------------------------------------------------------------------------------
 * 0x410660: blank the HUD text column of one player (player 0 -> x = -22, player 1 -> x = 0).
 * Prints 22 spaces on rows 0..0x1d, skipping rows 4/5/6, which hold other HUD elements. */
void __cdecl re_Hud_ClearPlayerText(char *player)
{
    SYS_COV();
    for (int y = 0; y < 0x1e; y++) {
        if (y != 4 && y != 5 && y != 6)
            Dbg_PrintAt((int16_t)(*player * 0x16 - 0x16), y, (const char *)(uintptr_t)0x45fbdc, 1);
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x410820: reset a 0x48-byte spring state: zero the 9 dwords at +0x00/+0x0c/+0x18, copy the 3
 * stiffness floats k[0..2] to +0x30, store the damping bit pattern at +0x3c. */
void __cdecl re_Spring_Init(float *s, const uint32_t *k, uint32_t dampBits)
{
    uint32_t *u = (uint32_t *)s;
    SYS_COV();
    u[3] = 0; u[4] = 0; u[5] = 0;      /* +0x0c */
    u[6] = 0; u[7] = 0; u[8] = 0;      /* +0x18 */
    u[0] = 0; u[1] = 0; u[2] = 0;      /* +0x00 */
    u[0xc] = k[0]; u[0xd] = k[1]; u[0xe] = k[2];   /* +0x30 */
    u[0xf] = dampBits;                 /* +0x3c */
}

/* ---------------------------------------------------------------------------------------------------
 * 0x410870: set a spring's position (+0x00) and velocity (+0x0c) from two vec3s, reset scale to 1
 * (+0x40) and the phase counter to 0 (+0x44).  Companion of Spring_Init. */
void __cdecl re_Spring_SetState(float *out, const float *pos, const float *vel)
{
    SYS_COV();
    out[0] = pos[0]; out[1] = pos[1]; out[2] = pos[2];
    out[3] = vel[0]; out[4] = vel[1]; out[5] = vel[2];
    out[0x10] = 1.0f;
    out[0x11] = 0.0f;
}

/* ---------------------------------------------------------------------------------------------------
 * 0x410b00: menu navigation decode for a digital pad port.  out[1] = vertical (up/down),
 * out[2] = horizontal (right/left), out[3] = confirm (+1 on A|B) / cancel (-1 on B).
 * The output record lives at 0x52b484 + player*4 and is pre-zeroed by Input_DecPort (0x410ce0). */
void __cdecl re_Input_DecMenuPad(InputPort *port, uint8_t *out)
{
    uint16_t e = port->edge;
    SYS_COV();
    if (e & 0x2000)      out[1] = 1;
    else if (e & 0x1000) out[1] = 0xff;
    if (e & 0x8000)      out[2] = 1;
    else if (e & 0x4000) out[2] = 0xff;
    if (e & 0xc00) {
        out[3] = 1;
    } else if (e & 0x200) {
        out[3] = 0xff;
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x410b60: menu navigation decode for a mouse/relative port.  Accumulate dY into 0x45fbf8 and dX
 * into 0x45fbfc, divide down to coarse cells (0x50 px vertical, 256 px horizontal), reset an axis
 * once it has moved, and decode the same button bits as re_Input_DecMenuPad. */
void __cdecl re_Input_DecMenuMouse(InputPort *port, uint8_t *out)
{
    int32_t v;
    SYS_COV();
    M16(0x45fbf8) = (int16_t)(M16(0x45fbf8) + port->dY);
    M16(0x45fbfc) = (int16_t)(M16(0x45fbfc) + port->dX);
    out[2] = (int8_t)((int16_t)M16(0x45fbfc) / 0x50);
    v = (int16_t)M16(0x45fbf8);
    out[1] = (int8_t)((v + ((v >> 31) & 0xff)) >> 8);   /* signed trunc-divide by 256, low byte */
    if (out[1] != 0) M16(0x45fbf8) = 0;
    if (out[2] != 0) M16(0x45fbfc) = 0;
    if (port->edge & 0xc00)      out[3] = 1;
    else if (port->edge & 0x200) out[3] = 0xff;
}

/* ---------------------------------------------------------------------------------------------------
 * 0x412060: spawn the per-player hit-marker event (0x28-byte body, handler 0x4120c0).  `player` is
 * the shooter index, x/y/z the impact position.  Body byte 0 = type 10 (flying to the player),
 * word +4 = 300-frame lifetime, +0x1c = 10.0f. */
void __cdecl re_HitMarker_Spawn(uint8_t player, uint32_t x, uint32_t y, uint32_t z)
{
    EvNode *task = (EvNode *)Event_Alloc(0x28);
    SYS_COV();
    if (task != NULL) {
        uint8_t *d = task->data;
        task->fn = (void (__cdecl *)(EvNode *))0x4120c0;
        task->id = 0xff;
        *(uint32_t *)(d + 8) = x;
        *(uint32_t *)(d + 0xc) = y;
        *(uint32_t *)(d + 0x10) = z;
        d[1] = player;
        d[0] = 10;
        *(uint16_t *)(d + 6) = 0;
        *(uint16_t *)(d + 4) = 300;
        *(uint32_t *)(d + 0x1c) = 0x41200000;   /* 10.0f */
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x4122a0: draw the hit-marker's HUD sprite.  pos = {data+0x14, data+0x18 - 20 (or -data+0x1c-10
 * while type 10), g_focal, 1.5}, sprite from the per-player table 0x4623dc, angle 0. */
void __cdecl re_HitMarker_DrawIcon(char *data)
{
    float pos[4];
    SYS_COV();
    pos[0] = *(float *)(data + 0x14);
    if (data[0] == 10)
        pos[1] = (*(float *)(data + 0x18) - *(float *)(data + 0x1c)) - 10.0f;
    else
        pos[1] = *(float *)(data + 0x18) - 20.0f;
    pos[2] = g_focal;
    pos[3] = 1.5f;
    Gfx_DrawSpriteRot(pos, *(const void **)(0x4623dc + data[1] * 0x14), 0);
}

/* ---------------------------------------------------------------------------------------------------
 * 0x412300: if this player's port is live and the shot hits the target sphere, turn the marker into
 * the recoil state: decrement the type, remember the player, and aim the velocity at +-144/77. */
void __cdecl re_HitMarker_UpdateAim(char *data, char *port, const void *spr)
{
    SYS_COV();
    if (port[2] != 0) {
        if (Shot_HitSphere((const uint8_t *)port, spr)) {
            float f;
            char c;
            data[0]--;
            c = port[0];
            data[2] = c;
            f = (c == 1) ? -144.0f : 144.0f;
            *(float *)(data + 0x20) = (f - *(float *)(data + 0x14)) * 0.1f;
            *(float *)(data + 0x24) = (77.0f - *(float *)(data + 0x18)) * 0.1f;
        }
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x412720 (CdAudio_Open): open the MCI "cdaudio" device once.  Win32/MCI wrapper: keep the exact
 * mciSendCommandA(MCI_OPEN, MCI_OPEN_TYPE, lpOpen) call; the opened device id lands in +4. */
void __cdecl re_CdAudio_Open(void)
{
    SYS_COV();
    if (M32(0x46c414) == 0) {
        MCI_OPEN_PARMSA parms;
        memset(&parms, 0, sizeof(parms));
        parms.lpstrDeviceType = (LPCSTR)(uintptr_t)0x46c430;   /* "cdaudio" */
        if (mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE, (DWORD_PTR)&parms) == 0) {
            M32(0x46c414) = 1;
            M32(0x52b47c) = parms.wDeviceID;
        }
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x412d00: secret button-code detector on the boot logo (mode 2).  Active only while the [GameSetting]
 * "Extra" byte (*0x786aa0) is 2; on completing the 7-entry sequence (0x46c458) set it to 3 (unlock),
 * play a sound and reset the counter. */
void __cdecl re_Secret_CodeBoot(void)
{
    SYS_COV();
    if (*(uint8_t *)M32(0x786aa0) == 2) {
        if (M8(0x46c450) == 7) {
            *(uint8_t *)M32(0x786aa0) = 3;
            Sound_Play(0xa01134ff);
            M8(0x46c450) = 0;
            return;
        }
        if (M16(0x52b94e) != 0) {
            if (*(int16_t *)(0x46c458 + (uint8_t)M8(0x46c450) * 2) == M16(0x52b94e)) {
                M8(0x46c450) = (uint8_t)(M8(0x46c450) + 1);
                return;
            }
            M8(0x46c450) = 0;
        }
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x412d70: the same detector on the title screen, requiring P1 = light gun (0x25) and P2 = digital
 * pad (2); completing the 10-entry sequence (0x46c468) also unlocks "Extra". */
void __cdecl re_Secret_CodeTitle(void)
{
    SYS_COV();
    if (M8(0x52b8f1) == 0x25 && M8(0x52b941) == 2) {
        if (M8(0x46c450) == 10) {
            *(uint8_t *)M32(0x786aa0) = 3;
            Sound_Play(0xa01134ff);
            M8(0x46c450) = 0;
            return;
        }
        if (M16(0x52b94e) != 0) {
            if (*(int16_t *)(0x46c468 + (uint8_t)M8(0x46c450) * 2) == M16(0x52b94e)) {
                M8(0x46c450) = (uint8_t)(M8(0x46c450) + 1);
                return;
            }
            M8(0x46c450) = 0;
        }
    }
}

/* ---------------------------------------------------------------------------------------------------
 * 0x413260/0x413420/0x4135b0/0x413780: spawn a 0x3c-byte actor burst effect at a position, attached
 * to `obj` (a flags dword) with matrix `mtx`.  Body: word 0 = type 3, word +2 = 1, vec3 at +4, scale
 * ramp at +0x10/+0x14/+0x18, obj at +0x28, mtx at +0x2c, model/anim selector at +0x38.  A (0x413260)
 * chains into C (0x4135b0) when its 10-frame ramp ends; B (0x413420) and D (0x413780) stand alone. */
static void __cdecl spawn_burst(void (__cdecl *handler)(EvNode *), uint32_t obj, uint32_t mtx,
                                const uint32_t *pos, uint32_t sel)
{
    EvNode *task = (EvNode *)Event_Alloc(0x3c);
    if (task != NULL) {
        uint8_t *d = task->data;
        task->fn = handler;
        task->id = 1;
        *(uint32_t *)(d + 4) = pos[0];
        *(uint32_t *)(d + 8) = pos[1];
        *(uint32_t *)(d + 0xc) = pos[2];
        *(uint32_t *)(d + 0x18) = 0;
        *(uint32_t *)(d + 0x14) = 0;
        *(uint32_t *)(d + 0x10) = 0;
        *(uint32_t *)(d + 0x28) = obj;
        *(uint32_t *)(d + 0x2c) = mtx;
        *(uint16_t *)(d + 0) = 3;
        *(uint16_t *)(d + 2) = 1;
        *(uint16_t *)(d + 0x34) = 0;
        *(uint32_t *)(d + 0x38) = sel;
    }
}

void __cdecl re_Effect_SpawnA(uint32_t obj, uint32_t mtx, const uint32_t *pos, uint32_t sel)
{
    SYS_COV();
    spawn_burst((void (__cdecl *)(EvNode *))0x4132d0, obj, mtx, pos, sel);
}

void __cdecl re_Effect_SpawnB(uint32_t obj, uint32_t mtx, const uint32_t *pos)
{
    SYS_COV();
    spawn_burst((void (__cdecl *)(EvNode *))0x413490, obj, mtx, pos, 0);
}

void __cdecl re_Effect_SpawnC(uint32_t obj, uint32_t mtx, const uint32_t *pos, uint32_t sel)
{
    SYS_COV();
    spawn_burst((void (__cdecl *)(EvNode *))0x413620, obj, mtx, pos, sel);
}

void __cdecl re_Effect_SpawnD(uint32_t obj, uint32_t mtx, const uint32_t *pos, uint32_t sel)
{
    SYS_COV();
    spawn_burst((void (__cdecl *)(EvNode *))0x4137f0, obj, mtx, pos, sel);
}

/* ---------------------------------------------------------------------------------------------------
 * 0x413960: react to a shot on the current actor (index 0x4dcdd9, -1 = none).  Only a plain, un-hit
 * actor whose bone 4 (noShadow 0) or bone 7 (noShadow 1) was hit counts; set that player's 0x14-tick
 * hit timer and increment their hit counter (P2 = hitBits & 0x20, else P1), and clear shootable. */
void __cdecl re_Enemy_PlayerHit(void)
{
    int8_t idx = (int8_t)M8(0x4dcdd9);
    uint8_t *e;
    SYS_COV();
    if (idx == -1) return;
    e = (uint8_t *)(0x52bbe0 + (uint32_t)idx * 0x5d0);   /* g_actors[idx] */
    if (e[0x4cd] != 0) return;
    if ((e[0x4ce] & 0xf8) != 0) return;
    if (e[0x4cf] != 0) return;
    if (e[0x4d2] != 0) return;
    if (!(((e[0xd6] == 0) && (e[0x4cc] == 4)) || ((e[0xd6] == 1) && (e[0x4cc] == 7)))) return;
    if (e[0x553] & 0x20) {
        M8(0x4cf22d) = 0x14;
        M16(0x4cf23c) = (uint16_t)(M16(0x4cf23c) + 1);
        e[0xb] = 0;
        return;
    }
    M8(0x4cf1e9) = 0x14;
    M16(0x4cf1f8) = (uint16_t)(M16(0x4cf1f8) + 1);
    e[0xb] = 0;
}
