## Project context (read this first)
This is the Virtua Cop 2 PC (1997) decompilation, a functional (not byte-matching) decomp.
- Original functions in the running PPJ2DD.EXE are replaced one at a time with clean C, via a hook DLL (vc2re.dll).
- Each replacement is proven equivalent by deterministic input replay. Both the per-tick game-state hash and the renderer draw-call stream must stay identical to the original.
- Repo: /path/to/virtua-cop-2-decomp on this machine (buildhost.example.org, the user's main machine: keep it light).
- All builds and Wine runs happen on the droplet named in your task section (ssh works). Sync source with `rsync -a --delete --exclude extract --exclude build --exclude 'build*' --exclude .git` and touch the synced files so ninja rebuilds.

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


## Context (batch 6)
Read docs/port.md first (Port replay, port-fix, WASM, wasm-render, wasm-replay, Web builds). The native port replays all 14 recordings identical to
Wine; the WASM build (-O0) replays menus identical and arcade-stage1 to t1300. Web builds are live: GitHub Pages (auto from main) and a private host.
Droplets are FRESH (the old ones with baselines are gone). Provisioned by the coordinator: game install /work/game (CD data track: VCOP2/{PROJECT,BIN,SE}),
recordings /work/recordings/<rec>/ (input.vc2i, vcop2.ini, wmcmd.txt, pokes.txt), a repo export /work/src (HEAD; rsync the live tree from pro for
your work: `rsync -a --exclude extract --exclude 'build*' --exclude .git`), emsdk 3.1.74 in /work/emsdk, gcc-multilib + libsdl2-dev:i386, Xvfb.
vc2-re-5 also has Wine (/work/wine/prefix) and lanes /work/lane-act (:93), /work/lane-sys (:94) from tools/wine/setup-lanes.sh.
Ground rules:
- The hook build (vc2re.dll) must stay bit-identical: port-only code behind #ifdef VC2_PORT/VC2_WASM or in src/port/; list every shared src/game file you edit.
- The default native port must keep replaying identical where baselines exist; WASM menus must stay identical.
- Game data is never committed or published. Builds/runs only on the droplets, never on pro.

## Wave rules (2 agents run in parallel)
- wasm-exact: vc2-re-5 (root@203.0.113.16), work dirs under /work (Wine lanes are yours on this droplet), Xvfb :93..:96.
- web-opt: vc2-re-6 (root@203.0.113.15), work dirs under /work, Xvfb :97.
- File ownership: wasm-exact owns VC2_WASM/VC2_PORTC/VC2_PORTNC #ifdef edits in src/game (incl. r3d_*), src/port/core_replay.c, tools/port/verify_port.sh,
  wine_baseline.sh, nc_residue.py, port_exclude.txt. web-opt owns tools/gen_port_calls.py, src/generated/port_*, new tools/port/check_call_abi.py,
  src/port/core_wasm*.c|inc, wasm_*.js|html|h, cmake/port_wasm.cmake, .github/workflows/pages.yml, tools/port/*wasm*. Shared (minimal, marked
  with your label): src/port/core.c, port.h. Each appends its own section to docs/port.md.
- Leave no background watchers running. Time box about 3 h. Do not commit. Report in at most 250 words.

## Task (agent `web-opt`): safe optimised WASM build + saved settings/scores
1. ABI bug (docs/port.md "Web builds"): callers pass narrow arguments through 32-bit `CALL(...)` prototypes (e.g. B26_RECT -> re_Hud_DrawSpriteRect(int16_t..));
   clang's wasm ABI lets an optimised callee assume int8/int16/bool params are already extended, so -O1/-O2 builds diverge (draw from t730 on menus).
   Write tools/port/check_call_abi.py: for every CALL/function-pointer use of an exe address that resolves to a re_ function, compare the call's
   parameter types with the callee's declared types (parse src/game prototypes); list mismatches involving narrow types (and return types).
   Fix them without touching the hook build: preferred: the port call generator (tools/gen_port_calls.py -> src/generated/port_*) routes such
   targets through generated VC2_PORT-only wrappers that take 32-bit args and narrow explicitly before calling re_X (also for function-pointer table
   entries / port_resolve). Avoid editing src/game.
2. Prove it differentially (no Wine needed): build wasm at -O0 (reference) and -O2; replay all 14 recordings in both via the replay mode under node
   (VC2_INPUT, VC2_HASHOUT, VC2_HEADLESS=1, wmcmd/pokes; see tools/port/verify_wasm.sh) and compare hashes.bin + draw.bin with tools/replay_diff.py
   (-O2 vs -O0). Bar: identical on all 14. Then measure ms/tick at -O0 vs -O2 (node, and a Chrome number if handy), and consider -O3 / dropping
   -sASSERTIONS. Switch cmake/port_wasm.cmake + .github/workflows/pages.yml to the fastest proven level.
3. Saved settings and scores in the browser: find which files the game writes (vcop2.ini via Config_SaveIni, ranking/bookkeeping files, anything
   else under PROJECT) and persist them in IndexedDB: restore into MEMFS before main, save after writes (e.g. FS.trackingDelegate onCloseFile, plus
   on visibilitychange/pagehide). Must work in both page modes (bundled game/manifest.json and player's own folder). Test in headless Chrome:
   change a setting / finish a run, reload, check it persisted.
Document in docs/port.md ("web-opt").
