/* Fixed-step virtual clock.
 *
 * PPJ2DD's main loop (inline in WinMain, 0x40d78d..0x40d92f) paces itself only through
 * timeGetTime(), which it calls through `call ebx` (ebx = [IAT 0x8074ac], loaded at 0x40d787).
 * We replace that IAT entry with hk_timeGetTime, which returns a virtual time V and decides what
 * to do from the call site (return address):
 *
 *   0x40d7eb  tick start      g_tickStartTime = t()   -> force FrameSkip=0 so next = V + 33
 *   0x40d808  on-time check   t() < g_nextTickTime     -> always true: tick + render, never skip
 *   0x40d835  after Game_Frame + Sprite_FlushBuckets   -> END OF LOGIC TICK: hash state, count tick
 *   0x40d8ba  after Flip      t() < next ?             -> V = g_nextTickTime (deadline reached)
 *   0x40d8c4  busy-wait loop                           -> same (never spins)
 *   anything else (fps counter, music, netplay)        -> V unchanged
 *
 * So V advances by exactly 33 ms per iteration and the loop does one Game_Frame + one render per
 * iteration, as fast as the CPU allows. With REALTIME=1 we additionally Sleep() at the deadline so
 * the wall clock keeps up with V (used when recording a human / xdotool session).
 */
#include "vc2re.h"
#include "../generated/symbols.h"

#define IAT_timeGetTime 0x008074acu
#define RA_TICK_START   0x0040d7ebu
#define RA_ONTIME_CHECK 0x0040d808u
#define RA_TICK_END     0x0040d835u
#define RA_AFTER_FLIP   0x0040d8bau
#define RA_BUSY_WAIT    0x0040d8c4u
#define RA_SKIP_REBASE  0x0040d8fdu

#define V_START 100000u          /* arbitrary fixed origin of virtual time */

DWORD (WINAPI *re_real_timeGetTime)(void);
static uint32_t V = V_START;
static uint32_t g_wall0;
static uint32_t g_otherCalls;    /* calls from unknown sites during the current tick */
static int g_warned;

static DWORD WINAPI hk_timeGetTime(void)
{
    uint32_t ra = (uint32_t)(uintptr_t)__builtin_return_address(0);
    switch (ra) {
    case RA_TICK_START:
        g_cfgFrameSkip = 0;              /* read right after this call: next = start + 33 */
        g_otherCalls = 0;
        return V;
    case RA_ONTIME_CHECK:
        return V;
    case RA_TICK_END:
        re_on_tick_end();
        return V;
    case RA_AFTER_FLIP:
    case RA_BUSY_WAIT:
        if ((int32_t)(g_nextTickTime - V) > 0) V = g_nextTickTime;
        if (g_re.realtime) {
            uint32_t target = g_wall0 + (uint32_t)(((uint64_t)(V - V_START) * 1000) / 1000);
            for (;;) {
                int32_t d = (int32_t)(target - re_real_timeGetTime());
                if (d <= 0) break;
                Sleep(d > 2 ? d - 1 : 0);
            }
        }
        return V;
    case RA_SKIP_REBASE:
        re_log("unexpected frame-skip path in fixed-step mode");
        return V;
    default:
        /* Unknown site. Return V, but if some other loop waits on time, let it make progress
         * (deterministically: driven by the call count, not the wall clock). */
        if (++g_otherCalls > 100000) {
            if (!g_warned++) re_log("timeGetTime spin from %08x: advancing V per call", ra);
            V++;
        }
        return V;
    }
}

void re_clock_init(void)
{
    re_real_timeGetTime = re_patch_iat(IAT_timeGetTime, (void *)hk_timeGetTime);
    g_wall0 = re_real_timeGetTime();
    re_log("fixed-step clock installed (timeGetTime IAT 0x%08x)", IAT_timeGetTime);
}
