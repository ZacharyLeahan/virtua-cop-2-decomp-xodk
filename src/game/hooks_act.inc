/* Lane ACT: actor/task callbacks (enemy, object and effect behaviour). Same HOOK() format; keep sorted by address. */
/* tbl_ActorCallbacks_46d858 (stage-object init callbacks), act_obj.c */
HOOK(0x0041b450, Obj_DrawOnly, 0)                   /* act_obj.c */
HOOK(0x0041e950, Obj_Init41e950, 0)                 /* act_obj.c (naked entry: stale local) */
HOOK(0x0041ed70, Obj_Init41ed70, 0)                 /* act_obj.c (naked entry: stale local) */
HOOK(0x00430770, Obj_Init430770, 0)                 /* act_obj.c */
HOOK(0x00430c30, Obj_Init430c30, 0)                 /* act_obj.c */
HOOK(0x004310e0, Obj_InitBodyByVariant, 0)          /* act_obj.c */
// ---- UNVERIFIED (act-b1): written and compiled, but no arcade-stage1/2/3 replay executes them (ACT_COVERAGE build).
// Enable one only after a recording reaches it (stage 1 / stage 7 objects of table 46d858 / 475d70).
// HOOK(0x00411520, Obj_Init411520, 0)                 /* act_obj.c */
// HOOK(0x0041f090, Obj_Init41f090, 0)                 /* act_obj.c */
// HOOK(0x0041f1e0, Obj_Init41f1e0, 0)                 /* act_obj.c */
// HOOK(0x0041f760, Obj_Init41f760, 0)                 /* act_obj.c */
// HOOK(0x0041f9c0, Obj_Init41f9c0, 0)                 /* act_obj.c */
// HOOK(0x00421f70, Obj_Init421f70, 0)                 /* act_obj.c */
// HOOK(0x00422030, Obj_Init422030, 0)                 /* act_obj.c */
// HOOK(0x004220d0, Obj_Init4220d0, 0)                 /* act_obj.c */
// HOOK(0x00422980, Obj_InitDrawFlagsByVariant, 0)     /* act_obj.c */
// HOOK(0x0042fa30, Obj_Init42fa30, 0)                 /* act_obj.c */
