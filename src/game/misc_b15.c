/* Lane MISC batch misc-b15 (coverage-driven): the camera-script cluster at 0x440010-0x440d50.
 *
 * Script ops are cdecl (a, s): `a` is the camera/actor record whose position is at +0x8c/+0x94, `s` is the script
 * state: +0 op pointer (ops are 0x10/0x18 bytes), +0x4c s16 wait counter, +0x4e flags (0x80 = op initialised,
 * 0x10 = "op finished" marker), +0x14/+0x1c/+0x20/+0x28 velocity words, +0x38/+0x40/+0x44 distance-wait state.
 * The second half (0x4409c0+) is the camera track player: two tables of 8-byte records {list, tick} that are stepped by
 * g_stageTimer, and the per-object visibility test / draw loop they feed. */
#pragma GCC optimize ("excess-precision=standard")
#include "sys.h"
#include "act.h"

#define U8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define U16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define U32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))
#define FL(p, o)   (*(float *)((uint8_t *)(p) + (o)))
#define IP(s)      (*(uint8_t **)(s))                 /* op pointer of script state s */
#define TIMER      MEM(uint16_t, 0x4db8d8)            /* g_stageTimer */
#define CAMX       MEM(float, 0x4db8b8)
#define CAMY       MEM(float, 0x4db8bc)
#define CAMZ       MEM(float, 0x4db8c0)
#define CAM_YAW    MEM(int16_t, 0x4db8b4)
#define CAM_PITCH  MEM(int16_t, 0x4db8b2)
#define CAM_FOV    MEM(int16_t, 0x4db8c4)
#define G_HALFANG  MEM(int16_t, 0x4cf83a)             /* atan2(focal, winHalfH): half view angle */
#define G_TBL      MEM(uint32_t *, 0x4cf840)          /* current track table (pairs {recsB, recsA}) */
#define G_IDX      MEM(uint16_t, 0x4cf838)            /* index of the current pair */
#define G_RECA     MEM(uint32_t *, 0x4cf834)
#define G_RECA_N   MEM(uint16_t, 0x4cf846)
#define G_RECB     MEM(uint32_t *, 0x4cf83c)
#define G_RECB_N   MEM(uint16_t, 0x4cf844)

static const float k_tenth = 0.1f;
static const float k_ten = 10.0f;

#define SO_SFX(v)       CALL(void, __cdecl, 0x431ee0, (uint32_t))(v)
#define TRACK_SELECT()  CALL(void, __cdecl, 0x4409c0, (void))()
#define TRACK_LOAD()    CALL(void, __cdecl, 0x4409e0, (void))()
#define TRACK_STEP_A()  CALL(void, __cdecl, 0x440c90, (void))()
#define OBJ_CULLED(p)   CALL(uint8_t, __cdecl, 0x440a40, (void *))(p)
#define DRAW_LIST(p)    CALL(void, __cdecl, 0x440bd0, (void *))(p)
#define DRAW_SETUP(p)   CALL(void, __cdecl, 0x440c40, (void *))(p)
#define MAT_PUSH()      CALL(int, __cdecl, 0x441a90, (void))()
#define MAT_POP()       CALL(int, __cdecl, 0x441a70, (void))()


/* |d| as the originals do it: the sign test is on the unrounded difference (zero and NaN take the negate path),
 * the stored result is the float-rounded value. */
static float abs_sub(long double d)
{
    float f = (float)d;
    return d > 0 ? f : -f;
}

/* 0x440010 CamScr_WaitUntil: op+8 = absolute stage tick; wait (op stays) until g_stageTimer >= it. */
void __cdecl re_CamScr_WaitUntil(uint8_t *a, uint8_t *s)
{
    uint8_t fl = U8(s, 0x4e);
    (void)a;
    SYS_COV();
    if (!(fl & 0x80)) {
        uint8_t *ip = IP(s);
        fl |= 0x80;
        U16(s, 0x4c) = (uint16_t)U32(ip, 8);
        U8(s, 0x4e) = fl;
    }
    if ((int16_t)U16(s, 0x4c) <= (int)TIMER) {
        uint8_t b = U8(s, 0x4e) & 0x7f;
        U8(s, 0x4e) = b;
        IP(s) += 0x10;
        U8(s, 0x4e) = b | 0x10;
    }
}

/* 0x440060 CamScr_ClearVel: zero the velocity words +0x14/+0x1c/+0x20/+0x28, op += 8. */
void __cdecl re_CamScr_ClearVel(uint8_t *a, uint8_t *s)
{
    uint8_t *ip = IP(s);
    (void)a;
    SYS_COV();
    U32(s, 0x1c) = 0;
    U32(s, 0x14) = 0;
    U32(s, 0x28) = 0;
    U32(s, 0x20) = 0;
    IP(s) = ip + 8;
}

/* 0x440080 CamScr_ClearBit80(w): single argument, clears bit 7 of the dword it points to. */
void __cdecl re_CamScr_ClearBit80(uint32_t *w)
{
    SYS_COV();
    *w &= ~0x80u;
}

/* 0x440090 CamScr_ScaleVel: op+0xc/+0x14 become the new +8/+0x10; then (+0x20,+0x28) are replaced by the op's
 * (+0xc,+0x14) scaled by 10 * |0.1*(+0x20,+0x28)|.  Op += 0x18. */
void __cdecl re_CamScr_ScaleVel(uint8_t *a, uint8_t *s)
{
    uint8_t *ip = IP(s);
    long double xl, zl, len, t;
    float x, z;
    (void)a;
    SYS_COV();
    U32(s, 0x8) = U32(ip, 0xc);
    U32(s, 0x10) = U32(ip, 0x14);
    xl = (long double)FL(s, 0x20) * k_tenth;
    zl = (long double)FL(s, 0x28) * k_tenth;
    x = (float)xl;
    z = (float)zl;
    /* the original squares the unrounded z against its rounded copy */
    len = Math_Sqrtf((float)(zl * z + (long double)x * x));
    t = len * k_ten;
    FL(s, 0x20) = (float)((long double)FL(ip, 0xc) * t);
    FL(s, 0x28) = (float)(t * (long double)FL(ip, 0x14));
    IP(s) += 0x18;
}

/* 0x440100 CamScr_WaitMoved: first run remembers a's (x,z) at +0x8c/+0x94 and the threshold op+0xc; then wait until the
 * manhattan distance moved reaches it.  Op += 0x10. */
void __cdecl re_CamScr_WaitMoved(uint8_t *a, uint8_t *s)
{
    uint8_t fl = U8(s, 0x4e);
    float dx, dz;
    long double sum;
    SYS_COV();
    if (!(fl & 0x80)) {
        uint8_t *ip = IP(s);
        fl |= 0x80;
        U32(s, 0x44) = U32(ip, 0xc);
        U32(s, 0x38) = U32(a, 0x8c);
        U32(s, 0x40) = U32(a, 0x94);
        U8(s, 0x4e) = fl;
        return;
    }
    dx = abs_sub((long double)FL(a, 0x8c) - FL(s, 0x38));
    dz = abs_sub((long double)FL(a, 0x94) - FL(s, 0x40));
    sum = (long double)dx + dz;
    if (sum >= (long double)FL(s, 0x44)) {
        uint8_t *ip;
        fl &= 0x7f;
        ip = IP(s) + 0x10;
        U8(s, 0x4e) = fl;
        fl |= 0x10;
        IP(s) = ip;
        U8(s, 0x4e) = fl;
    }
}

/* 0x4401d0 CamScr_SetVel: s+0x20 = op+0xc, s+0x28 = op+0x14, op += 0x18. */
void __cdecl re_CamScr_SetVel(uint8_t *a, uint8_t *s)
{
    uint8_t *ip = IP(s);
    (void)a;
    SYS_COV();
    U32(s, 0x20) = U32(ip, 0xc);
    U32(s, 0x28) = U32(ip, 0x14);
    IP(s) = ip + 0x18;
}

/* 0x4401f0 CamScr_WaitFrames: counter = (s8)a[7] * op+0x10 + op+8 (16-bit); the op ends when the counter, decremented every
 * call, was 0.  Op += 0x18. */
void __cdecl re_CamScr_WaitFrames(uint8_t *a, uint8_t *s)
{
    uint8_t fl = U8(s, 0x4e);
    uint16_t c;
    SYS_COV();
    if (!(fl & 0x80)) {
        uint8_t *ip = IP(s);
        fl |= 0x80;
        U16(s, 0x4c) = (uint16_t)((int16_t)(int8_t)U8(a, 7) * U16(ip, 0x10) + U16(ip, 8));
        U8(s, 0x4e) = fl;
    }
    c = U16(s, 0x4c);
    U16(s, 0x4c) = (uint16_t)(c - 1);
    if (c == 0) {
        U8(s, 0x4e) &= 0x7f;
        IP(s) += 0x18;
    }
}

/* 0x440240 CamScr_WaitMovedN: like CamScr_WaitMoved but the threshold is (s8)a[7] * op+0x14 + op+0xc; op += 0x18. */
void __cdecl re_CamScr_WaitMovedN(uint8_t *a, uint8_t *s)
{
    uint8_t fl = U8(s, 0x4e);
    float dx, dz;
    long double sum;
    SYS_COV();
    if (!(fl & 0x80)) {
        uint8_t *ip = IP(s);
        int32_t n = (int8_t)U8(a, 7);
        fl |= 0x80;
        FL(s, 0x44) = (float)((long double)n * FL(ip, 0x14) + FL(ip, 0xc));
        U32(s, 0x38) = U32(a, 0x8c);
        U32(s, 0x40) = U32(a, 0x94);
        U8(s, 0x4e) = fl;
        return;
    }
    dx = abs_sub((long double)FL(a, 0x8c) - FL(s, 0x38));
    dz = abs_sub((long double)FL(a, 0x94) - FL(s, 0x40));
    sum = (long double)dx + dz;
    if (sum >= (long double)FL(s, 0x44)) {
        uint8_t *ip;
        fl &= 0x7f;
        ip = IP(s) + 0x18;
        U8(s, 0x4e) = fl;
        fl |= 0x10;
        IP(s) = ip;
        U8(s, 0x4e) = fl;
    }
}

/* 0x440320 CamScr_Steer: first run adds the unit direction of 0.1*(+0x20,+0x28) times op+0xc to the position words
 * +0x14/+0x1c, and remembers the target distance op+0x14 and a's (x,z); then wait until a has moved that far, zero
 * the +0x14/+0x1c words and end the op.  Op += 0x18. */
void __cdecl re_CamScr_Steer(uint8_t *a, uint8_t *s)
{
    SYS_COV();
    if (!(U8(s, 0x4e) & 0x80)) {
        uint8_t *ip;
        long double xl, zl, len;
        float x, z;
        xl = (long double)FL(s, 0x20) * k_tenth;
        zl = (long double)FL(s, 0x28) * k_tenth;
        x = (float)xl;
        z = (float)zl;
        len = Math_Sqrtf((float)(zl * z + (long double)x * x));
        ip = IP(s);
        {
            long double nx = (long double)x / len * FL(ip, 0xc);
            long double nz = (long double)z / len * FL(ip, 0xc);
            FL(s, 0x14) = (float)(nx + FL(s, 0x14));
            FL(s, 0x1c) = (float)(nz + FL(s, 0x1c));
        }
        U32(s, 0x44) = U32(ip, 0x14);
        U32(s, 0x38) = U32(a, 0x8c);
        U32(s, 0x40) = U32(a, 0x94);
        U8(s, 0x4e) |= 0x80;
    } else {
        long double dx = (long double)FL(a, 0x8c) - FL(s, 0x38);
        long double dz = (long double)FL(a, 0x94) - FL(s, 0x40);
        long double len = Math_Sqrtf((float)(dx * dx + dz * dz));
        if (len >= (long double)FL(s, 0x44)) {
            uint8_t b;
            U32(s, 0x1c) = 0;
            U32(s, 0x14) = 0;
            b = U8(s, 0x4e) & 0x7f;
            IP(s) += 0x18;
            U8(s, 0x4e) = b;
            U8(s, 0x4e) = b | 0x10;
        }
    }
}

/* 0x440420 CamScr_Skip8: op += 8. */
void __cdecl re_CamScr_Skip8(uint8_t *a, uint8_t *s)
{
    (void)a;
    SYS_COV();
    IP(s) += 8;
}

/* 0x440430 CamScr_Sfx: call 0x431ee0(op+8), op += 0x10. */
void __cdecl re_CamScr_Sfx(uint8_t *a, uint8_t *s)
{
    (void)a;
    SYS_COV();
    SO_SFX(U32(IP(s), 8));
    IP(s) += 0x10;
}

/* 0x4409c0 CamTrack_Select: current track table = g_trackTables[(s16)0x4cf148][(s8)0x4cf13b]. */
void __cdecl re_CamTrack_Select(void)
{
    uint32_t **tbl = (uint32_t **)0x4b4020;
    SYS_COV();
    G_TBL = (uint32_t *)((uint32_t **)tbl[(int16_t)MEM(uint16_t, 0x4cf148)])[(int8_t)MEM(uint8_t, 0x4cf13b)];
}

/* 0x4409e0 CamTrack_Load: pick the table, then load pair G_IDX: G_RECB = pair[0], G_RECA = pair[1]; both counters 0. */
void __cdecl re_CamTrack_Load(void)
{
    uint32_t *t;
    int16_t i;
    SYS_COV();
    TRACK_SELECT();
    t = G_TBL;
    i = (int16_t)G_IDX;
    G_RECB = (uint32_t *)t[2 * i];
    G_RECA = (uint32_t *)t[2 * i + 1];
    G_RECB_N = 0;
    G_RECA_N = 0;
}

/* 0x440a20 CamTrack_Restart: G_IDX = 0, select the table and load pair 0 (the original tail-jumps into Load). */
void __cdecl re_CamTrack_Restart(void)
{
    SYS_COV();
    G_IDX = 0;
    TRACK_SELECT();
    TRACK_LOAD();
}

/* 0x440a40 Cam_ObjCulled(o): 1 when the object at o (pos +4/+8/+0xc, u16 flags +0x10: low byte = test bits, high byte = margin)
 * is outside the view cone.  Bits: 0x10 never cull, 0x0c horizontal / vertical cone tests (0x20 selects cos/sin
 * form), 0x40 skip the yaw tests, 1/2 yaw left/right with margin. */
uint8_t __cdecl re_Cam_ObjCulled(uint8_t *o)
{
    uint16_t si = U16(o, 0x10) & 0xff;
    float dx, dy, dz;
    int16_t ang, thr;
    SYS_COV();
    if (si & 0x10)
        return 0;
    dx = (float)((long double)FL(o, 4) - CAMX);
    dy = (float)((long double)FL(o, 8) - CAMY);
    dz = (float)((long double)FL(o, 0xc) - CAMZ);
    ang = Math_Atan2(dz, dx);
    if (si & 0xc) {
        float d;
        int16_t ang2;
        long double prod;
        if (si & 0x20)
            d = (float)((long double)dz / Math_CosLut(ang));
        else
            d = (float)((long double)dx / Math_SinLut(ang));
        prod = Math_CosLut((int16_t)(CAM_YAW - ang)) * (long double)d;
        if (!(prod >= 0.0L))
            return 1;
        ang2 = (int16_t)-Math_Atan2(d, dy);
        if (si & 8) {
            if ((int16_t)(G_HALFANG + CAM_PITCH) < ang2)
                return 1;
        } else if (si & 4) {
            if ((int16_t)(CAM_PITCH - G_HALFANG) > ang2)
                return 1;
        }
        if (si & 0x40)
            return 0;
    }
    thr = (int16_t)((U16(o, 0x10) >> 8) * 0xb6 + (CAM_FOV >> 1));
    if (si & 1) {
        if ((int16_t)(ang - CAM_YAW + thr) < 0)
            return 1;
    }
    if (si & 2) {
        if ((int16_t)(ang - CAM_YAW - thr) > 0)
            return 1;
    }
    return 0;
}

/* 0x440bd0 Cam_DrawList(p): list of 0x14-byte entries (first dword = model); sets the half view angle from the focal
 * length and window height, then draws every entry that is not culled. */
void __cdecl re_Cam_DrawList(uint8_t *p)
{
    SYS_COV();
    if (!p)
        return;
    G_HALFANG = Math_Atan2(MEM(float, 0x4cf260), (float)(uint32_t)MEM(uint16_t, 0x4cf268));
    if (U32(p, 0)) {
        uint32_t nxt;
        do {
            if (!OBJ_CULLED(p))
                R3d_DrawObject((const void *)(uintptr_t)U32(p, 0));
            nxt = U32(p, 0x14);
            p += 0x14;
        } while (nxt);
    }
}

/* 0x440c40 Cam_DrawSetup(list): push a matrix, load the render camera (g_cameraSelect picks 0x4c8a08 / 0x4c89d8), apply the
 * view, draw the list, pop; then tail-jumps to 0x440df0 (viewport reset), so the entry is naked. */
void misc_b15_drawsetup(uint8_t *list)
{
    MAT_PUSH();
    Camera_CopyToRender((const uint32_t *)(MEM(uint8_t, 0x4c8940) ? 0x4c8a08 : 0x4c89d8));
    Camera_ApplyView((const void *)0x4db8b0);
    DRAW_LIST(list);
    MAT_POP();
}
#ifdef VC2_WASM
void __cdecl re_Cam_DrawSetup(uint8_t *list)
{
    misc_b15_drawsetup(list);
    CALL(void, __cdecl, 0x440df0, (void))();
}
#else
__attribute__((naked)) void __cdecl re_Cam_DrawSetup(uint8_t *list)
{
    __asm__ volatile("pushl 4(%esp)\n\t"
                     "call _misc_b15_drawsetup\n\t"
                     "addl $4, %esp\n\t"
                     "movl $0x440df0, %eax\n\t"
                     "jmp *%eax");
}
#endif

/* 0x440c90 CamTrack_StepA: advance the A record pointer when its tick == g_stageTimer, then draw its list via Cam_DrawSetup. */
void __cdecl re_CamTrack_StepA(void)
{
    uint32_t *r = G_RECA;
    SYS_COV();
    if (r[1] == (uint32_t)TIMER) {
        G_RECA_N++;
        G_RECA = r + 2;
    }
    r = G_RECA;
    if (r[0])
        DRAW_SETUP((void *)(uintptr_t)r[0]);
}

/* 0x440cd0 CamTrack_StepB: step A, then advance the B record (loading the next pair at end markers, 0xffffffff in
 * record word 3) and draw its list. */
void __cdecl re_CamTrack_StepB(void)
{
    SYS_COV();
    TRACK_STEP_A();
    if (G_RECB[1] == (uint32_t)TIMER) {
        for (;;) {
            if (G_RECB[3] != 0xffffffffu) {
                G_RECB_N++;
                G_RECB += 2;
                break;
            }
            G_IDX++;
            TRACK_LOAD();
            if (G_RECB[1] != (uint32_t)TIMER)
                break;
        }
    }
    DRAW_LIST((void *)(uintptr_t)G_RECB[0]);
}

/* 0x440d50 Cam_BossIntro: when flag 0x4dcdd8 is set, 0x4cf148 == 0 and g_stageTimer == 0x174e: viewport reset (0x440df0), then
 * draw list 0x4b8578 (when 0x4cf13b != 0) or 0x4b8460. */
void __cdecl re_Cam_BossIntro(void)
{
    SYS_COV();
    if (MEM(uint8_t, 0x4dcdd8) && MEM(int16_t, 0x4cf148) == 0 && TIMER == 0x174e) {
        CALL(void, __cdecl, 0x440df0, (void))();
        DRAW_LIST((void *)(MEM(uint8_t, 0x4cf13b) ? 0x4b8578 : 0x4b8460));
    }
}
