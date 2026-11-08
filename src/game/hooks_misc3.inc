/* misc lane, batch 3 (proving-ground coverage batches, misc-b43+) */
HOOK(0x00401000, Pg_DrawLivesIcons, 0)          /* misc_b43.c */
HOOK(0x004010d0, Pg_DrawLifeGauges, 0)          /* misc_b43.c */
HOOK(0x00401240, Pg_DrawTimeDigits, 0)          /* misc_b43.c */
HOOK(0x00401340, Pg_DrawFlash, 0)               /* misc_b43.c */
HOOK(0x004013b0, Pg_DrawBackdrop, 0)            /* misc_b43.c */
HOOK(0x004013f0, Pg_DrawTimeFromTicks, 0)       /* misc_b43.c */
HOOK(0x00401420, Pg_DrawTargetMarker, 0)        /* misc_b43.c */
HOOK(0x004014f0, Pg_DrawCornerFrame, 0)         /* misc_b43.c */
HOOK(0x00409500, Pg_Mode_Countdown, 0)          /* misc_b43.c */
HOOK(0x0040a8c0, Tex_UploadFromMemory, 0)       /* misc_b43.c */
HOOK(0x004110b0, Menu_DrawCursorPair, 0)        /* misc_b43.c */
HOOK(0x00411310, Mode_ExitToTitle, 0)           /* misc_b43.c */
HOOK(0x00416a40, Pg_Start, 0)                   /* misc_b43.c (asm call skeleton + C helpers) */
HOOK(0x00416bb0, Pg_Mode_Intro, 0)              /* misc_b43.c */
HOOK(0x00417a20, Pg_StageSetup2, 0)             /* misc_b43.c */
HOOK(0x00417a50, Pg_SpawnTargets, 0)            /* misc_b43.c */
HOOK(0x00417d70, Pg_CheckAllDone, 0)            /* misc_b43.c */
HOOK(0x0041bfd0, Stage_CopySeed, 0)             /* misc_b43.c */
HOOK(0x0041e230, Net_SyncWord, 0)               /* misc_b43.c */
HOOK(0x0041e2f0, Net_SyncKind2, 0)              /* misc_b44.c */
HOOK(0x0041e410, Net_SyncKind3, 0)              /* misc_b44.c */
HOOK(0x0041e6f0, Net_SyncKind4, 0)              /* misc_b44.c */
HOOK(0x0041e750, Net_SyncKind5, 0)              /* misc_b44.c */
HOOK(0x004270e0, Pg_EnterModeA, 0)              /* misc_b44.c */
HOOK(0x00427180, Pg_ModeTickA, 0)               /* misc_b44.c */
HOOK(0x004271f0, Pg_EnterModeB, 0)              /* misc_b44.c */
HOOK(0x004272d0, Pg_SetView, 0)                 /* misc_b44.c */
HOOK(0x00427370, Pg_DrawCountdown, 0)           /* misc_b44.c */
HOOK(0x0042a9b0, Pg_SetPage, 0)                 /* misc_b44.c */
HOOK(0x0042a9e0, Pg_ResultInit, 0)              /* misc_b44.c */
HOOK(0x0042ab20, Pg_ResultTick1, 0)             /* misc_b44.c */
HOOK(0x0042ac80, Pg_ResultTick2, 0)             /* misc_b44.c */
HOOK(0x0042acf0, Pg_ResultBackdrop, 0)         /* misc_b44.c */
HOOK(0x0042ad30, Pg_DrawScoreBoxes, 0)          /* misc_b44.c */
HOOK(0x0042ae50, Pg_DrawMessage, 0)             /* misc_b44.c */
HOOK(0x0042ae70, Pg_DrawRankBoxes, 0)           /* misc_b44.c */
HOOK(0x0042af10, Pg_DrawBlinkText, 0)           /* misc_b44.c */
HOOK(0x0042b350, Pg_Init, 0)                    /* misc_b44.c */
/* misc-b45 (Proving Ground select/stage, verbatim naked ports) */
HOOK(0x0042b4d0, Pk_ModeTick42b4d0, 0)          /* misc_b45.c */
HOOK(0x0042b510, Pk_ModeSelect, 0)          /* misc_b45.c */
HOOK(0x0042b6f0, Pk_SlideOutStart, 0)          /* misc_b45.c */
HOOK(0x0042b730, Pk_SlideOutTick, 0)          /* misc_b45.c */
HOOK(0x0042b880, Pk_SlideInStart, 0)          /* misc_b45.c */
HOOK(0x0042b8c0, Pk_SlideInTick, 0)          /* misc_b45.c */
HOOK(0x0042ba10, Pk_ZoomStart, 0)          /* misc_b45.c */
HOOK(0x0042ba40, Pk_ZoomTick, 0)          /* misc_b45.c */
HOOK(0x0042bc90, Pk_DrawBackground, 0)          /* misc_b45.c */
HOOK(0x0042bcd0, Pk_DrawCenteredText, 0)          /* misc_b45.c */
HOOK(0x0042be00, Pk_StageStart, 0)          /* misc_b45.c */
HOOK(0x0042bee0, Pk_StageTick, 0)          /* misc_b45.c */
HOOK(0x0042bfd0, Pk_StageEndCheck, 0)          /* misc_b45.c */
HOOK(0x0042c0e0, Pk_FinishStart, 0)          /* misc_b45.c */
HOOK(0x0042c100, Pk_FinishTick, 0)          /* misc_b45.c */
HOOK(0x0042c110, Pk_UpdateFinish, 0)          /* misc_b45.c */
HOOK(0x0042c190, Pk_UpdateIdle, 0)          /* misc_b45.c */
HOOK(0x0042c210, Pk_CheckEnd, 0)          /* misc_b45.c */
HOOK(0x0042c470, Pk_SetDual, 0)          /* misc_b45.c */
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
HOOK(0x00405130, Cfg_RunSettingsDlg, 0)          /* misc_b48.c */
HOOK(0x00405170, Cfg_ShowTabControls, 0)          /* misc_b48.c */
HOOK(0x00405250, Cfg_SettingsDlgProc, 0)          /* misc_b48.c */
HOOK(0x004059f0, Cfg_CheckRadiosA, 0)          /* misc_b48.c */
HOOK(0x00405bc0, Cfg_FillCombos, 0)          /* misc_b48.c */
HOOK(0x00405ca0, Cfg_FillCombo, 0)          /* misc_b48.c */
HOOK(0x00405cf0, Cfg_SelectCombos, 0)          /* misc_b48.c */
HOOK(0x00405e30, Cfg_CheckRadiosB, 0)          /* misc_b48.c */
HOOK(0x00405f50, Cfg_CheckRadiosC, 0)          /* misc_b48.c */
HOOK(0x00406eb0, Config_SaveIni, 0)          /* misc_b48.c */
HOOK(0x004079e0, Cfg_SaveBytes, 0)          /* misc_b48.c */
HOOK(0x00407b30, Cfg_UpdateMenu, 0)          /* misc_b48.c */
/* misc-b51 (menu8 / padhud poke recordings) */
HOOK(0x00403980, M8_Init, 0)                    /* misc_b51.c */
HOOK(0x00403a60, M8_Tick, 0)                    /* misc_b51.c */
HOOK(0x00403b40, M8_State0, 0)                  /* misc_b51.c */
HOOK(0x00403f30, M8_DrawFrame, 0)               /* misc_b51.c */
HOOK(0x00403fd0, M8_DrawTrail, 0)               /* misc_b51.c */
HOOK(0x00404080, M8_Dispatch, 0)                /* misc_b51.c */
HOOK(0x004040c0, M8_DrawPlayerMark, 0)          /* misc_b51.c */
HOOK(0x00404100, M8_DrawBanner, 0)              /* misc_b51.c */
HOOK(0x00404140, M8_DrawSprite, 0)              /* misc_b51.c */
HOOK(0x00408b80, M8_PadsRun, 0)                 /* misc_b51.c */
HOOK(0x00408ba0, M8_PadPage, 0)                 /* misc_b51.c verbatim naked */
HOOK(0x00409160, M8_PadMove, 0)                 /* misc_b51.c */
HOOK(0x004092a0, M8_PadsOff, 0)                 /* misc_b51.c */
HOOK(0x004093a0, M8_RowCursorA, 0)              /* misc_b51.c */
HOOK(0x004093d0, M8_RowCursorB, 0)              /* misc_b51.c */
HOOK(0x00409400, M8_DrawPadIcon, 0)             /* misc_b51.c */
HOOK(0x0040cde0, Cur_StyleA, 0)                 /* misc_b51.c */
HOOK(0x0040cf10, Cur_StyleB, 0)                 /* misc_b51.c */
HOOK(0x0040d0f0, Cur_StyleC, 0)                 /* misc_b51.c */
HOOK(0x0040f870, Cur_DrawStateAnim, 0)          /* misc_b51.c */
HOOK(0x00407c50, Dlg_StatsShow, 0)              /* misc_b49.c */
HOOK(0x00407c90, Dlg_FmtTime, 0)                /* misc_b49.c */
HOOK(0x00407d50, Dlg_StatsProc, 0)              /* misc_b49.c */
HOOK(0x00407ee0, Dlg_StatsFill, 0)              /* misc_b49.c */
HOOK(0x00408090, Dlg_ScoreShow, 0)              /* misc_b49.c */
HOOK(0x004080d0, Dlg_ScoreFill, 0)              /* misc_b49.c */
HOOK(0x004081f0, Dlg_ScoreProc, 0)              /* misc_b49.c */
HOOK(0x0040a500, Hgl_Shutdown, 0)               /* misc_b49.c */
HOOK(0x0040e7b0, Gfx_SetSuspend, 0)             /* misc_b49.c */
HOOK(0x0040ec60, Gfx_DrawMarkBox, 0)            /* misc_b49.c */
HOOK(0x00412c60, Cd_Play, 0)                    /* misc_b49.c */
HOOK(0x0042c860, Net_StartLobby, 0)             /* misc_b49.c */
HOOK(0x004335f0, DInput_Acquire, 0)             /* misc_b49.c */
HOOK(0x00433660, DInput_Shutdown, 0)            /* misc_b49.c */
HOOK(0x0040fbc0, Hud_GaugeA, 0)                 /* misc_b52.c */
HOOK(0x0040fd80, Hud_GaugeB, 0)                 /* misc_b52.c */
HOOK(0x004125f0, Nop_4125f0, 0)                 /* misc_b52.c */
HOOK(0x0043add0, Mn_TextCur3A, 0)               /* misc_b52.c */
HOOK(0x0043adf0, Mn_TextCur3B, 0)               /* misc_b52.c */
HOOK(0x0043ae10, Mn_TextCur2A, 0)               /* misc_b52.c */
HOOK(0x0043ae30, Mn_TextCur2B, 0)               /* misc_b52.c */
HOOK(0x0043afa0, Mn_ResetPadsAB, 0)             /* misc_b52.c */
HOOK(0x0043afc0, Mn_ResetPads0, 0)              /* misc_b52.c */
HOOK(0x0043afe0, Mn_ResetPadsAll, 0)            /* misc_b52.c */
HOOK(0x0043b080, Mn_SetCurRow, 0)               /* misc_b52.c */
HOOK(0x0043b0b0, Mn_TextCycle, 0)               /* misc_b52.c */
HOOK(0x0043b100, Mn_DrawOptionsPage, 0)         /* misc_b52.c */
HOOK(0x0043b3e0, Mn_OptionsSelect, 0)           /* misc_b52.c */
HOOK(0x0043b5d0, Mn_DrawSightPage, 0)           /* misc_b52.c */
HOOK(0x0043b7e0, Mn_SightSelect, 0)             /* misc_b52.c */
HOOK(0x0043b920, Mn_DrawMirrorPage, 0)          /* misc_b52.c */
HOOK(0x0043ba90, Mn_MirrorSelect, 0)            /* misc_b52.c */
HOOK(0x0043bb50, Mn_DrawPlayTime, 0)            /* misc_b52.c */
HOOK(0x004336e0, Dev_Run, 0)                    /* misc_b50.c */
HOOK(0x00433a70, Dev_DlgProc, 0)                /* misc_b50.c */
HOOK(0x00433fa0, Dev_EnableCtrls, 0)            /* misc_b50.c */
HOOK(0x004340b0, Dev_ModeToRadio, 0)            /* misc_b50.c */
HOOK(0x004341b0, Dev_CheckRadios, 0)            /* misc_b50.c */
HOOK(0x004341f0, Dev_RadioToMode, 0)            /* misc_b50.c */
HOOK(0x00434310, Key_DisablePlayer, 0)          /* misc_b50.c */
HOOK(0x00434350, Key_DlgProc, 0)                /* misc_b50.c */
HOOK(0x00434640, Key_Index, 0)                  /* misc_b50.c */
HOOK(0x00434670, Key_Load, 0)                   /* misc_b50.c */
HOOK(0x00434690, Key_Store, 0)                  /* misc_b50.c */
HOOK(0x004346b0, Key_Code, 0)                   /* misc_b50.c */
HOOK(0x004346c0, Key_FillAll, 0)                /* misc_b50.c */
HOOK(0x00434710, Key_FillCombo, 0)              /* misc_b50.c */
HOOK(0x00434760, Key_Used, 0)                   /* misc_b50.c */
HOOK(0x00434780, Pad_DlgProc, 0)                /* misc_b50.c */
HOOK(0x00434a90, Pad_Load, 0)                   /* misc_b50.c */
HOOK(0x00434ab0, Pad_FillBoth, 0)               /* misc_b50.c */
HOOK(0x00434b40, Pad_FillCombo, 0)              /* misc_b50.c */
HOOK(0x00437d70, Snd_Shutdown, 0)               /* misc_b50.c */
HOOK(0x00438ca0, Snd_PauseToggle, 0)            /* misc_b50.c */
HOOK(0x0043bc70, Mn_StatsPage,           0)  /* misc_b53.c */
HOOK(0x0043be20, Nop_43be20,             0)  /* misc_b53.c */
HOOK(0x0043be30, Mn_Page8Head,           0)  /* misc_b53.c */
HOOK(0x0043bef0, Mn_EnterSub,            0)  /* misc_b53.c */
HOOK(0x0043bfa0, Mn_DrawList,            0)  /* misc_b53.c */
HOOK(0x0043c060, Mn_ScrollDraw,          0)  /* misc_b53.c */
HOOK(0x0043c0f0, Mn_StepCursor,          0)  /* misc_b53.c */
HOOK(0x0043c1a0, Mn_PadAction,           0)  /* misc_b53.c */
HOOK(0x0043c210, Mn_ClickRow,            0)  /* misc_b53.c */
HOOK(0x0043c2a0, Mn_Page8Input,          0)  /* misc_b53.c */
HOOK(0x0043c380, Mn_ScrollInput,         0)  /* misc_b53.c */
HOOK(0x0043c470, Mn_ScrollAnimate,       0)  /* misc_b53.c */
HOOK(0x0043c4d0, Mn_OptMarkers,          0)  /* misc_b53.c */
HOOK(0x0043c530, Mn_RowLabel,            0)  /* misc_b53.c */
HOOK(0x0043c5e0, Mn_OptPage5,            0)  /* misc_b53.c */
HOOK(0x0043c6f0, Mn_OptOk,               0)  /* misc_b53.c */
HOOK(0x0043c730, Mn_OptPage6,            0)  /* misc_b53.c */
HOOK(0x0043c920, Mn_OptPage7,            0)  /* misc_b53.c */
HOOK(0x0043ca10, Mn_PlayEntry,           0)  /* misc_b53.c */
HOOK(0x0043cb40, Mn_FourFrames,          0)  /* misc_b53.c */
HOOK(0x00418e30, Obj_FollowerTick, 0)            /* misc_b54.c */
HOOK(0x00418e40, Obj_FollowerInit, 0)            /* misc_b54.c */
HOOK(0x004190a0, Obj_CopyParentTick, 0)          /* misc_b54.c */
HOOK(0x00419130, Obj_CopyParentInit, 0)          /* misc_b54.c */
HOOK(0x0041fba0, Obj_Gate41fba0, 0)              /* misc_b54.c */
HOOK(0x0041fc90, Obj_Gate41fc90, 0)              /* misc_b54.c */
HOOK(0x0041fe60, Obj_Gate41fe60, 0)              /* misc_b54.c */
HOOK(0x00420170, Obj_Gate420170, 0)              /* misc_b54.c */
HOOK(0x004203b0, Obj_Gate4203b0, 0)              /* misc_b54.c */
HOOK(0x004204b0, Obj_Gate4204b0, 0)              /* misc_b54.c */
HOOK(0x00420600, Obj_Gate420600, 0)              /* misc_b54.c */
HOOK(0x004207f0, Obj_Gate4207f0, 0)              /* misc_b54.c */
HOOK(0x00420910, Obj_Gate420910, 0)              /* misc_b54.c */
HOOK(0x00420a30, Obj_Gate420a30, 0)              /* misc_b54.c */
HOOK(0x00420c90, Obj_Gate420c90, 0)              /* misc_b54.c */
HOOK(0x00420df0, Obj_Init420df0, 0)              /* misc_b54.c */
HOOK(0x00420e00, Obj_Tick420e00, 0)              /* misc_b54.c */
HOOK(0x00420eb0, Obj_InitBody420eb0, 0)          /* misc_b54.c */
HOOK(0x00420ee0, Obj_KickBody, 0)                /* misc_b54.c */
HOOK(0x00421040, Obj_InitBody421040, 0)          /* misc_b54.c */
HOOK(0x00421070, Obj_KickBodyTick, 0)           /* misc_b55.c */
HOOK(0x00422740, Obj_GateInit, 0)               /* misc_b55.c */
HOOK(0x00422770, Obj_GateTick, 0)               /* misc_b55.c */
HOOK(0x004228e0, Obj_SpinTick, 0)               /* misc_b55.c */
HOOK(0x00424450, Table_Flip, 0)                 /* misc_b55.c */
HOOK(0x004274e0, Obj_Init4274e0, 0)             /* misc_b55.c */
HOOK(0x00427500, Obj_Tick427500, 0)             /* misc_b55.c */
HOOK(0x00427590, Obj_Init427590, 0)             /* misc_b55.c */
HOOK(0x004275b0, Obj_Init4275b0, 0)             /* misc_b55.c */
HOOK(0x00427610, Obj_Init427610, 0)             /* misc_b55.c */
HOOK(0x00427630, Obj_Tick427630, 0)             /* misc_b55.c */
HOOK(0x00427670, Obj_Init427670, 0)             /* misc_b55.c */
HOOK(0x004276b0, Obj_Tick4276b0, 0)             /* misc_b55.c */
HOOK(0x00427960, Obj_Init427960, 0)             /* misc_b55.c */
HOOK(0x004279a0, Obj_Tick4279a0, 0)             /* misc_b55.c */
HOOK(0x00427c10, Obj_Tick427c10, 0)             /* misc_b55.c */
HOOK(0x0042ff70, Obj_Init42ff70, 0)             /* misc_b55.c */
HOOK(0x0042ffb0, Obj_Tick42ffb0, 0)             /* misc_b55.c */
HOOK(0x00430070, Obj_Tick430070, 0)             /* misc_b55.c */
HOOK(0x00434b80, Dlg_DeviceAssignProc, 0)       /* misc_b55.c */
HOOK(0x00435160, Dlg_PadLoad4, 0)               /* misc_b56.c */
HOOK(0x004351a0, Dlg_PadFill4, 0)               /* misc_b56.c */
HOOK(0x004354a0, Dlg_ComboFillN, 0)             /* misc_b56.c */
HOOK(0x00435510, Dlg_PadProc3, 0)               /* misc_b56.c */
HOOK(0x00435a10, Dlg_PadLoad3, 0)               /* misc_b56.c */
HOOK(0x00435a40, Dlg_PadFill3, 0)               /* misc_b56.c */
HOOK(0x00435c00, Dlg_JoyProc2, 0)               /* misc_b56.c */
HOOK(0x00435f90, Dlg_JoyLoad2, 0)               /* misc_b56.c */
HOOK(0x00435fc0, Dlg_JoyFill2, 0)               /* misc_b56.c */
HOOK(0x00436060, Dlg_Joy3Proc, 0)               /* misc_b56.c */
HOOK(0x00436420, Dlg_Joy3Load, 0)               /* misc_b56.c */
HOOK(0x00436450, Dlg_Joy3Fill, 0)               /* misc_b56.c */
HOOK(0x00436790, Obj_Init436790, 0)             /* misc_b56.c */
HOOK(0x00436800, Obj_Tick436800, 0)             /* misc_b56.c */
HOOK(0x00436af0, Path_Step436af0, 0)            /* misc_b56.c */
HOOK(0x00436de0, Path_TimedAdvance, 0)          /* misc_b56.c */
HOOK(0x00438e90, Obj_Fwd438e90, 0)              /* misc_b56.c */
HOOK(0x00438ea0, Obj_Init438ea0, 0)             /* misc_b56.c */
HOOK(0x0043f160, Obj_Init43f160, 0)             /* misc_b56.c */
/* HOOK(0x00403aa0, Mn_PortPick, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (pad cursor page, options/continue screen) */
/* HOOK(0x00403ce0, Mn_PortCursorTick, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (pad cursor page) */
/* HOOK(0x00403de0, Mn_PortCursorReset, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (pad cursor page) */
/* HOOK(0x00403e10, Mn_PortCursorRestore, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (pad cursor page) */
/* HOOK(0x00403e50, Mn_PortCursorsCommit, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (pad cursor page) */
/* HOOK(0x00403eb0, Mn_PortTrailPush, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (pad cursor page) */
/* HOOK(0x004092c0, Hud_PortLevelStep, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (HUD level picker) */
/* HOOK(0x00409340, Hud_PortMarkOn, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (HUD level picker) */
/* HOOK(0x00409370, Hud_PortMarkOff, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (HUD level picker) */
/* HOOK(0x004096f0, Cutscene_Step4096f0, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (unused cutscene script step) */
/* HOOK(0x00409720, Cutscene_Step409720, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (unused cutscene script step) */
/* HOOK(0x00409750, Cutscene_Offset409750, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (unused cutscene script step) */
/* HOOK(0x00409770, Cutscene_Offset409770, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (unused cutscene script step) */
/* HOOK(0x004097a0, Cutscene_Offset4097a0, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (unused cutscene script step) */
/* HOOK(0x004097c0, Cutscene_OrbitCam, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (orbiting camera of an unused cutscene) */
/* HOOK(0x00409af0, Cutscene_Offset409af0, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (unused cutscene script step) */
/* HOOK(0x00409b10, Cutscene_Offset409b10, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (unused cutscene script step) */
/* HOOK(0x00409b30, Cutscene_Step409b30, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (unused cutscene script step) */
/* HOOK(0x00409c00, Cutscene_Cam409c00, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (unused cutscene script step) */
/* HOOK(0x0040b410, Obj_DrawParts40b410, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (object that crashes the renderer when spawned) */
/* HOOK(0x0040bca0, Input_FoldButtons, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (caller 0x40bce0 never takes the path) */
/* HOOK(0x0040caf0, Input_PortRefreshType2, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (rarely-taken port type 2 path) */
/* HOOK(0x0040e520, Dlg_SquadChoiceProc, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (modal dialog, never opened) */
/* HOOK(0x0040eac0, Mem_Copy30, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (no caller executed) */
/* HOOK(0x0040eef0, Hud_JoinPrompt, 0) */  /* misc_unv_b1.c UNVERIFIED: unreachable by any recording (join prompt, no recording leaves a port idle) */
/* HOOK(0x0040ef60, Port_CheckDeviceCursor, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (device-ready check of a port record, no recording reaches it) */
/* HOOK(0x0040f430, Hud_DrawPortMenuRows, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (port menu rows page) */
/* HOOK(0x00410bf0, Input_StickToCursorDelta, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (stick menu step, menu pad page) */
/* HOOK(0x00410cb0, Input_PadToMenuMove, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (pad menu step, menu pad page) */
/* HOOK(0x00413000, FxSpinObj_Spawn, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (spawner never called) */
/* HOOK(0x00413060, FxSpinObj_Run, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (task of FxSpinObj_Spawn, never spawned) */
/* HOOK(0x00413fa0, Hud_DrawBarGauge, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (gauge never drawn) */
/* HOOK(0x00414080, Hud_DrawPortNumber, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (number never drawn) */
/* HOOK(0x00415350, Actor_StepIfScriptDone, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (no caller executed) */
/* HOOK(0x00416530, Enemy_StartDebrisFall, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (enemy debris state, never entered) */
/* HOOK(0x004188a0, Score_InsertEntry, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (high-score insert, no recording reaches the name entry) */
/* HOOK(0x00418dc0, StageObj_StepTrackW, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (track-follow object never spawned) */
/* HOOK(0x00418dd0, StageObj_StartTrackA, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (track-follow object never spawned) */
/* HOOK(0x00418e00, StageObj_StartTrackB, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (track-follow object never spawned) */
/* HOOK(0x00418e60, StageObj_FallState, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (fall object never spawned) */
/* HOOK(0x00419070, StageObj_FallStart, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (fall object never spawned) */
/* HOOK(0x00419170, StageObj_AimYawAtCamera, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (object never spawned) */
/* HOOK(0x0041a8f0, Stage_SetBgTable, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (no caller executed) */
/* HOOK(0x0041d3f0, TrackCmd_SetHeadingVec, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (track script command, scripts never run) */
/* HOOK(0x0041d470, TrackCmd_SetField18, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (track script command, scripts never run) */
/* HOOK(0x0041d490, TrackCmd_SetAccel, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (track script command, scripts never run) */
/* HOOK(0x0041d4d0, TrackCmd_SetVelocity, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (track script command, scripts never run) */
/* HOOK(0x0041d510, TrackCmd_SetAngVel, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (track script command, scripts never run) */
/* HOOK(0x0041d870, StageObj_DrawWithParts, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (draw of the break-apart object, never spawned) */
/* HOOK(0x0041d990, StageObj_BreakApart, 0) */  /* misc_unv_b2.c UNVERIFIED: unreachable by any recording (break-apart object, never spawned (crashes the renderer when spawned)) */
/* HOOK(0x0041dcf0, StageObj_BurstRun, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (burst-debris object, never spawned (crashes the renderer when spawned)) */
/* HOOK(0x0041fd60, StageObj_DoorSeqA, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (door swing sequence A, object never spawned) */
/* HOOK(0x0041ff80, StageObj_DoorSeqB, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (door swing sequence B, object never spawned) */
/* HOOK(0x00420050, StageObj_DoorSeqC, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (door swing sequence C, object never spawned) */
/* HOOK(0x00420260, StageObj_DoorSeqD, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (door swing sequence D, object never spawned) */
/* HOOK(0x004206d0, StageObj_DoorSeqE, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (door swing sequence E, object never spawned) */
/* HOOK(0x00422430, StageObj_LaunchInit, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (launch object init, never spawned) */
/* HOOK(0x00422590, StageObj_LaunchRun, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (launch object run, never spawned) */
/* HOOK(0x00422660, StageObj_LaunchClamp, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (launch object bounds clamp, never spawned) */
/* HOOK(0x00422bc0, StageObj_BurstFall, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (ring-burst debris object, never spawned) */
/* HOOK(0x004234d0, TrackCmd2_SetAccel, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (track script command (second engine), scripts never run) */
/* HOOK(0x00423530, TrackCmd2_SetAngRateX, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (track script command (second engine), scripts never run) */
/* HOOK(0x00423610, TrackCmd2_SetHeading, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (track script command (second engine), scripts never run) */
/* HOOK(0x004237f0, TrackCmd2_Stop, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (track script command (second engine), scripts never run) */
/* HOOK(0x004244e0, StageObj_EmitSparks, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (spark emitter of the spark-shower object, never spawned) */
/* HOOK(0x00424560, StageObj_SparkShower, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (spark-shower object, never spawned) */
/* HOOK(0x00425640, Mode_GunLockToggle, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (gun lock bit 0x80 of 0x52b8fe never set) */
/* HOOK(0x00425a80, Hud_StateEightStep, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (HUD state 8 branch, never taken) */
/* HOOK(0x00425d10, Stage_QueueLoadsA, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (stage asset load sequence A, never called) */
/* HOOK(0x00425db0, Stage_QueueLoadsB, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (stage asset load sequence B, never called) */
/* HOOK(0x00425e50, Stage_QueueLoadsC, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (stage asset load sequence C, never called) */
/* HOOK(0x004273e0, StageObj_DrawPartsRot, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (draw of a 20-part object, never spawned) */
/* HOOK(0x004275d0, StageObj_ZDriftInit, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (tiny object, never spawned) */
/* HOOK(0x004275f0, StageObj_ZDrift19, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (tiny object, never spawned) */
/* HOOK(0x00427770, StageObj_ZDrift09, 0) */  /* misc_unv_b3.c UNVERIFIED: unreachable by any recording (tiny object, never spawned) */
/* HOOK(0x00427790, StageObj_TimedFlyInit, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (stage object init, spawned only in the end-of-stage timed sequence) */
/* HOOK(0x00427810, StageObj_TimedFlyUpdate, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (update of the timed fly object, never spawned) */
/* HOOK(0x00428ec0, StageObj_SetPartSteps, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (part rest-step setup, never called) */
/* HOOK(0x004290f0, StageObj_HitTilt, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (one-shot tilt on hit, never reached) */
/* HOOK(0x00429df0, SprCache_DrawStringStep, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (spaced sprite string draw, never called) */
/* HOOK(0x0042ab70, EndCard_Step1, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (PG end card step, never shown) */
/* HOOK(0x0042abc0, EndCard_Step2, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (PG end card step, never shown) */
/* HOOK(0x0042ac20, EndCard_Step3, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (PG end card step, never shown) */
/* HOOK(0x0042c5d0, Game_ResetFrameState, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (frame state reset, error path) */
/* HOOK(0x0042cdb0, Net_CallIfSession, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (DirectPlay netplay, no session in any recording) */
/* HOOK(0x0042cdd0, Net_SuspendGfxIfSession, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (DirectPlay netplay, no session in any recording) */
/* HOOK(0x0042cdf0, Net_PollDisconnect, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (DirectPlay netplay, no session in any recording) */
/* HOOK(0x0042cef0, Net_SendMsg23, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (DirectPlay netplay, no session in any recording) */
/* HOOK(0x0042cf20, Net_SendMsg24, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (DirectPlay netplay, no session in any recording) */
/* HOOK(0x0042cf50, Net_SendAndWaitAck, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (DirectPlay netplay, no session in any recording) */
/* HOOK(0x0042d020, Net_WaitMsg22, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (DirectPlay netplay, no session in any recording) */
/* HOOK(0x0042d0c0, Dlg_NetErrorProc, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (net error dialog, no session in any recording) */
/* HOOK(0x0042d240, Dlg_NetErrorShowA, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (net error dialog, no session in any recording) */
/* HOOK(0x0042d2c0, Dlg_NetErrorShowB, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (net error dialog, no session in any recording) */
/* HOOK(0x00430090, StageObj_PickupTumble, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (pickup object never spawned) */
/* HOOK(0x00430130, StageObj_PickupBounce, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (pickup object never spawned) */
/* HOOK(0x004302a0, StageObj_PickupFade, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (pickup object never spawned) */
/* HOOK(0x004302d0, StageObj_PopEffect, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (pickup pop effect, never reached) */
/* HOOK(0x00431410, StageObj_SpawnDebris, 0) */  /* misc_unv_b4.c UNVERIFIED: unreachable by any recording (debris spawn on hit, never reached) */
/* HOOK(0x00433270, DInput_PollKeyboardNative, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (harness input.c replaces the poll in record/replay) */
/* HOOK(0x004332c0, DInput_PollMouseNative, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (harness input.c replaces the poll in record/replay) */
/* HOOK(0x004354e0, DevChoice_FindN, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (Device Select path never taken) */
/* HOOK(0x00435bd0, DevChoice_FindN2, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (Device Select path never taken) */
/* HOOK(0x00436040, DevChoice_Find2, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (Device Select path never taken) */
/* HOOK(0x004364f0, DevChoice_Find3, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (Device Select path never taken) */
/* HOOK(0x00436b20, ScriptCmd_SetWord36c, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (track-script command never run) */
/* HOOK(0x00436b40, ScriptCmd_SetVelFromAngles, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (track-script command never run) */
/* HOOK(0x00436bd0, ScriptCmd_MoveDirUntilDist, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (track-script command never run) */
/* HOOK(0x00436ce0, ScriptCmd_WaitFrames, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (track-script command never run) */
/* HOOK(0x00436d20, ScriptCmd_WaitDist, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (track-script command never run) */
/* HOOK(0x00436da0, ScriptCmd_WaitStageTimer, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (track-script command never run) */
/* HOOK(0x00436e20, Flag_ClearBit7, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (never called) */
/* HOOK(0x00437b20, Misc_SetWord4d01fc, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (never called) */
/* HOOK(0x004389f0, Snd_PlayDupByCode, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (no DirectSound in the Wine runs) */
/* HOOK(0x00438b60, Snd_ReleaseSlot, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (no DirectSound in the Wine runs) */
/* HOOK(0x00438c20, Snd_ReleaseSlotsByTag, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (no DirectSound in the Wine runs) */
/* HOOK(0x00438c60, Snd_ReleaseSlotsByGroup, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (no DirectSound in the Wine runs) */
/* HOOK(0x0043a0b0, StageObj_TimedFall_Init, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (object never spawned) */
/* HOOK(0x0043a140, StageObj_TimedFall_Run, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (object never spawned) */
/* HOOK(0x0043a570, Menu_SlideA_Start, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (menu slide never started) */
/* HOOK(0x0043a5a0, Menu_SlideA_Step, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (menu slide never started) */
/* HOOK(0x0043a670, Menu_SlideB_Start, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (menu slide never started) */
/* HOOK(0x0043a6a0, Menu_SlideB_Step, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (menu slide never started) */
/* HOOK(0x0043a7c0, Pad_ButtonsToBits, 0) */  /* misc_unv_b5.c UNVERIFIED: unreachable by any recording (pad record decode never reached) */
/* HOOK(0x0043c4f0, Mn_OptBackToTop, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (option menu back to top) */
/* HOOK(0x0043c6b0, Mn_SubMenuNext, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (option sub-menu next) */
/* HOOK(0x0043c6d0, Mn_SubMenuPrev, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (option sub-menu prev) */
/* HOOK(0x0043c840, Mn_OptKeyA, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (option menu key handler, never reached) */
/* HOOK(0x0043c890, Mn_OptKeyB, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (option menu key handler, never reached) */
/* HOOK(0x0043c8d0, Mn_OptKeyC, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (option menu key handler, never reached) */
/* HOOK(0x0043c9d0, Mn_OptKeyD, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (option menu key handler, never reached) */
/* HOOK(0x0043ca80, Mn_OptApplyExit, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (option menu apply and exit, never reached) */
/* HOOK(0x0043cb60, Mn_OptSnapshot, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (option snapshot copy, only via 0x43ca80) */
/* HOOK(0x0043cbe0, Mn_OptSetDefaults, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (option defaults, never reached) */
/* HOOK(0x0043cf80, Pk_ResultsState2, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (PG results state 2, never reached) */
/* HOOK(0x0043cfe0, Pk_ResultsState3, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (PG results state 3, never reached) */
/* HOOK(0x0043d040, Pk_ResultsState4, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (PG results state 4, never reached) */
/* HOOK(0x0043e430, Boss2_SpawnDebris, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (boss-2 debris burst, never reached) */
/* HOOK(0x0043e620, Boss2_DebrisUpdate, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (boss-2 debris, only via 0x43e430) */
/* HOOK(0x00440450, ScriptOp_SetXZ, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (camera script op, never reached) */
/* HOOK(0x00440f50, Obj_CullStoreTimer, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (stage object helper, never reached) */
/* HOOK(0x00440fc0, Obj_AnimPickA, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (stage object anim pick, never reached) */
/* HOOK(0x00441000, Obj_AnimPickB, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (stage object anim pick, never reached) */
/* HOOK(0x00441050, Obj_AnimPickC, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (stage object anim pick, never reached) */
/* HOOK(0x004410c0, Obj_AnimPickD, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (stage object anim pick, never reached) */
/* HOOK(0x004410e0, Obj_AnimPickE, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (stage object anim pick, never reached) */
/* HOOK(0x00441110, Obj_AnimPickF, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (stage object anim pick, never reached) */
/* HOOK(0x004463d0, Rank_DrawScreen, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (ranking screen, never reached) */
/* HOOK(0x00446430, Rank_DrawHeader, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (ranking screen, never reached) */
/* HOOK(0x004464b0, Rank_DrawRows, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (ranking screen, never reached) */
/* HOOK(0x00446620, Rank_ShowCaption0, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (ranking screen, never reached) */
/* HOOK(0x00447470, Midi_StreamPause, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (MIDI pause, never reached) */
/* HOOK(0x00447640, Midi_ResumeCurrent, 0) */  /* misc_unv_b6.c UNVERIFIED: unreachable by any recording (MIDI resume, never reached) */
