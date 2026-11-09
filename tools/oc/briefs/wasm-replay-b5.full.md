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


## Port context (batch 5, M6)
Read docs/port.md first (sections: Port replay, port-fix, WASM, wasm-b2). State at HEAD: the native port `vc2port` (cmake -DVC2_PORT=ON, gcc -m32)
replays all 14 recordings identical (state + draw) to the Wine original via tools/port/verify_port.sh (baselines + nc_residue on vc2-re-4:
BASES=/work/port-plat/m1/runs NCRES=/work/port-plat/nc RECS=/work/recordings M1_ROOT=/work/port-plat/m1; see /work/port-plat/allverify.sh for the
exact invocation). The WASM build (emsdk 3.1.74 in /work/emsdk on vc2-re-3; -DVC2_WASM=ON; tools/port/sync_wasm.sh, run_wasm_cdp.sh) plays title ->
arcade stage 1 in headless Chrome, but most 3D ground/buildings are missing (~300 polys/frame vs ~700 native). Code that differs between native
and wasm sits under VC2_WASM, and can be compiled natively with -DVC2_PORTC (portable C for naked asm) / -DVC2_PORTNC (near-clip C).
Ground rules:
- The hook build (vc2re.dll) must stay bit-identical: port-only code behind #ifdef or in src/port/. List every shared src/game file you edit.
- The default native port (no PORTC/PORTNC) must keep replaying identical: re-run verify_port.sh on arcade-stage1 + menus before you finish.
- Game data is never committed or published (no data, screenshots, audio in the repo). Builds/runs only on the droplets, never on pro.
- Wine lanes /work/lane-* are not to be used by you (the coordinator's). Never kill processes you didn't start.

## Wave rules (2 agents run in parallel)
- wasm-render: vc2-re-4 (root@203.0.113.11): native work dir /work/port-render (copy /work/port-plat/repo setup; use port-plat's baselines read-only), Xvfb :97.
  If you need a wasm build too, ask in your report (emsdk is on vc2-re-3 only) or install emsdk 3.1.74 in /work/emsdk on vc2-re-4.
- wasm-replay: vc2-re-3 (root@203.0.113.12): /work/port-wasm, Xvfb :98. Wine baselines: copy port-plat's pb-* dirs and nc/ from vc2-re-4
  (scp via pro is fine for a few MB, or droplet-to-droplet if keys allow) — never re-make them in /work/lane-*.
- File ownership: wasm-render owns VC2_WASM/VC2_PORTC/VC2_PORTNC #ifdef edits in src/game (incl. r3d_*.c, r3d.h), src/render/*.
  wasm-replay owns src/port/core_wasm*.c|inc, wasm_*.js|html|h, cmake/port_wasm.cmake, tools/port/*wasm*, and wasm-only parts of core_replay.c
  (mark with /* wasm-replay */). Shared (minimal, marked): src/port/core.c, port.h. Each appends its own section to docs/port.md.
- Leave no background watchers running. Time box about 2.5 h. Do not commit. Report in at most 250 words.

## Task (agent `wasm-replay`): replay proof for the WASM build
1. Build the replay mode into the wasm build: same env-style options as native (VC2_INPUT, VC2_HASHOUT, wmcmd/pokes, NCRES) passed via URL params or
   Module args; the HGL draw hashing must work without real GL, so add a headless path: a null HGL backend that only hashes slot calls (no WebGL),
   runnable under node with NODEFS mounts for the game dir, the recording and the output dir. Output hashes.bin/draw.bin in the native format.
2. tools/port/verify_wasm.sh REC...: build (optional) + node replay + tools/replay_diff.py against the Wine baseline (same exclusion list as native).
3. Run arcade-stage1, menus, freeplay-beginner; report first divergent state tick and draw call per recording, and a short diagnosis of the first
   divergence (compare with a native -DVC2_PORTC -DVC2_PORTNC run if helpful; the other agent is fixing render C natively in parallel, so don't
   fix src/game portable C yourself, just report the function).
4. Measure: node replay ticks/s, and in Chrome the per-tick cost; note whether long double soft-float or EMULATE_FUNCTION_POINTER_CASTS dominate (a
   quick profile), and try -sEMULATE_FUNCTION_POINTER_CASTS=0 if the call sites allow it. Document in docs/port.md ("wasm-replay").
