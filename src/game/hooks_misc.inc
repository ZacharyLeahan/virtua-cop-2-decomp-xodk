/* Lane MISC: coverage-driven batches outside the R3D/SYS/ACT files. Same HOOK() format; keep sorted by address. */
HOOK(0x00410660, Hud_ClearPlayerText, 0)   /* misc_410.c */
HOOK(0x00410820, Spring_Init, 0)           /* misc_410.c */
HOOK(0x00410870, Spring_SetState, 0)       /* misc_410.c */
HOOK(0x00410b00, Input_DecMenuPad, 0)      /* misc_410.c */
HOOK(0x00410b60, Input_DecMenuMouse, 0)    /* misc_410.c */
HOOK(0x00412060, HitMarker_Spawn, 0)       /* misc_410.c */
HOOK(0x004122a0, HitMarker_DrawIcon, 0)    /* misc_410.c */
HOOK(0x00412300, HitMarker_UpdateAim, 0)   /* misc_410.c */
HOOK(0x00412720, CdAudio_Open, 0)          /* misc_410.c */
HOOK(0x00412d00, Secret_CodeBoot, 0)       /* misc_410.c */
HOOK(0x00412d70, Secret_CodeTitle, 0)      /* misc_410.c */
HOOK(0x00413260, Effect_SpawnA, 0)         /* misc_410.c */
HOOK(0x00413420, Effect_SpawnB, 0)         /* misc_410.c */
HOOK(0x004135b0, Effect_SpawnC, 0)         /* misc_410.c */
HOOK(0x00413780, Effect_SpawnD, 0)         /* misc_410.c */
HOOK(0x00413960, Enemy_PlayerHit, 0)       /* misc_410.c */
