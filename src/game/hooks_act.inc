/* Lane ACT: actor/task callbacks (enemy, object and effect behaviour). Same HOOK() format; keep sorted by address. */
/* tbl_ActorCallbacks_46d858 (stage-object init callbacks), act_obj.c */
HOOK(0x0041a9d0, StageObj_Spawn, 0)                  /* act_obj.c */
HOOK(0x0041b450, Obj_DrawOnly, 0)                   /* act_obj.c */
HOOK(0x0041e950, Obj_Init41e950, 0)                 /* act_obj.c (naked entry: stale local) */
HOOK(0x0041ed70, Obj_Init41ed70, 0)                 /* act_obj.c (naked entry: stale local) */
HOOK(0x00430770, Obj_Init430770, 0)                 /* act_obj.c */
HOOK(0x00430c30, Obj_Init430c30, 0)                 /* act_obj.c */
HOOK(0x004310e0, Obj_InitBodyByVariant, 0)          /* act_obj.c */
/* act-b2 (act_stage0.c): tables 48ae80 (stage 0), 475d70 (stage 1) */
HOOK(0x0041e840, Obj_Init41e840, 0)     /* act_stage0.c */
HOOK(0x0041f0c0, Obj_Init41f0c0, 0)     /* act_stage0.c */
HOOK(0x0042f0e0, Obj_Init42f0e0, 0)     /* act_stage0.c */
HOOK(0x0042f2f0, Obj_Init42f2f0, 0)     /* act_stage0.c */
HOOK(0x0042f350, Obj_State42f350, 0)    /* act_stage0.c */
HOOK(0x0042f390, Obj_Init42f390, 0)     /* act_stage0.c */
HOOK(0x0042f3e0, Obj_State42f3e0, 0)    /* act_stage0.c */
HOOK(0x0042f420, Obj_Setup42f420, 0)    /* act_stage0.c */
HOOK(0x0042f460, Obj_Init42f460, 0)     /* act_stage0.c */
HOOK(0x0042f480, Obj_State42f480, 0)    /* act_stage0.c */
HOOK(0x0042f4c0, Obj_Init42f4c0, 0)     /* act_stage0.c */
HOOK(0x0042f4e0, Obj_State42f4e0, 0)    /* act_stage0.c */
HOOK(0x0042f520, Obj_Init42f520, 0)     /* act_stage0.c */
HOOK(0x0042f570, Obj_Init42f570, 0)     /* act_stage0.c */
HOOK(0x0042fa30, Obj_Init42fa30, 0)     /* act_obj.c (verified on freeplay-beginner) */
/* act-b3 (act_stage1.c, act_stage2.c): tables 475d70 (stage 1) and 461640 (stage 2) */
HOOK(0x00411340, Obj_State411340, 0)    /* act_stage2.c */
HOOK(0x00411430, Obj_Init411430, 0)     /* act_stage2.c */
HOOK(0x00411e60, Obj_State411e60, 0)    /* act_stage2.c */
HOOK(0x00411f00, Obj_Init411f00, 0)     /* act_stage2.c */
HOOK(0x0041b770, Obj_Test41b770, 0)    /* act_obj.c */
HOOK(0x0041b7a0, Obj_Test41b7a0, 0)    /* act_obj.c */
HOOK(0x0041bfa0, Obj_Trigger41bfa0, 0)  /* act_stage1.c */
HOOK(0x0041e870, Obj_State41e870, 0)    /* act_stage1.c */
HOOK(0x0041f0f0, Obj_State41f0f0, 0)    /* act_stage1.c */
HOOK(0x004215d0, Obj_State4215d0, 0)    /* act_stage1.c */
HOOK(0x0043f0d0, Obj_Init43f0d0, 0)     /* act_stage2.c */
HOOK(0x00440750, Obj_Init440750, 0)     /* act_stage2.c */
HOOK(0x004408d0, Obj_State4408d0, 0)    /* act_stage2.c */
HOOK(0x00440970, Obj_Init440970, 0)     /* act_stage2.c */
/* act-b4: left-for-later stage-object functions and helpers */
HOOK(0x0041b0e0, Obj_SetPartVel41b0e0, 0)  /* act_obj.c */
HOOK(0x0041b160, Obj_PartsFall41b160, 0)   /* act_obj.c */
HOOK(0x0041b2a0, Obj_SetModeByte41b2a0, 0) /* act_obj.c */
HOOK(0x0041b2b0, Obj_Run41b2b0, 0)         /* act_obj.c */
HOOK(0x0041bc40, Obj_Draw41bc40, 0)        /* act_obj.c */
HOOK(0x004407d0, Obj_Follow4407d0, 0)      /* act_obj.c */
// DIVERGENT (act-b4): needs the original frame residue, see docs/decomp-act.md; stage2 tick 4713, stage3 tick 5573.
// HOOK(0x0041c070, Obj_Init41c070, 0)        /* act_stage0.c */
// HOOK(0x0041c2a0, Obj_State41c2a0, 0)    /* act_stage0.c  UNVERIFIED: diverges on freeplay-beginner t5741 (g_stageObjs+0x1ea0) together with 0x422e90; each alone identical. Suspect stale stack. */
// HOOK(0x00422d90, Obj_Init422d90, 0)        /* act_stage1.c */  UNVERIFIED: freeplay-beginner t11076 g_stageObjs+0x2ea0 (single-hook culprit, bisected)
// HOOK(0x00422e90, Obj_State422e90, 0)    /* act_stage1.c  UNVERIFIED: see 0x41c2a0 */
HOOK(0x0041e9c0, Obj_State41e9c0, 0)       /* act_stage1.c */
HOOK(0x0041edc0, Obj_State41edc0, 0)       /* act_stage1.c */
HOOK(0x0042edf0, Obj_State42edf0, 0)       /* act_stage0.c */
HOOK(0x0042f160, Obj_State42f160, 0)       /* act_stage0.c */
HOOK(0x0042f580, Obj_State42f580, 0)       /* act_stage0.c */
HOOK(0x0043f1a0, Obj_InitWork43f1a0, 0)    /* act_stage2.c */
HOOK(0x00440480, Obj_State440480, 0)       /* act_stage2.c */
/* enm-b1 (act_enemy.c): the enemy pool g_actors (0x52bbe0) */
HOOK(0x0040a9b0, Enemy_Init, 0)          /* act_enemy.c */
HOOK(0x0040b350, Enemy_Draw, 0)          /* act_enemy.c */
HOOK(0x0040b570, Enemy_TickBody, 0)      /* act_enemy.c */
HOOK(0x0040b610, Enemy_HitTest, 0)       /* act_enemy.c */
HOOK(0x0040b6a0, Enemy_HitTestCoarse, 0) /* act_enemy.c */
HOOK(0x0040b710, Enemy_HitTestParts, 0)  /* act_enemy.c */
HOOK(0x004146b0, Enemy_SpawnWave, 0)     /* act_enemy.c */
HOOK(0x00414830, Enemy_Spawn, 0)         /* act_enemy.c */
HOOK(0x00414b10, Enemy_UpdateAll, 0)     /* act_enemy.c */
HOOK(0x00415d70, Enemy_RunState, 0)      /* act_enemy.c */
HOOK(0x00415e30, Enemy_SetStateFn, 0)    /* act_enemy.c */
HOOK(0x0043dee0, Enemy_RunAi, 0)         /* act_enemy.c */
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
HOOK(0x00414c00, Enemy_State414c00, 0)  /* act_enemy_states.c */
HOOK(0x00414cd0, Enemy_State414cd0, 0)  /* act_enemy_states.c */
HOOK(0x00415070, Enemy_State415070, 0)  /* act_enemy_states.c */
HOOK(0x004150d0, Enemy_DeathFade, 0)  /* act_enemy_states.c */
HOOK(0x00415150, Enemy_State415150, 0)  /* act_enemy_states.c */
HOOK(0x004151d0, Enemy_State4151d0, 0)  /* act_enemy_states.c */
HOOK(0x00415230, Enemy_State415230, 0)  /* act_enemy_states.c (verified on freeplay-beginner) */
HOOK(0x00415300, Enemy_State415300, 0)  /* act_enemy_states.c */
HOOK(0x00415370, Enemy_State415370, 0)  /* act_enemy_states.c */
HOOK(0x00415390, Enemy_State415390, 0)  /* act_enemy_states.c */
HOOK(0x00415460, Enemy_State415460, 0)  /* act_enemy_states.c */
HOOK(0x004154d0, Enemy_State4154d0, 0)  /* act_enemy_states.c (verified on freeplay-beginner) */
HOOK(0x00415560, Enemy_State415560, 0)  /* act_enemy_states.c */
HOOK(0x00415620, Enemy_State415620, 0)  /* act_enemy_states.c (verified on freeplay-beginner) */
HOOK(0x004156b0, Enemy_State4156b0, 0)  /* act_enemy_states.c (verified on freeplay-beginner) */
HOOK(0x004159a0, Enemy_State4159a0, 0)  /* act_enemy_states.c */
// HOOK(0x00415840, Enemy_Hit415840, 0)  /* act_enemy_states.c */  UNVERIFIED: freeplay-beginner draw t10951 / state t11352 (single-hook culprit, bisected)
HOOK(0x00415aa0, Enemy_State415aa0, 0)  /* act_enemy_states.c */
HOOK(0x00415cd0, Enemy_State415cd0, 0)  /* act_enemy_states.c (verified on freeplay-beginner) */
HOOK(0x0042af40, Enemy_State42af40, 0)  /* act_enemy_states.c */
HOOK(0x0042af70, Enemy_State42af70, 0)  /* act_enemy_states.c */
HOOK(0x0042b010, Enemy_State42b010, 0)  /* act_enemy_states.c */
HOOK(0x0042b030, Enemy_State42b030, 0)  /* act_enemy_states.c */
HOOK(0x0042b050, Enemy_State42b050, 0)  /* act_enemy_states.c */
HOOK(0x0042b070, Enemy_State42b070, 0)  /* act_enemy_states.c */
HOOK(0x0042b090, Enemy_State42b090, 0)  /* act_enemy_states.c */
HOOK(0x0042b0b0, Enemy_State42b0b0, 0)  /* act_enemy_states.c */
HOOK(0x0042b0d0, Enemy_State42b0d0, 0)  /* act_enemy_states.c */
HOOK(0x0042b290, Enemy_State42b290, 0)  /* act_enemy_states.c (verified on freeplay-beginner) */
// UNVERIFIED (enm-b3): no recording executes these.
// HOOK(0x004152d0, Enemy_State4152d0, 0)  /* act_enemy_states.c */
// HOOK(0x00415400, Enemy_State415400, 0)  /* act_enemy_states.c */
// HOOK(0x00415520, Enemy_State415520, 0)  /* act_enemy_states.c */
// HOOK(0x00415540, Enemy_State415540, 0)  /* act_enemy_states.c */
// HOOK(0x004157a0, Enemy_State4157a0, 0)  /* act_enemy_states.c */
// HOOK(0x00415bc0, Enemy_State415bc0, 0)  /* act_enemy_states.c */
// HOOK(0x0042b1b0, Enemy_State42b1b0, 0)  /* act_enemy_states.c */
