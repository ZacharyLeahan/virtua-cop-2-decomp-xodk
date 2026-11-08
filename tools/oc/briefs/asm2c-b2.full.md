## Project context (read this first)
This is the Virtua Cop 2 PC (1997) decompilation, a functional (not byte-matching) decomp.
- Original functions in the running PPJ2DD.EXE are replaced one at a time with clean C, via a hook DLL (vc2re.dll).
- Each replacement is proven equivalent by deterministic input replay. Both the per-tick game-state hash and the renderer draw-call stream must stay identical to the original.
- Repo: /path/to/virtua-cop-2-decomp on this machine (buildhost.example.org, the user's main machine: keep it light).
- All builds and Wine runs happen on the droplet root@203.0.113.12 (ssh works). Sync source with `rsync -a --delete --exclude extract --exclude build --exclude 'build*' --exclude .git` and touch the synced files so ninja rebuilds.

Read only what you need:
- docs/harness.md §2: the recipe for adding a replacement.
- docs/batch-agent.md: per-batch steps and context hygiene.
- The gotchas sections of docs/decomp-act.md (§3 and §4), docs/decomp-sys.md (§6) and docs/decomp-r3d.md (§4).
These gotchas are hard-won. The key ones:
- **Calling convention:** check it in the disassembly, not in Ghidra's guess.
- **Floating point:** keep the original x87 operation order. Use the precision pragma, and VF() for values the original stores and then reloads rounded. `__ftol` truncates via a 64-bit fistp.
- **Stale stack:** some originals read uninitialised stack slots. Use the naked-entry pattern to pass those values through.
- **Compiler flags:** -mpreferred-stack-boundary=2 and -fno-optimize-sibling-calls for game-logic files.
- **Baselines:** delete cached baselines after every rebuild.

Decompiled reference code is in extract/ghidra/decomp/ppj2dd.c on pro. It is huge: extract single functions with awk/grep by address, never cat it.
Names: append to re/symbols/names.csv (address,kind,name,comment,module), never rewrite it. Then run tools/progress.py.

## Context hygiene (cost matters)
- Never print whole large files or logs: redirect output to files and grep/tail them.
- Temporary files go in /path/to/virtua-cop-2-decomp/extract/tmp/<your label>/, never /tmp (headless opencode rejects paths outside the repo).
- Stay strictly in scope.

## Rules
- Don't git commit or push; the coordinator reviews and commits.
- Don't create or destroy droplets.
- Don't run Wine or builds on pro.
- Don't contact anyone.
- Don't edit files owned by other running batches (listed in your brief).

- The droplet is new (vc2-re-3) and has **no Ghidra**. Use extract/ghidra/decomp/ppj2dd.c on pro for decompiles, and on the droplet use
  `i686-w64-mingw32-objdump -d -M intel --start-address=0xA --stop-address=0xB /work/game/VCOP2/PROJECT/PPJ2DD.EXE` for disassembly.
- Addresses that are not 16-byte aligned may be mid-function entries or jump-table case bodies (see the 0x437b2c note in misc_b7.c). Check before hooking; skip them if they are not real function entries.

## Wave rules (4 agents run in parallel)
- Agents: fix-b5 (vc2-re-3 /work/lane-act :93), harness-cmd (vc2-re-3 /work/lane-rec :95), harness-poke (vc2-re-3 /work/lane-act :93),
  asm2c-b2 (vc2-re-3 /work/lane-rec :95) [this agent list is outdated: only the agents named in your task section are running now]. Use ONLY your own lane; never `wineserver -k` without your own WINEPREFIX.
- File ownership (edit only yours; shared append-only files: re/symbols/names.csv, docs/decomp-act.md §4 one-liners, re/claims.txt):
  fix-b5: misc_b25.c and the files holding the functions in its list + their hooks lines; harness-cmd: src/harness/input.c,
  new src/harness/wmcmd.c, tools/m1/*; harness-poke: new src/harness/poke.c, src/harness/vc2re.h; asm2c-b1: misc_b42.c,
  misc_b43.c, misc_b44.c. src/harness/main.c is shared by the two harness agents: add at most a few lines (one call site each).
- When you rsync the pro tree to your lane, other agents' in-progress files come along; if they break your build, exclude them in
  your droplet copy only and say so in your report.
- Bar for game code: `tools/act/verify.sh all` (no recording args = the 6 standard recordings) identical, plus `proving-ground-f2`
  and `proving-ground-f3` (f2 currently diverges at t5290 from Obj_MultiPart_Update until fix-b5 lands; that one is not your concern
  unless you are fix-b5). Check the `hooks (N)` count in your verify log. rm -rf <lane>/base after every rebuild.
- Harness changes must be inert when unused: with the feature off, all recordings replay identical to before (state + draw).
- Clean C is the goal (end target: portable C / WASM); naked asm only when C demonstrably diverges, keep C under #if 0 with reason.
- Time box about 1.5 h. Do not commit. Report in at most 200 words.

You are agent `asm2c-b2`, workspace /work/lane-rec on vc2-re-3 (root@203.0.113.12, Xvfb :95). Other agents run misc-b50/b52/b53
right now (files misc_b50.c, misc_b52.c, misc_b53.c and their lines in hooks_misc3.inc): exclude those from your droplet copy if
they break your build. You own misc_b33.c and misc_fix3.c.
## Task: replace verbatim naked-asm ports with clean C where possible
- misc_b33.c: 8 generator-made naked ports that re-plant original return addresses for callees reading dead stack slots.
- misc_fix3.c: 8 naked ports (Config_LoadIni 0x406090, Config_ReadBookKeep 0x406e40, Result_DrawPlayerStats414160, Result_Update
  0x414370, Hud_AllUpdate 0x414590, Obj_ClampPos_A 0x421a10, Obj_Init41f090, Obj_Init41f1e0); their old C is under #if 0 in
  misc_b42.c / misc_b25.c / act_obj.c (read-only reference for you; don't edit those files).
Lessons from asm2c-b1 (read its docs/decomp-act.md §4 line): several "stack residue" diagnoses were wrong and the real bug was a
plain C mistake (swapped globals); re-check the C against the disassembly before assuming residue. Real residue cases can often be
handled by a tiny naked stub that plants the value and calls a C body. Bar: `verify.sh all` (6 standard) + `verify.sh all
proving-ground-f2 proving-ground-f3 menus menu8 padhud`, identical; f2 may diverge at t5290 until fix-b5's change is in your copy
(it is on pro now). Report counts C / hybrid / asm and the reason for each remaining asm.

## RESUME NOTE (2026-11-09)
A previous agent with this label was stopped mid-task (usage limit). Its partial work is in the working tree and on the droplet lane:
inspect it first (your src files, re/claims.txt, logs in your lane dir / extract/tmp/<label>) and continue from there rather than
starting over. Coordinator state: fix-b5 is committed (pg-f2 identical now, so every recording should be identical with all hooks);
misc-b49/b50/b52 + trivial-b1 are being verified for commit. If a run gets killed with exit 137, re-run it alone (don't run two Wine
replays in one lane at once).
