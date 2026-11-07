# Pause state (2026-11-07)

Paused at the user's request ("wrap up until 3am Sunday"). Droplet vc2-re-2 is destroyed; main is clean.

- **Progress:** 1048/1588 fns done (66.0%, 66.8% of bytes), 28 unverified/parked. Every committed batch
  (misc-b19..b38, b40) was verified identical on all 5 recordings against most of HEAD at the time.
- **First step on resume:** one combined `tools/act/verify.sh all` on HEAD (no batch has run against the exact final HEAD).
- **Interrupted:** misc-b42 (19 hooks, 0x406000-0x415000) is on branch `wip/misc-b42`. freeplay-all diverges at tick
  72458 (mode 7, draw too); the bisect had narrowed it to 5 of 10 hooks. Finish the bisect, park the culprit, re-verify, merge.
- **Coverage-driven todo is exhausted** apart from b42: the remaining ~490 todo functions are never reached by the 5 recordings.
  Next: new recordings that reach them (2P, continue/game over, options/menus, ranking, sound paths), or write them
  unverified. Also: parked functions (Obj_ClampPos_A, Obj_Init41f090/41f1e0, WinMain, MainWndProc, ...), C rewrites of
  naked-asm ports (misc-b33 has 8), retire the 0x437b2c hook now that 0x437b00 is hooked whole.
- **New droplet:** `tools/wine/setup-droplet.sh` + `tools/wine/setup-lanes.sh` (game from extract/fs, recordings from
  extract/recordings). Brief generator pattern: tools/oc/briefs/misc-b19.full.md (lane-act) / misc-b20.full.md (lane-sys).
