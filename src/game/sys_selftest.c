/* Lane SYS differential self-test.
 *
 * Replay verification only proves the code paths a recording reaches.  For everything else this
 * runs the ORIGINAL function and our replacement on identical synthetic state and compares the
 * whole EXE .data/.bss image (0x44f000-0x807000) and the return value after each call:
 *     snapshot S -> original(args) -> snapshot A -> restore S -> replacement(args) -> compare with A.
 * The state after the step is A, so sequences (allocate / free / compact ...) keep evolving.
 * Enabled by vc2re.ini [vc2re] SYSTEST=1 (env VC2RE_SYSTEST=1 with launch.sh); runs once, at the
 * first Asset_LoadScene (attract demo, tick ~239, renderer up), with the game's own state restored afterwards.
 * Run it with VC2RE_HOOKS=Asset_LoadScene only, so that the originals stay unpatched.
 * Results go to vc2re.log as "SELFTEST <name> cases=N mismatches=M". */
#include "sys.h"

#define IMG_BASE 0x44f000u
#define IMG_SIZE (0x807000u - 0x44f000u)

typedef uint32_t (__cdecl *Fn3)(uint32_t, uint32_t, uint32_t);

static uint8_t *snapS, *snapA;
static uint32_t rng_state = 0x1234567u;
static uint32_t rnd(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}
static uint32_t rnd_n(uint32_t n) { return rnd() % n; }

static uint32_t g_cases, g_bad;
static int g_verbose;

#define IMG ((uint8_t *)(uintptr_t)IMG_BASE)

/* One differential step; returns the original's return value. */
static uint32_t step(const char *name, uint32_t orig_va, void *repl, uint32_t a, uint32_t b, uint32_t c, int cmp_ret)
{
    memcpy(snapS, IMG, IMG_SIZE);
    uint32_t r1 = ((Fn3)(uintptr_t)orig_va)(a, b, c);
    memcpy(snapA, IMG, IMG_SIZE);
    memcpy(IMG, snapS, IMG_SIZE);
    uint32_t r2 = ((Fn3)(uintptr_t)repl)(a, b, c);
    memcpy(IMG + (0x4d4480 - IMG_BASE), snapA + (0x4d4480 - IMG_BASE), 8);   /* timeGetTime stamps (Net_SyncInput) */
    g_cases++;
    int bad = 0;
    if (cmp_ret && r1 != r2) {
        bad = 1;
        re_log("SELFTEST %s MISMATCH return orig=%08x repl=%08x args %08x %08x %08x", name, r1, r2, a, b, c);
    }
    if (memcmp(IMG, snapA, IMG_SIZE) != 0) {
        bad = 1;
        int n = 0;
        for (uint32_t i = 0; i < IMG_SIZE && n < 6; i++)
            if (IMG[i] != snapA[i]) {
                re_log("SELFTEST %s MISMATCH at %08x orig=%02x repl=%02x args %08x %08x %08x", name,
                       IMG_BASE + i, snapA[i], IMG[i], a, b, c);
                n++;
            }
    }
    if (bad) g_bad++;
    memcpy(IMG, snapA, IMG_SIZE);       /* continue from the original's result */
    return r1;
}

#define W8(a, v)   (MEM(uint8_t, a) = (uint8_t)(v))
#define W16(a, v)  (MEM(uint16_t, a) = (uint16_t)(v))
#define W32(a, v)  (MEM(uint32_t, a) = (uint32_t)(v))

/* ------------------------------------------------------------------ task / event RAM */
static void test_tasks(void)
{
    uint32_t c0 = g_cases, b0 = g_bad;
    for (int seq = 0; seq < 60; seq++) {
        for (uint32_t a = 0x4db988; a < 0x4dcdb0; a++) MEM(uint8_t, a) = (uint8_t)rnd();   /* dirty everything InitPools resets */
        step("Task_InitPools", 0x4265f0, (void *)re_Task_InitPools, 0, 0, 0, 0);
        uint8_t *live[80]; int nlive = 0;
        int maxsz = seq % 3 == 0 ? 0x40 : seq % 3 == 1 ? 0x180 : 0x500;
        for (int op = 0; op < 120; op++) {
            uint32_t r = rnd_n(100);
            if (r < 55 || nlive == 0) {                                         /* alloc */
                uint32_t sz = 1 + rnd_n(maxsz);
                uint32_t rounded = (((sz & 0xffff) + 3) >> 2) * 4;
                if (g_eventRamUsed + rounded > EV_RAM_SIZE) continue;
                /* the node pool must not run dry (the original spins) */
                int freeNodes = 0;
                for (uint8_t *n = g_nodeFreeHead; n && freeNodes < 4; n = (uint8_t *)((EvNode *)n)->next) freeNodes++;
                if (freeNodes < 3) continue;
                uint32_t n = step("Event_Alloc", 0x426770, (void *)re_Event_Alloc, sz, 0, 0, 1);
                if (nlive < 80) live[nlive++] = (uint8_t *)n;
            } else if (r < 85) {                                                /* free */
                int k = rnd_n(nlive);
                step("Task_Free", 0x426890, (void *)re_Task_Free, (uint32_t)live[k], 0, 0, 0);
                live[k] = live[--nlive];
            } else if (r < 92) {                                                /* make a task dead/other state, then reap */
                int k = rnd_n(nlive);
                uint8_t st[] = { 0x21, 0x11, 0x01, 0x02, 0x31, 0x41 };   /* (all kept by EvList_Compact) */
                ((EvNode *)live[k])->state = st[rnd_n(6)];
            } else {
                step("EvList_Compact", 0x426960, (void *)re_EvList_Compact, 0, 0, 0, 0);
            }
        }
        /* drain: free everything that is still live */
        while (nlive > 0) {
            int k = rnd_n(nlive);
            step("Task_Free", 0x426890, (void *)re_Task_Free, (uint32_t)live[k], 0, 0, 0);
            live[k] = live[--nlive];
        }
    }
    re_log("SELFTEST tasks cases=%u mismatches=%u", g_cases - c0, g_bad - b0);
}

/* ------------------------------------------------------------------ asset queue */
static void __cdecl dummy_loader(int arg) { MEM(int32_t, 0x4ea244) += arg + 1; }

static void test_assets(void)
{
    uint32_t c0 = g_cases, b0 = g_bad;
    for (int i = 0; i < 400; i++) {
        W32(VA_g_assetQueueCount, rnd_n(10));
        W32(VA_g_assetQueueHead, rnd_n(10));
        W32(VA_g_assetQueueTail, rnd_n(10));
        W32(VA_g_gfsStatus, rnd_n(2) ? 0x100 : 0);
        W16(VA_g_assetLoaded, rnd_n(2));
        W8(VA_g_assetFlags, rnd_n(8));
        W32(VA_g_assetFile, rnd_n(2) ? 0 : 0x1234);
        for (int k = 0; k < 10; k++) {
            ASSET_QUEUE[k].fn = rnd_n(3) ? dummy_loader : NULL;
            ASSET_QUEUE[k].arg = (int8_t)rnd();
        }
        uint32_t which = rnd_n(5);
        if (which == 0) step("Asset_QueuePush", 0x41a7c0, (void *)re_Asset_QueuePush, (uint32_t)dummy_loader, rnd(), 0, 0);
        else if (which == 1) step("Asset_QueuePump", 0x41a830, (void *)re_Asset_QueuePump, 0, 0, 0, 1);
        else if (which == 2) step("Asset_RememberHandle", 0x41a5a0, (void *)re_Asset_RememberHandle, 0, 0, 0, 0);
        else if (which == 3) step("Asset_LoadWithRemember", 0x41a790, (void *)re_Asset_LoadWithRemember, (uint32_t)dummy_loader, rnd(), 0, 0);
        else step("Gfs_PollStatus", 0x41a540, (void *)re_Gfs_PollStatus, 0, 0, 0, 1);
    }
    re_log("SELFTEST assets cases=%u mismatches=%u", g_cases - c0, g_bad - b0);
}

/* ------------------------------------------------------------------ input */
static void random_raw(PadRaw *r)
{
    static const uint8_t ids[] = { 0x02, 0x16, 0x25, 0xe3, 0xff, 0x00, 0x77 };
    r->id = ids[rnd_n(7)];
    r->held = (uint16_t)rnd();
    r->edge = (uint16_t)rnd();
    r->x = (rnd_n(3) == 0) ? 0 : (int16_t)(rnd_n(2) ? rnd_n(600) : (int16_t)rnd());
    r->y = (rnd_n(3) == 0) ? 0 : (int16_t)(rnd_n(2) ? rnd_n(480) : (int16_t)rnd());
}

static void random_port(InputPort *p, PadRaw *raw, int player)
{
    memset(p, 0, 0);
    p->player = (uint8_t)player;
    p->raw = raw;
    p->periph = raw->id;
    p->active = (uint8_t)rnd_n(2);
    p->held = (uint16_t)rnd();
    p->edge = (uint16_t)rnd();
    p->cellX = (int16_t)(rnd_n(3) ? rnd_n(0x2a) : (int16_t)rnd());
    p->cellY = (int16_t)(rnd_n(3) ? rnd_n(0x1c) : (int16_t)rnd());
    p->subX = (int16_t)(rnd_n(4) ? rnd_n(8) : (int16_t)rnd());
    p->subY = (int16_t)(rnd_n(4) ? rnd_n(8) : (int16_t)rnd());
    p->curX = (int16_t)rnd(); p->curY = (int16_t)rnd();
    p->rawX = (int16_t)rnd(); p->rawY = (int16_t)rnd();
    p->dX = (int16_t)(rnd_n(2) ? (int)rnd_n(64) - 32 : (int16_t)rnd());
    p->dY = (int16_t)(rnd_n(2) ? (int)rnd_n(64) - 32 : (int16_t)rnd());
    p->offX = (int16_t)rnd_n(40); p->offY = (int16_t)rnd_n(40);
    p->w34 = (uint16_t)rnd(); p->w38 = (uint16_t)rnd();
    p->b2c = (uint8_t)rnd_n(2);
    p->gunState = (uint8_t)rnd_n(4);
    p->needInit = (uint8_t)rnd_n(2);
    p->cooldown = (int8_t)(rnd_n(5) - 1);
    p->devType = (uint8_t)rnd_n(7);
}

static void test_input(void)
{
    uint32_t c0 = g_cases, b0 = g_bad;
    static uint8_t devInfo[2][64];                       /* what 0x786aa4[player] points at (per-player device info) */
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < 64; i++) devInfo[k][i] = (uint8_t)rnd();
        W32(0x786aa4 + k * 4, (uint32_t)(uintptr_t)devInfo[k]);
    }
    for (int i = 0; i < 3000; i++) {
        int player = rnd_n(2);
        InputPort *p = INPUT_PORT(player);
        PadRaw *raw = PADRAW(player);
        random_raw(raw);
        random_port(p, raw, player);
        W32(0x52bbcf, 1 + rnd_n(4)); W32(0x52bbd0, 1 + rnd_n(4));   /* cursor divisor table */
        W16(VA_g_winHalfW, rnd_n(2) ? 320 : rnd()); W16(VA_g_winHalfH, rnd_n(2) ? 240 : rnd());
        uint32_t which = rnd_n(13);
        switch (which) {
        case 0: step("Input_DecodePort", 0x40bfe0, (void *)re_Input_DecodePort, (uint32_t)p, 0, 0, 0); break;
        case 1: step("Input_DecPad", 0x40c1a0, (void *)re_Input_DecPad, (uint32_t)p, (uint32_t)raw, 0, 0); break;
        case 2: step("Input_DecMouse", 0x40c1d0, (void *)re_Input_DecMouse, (uint32_t)p, (uint32_t)raw, 0, 0); break;
        case 3: step("Input_DecAnalog", 0x40c210, (void *)re_Input_DecAnalog, (uint32_t)p, (uint32_t)raw, 0, 0); break;
        case 4: step("Input_DecGun", 0x40c270, (void *)re_Input_DecGun, (uint32_t)p, (uint32_t)raw, 0, 0); break;
        case 5: step("Cursor_UpdatePad", 0x40c310, (void *)re_Cursor_UpdatePad, (uint32_t)p, 0, 0, 0); break;
        case 6: step("Cursor_UpdateMouse", 0x40c480, (void *)re_Cursor_UpdateMouse, (uint32_t)p, 0, 0, 0); break;
        case 7: step("Cursor_UpdateGun", 0x40c5e0, (void *)re_Cursor_UpdateGun, (uint32_t)p, 0, 0, 0); break;
        case 8: step("Cursor_UpdateNone", 0x40c6e0, (void *)re_Cursor_UpdateNone, (uint32_t)p, 0, 0, 0); break;
        case 9: step("Input_ResetPort", 0x40c730, (void *)re_Input_ResetPort, (uint32_t)p, 0, 0, 0); break;
        case 10: step("Input_PortLazyInit", 0x40cac0, (void *)re_Input_PortLazyInit, (uint32_t)p, 0, 0, 0); break;
        case 11: step("Input_InitCursorStyle", 0x40d200, (void *)re_Input_InitCursorStyle, (uint32_t)p, 0, 0, 0); break;
        default: {
            /* Input_Update: both ports' raw blocks random, random game mode / netplay flags */
            random_raw(PADRAW(0)); random_raw(PADRAW(1));
            random_port(INPUT_PORT(0), PADRAW(0), 0); random_port(INPUT_PORT(1), PADRAW(1), 1);
            W32(VA_g_gameMode, rnd_n(14));
            W32(VA_g_netMode, 0);             /* (Net_SyncInput with a peer would block) */
            W8(VA_g_p2MergeFlag, rnd_n(2));
            /* DInput_PollKeyboard / DInput_PollMouse consume live (or recorded) device state, so
               they must not run twice: stub them with RET for this step */
            uint8_t save[2][1];
            DWORD old;
            static const uint32_t polls[2] = { 0x433270, 0x4332c0 };
            for (int k = 0; k < 2; k++) {
                VirtualProtect((void *)(uintptr_t)polls[k], 8, PAGE_EXECUTE_READWRITE, &old);
                save[k][0] = *(uint8_t *)(uintptr_t)polls[k];
                *(uint8_t *)(uintptr_t)polls[k] = 0xc3;
            }
            step("Input_Update", 0x40beb0, (void *)re_Input_Update, 0, 0, 0, 0);
            for (int k = 0; k < 2; k++) *(uint8_t *)(uintptr_t)polls[k] = save[k][0];
            break;
        }
        }
    }
    step("Input_ClearTable", 0x40d3c0, (void *)re_Input_ClearTable, 0, 0, 0, 0);
    step("Input_ResetPorts", 0x40c700, (void *)re_Input_ResetPorts, 0, 0, 0, 0);

    /* Input_ReadPort: every device type with random device state */
    for (int i = 0; i < 4000; i++) {
        int player = rnd_n(2);
        PadRaw *raw = PADRAW(player);
        random_raw(raw);
        W32(0x48f8b8 + player * 4, rnd_n(9));
        W16(0x4cee78 + player * 2, rnd());
        W32(VA_g_diMouseHr, rnd_n(4) == 0);
        for (int k = 0; k < 256; k++) g_keyState[k] = (uint8_t)(rnd_n(4) == 0 ? 0x80 : 0);
        for (int k = 0; k < 4; k++) g_mouseButtons[k] = (uint8_t)rnd_n(2);
        W16(0x4cedf8, rnd()); W16(0x4cedfc, rnd());
        for (int k = 0; k < 6; k++) { g_cfgMouse[k % 3] = (uint8_t)rnd_n(4); }
        for (int k = 0; k < 16; k++) g_cfgKeys[k] = (uint8_t)rnd_n(256);
        for (int k = 0; k < 8; k++) { g_cfgSsPad[k] = (uint8_t)rnd_n(9); g_cfgJoyPad[k] = (uint8_t)rnd_n(32); g_cfgJoyStick[k] = (uint8_t)rnd_n(32); }
        for (int k = 3; k < 8; k += 4) { g_cfgSsPad[k] = (uint8_t)rnd_n(6); g_cfgJoyStick[k] = (uint8_t)rnd_n(6); }
        for (int k = 0; k < 6; k++) g_cfgSsMouse[k] = (uint8_t)rnd_n(k % 3 == 2 ? 4 : 9);
        g_joyInfo[2] = rnd_n(2) ? rnd_n(0x10000) : rnd(); g_joyInfo[3] = rnd_n(2) ? rnd_n(0x10000) : rnd();
        g_joyInfo[8] = rnd();
        g_joyCenterX[0] = g_joyCenterX[1] = 0x7fff; g_joyCenterY[0] = g_joyCenterY[1] = 0x7fff;
        W32(VA_g_segaJoyHandle, 0);
        static const int types[] = { 3, 5, 0xb, 4 };
        g_ssPadType = types[rnd_n(4)]; g_ssPadSub = rnd_n(4) == 0 ? 0xe : (int)rnd_n(3);
        g_ssPadX = rnd_n(256); g_ssPadY = rnd_n(256); g_ssPadButtons = rnd();
        W32(VA_g_menuReq9c51, rnd_n(2)); W32(VA_g_menuReq9c42, rnd_n(3) == 0);
        W32(VA_g_netMode, rnd_n(2)); W32(VA_g_netIsClient, rnd_n(2));
        W32(VA_g_gameMode, rnd_n(2) ? 0xc : 7);
        W8(VA_g_gunLockMask, rnd_n(3) == 0 ? rnd_n(4) : 0);
        for (int k = 0; k < 2; k++) { W8(0x4cf1c0 + k * 0x44, 1 << rnd_n(2)); W8(0x4cf1c1 + k * 0x44, rnd_n(3)); W8(0x4cf1c2 + k * 0x44, rnd_n(2)); }
        step("Input_ReadPort", 0x432840, (void *)re_Input_ReadPort, (uint32_t)raw, (uint32_t)player, 0, 0);
    }
    re_log("SELFTEST input cases=%u mismatches=%u", g_cases - c0, g_bad - b0);
}


/* ------------------------------------------------------------------ game modes (the ones with deterministic side effects) */
static void test_modes(void)
{
    uint32_t c0 = g_cases, b0 = g_bad;
    for (int i = 0; i < 1500; i++) {
        /* random pad words and player records */
        for (int k = 0; k < 2; k++) {
            InputPort *p = INPUT_PORT(k);
            p->held = (uint16_t)rnd(); p->edge = (uint16_t)rnd();
            if (rnd_n(3) == 0) p->held |= 0x0700;
            if (rnd_n(3) == 0) p->edge |= 0x0800;
            W8(0x4cf1c0 + k * 0x44, 1 << k); W8(0x4cf1c1 + k * 0x44, rnd_n(10)); W8(0x4cf1c2 + k * 0x44, rnd_n(8));
            W32(0x4cf1d0 + k * 0x44, rnd_n(100000));
        }
        W16(VA_g_gameMode, rnd_n(14));
        W16(0x4cf120, rnd_n(30));
        W32(0x4cf1b0, rnd_n(0x1c0));
        W32(0x4dcdb4, rnd_n(100000));
        W8(0x4dcdb8, rnd_n(4)); W8(0x4dcdaf, rnd_n(256));
        W32(0x489d8c, rnd_n(2));
        static uint32_t statsBuf[8], settingsBuf[4];
        for (int k = 0; k < 8; k++) statsBuf[k] = rnd_n(1000);
        W32(0x786a98, (uint32_t)(uintptr_t)statsBuf);
        static uint8_t settingsB[16];
        for (int k = 0; k < 16; k++) settingsB[k] = (uint8_t)rnd_n(3);
        (void)settingsBuf;
        W32(0x786aa0, (uint32_t)(uintptr_t)settingsB);
        switch (rnd_n(9)) {
        case 0: step("Port_SoftResetCombo", 0x436e50, (void *)re_Port_SoftResetCombo, (uint32_t)(uintptr_t)INPUT_PORT(rnd_n(2)), 0, 0, 1); break;
        case 1: step("Mode_SoftReset", 0x436ec0, (void *)re_Mode_SoftReset, 0, 0, 0, 0); break;
        case 2: step("Arc_Exit", 0x424e20, (void *)re_Arc_Exit, 0, 0, 0, 0); break;
        case 3: step("Arc_PlayerTick", 0x424bc0, (void *)re_Arc_PlayerTick, 0, 0, 0, 0); break;
        case 4: step("Arc_ResultsInit", 0x425000, (void *)re_Arc_ResultsInit, 0, 0, 0, 0); break;
        case 5: step("Arc_Results", 0x425100, (void *)re_Arc_Results, 0, 0, 0, 0); break;
        case 6: step("Title_State0", 0x410e50, (void *)re_Title_State0, 0, 0, 0, 0); break;
        case 7: step("Demo_State2", 0x409650, (void *)re_Demo_State2, 0, 0, 0, 0); break;
        default: step("Arc_CourseIntroWait", 0x426e10, (void *)re_Arc_CourseIntroWait, 0, 0, 0, 0); break;
        }
    }
    re_log("SELFTEST modes cases=%u mismatches=%u", g_cases - c0, g_bad - b0);
}

void sys_selftest_run(void)
{
    static int done;
    if (done) return;
    done = 1;
    if (GetPrivateProfileIntA("vc2re", "SYSTEST", 0, ".\\vc2re.ini") == 0) return;
    g_verbose = 0;
    snapS = VirtualAlloc(NULL, IMG_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    snapA = VirtualAlloc(NULL, IMG_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    uint8_t *keep = VirtualAlloc(NULL, IMG_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    memcpy(keep, IMG, IMG_SIZE);
    re_log("SELFTEST begin");
    test_tasks();
    test_assets();
    test_input();
    test_modes();
    memcpy(IMG, keep, IMG_SIZE);
    re_log("SELFTEST done: %u cases, %u mismatching", g_cases, g_bad);
}
