/* Lane MISC batch misc-b5 (coverage-driven):
 *  - the sprite-cell cache (0x4298b0-0x429e60): 4 layers x 128 sprite entries (0x4d90a0, 20 bytes each) plus a 4 x 64 x 64 byte
 *    grid of slot ids (0x4d50a0); the cursor x/y/layer live in three shorts at 0x4db8a4/a2/a0; Sprite_FlushBuckets draws them;
 *  - a small digit printer on top of it (0x429c30) and a 2-D point classifier (0x429e60);
 *  - the "pushed" actor state helpers of the actor sub-struct at obj+0x730 (0x428650-0x429080).
 * See docs/harness.md section 2.  Float expressions keep the original x87 order (fild / fmul / fstp float). */
#include "sys.h"
#include "act.h"

#define F8(p, o)   (*(uint8_t *)((uint8_t *)(p) + (o)))
#define FS8(p, o)  (*(int8_t *)((uint8_t *)(p) + (o)))
#define F16(p, o)  (*(uint16_t *)((uint8_t *)(p) + (o)))
#define FS16(p, o) (*(int16_t *)((uint8_t *)(p) + (o)))
#define F32(p, o)  (*(uint32_t *)((uint8_t *)(p) + (o)))
#define FF(p, o)   (*(float *)((uint8_t *)(p) + (o)))

/* sprite cache state */
#define SC_X     MEM(int16_t, 0x4db8a4)      /* cursor x (cell column, also the pixel x origin / 8) */
#define SC_Y     MEM(int16_t, 0x4db8a2)
#define SC_LAYER MEM(int16_t, 0x4db8a0)
#define SC_GRID(layer, y, x) MEM(uint8_t, 0x4d50a0 + ((((uint32_t)(int32_t)(layer) << 6) + (uint32_t)(int32_t)(y)) << 6) + (int32_t)(x))
#define SC_ENT(layer, slot)  ((uint8_t *)(uintptr_t)(0x4d90a0 + ((((uint32_t)(int32_t)(layer) << 7) + (uint32_t)(slot)) << 2) * 5))

/* 0x4298b0 SprCache_ClearAll: zero the whole slot-id grid (4 x 0x1000 bytes), then the first dword (sprite def pointer) of every
 * entry in the 4 x 128 entry table. */
void __cdecl re_SprCache_ClearAll(void)
{
    SYS_COV();
    for (uint32_t i = 0; i < 0x4000 / 4; i++) MEM(uint32_t, 0x4d50a0 + i * 4) = 0;
    for (uint32_t i = 0; i < 4 * 0x80; i++) MEM(uint32_t, 0x4d90a0 + i * 0x14) = 0;
}

/* 0x429b20 SprCache_ClearAll2: the same clear, entries first (a second copy of the function in the exe). */
void __cdecl re_SprCache_ClearAll2(void)
{
    SYS_COV();
    for (uint32_t i = 0; i < 4 * 0x80; i++) MEM(uint32_t, 0x4d90a0 + i * 0x14) = 0;
    for (uint32_t i = 0; i < 0x4000 / 4; i++) MEM(uint32_t, 0x4d50a0 + i * 4) = 0;
}

/* 0x429b70 SprCache_ClearLayer(layer): the same for one layer (the argument is masked to 16 bits, no range check). */
void __cdecl re_SprCache_ClearLayer(uint32_t layer)
{
    SYS_COV();
    layer &= 0xffff;
    for (uint32_t i = 0; i < 0x80; i++) MEM(uint32_t, 0x4d90a0 + layer * 0xa00 + i * 0x14) = 0;
    for (uint32_t i = 0; i < 0x1000 / 4; i++) MEM(uint32_t, 0x4d50a0 + layer * 0x1000 + i * 4) = 0;
}

/* 0x429900 SprCache_SetCursor(x, y, layer): the three shorts at 0x4db8a4 / 0x4db8a2 / 0x4db8a0 (args are shorts). */
void __cdecl re_SprCache_SetCursor(int16_t x, int16_t y, int16_t layer)
{
    SYS_COV();
    SC_X = x;
    SC_Y = y;
    SC_LAYER = layer;
}

/* 0x429930 SprCache_Add(def): put a sprite definition into the first free entry (slot 1..127) of the cursor layer and
 * compute its screen rectangle from def (shorts +4/+6/+8/+10) and the cursor:
 *   x0 = (def.x + cx*8) * K (K = float at 0x44d838), y0 = (def.y + cy*8) * 2, x1 = def.w + x0, y1 = def.h + y0.
 * Returns the slot, or 0 when the layer is full. */
uint32_t __cdecl re_SprCache_Add(uint8_t *def)
{
    SYS_COV();
    int32_t layer = SC_LAYER;
    uint32_t slot = 1;
    for (uint8_t *e = SC_ENT(layer, 1); F32(e, 0) != 0; e += 0x14) {
        if (++slot >= 0x80) break;
    }
    if (slot >= 0x80) return 0;
    uint8_t *e = SC_ENT(layer, slot);
    F32(e, 0) = (uint32_t)(uintptr_t)def;
    int32_t a = FS16(def, 4) + (int32_t)SC_X * 8;
    FF(e, 4) = (float)((long double)a * MEM(float, 0x44d838));
    int32_t b = (FS16(def, 6) + (int32_t)SC_Y * 8) * 2;
    FF(e, 8) = (float)b;
    FF(e, 0xc) = (float)((long double)FS16(def, 8) + FF(e, 4));
    FF(e, 0x10) = (float)((long double)FS16(def, 0xa) + FF(e, 8));
    return slot;
}

/* 0x429a00 SprCache_Remove(slot, layer): clear the definition pointer of that entry. */
void __cdecl re_SprCache_Remove(uint32_t slot, int16_t layer)
{
    SYS_COV();
    F32(SC_ENT(layer, slot & 0xff), 0) = 0;
}

/* 0x429a20 SprCache_Show(table, idx): at the cursor cell, drop the sprite already shown there (if any), then add table[idx] and
 * remember its slot in the cell. */
void __cdecl re_SprCache_Show(uint32_t *table, int32_t idx)
{
    SYS_COV();
    uint8_t slot = SC_GRID(SC_LAYER, SC_Y, SC_X);
    if (slot) {
        CALL(void, __cdecl, 0x429a00, (uint32_t, int16_t))(slot, SC_LAYER);
        SC_GRID(SC_LAYER, SC_Y, SC_X) = 0;
    }
    uint32_t r = CALL(uint32_t, __cdecl, 0x429930, (uint32_t))(table[idx]);
    SC_GRID(SC_LAYER, SC_Y, SC_X) = (uint8_t)r;
}

/* 0x429ac0 SprCache_ClearCell: drop the sprite shown at the cursor cell. */
void __cdecl re_SprCache_ClearCell(void)
{
    SYS_COV();
    uint8_t slot = SC_GRID(SC_LAYER, SC_Y, SC_X);
    if (slot) {
        CALL(void, __cdecl, 0x429a00, (uint32_t, int16_t))(slot, SC_LAYER);
        SC_GRID(SC_LAYER, SC_Y, SC_X) = 0;
    }
}

#ifdef VC2_PORT
/* port (web "Modern" HUD): tag the classic HUD sprites of the cache's layer 1 so the presentation can hide them and draw its own
 * (render.h r_quad_tag; the tags only travel with the drawn quads, the game never sees them).  Families by definition pointer, found
 * with VC2_HUD_PROBE over the arcade recordings: revolver drum 0x456c00..0x456e9f, life heart 0x456ea0.., RELOAD 0x457280..0x4572bf,
 * CREDIT(S) 0x457400/0x457410 + its digit (0x457590.. at the bottom), PRESS START 0x457690, hit-score popup digits (0x457590.. at the
 * top), the continue screen's SCORE label 0x457430 (tag 14, only noted) and, in layer 2, the JUSTICE SHOT text 0x4573b0.  Also sets the probe context (VC2_HUD_PROBE logs). */
static void hud_tag_entry(uint8_t *e, uint8_t *def, int layer, int slot)
{
    extern int r_quad_tag, r_probe_ctx; extern uint32_t r_probe_def;
    uint32_t d = (uint32_t)(uintptr_t)def;
    float y0 = FF(e, 8);
    int t = 0;
    r_probe_ctx = 0x10000 | layer << 8 | slot; r_probe_def = d;
    if (layer == 1) {
        if (d >= 0x456c00 && d < 0x456ea0) t = 7;
        else if (d >= 0x456ea0 && d < 0x456ec0) t = 8;
        else if (d >= 0x457280 && d < 0x4572c0) t = 9;
        else if (d == 0x457400 || d == 0x457410 || (d >= 0x457590 && d < 0x457690 && y0 >= 400.0f)) t = 10;
        else if (d == 0x457690) t = 11;
        else if (d >= 0x457590 && d < 0x457690 && y0 < 100.0f) t = 12;
        else if (d == 0x457430) t = 14;   /* continue screen's SCORE label: noted, not hidden */
    } else if (layer == 2 && d == 0x4573b0) t = 13;
    r_quad_tag = t;
}
#endif

/* 0x429bc0 Sprite_FlushBuckets: draw every cached sprite, layer 3 down to 0, entry 0..127; each entry's definition chain
 * (next pointer at +0xc) is drawn with Gfx_DrawSprite(rect = entry+4, attr = def->[0], w = layer width at 0x4888a0 + 4*layer). */
void __cdecl re_Sprite_FlushBuckets(void)
{
    SYS_COV();
    uint32_t base = 0x4daea0;
    uint32_t wptr = 0x4888ac;
    do {
        uint8_t *e = (uint8_t *)(uintptr_t)base;
        int n = 0x80;
        do {
            uint8_t *def = (uint8_t *)(uintptr_t)F32(e, 0);
            if (def) {
#ifdef VC2_PORT
                hud_tag_entry(e, def, (int)((base - 0x4d90a0) / 0xa00), 0x80 - n);
#endif
                do {
                    CALL(void, __cdecl, 0x4459d0, (void *, void *, int32_t))(e + 4, (void *)(uintptr_t)F32(def, 0),
                                                                              MEM(int32_t, wptr));
                    def = (uint8_t *)(uintptr_t)F32(def, 0xc);
                } while (def);
            }
            e += 0x14;
        } while (--n);
#ifdef VC2_PORT
        { extern int r_quad_tag, r_probe_ctx; r_quad_tag = 0; r_probe_ctx = 0; }
#endif
        wptr -= 4;
        base -= 0xa00;
    } while (base >= 0x4d90a0);
}

/* 0x429c30 SprCache_PrintNumber(table, number, fmt): draw `number` (packed BCD from Num_ToBcd, 0x404f50) one sprite per digit at
 * the cursor, advancing the cursor x by a step after each; the sprite shown for a digit d is table[d].  fmt is a 3-char string:
 *   fmt[0] - '0' = field width (> 8 = nothing drawn), fmt[1] - '0' = x step (16-bit, may be negative),
 *   fmt[2] == ':' pads with '0', anything else pads with ':' (= advance without drawing).
 * The last `width` digits are right-aligned with `pad` in front (always, whatever the step's sign; see the wasm-exact note in the
 * portable C).  Zero prints `width-1` pad characters and a '0'.  The cursor x is restored afterwards.
 * Kept as a verbatim copy of the original code (naked asm): the digit buffer / locals it leaves below esp are read as
 * uninitialised stack by a later draw call, and a C frame changed the draw stream (misc-b5, arcade-stage1 tick 1301).
 * The only edits: direct calls go through a register (ecx, or eax for the 0x429a20 call) and jumps use local labels. */
#if defined(VC2_WASM) || defined(VC2_PORTC)
void __cdecl re_SprCache_PrintNumber(uint32_t table, uint32_t number, const char *fmt)
{
    char buf[16];
    uint32_t n = 0, bcd, w;
    int16_t step;
    char pad;
    uint16_t savedX;
    const char *s;
    if (fmt == 0) return;
    w = (uint8_t)(fmt[0] - '0');
    if (w > 8) return;
    step = (int16_t)(uint16_t)((uint8_t)fmt[1] - 0x30);
    pad = ((uint8_t)fmt[2] == ':') ? '0' : ':';
    if (number == 0) {
        int32_t cnt = (int32_t)w - 1;
        uint8_t i = 0;
        if (cnt > 0)
            do { buf[i++] = pad; } while ((int32_t)i < cnt);
        buf[i] = '0';
        buf[i + 1] = 0;
    } else {
        bcd = CALL(uint32_t, __cdecl, 0x404f50, (uint32_t))(number);
        /* wasm-exact: the original tests [esp+0x13] right after `call Num_ToBcd` and BEFORE `add esp,4`, i.e. the pad byte
         * (nonzero: ':' or '0'), not the step's high byte; so it ALWAYS takes the right-align branch (the leading-zero strip
         * loop at 0x429cd1 is dead code) and the pad cells at the front advance the cursor even for a positive step. */
        {
            int32_t lim = 8 - (int32_t)w;
            uint8_t flag = 0, i;
            for (i = 0; i < 8; i++) {
                uint32_t top = bcd & 0xf0000000u;
                if ((int32_t)i < lim) {
                    if (top) flag = 1;
                } else if (top == 0 && !flag) {
                    buf[n++] = pad;
                } else {
                    flag = 1;
                    buf[n++] = (char)((top >> 28) + '0');
                }
                bcd <<= 4;
            }
        }
        buf[n] = 0;
    }
    savedX = MEM(uint16_t, 0x4db8a4);
    for (s = buf; *s; s++) {
        if (*s != ':') CALL(void, __cdecl, 0x429a20, (uint32_t, uint32_t))(table, (uint32_t)(uint8_t)*s - 0x30);
        MEM(uint16_t, 0x4db8a4) = (uint16_t)(MEM(uint16_t, 0x4db8a4) + (uint16_t)step);
    }
    MEM(uint16_t, 0x4db8a4) = savedX;
}
#else
__attribute__((naked)) void re_SprCache_PrintNumber(void)
{
    __asm__ volatile(
    ".intel_syntax noprefix\n"
    "mov eax,DWORD PTR [esp+0xc]\n"
    "sub esp,0x1c\n"
    "xor ecx,ecx\n"
    "mov BYTE PTR [esp+0x4],cl\n"
    "push ebx\n"
    "push esi\n"
    "cmp eax,ecx\n"
    "push edi\n"
    "je .Lpn_429ddf\n"
    "mov dl,BYTE PTR [eax]\n"
    "sub dl,0x30\n"
    "mov BYTE PTR [esp+0x14],dl\n"
    "cmp dl,0x8\n"
    "ja .Lpn_429ddf\n"
    "mov dl,BYTE PTR [eax+0x1]\n"
    "mov al,BYTE PTR [eax+0x2]\n"
    "and edx,0xffff00ff\n"
    "sub al,0x3a\n"
    "sub dx,0x30\n"
    "cmp al,0x1\n"
    "sbb al,al\n"
    "mov WORD PTR [esp+0x12],dx\n"
    "and al,0xf6\n"
    "add al,0x3a\n"
    "mov BYTE PTR [esp+0xf],al\n"
    "mov eax,DWORD PTR [esp+0x30]\n"
    "cmp eax,ecx\n"
    "jne .Lpn_429cb9\n"
    "xor ebx,ebx\n"
    "mov bl,BYTE PTR [esp+0x14]\n"
    "dec ebx\n"
    "test ebx,ebx\n"
    "jle .Lpn_429ca6\n"
    ".Lpn_429c90:\n"
    "xor eax,eax\n"
    "mov dl,BYTE PTR [esp+0xf]\n"
    "mov al,cl\n"
    "inc cl\n"
    "mov BYTE PTR [esp+eax*1+0x18],dl\n"
    "xor eax,eax\n"
    "mov al,cl\n"
    "cmp eax,ebx\n"
    "jl .Lpn_429c90\n"
    ".Lpn_429ca6:\n"
    "xor eax,eax\n"
    "mov al,cl\n"
    "mov BYTE PTR [esp+eax*1+0x18],0x30\n"
    "mov BYTE PTR [esp+eax*1+0x19],0x0\n"
    "jmp .Lpn_429d98\n"
    ".Lpn_429cb9:\n"
    "push eax\n"
    "mov ecx,0x404f50\n"
    "call ecx\n"
    "mov cl,BYTE PTR [esp+0x13]\n"
    "add esp,0x4\n"
    "test cl,cl\n"
    "jne .Lpn_429d03\n"
    "mov BYTE PTR [esp+0x14],0x8\n"
    "xor bl,bl\n"
    ".Lpn_429cd1:\n"
    "mov ecx,eax\n"
    "and ecx,0xf0000000\n"
    "jne .Lpn_429cdf\n"
    "test bl,bl\n"
    "je .Lpn_429cef\n"
    ".Lpn_429cdf:\n"
    "shr ecx,0x1c\n"
    "xor edx,edx\n"
    "add cl,0x30\n"
    "mov dl,bl\n"
    "inc bl\n"
    "mov BYTE PTR [esp+edx*1+0x18],cl\n"
    ".Lpn_429cef:\n"
    "shl eax,0x4\n"
    "mov cl,BYTE PTR [esp+0x14]\n"
    "dec cl\n"
    "mov BYTE PTR [esp+0x14],cl\n"
    "jne .Lpn_429cd1\n"
    "jmp .Lpn_429d8f\n"
    ".Lpn_429d03:\n"
    "xor ebx,ebx\n"
    "mov esi,0x8\n"
    "xor ecx,ecx\n"
    "mov BYTE PTR [esp+0x11],bl\n"
    "mov cl,BYTE PTR [esp+0x14]\n"
    "sub esi,ecx\n"
    ".Lpn_429d16:\n"
    "mov ecx,eax\n"
    "mov dl,BYTE PTR [esp+0x11]\n"
    "mov DWORD PTR [esp+0x14],0x0\n"
    "and ecx,0xf0000000\n"
    "mov BYTE PTR [esp+0x14],dl\n"
    "cmp DWORD PTR [esp+0x14],esi\n"
    "jl .Lpn_429d74\n"
    "test ecx,ecx\n"
    "jne .Lpn_429d50\n"
    "mov dl,BYTE PTR [esp+0x10]\n"
    "test dl,dl\n"
    "jne .Lpn_429d50\n"
    "xor ecx,ecx\n"
    "mov dl,BYTE PTR [esp+0xf]\n"
    "mov cl,bl\n"
    "inc bl\n"
    "mov BYTE PTR [esp+ecx*1+0x18],dl\n"
    "jmp .Lpn_429d7d\n"
    ".Lpn_429d50:\n"
    "mov BYTE PTR [esp+0x10],0x1\n"
    "mov DWORD PTR [esp+0x14],0x0\n"
    "shr ecx,0x1c\n"
    "mov BYTE PTR [esp+0x14],bl\n"
    "add cl,0x30\n"
    "mov edx,DWORD PTR [esp+0x14]\n"
    "inc bl\n"
    "nop\n"
    "mov BYTE PTR [esp+edx*1+0x18],cl\n"
    "jmp .Lpn_429d7d\n"
    ".Lpn_429d74:\n"
    "test ecx,ecx\n"
    "je .Lpn_429d7d\n"
    "mov BYTE PTR [esp+0x10],0x1\n"
    ".Lpn_429d7d:\n"
    "shl eax,0x4\n"
    "mov cl,BYTE PTR [esp+0x11]\n"
    "inc cl\n"
    "mov BYTE PTR [esp+0x11],cl\n"
    "cmp cl,0x8\n"
    "jb .Lpn_429d16\n"
    ".Lpn_429d8f:\n"
    "xor eax,eax\n"
    "mov al,bl\n"
    "mov BYTE PTR [esp+eax*1+0x18],0x0\n"
    ".Lpn_429d98:\n"
    "mov bx,WORD PTR ds:0x4db8a4\n"
    "lea edi,[esp+0x18]\n"
    "mov al,BYTE PTR [esp+0x18]\n"
    "test al,al\n"
    "je .Lpn_429dd8\n"
    "mov esi,DWORD PTR [esp+0x2c]\n"
    ".Lpn_429daf:\n"
    "mov al,BYTE PTR [edi]\n"
    "cmp al,0x3a\n"
    "je .Lpn_429dc6\n"
    "xor ecx,ecx\n"
    "mov cl,al\n"
    "sub ecx,0x30\n"
    "push ecx\n"
    "push esi\n"
    "mov eax,0x429a20\n"
    "call eax\n"
    "add esp,0x8\n"
    ".Lpn_429dc6:\n"
    "mov dx,WORD PTR [esp+0x12]\n"
    "inc edi\n"
    "add WORD PTR ds:0x4db8a4,dx\n"
    "cmp BYTE PTR [edi],0x0\n"
    "jne .Lpn_429daf\n"
    ".Lpn_429dd8:\n"
    "mov WORD PTR ds:0x4db8a4,bx\n"
    ".Lpn_429ddf:\n"
    "pop edi\n"
    "pop esi\n"
    "pop ebx\n"
    "add esp,0x1c\n"
    "ret\n"
    ".att_syntax\n");
}
#endif

/* 0x429e60 Pt_LineSide(p, q, r, s): classify the point (r, s) against the line through p = {x, y} and q = {x, y} (int pairs).
 * Vertical line (same x): 1 + (r >= p.x); horizontal (same y): 8 if s < p.y else 4; otherwise slope = (p.y-q.y)/(p.x-q.x) (float),
 * yy = trunc(slope * (r - p.x)) + p.y, and the result is 10/5 (slope > 0) or 9/6 (slope <= 0, including -0.0) for
 * s <= float(yy) / s > float(yy). */
uint8_t __cdecl re_Pt_LineSide(int32_t *p, int32_t *q, int32_t r, int32_t s)
{
    SYS_COV();
    int32_t px = p[0], qx = q[0];
    if (qx == px) return (uint8_t)((r >= px) + 1);
    int32_t qy = q[1], py = p[1];
    if (qy == py) return (s < py) ? 8 : 4;
    int32_t dy = py - qy, dx = px - qx;
    float slope = (float)((long double)dy / (long double)dx);
    int32_t t = r - px;
    int32_t yy = CALL(int32_t, __cdecl, 0x40e9a0, (float, float))(slope, (float)t) + py;
    volatile float yyf = (float)yy;
    int le = ((long double)s <= (long double)yyf);
    uint32_t sbits;
    __builtin_memcpy(&sbits, &slope, 4);
    if ((int32_t)sbits <= 0) return le ? 9 : 6;
    return le ? 0xa : 5;
}

/* ---------------------------------------------------------------------------------------------------
 * "Pushed" actor helpers.  A = actor (flags d788, heading w27a, x/z floats 0x8c/0x94), S = A + 0x730 = its move-script state:
 * w4e step counter, f50 speed, d58 flags, b41/b44..b49 phase bytes, p28 -> script (8-byte records: i8 kind, ?, float). */

/* 0x428650 Move_NextStep(S): advance S->p28 to the next script record (restarting at 0x46da50, or 0x46dc08 when flags & 0x120,
 * when the record kind is 0xff), load d54 from the table at 0x4867c0 and the speed f50 from the record, reset w4e to -1. */
void __cdecl re_Move_NextStep(uint8_t *S)
{
    SYS_COV();
    uint8_t *rec = (uint8_t *)(uintptr_t)F32(S, 0x28);
    if (*(int8_t *)rec == (int8_t)0xff) {
        rec = (uint8_t *)(uintptr_t)0x46da50;
        if (F32(S, 0x58) & 0x120) rec = (uint8_t *)(uintptr_t)0x46dc08;
        F32(S, 0x28) = (uint32_t)(uintptr_t)rec;
    }
    F32(S, 0x28) += 8;
    F32(S, 0x54) = MEM(uint32_t, 0x4867c0 + (int32_t)*(int8_t *)rec * 4);
    uint32_t sp = F32(rec, 4);
    F16(S, 0x4e) = 0xffff;
    F32(S, 0x50) = sp;
}

/* 0x4286a0 Move_ApplyHeading(A): unless flags & 0x120, move x by -sin(heading)*speed and z by -cos(heading)*speed. */
void __cdecl re_Move_ApplyHeading(uint8_t *A)
{
    SYS_COV();
    uint8_t *S = A + 0x730;
    if (!(F32(A, 0x788) & 0x120)) {
        float sinv = (float)(Math_SinLut((int16_t)F16(A, 0x27a)) * FF(S, 0x50));
        long double cosv = Math_CosLut((int16_t)F16(A, 0x27a)) * FF(S, 0x50);
        float nx = (float)((long double)FF(A, 0x8c) - sinv);
        float nz = (float)((long double)FF(A, 0x94) - cosv);
        FF(A, 0x8c) = nx;
        FF(A, 0x94) = nz;
    }
}

/* 0x428870 Move_CheckSpeedStop(A): when the 16-bit limit at +0x77e >= speed, mark b41 = 0xff and take the next script step. */
void __cdecl re_Move_CheckSpeedStop(uint8_t *A)
{
    SYS_COV();
    uint8_t *S = A + 0x730;
    int32_t lim = FS16(A, 0x77e);
    if ((long double)lim >= (long double)FF(S, 0x50)) {
        F8(S, 0x41) = 0xff;
        CALL(void, __cdecl, 0x428650, (uint8_t *))(S);
    }
}

/* 0x4288b0 Move_StartStep(A): at step 0 (and neither flag set) copy x, z and heading from the 12-byte table at 0x4867a0 indexed by
 * trunc(speed); otherwise (flags & 0x120 or step >= 0x1e) take the next script step.  Then clear the six 16-bit offsets at
 * 0x2c0/2cc/2d2 (if b46 == 0) and 0x2d8/2e4/2ea (if b47 == 0). */
void __cdecl re_Move_StartStep(uint8_t *A)
{
    SYS_COV();
    uint8_t *S = A + 0x730;
    int doNext = 1;
    if (!(F32(A, 0x788) & 0x120) && FS16(S, 0x4e) < 0x1e) {
        doNext = 0;
        if (FS16(S, 0x4e) == 0) {
            int32_t i = (int32_t)(int64_t)FF(S, 0x50);
            F32(A, 0x8c) = MEM(uint32_t, 0x4867a0 + i * 12);
            i = (int32_t)(int64_t)FF(S, 0x50);
            F32(A, 0x94) = MEM(uint32_t, 0x4867a4 + i * 12);
            i = (int32_t)(int64_t)FF(S, 0x50);
            F16(A, 0x27a) = MEM(uint16_t, 0x4867a8 + i * 12);
        }
    }
    if (doNext) CALL(void, __cdecl, 0x428650, (uint8_t *))(S);
    if (F8(S, 0x46) == 0) {
        F16(A, 0x2c0) = 0;
        F16(A, 0x2cc) = 0;
        F16(A, 0x2d2) = 0;
    }
    if (F8(S, 0x47) == 0) {
        F16(A, 0x2d8) = 0;
        F16(A, 0x2e4) = 0;
        F16(A, 0x2ea) = 0;
    }
}

/* 0x428a40 Move_Tick(A): step >= 0x1e -> next script step, else apply the heading movement. */
void __cdecl re_Move_Tick(uint8_t *A)
{
    SYS_COV();
    uint8_t *S = A + 0x730;
    if (FS16(S, 0x4e) >= 0x1e) {
        CALL(void, __cdecl, 0x428650, (uint8_t *))(S);
        return;
    }
    CALL(void, __cdecl, 0x4286a0, (uint8_t *))(A);
}

/* 0x428bf0 Move_BeginFade(A): clear b776/b777, b41 = 0xff; n = 0x20 - step.  n == 0: play a sound and clear bit 1 of b4b.
 * n > 0: each of the six 16-bit offsets decays: v -= v / n (truncating). */
void __cdecl re_Move_BeginFade(uint8_t *A)
{
    SYS_COV();
    uint8_t *S = A + 0x730;
    F8(A, 0x776) = 0;
    F8(A, 0x777) = 0;
    F8(S, 0x41) = 0xff;
    int32_t n = 0x20 - FS16(S, 0x4e);
    if (n == 0) {
        CALL(void, __cdecl, 0x431ee0, (uint32_t))(0xa01909ffu);
        F8(S, 0x4b) &= 0xfd;
    }
    if (n > 0) {
        static const uint16_t offs[6] = { 0x2c0, 0x2cc, 0x2d2, 0x2d8, 0x2e4, 0x2ea };
        for (int i = 0; i < 6; i++) {
            int16_t v = FS16(A, offs[i]);
            F16(A, offs[i]) = (uint16_t)(v - (int16_t)((int32_t)v / n));
        }
    }
}

/* 0x428f60 Move_SlotPhase(A, k): per-slot (k = 0/1) phase machine on the bytes S[k + 0x42..0x48]; case b48 == 1 starts it
 * (global mask 0x48ab7c = 1 << k), case 2 calls 0x428ec0 when b42 == 2; cases 2/3 end with b48 = 0 if b46 == 0. */
void __cdecl re_Move_SlotPhase(uint8_t *A, int8_t k)
{
    SYS_COV();
    uint8_t *e = A + (int32_t)k + 0x730;
    switch ((int8_t)F8(e, 0x48)) {
    case 1:
        M8(0x48ab7c) = (uint8_t)(1 << (k & 31));
        F8(e, 0x46) = 2;
        F8(e, 0x44) = 0;
        F8(e, 0x42) = 0;
        F8(e, 0x48) = 2;
        return;
    case 2:
        if (F8(e, 0x42) == 2) CALL(void, __cdecl, 0x428ec0, (uint8_t *, int32_t))(A, k);
        /* fall through */
    case 3:
        if (F8(e, 0x46) == 0) F8(e, 0x48) = 0;
        return;
    default:
        return;
    }
}

/* 0x428fd0 Move_Phase(A): when b776 == 0 set b46 = 1, b44 = 0 (and b41 0xff -> 0x20); a positive countdown b41 ticks down,
 * otherwise start phase 2 (b47 = 1, b45 = 0) if it has not started. */
void __cdecl re_Move_Phase(uint8_t *A)
{
    SYS_COV();
    uint8_t *S = A + 0x730;
    if (F8(A, 0x776) == 0) {
        F8(S, 0x46) = 1;
        F8(S, 0x44) = 0;
        if (F8(S, 0x41) == 0xff) F8(S, 0x41) = 0x20;
    }
    if ((int8_t)F8(S, 0x41) > 0) {
        F8(S, 0x41)--;
        return;
    }
    if (F8(S, 0x47) == 0) {
        F8(S, 0x47) = 1;
        F8(S, 0x45) = 0;
    }
}

/* 0x429080 Anim_StepB(A): state byte b8 >= 0xa: count b9 up; states 0xb/0xd reset b9 and advance b8; state 0xc adds 0x6c to the
 * short at +0x27e and falls back to 0xa once b9 > 0x7d; state 0xe subtracts 0xb4 and falls back to 0 once b9 > 0x4b. */
void __cdecl re_Anim_StepB(uint8_t *A)
{
    SYS_COV();
    uint8_t st = F8(A, 8);
    if (st >= 0xa) {
        uint8_t c = F8(A, 9) + 1;
        F8(A, 9) = c;
        if (st == 0xb || st == 0xd) {
            F8(A, 9) = 0;
            st++;
            F8(A, 8) = st;
        }
        if (F8(A, 8) == 0xc) {
            F16(A, 0x27e) += 0x6c;
            if (F8(A, 9) > 0x7d) F8(A, 8) = 0xa;
        }
        if (F8(A, 8) == 0xe) {
            F16(A, 0x27e) -= 0xb4;
            if (F8(A, 9) > 0x4b) F8(A, 8) = 0;
        }
    }
}
