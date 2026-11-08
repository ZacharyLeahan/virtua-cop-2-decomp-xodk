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
HOOK(0x0042b4d0, Pk_ModeTick42b4d0, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042b510, Pk_ModeSelect, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042b6f0, Pk_SlideOutStart, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042b730, Pk_SlideOutTick, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042b880, Pk_SlideInStart, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042b8c0, Pk_SlideInTick, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042ba10, Pk_ZoomStart, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042ba40, Pk_ZoomTick, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042bc90, Pk_DrawBackground, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042bcd0, Pk_DrawCenteredText, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042be00, Pk_StageStart, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042bee0, Pk_StageTick, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042bfd0, Pk_StageEndCheck, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042c0e0, Pk_FinishStart, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042c100, Pk_FinishTick, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042c110, Pk_UpdateFinish, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042c190, Pk_UpdateIdle, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042c210, Pk_CheckEnd, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0042c470, Pk_SetDual, 0)          /* misc_b45.c verbatim naked */
HOOK(0x0043a810, Pk_PadDirBits, 0)          /* misc_b47.c */
HOOK(0x0043a870, Pk_DrawPadHelp, 0)          /* misc_b47.c */
HOOK(0x0043ce20, Pk_ResultsInit, 0)          /* misc_b47.c */
HOOK(0x0043cee0, Pk_ResultsFrame, 0)          /* misc_b47.c */
HOOK(0x0043cf30, Pk_ResultsState0, 0)          /* misc_b47.c */
HOOK(0x0043d0a0, Pk_ResultsState1, 0)          /* misc_b47.c */
HOOK(0x0043d0f0, Pk_DrawResultsBack, 0)          /* misc_b47.c */
HOOK(0x0043d140, Pk_DrawResultsBoxes, 0)          /* misc_b47.c */
HOOK(0x0043d240, Pk_DrawResultsTitle, 0)          /* misc_b47.c */
HOOK(0x0043d280, Pk_DrawWinCounts, 0)          /* misc_b47.c */
HOOK(0x0043d450, Pk_DrawStatTable, 0)          /* misc_b47.c */
HOOK(0x0043d520, Pk_DrawBlinkPrompt, 0)          /* misc_b47.c */
HOOK(0x0043d550, Pk_DrawNumberRtl, 0)          /* misc_b47.c */
HOOK(0x00440f70, Pg_CopyTimerState, 0)          /* misc_b47.c */
HOOK(0x00447330, Midi_StreamPlay, 0)          /* misc_b47.c */
HOOK(0x004474c0, Midi_StreamClose, 0)          /* misc_b47.c */
HOOK(0x00447560, Midi_StreamProc, 0)          /* misc_b47.c */
HOOK(0x004475a0, Song_Play, 0)          /* misc_b47.c */
HOOK(0x00447670, Midi_PauseCurrent, 0)          /* misc_b47.c */
HOOK(0x0042c480, Pk_SetActiveFlag, 0)          /* misc_b46.c */
HOOK(0x0042c4d0, Pk_DrawHudRect, 0)          /* misc_b46.c */
HOOK(0x0042c520, Pk_ToggleModeOnPad, 0)          /* misc_b46.c */
HOOK(0x0042ce10, Pk_NetPollTimeout, 0)          /* misc_b46.c */
HOOK(0x0042d370, Pk_StageInit, 0)          /* misc_b46.c */
HOOK(0x0042d500, Pk_StageTick42d500, 0)          /* misc_b46.c */
HOOK(0x0042d550, Pk_DrawStageMarkers, 0)          /* misc_b46.c */
HOOK(0x0042d710, Pk_DrawStageMarkers2, 0)          /* misc_b46.c */
HOOK(0x0042d870, Pk_StageCursorHit, 0)          /* misc_b46.c */
HOOK(0x0042d910, Pk_MarkerSelectTick, 0)          /* misc_b46.c */
HOOK(0x0042d990, Pk_MarkerBlinkTick, 0)          /* misc_b46.c */
HOOK(0x0042d9e0, Pk_DrawTimeHud, 0)          /* misc_b46.c */
HOOK(0x0042da10, Pk_DrawProjectedMark, 0)          /* misc_b46.c */
HOOK(0x00436510, Pk_ContinueScreen, 0)          /* misc_b46.c */
HOOK(0x0043a3c0, Pk_MenuStart, 0)          /* misc_b46.c */
HOOK(0x0043a420, Pk_MenuTick, 0)          /* misc_b46.c */
HOOK(0x0043a460, Pk_MenuState, 0)          /* misc_b46.c */
HOOK(0x0043a780, Pk_ReadPad, 0)          /* misc_b46.c */
