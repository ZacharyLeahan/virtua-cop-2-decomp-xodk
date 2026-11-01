/* Lane SYS: asset loaders, task/event system, input decode. Same HOOK() format as hooks.inc; keep sorted by address. */
HOOK(0x004265f0, Task_InitPools, 0)                 /* task_alloc.c */
HOOK(0x00426680, EvNode_Pop, 0)                     /* task_alloc.c */
HOOK(0x004266c0, EvNode_Push, 0)                    /* task_alloc.c */
HOOK(0x00426700, EvList_Append, 0)                  /* task_alloc.c */
HOOK(0x00426730, EvNode_SplitAfter, 0)              /* task_alloc.c */
HOOK(0x00426770, Event_Alloc, 0)                    /* task_alloc.c */
HOOK(0x00426890, Task_Free, 0)                      /* task_alloc.c */
HOOK(0x00426960, EvList_Compact, 0)                 /* task_alloc.c */
HOOK(0x00426b90, File_OpenBin, 0)                   /* loaders_file.c */
HOOK(0x00426c40, File_ReadRequests, 0)              /* loaders_file.c */
HOOK(0x0041a400, Asset_Init, 0)                     /* loaders_file.c */
HOOK(0x0041a490, Asset_LoadFile, 0)                 /* loaders_file.c */
HOOK(0x0041a540, Gfs_PollStatus, 0)                 /* loaders_file.c */
HOOK(0x0041a5a0, Asset_RememberHandle, 0)           /* loaders_file.c */
HOOK(0x0041a5e0, Asset_LoadMot, 0)                  /* loaders_file.c */
HOOK(0x0041a610, Asset_LoadModelPack, 0)            /* loaders_file.c */
HOOK(0x0041a650, Asset_LoadTexPack, 0)              /* loaders_file.c */
HOOK(0x0041a660, Asset_LoadCamMov, 0)               /* loaders_file.c */
HOOK(0x0041a690, Asset_LoadSoundSet, 0)             /* loaders_file.c */
HOOK(0x0041a6d0, Asset_LoadScene, 0)                /* loaders_file.c */
HOOK(0x0041a750, Asset_LoadCommon, 0)               /* loaders_file.c */
HOOK(0x0041a790, Asset_LoadWithRemember, 0)         /* loaders_file.c */
HOOK(0x0041a7c0, Asset_QueuePush, 0)                /* loaders_file.c */
HOOK(0x0041a830, Asset_QueuePump, 0)                /* loaders_file.c */
HOOK(0x0040a630, Tex_LoadPack, 0)                   /* loaders_file.c */
HOOK(0x0040bdf0, Input_PollHw, 0)                   /* input_decode.c */
HOOK(0x0040beb0, Input_Update, 0)                   /* input_decode.c */
HOOK(0x0040bfe0, Input_DecodePort, 0)               /* input_decode.c */
HOOK(0x0040c1a0, Input_DecPad, 0)                   /* input_decode.c */
HOOK(0x0040c1d0, Input_DecMouse, 0)                 /* input_decode.c */
HOOK(0x0040c210, Input_DecAnalog, 0)                /* input_decode.c */
HOOK(0x0040c270, Input_DecGun, 0)                   /* input_decode.c */
HOOK(0x0040c310, Cursor_UpdatePad, 0)               /* input_decode.c */
HOOK(0x0040c480, Cursor_UpdateMouse, 0)             /* input_decode.c */
HOOK(0x0040c5e0, Cursor_UpdateGun, 0)               /* input_decode.c */
HOOK(0x0040c6e0, Cursor_UpdateNone, 0)              /* input_decode.c */
HOOK(0x0040c700, Input_ResetPorts, 0)               /* input_decode.c */
HOOK(0x0040c730, Input_ResetPort, 0)                /* input_decode.c */
HOOK(0x0040cac0, Input_PortLazyInit, 0)             /* input_decode.c */
HOOK(0x0040d200, Input_InitCursorStyle, 0)          /* input_decode.c */
HOOK(0x0040d3c0, Input_ClearTable, 0)               /* input_decode.c */
HOOK(0x00426a50, Input_PollDevices, 0)              /* input_decode.c */
HOOK(0x00432840, Input_ReadPort, 0)                 /* input_decode.c */
HOOK(0x00409cb0, PgStg_LoadAll, 0)                  /* loaders_pgstg.c */
HOOK(0x00409d50, PgStg_FreeAll, 0)                  /* loaders_pgstg.c */
HOOK(0x00409d80, PgStg_LoadDll, 0)                  /* loaders_pgstg.c */
HOOK(0x0041e120, PgStg_BuildList, 0)                /* loaders_pgstg.c */
HOOK(0x00436e30, Game_ModeDispatch, 0)              /* mode_dispatch.c */
HOOK(0x00436e50, Port_SoftResetCombo, 0)            /* mode_dispatch.c */
HOOK(0x00436e70, Mode_CheckSoftReset, 0)            /* mode_dispatch.c */
HOOK(0x00436ec0, Mode_SoftReset, 0)                 /* mode_dispatch.c */
HOOK(0x00446390, Mode_Boot, 0)                      /* mode_dispatch.c */
HOOK(0x0042e7e0, Mode_LogoInit, 0)                  /* mode_dispatch.c */
HOOK(0x0042e8b0, Mode_Logo, 0)                      /* mode_dispatch.c */
HOOK(0x004109e0, Mode_TitleInit, 0)                 /* mode_dispatch.c */
HOOK(0x00410a90, Mode_Title, 0)                     /* mode_dispatch.c */
HOOK(0x004326d0, Mode_DemoInit, 0)                  /* mode_dispatch.c */
HOOK(0x00432740, Mode_Demo, 0)                      /* mode_dispatch.c */
HOOK(0x00425240, Mode_Arcade, 0)                    /* mode_dispatch.c */
HOOK(0x0043ae50, Mode_MenuInit, 0)                  /* mode_dispatch.c */
HOOK(0x0043b000, Mode_Menu, 0)                      /* mode_dispatch.c */
HOOK(0x0042bd80, Mode_StageLoad, 0)                 /* mode_dispatch.c */
HOOK(0x0042bdf0, Mode_StagePlay, 0)                 /* mode_dispatch.c */
HOOK(0x00424ea0, Arc_CommonTick, 0)             /* mode_arcade.c */
HOOK(0x00424980, Arc_Init, 0)                   /* mode_arcade.c */
HOOK(0x00423870, Arc_MenuInit, 0)               /* mode_arcade.c */
HOOK(0x004238e0, Arc_Menu, 0)                   /* mode_arcade.c */
HOOK(0x00426cd0, Arc_CourseIntro, 0)            /* mode_arcade.c */
HOOK(0x00426e10, Arc_CourseIntroWait, 0)        /* mode_arcade.c */
HOOK(0x00424a20, Arc_StageSetup, 0)             /* mode_arcade.c */
HOOK(0x0043a920, Arc_PlayersStart, 0)           /* mode_arcade.c */
HOOK(0x0043aaa0, Arc_PreRoll, 0)                /* mode_arcade.c */
HOOK(0x00424ab0, Arc_PlayInit, 0)               /* mode_arcade.c */
HOOK(0x00424b10, Arc_Play, 0)                   /* mode_arcade.c */
HOOK(0x00424bc0, Arc_PlayerTick, 0)             /* mode_arcade.c */
HOOK(0x0041df10, Arc_EndInit, 0)                /* mode_arcade.c */
HOOK(0x0041dfe0, Arc_End, 0)                    /* mode_arcade.c */
HOOK(0x00424cb0, Arc_ContinueInit, 0)           /* mode_arcade.c */
HOOK(0x00424d00, Arc_Continue, 0)               /* mode_arcade.c */
HOOK(0x00424d80, Arc_GameOverInit, 0)           /* mode_arcade.c */
HOOK(0x00424df0, Arc_GameOver, 0)               /* mode_arcade.c */
HOOK(0x0040e7e0, Arc_NameEntryInit, 0)          /* mode_arcade.c */
HOOK(0x0040e860, Arc_NameEntry, 0)              /* mode_arcade.c */
HOOK(0x00424e60, Arc_State20, 0)                /* mode_arcade.c */
HOOK(0x00424e20, Arc_Exit, 0)                   /* mode_arcade.c */
HOOK(0x00424f70, Arc_BgLoadInit, 0)             /* mode_arcade.c */
HOOK(0x00424fb0, Arc_BgLoad, 0)                 /* mode_arcade.c */
HOOK(0x00425000, Arc_ResultsInit, 0)            /* mode_arcade.c */
HOOK(0x00425100, Arc_Results, 0)                /* mode_arcade.c */
HOOK(0x00424c40, Arc_EndCard, 0)                /* mode_arcade.c */
HOOK(0x00410e50, Title_State0, 0)                   /* mode_dispatch.c */
HOOK(0x00410f10, Title_State1, 0)                   /* mode_dispatch.c */
HOOK(0x00416c30, Demo_State0, 0)                    /* mode_dispatch.c */
HOOK(0x00416d20, Demo_State1, 0)                    /* mode_dispatch.c */
HOOK(0x00409650, Demo_State2, 0)                    /* mode_dispatch.c */
HOOK(0x004096b0, Demo_State3, 0)                    /* mode_dispatch.c */
HOOK(0x00432800, Demo_State4, 0)                    /* mode_dispatch.c */
HOOK(0x0040d300, Cursor_DrawBoth, 0)               /* input_decode.c */
HOOK(0x0040d330, Cursor_DrawSprite, 0)             /* input_decode.c */
HOOK(0x0040d4a0, Cursor_SpritesStep, 0)            /* input_decode.c */
HOOK(0x0040d540, Cursor_SpritesDraw, 0)            /* input_decode.c */
HOOK(0x0040ebe0, Hud_Box0, 0)                      /* input_decode.c */
HOOK(0x00424750, Arc_NameEntrySetup, 0)            /* mode_arcade.c */
// ---- UNVERIFIED: replacements written but not proven by replay (not exercised by the recordings, or added after the
// last full run). Move a line up only after tools/sys/verify.sh SYS passes with it. ----
// HOOK(0x0040ec60, Hud_Box1, 0)                      /* input_decode.c */
// HOOK(0x004247b0, Arc_NameEntryTick, 0)             /* mode_arcade.c */
// HOOK(0x00417db0, Arc_RankInit, 0)                  /* mode_arcade.c */
// HOOK(0x00417f50, Arc_RankTick, 0)                  /* mode_arcade.c */
// HOOK(0x00446e70, File_MapWhole, 0)                  /* loaders_mids.c */
// HOOK(0x00446fd0, Mids_Parse, 0)                     /* loaders_mids.c */
// HOOK(0x004471d0, Mids_ConvertBlock, 0)              /* loaders_mids.c */
// HOOK(0x004472d0, Mids_Free, 0)                      /* loaders_mids.c */
// HOOK(0x00437ff0, Snd_LoadWvp, 0)                    /* loaders_wvp.c (UNVERIFIED beyond the no-DirectSound early-out) */
// HOOK(0x0040c830, Input_PortStep, 0)                 /* input_decode.c */
// HOOK(0x0040c7d0, Input_PlayersUpdate, 0)            /* input_decode.c */
// HOOK(0x0040c8c0, Input_PortAttract, 0)              /* input_decode.c */
