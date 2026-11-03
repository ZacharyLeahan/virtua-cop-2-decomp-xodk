/* Hook table: every replacement listed in src/game/hooks.inc, enabled per entry by the HOOKS config.
 *
 *   VC2RE_HOOKS=none                 100% original code (default)
 *   VC2RE_HOOKS=all                  every non-test replacement
 *   VC2RE_HOOKS=all,-Game_Frame      all but one
 *   VC2RE_HOOKS=Math_SinLut,Scene_Relocate   a chosen subset
 *   VC2RE_HOOKS=all,Mot_SelectTable_BROKEN   test-only entries must be named explicitly; the last
 *                                    enabled entry for an address wins
 * Enabling writes JMP rel32 over the first 5 bytes of the original function, so every caller
 * (direct calls, function-pointer tables, our own C calling the original address) reaches the
 * replacement.
 */
#include "vc2re.h"
#include <string.h>

#define HOOK_TEST 1

typedef struct { uint32_t va; void *fn; const char *name; unsigned flags; } ReHook;

#define HOOK(va, name, flags) extern void re_##name(void);
#include "../game/hooks.inc"
#undef HOOK

static const ReHook g_hooks[] = {
#define HOOK(va, name, flags) { va, (void *)re_##name, #name, flags },
#include "../game/hooks.inc"
#undef HOOK
};
#define NHOOKS (int)(sizeof g_hooks / sizeof g_hooks[0])

void re_hooks_install(void)
{
    int on[NHOOKS] = { 0 };
    static char cfg[sizeof g_re.hooks];
    char *tok;
    strncpy(cfg, g_re.hooks, sizeof cfg - 1);
    cfg[sizeof cfg - 1] = 0;
    for (tok = strtok(cfg, ", ;"); tok; tok = strtok(NULL, ", ;")) {
        int neg = *tok == '-';
        if (*tok == '-' || *tok == '+') tok++;
        if (!_stricmp(tok, "none")) { memset(on, 0, sizeof on); continue; }
        int found = 0;
        for (int i = 0; i < NHOOKS; i++) {
            int match = !_stricmp(tok, "all") ? !(g_hooks[i].flags & HOOK_TEST) : !_stricmp(tok, g_hooks[i].name);
            if (!match) continue;
            found = 1;
            if (neg) { on[i] = 0; continue; }
            for (int j = 0; j < NHOOKS; j++)  /* one replacement per address: last one wins */
                if (j != i && g_hooks[j].va == g_hooks[i].va) on[j] = 0;
            on[i] = 1;
        }
        if (!found) re_fatal("HOOKS: unknown replacement '%s'", tok);
    }
    int n = 0;
    for (int i = 0; i < NHOOKS; i++) {
        if (!on[i]) continue;
        if (!re_write_jmp(g_hooks[i].va, g_hooks[i].fn, NULL)) re_fatal("patch failed at %08x", g_hooks[i].va);
        re_log("hook %08x -> %s", g_hooks[i].va, g_hooks[i].name);
        n++;
    }
    re_log("%d of %d replacements enabled", n, NHOOKS);
}
