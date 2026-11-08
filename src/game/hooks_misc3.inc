/* misc lane, batch 3 (proving-ground coverage batches, misc-b43+) */
HOOK(0x00401000, Pg_DrawLivesIcons, 0)          /* misc_b43.c */
HOOK(0x004010d0, Pg_DrawLifeGauges, 0)          /* misc_b43.c */
HOOK(0x00401240, Pg_DrawTimeDigits, 0)          /* misc_b43.c */
HOOK(0x00401340, Pg_DrawFlash, 0)               /* misc_b43.c */
HOOK(0x004013b0, Pg_DrawBackdrop, 0)            /* misc_b43.c */
HOOK(0x004013f0, Pg_DrawTimeFromTicks, 0)       /* misc_b43.c */
HOOK(0x00401420, Pg_DrawTargetMarker, 0)        /* misc_b43.c */
HOOK(0x004014f0, Pg_DrawCornerFrame, 0)         /* misc_b43.c */
HOOK(0x00409500, Pg_Mode_Countdown, 0)          /* misc_b43.c verbatim naked */
HOOK(0x0040a8c0, Tex_UploadFromMemory, 0)       /* misc_b43.c */
HOOK(0x004110b0, Menu_DrawCursorPair, 0)        /* misc_b43.c */
HOOK(0x00411310, Mode_ExitToTitle, 0)           /* misc_b43.c */
HOOK(0x00416a40, Pg_Start, 0)                   /* misc_b43.c verbatim naked */
HOOK(0x00416bb0, Pg_Mode_Intro, 0)              /* misc_b43.c verbatim naked */
HOOK(0x00417a20, Pg_StageSetup2, 0)             /* misc_b43.c verbatim naked */
HOOK(0x00417a50, Pg_SpawnTargets, 0)            /* misc_b43.c verbatim naked */
HOOK(0x00417d70, Pg_CheckAllDone, 0)            /* misc_b43.c */
HOOK(0x0041bfd0, Stage_CopySeed, 0)             /* misc_b43.c */
HOOK(0x0041e230, Net_SyncWord, 0)               /* misc_b43.c */
HOOK(0x0041e2f0, Net_SyncKind2, 0)              /* misc_b44.c */
HOOK(0x0041e410, Net_SyncKind3, 0)              /* misc_b44.c */
HOOK(0x0041e6f0, Net_SyncKind4, 0)              /* misc_b44.c */
HOOK(0x0041e750, Net_SyncKind5, 0)              /* misc_b44.c */
HOOK(0x004270e0, Pg_EnterModeA, 0)              /* misc_b44.c verbatim naked */
HOOK(0x00427180, Pg_ModeTickA, 0)               /* misc_b44.c verbatim naked */
HOOK(0x004271f0, Pg_EnterModeB, 0)              /* misc_b44.c verbatim naked */
HOOK(0x004272d0, Pg_SetView, 0)                 /* misc_b44.c */
HOOK(0x00427370, Pg_DrawCountdown, 0)           /* misc_b44.c */
HOOK(0x0042a9b0, Pg_SetPage, 0)                 /* misc_b44.c verbatim naked */
HOOK(0x0042a9e0, Pg_ResultInit, 0)              /* misc_b44.c verbatim naked */
HOOK(0x0042ab20, Pg_ResultTick1, 0)             /* misc_b44.c */
HOOK(0x0042ac80, Pg_ResultTick2, 0)             /* misc_b44.c */
HOOK(0x0042acf0, Pg_ResultBackdrop, 0)         /* misc_b44.c */
HOOK(0x0042ad30, Pg_DrawScoreBoxes, 0)          /* misc_b44.c */
HOOK(0x0042ae50, Pg_DrawMessage, 0)             /* misc_b44.c */
HOOK(0x0042ae70, Pg_DrawRankBoxes, 0)           /* misc_b44.c */
HOOK(0x0042af10, Pg_DrawBlinkText, 0)           /* misc_b44.c */
HOOK(0x0042b350, Pg_Init, 0)                    /* misc_b44.c verbatim naked */
/* misc-b45 (Proving Ground select/stage, verbatim naked ports) */
