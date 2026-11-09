// vc2port WASM pre-js. Under node: mount the host game install ($VC2_GAMEDIR_HOST, default /work/game/VCOP2) read-write at /game
// with NODEFS and forward VC2_* / SDL_* environment variables. In a browser nothing is mounted here: the page fills /game (MEMFS,
// user-uploaded files; see docs/port.md "WASM") before calling main.
Module['preRun'] = Module['preRun'] || [];
Module['preRun'].push(function () {
  (Module['vc2env'] || '').split(',').filter(Boolean).forEach(function (kv) { var i = kv.indexOf('='); ENV[kv.slice(0, i)] = kv.slice(i + 1); });
  if (typeof process !== 'undefined' && process.versions && process.versions.node) {
    FS.mkdir('/game');
    FS.mount(NODEFS, { root: process.env.VC2_GAMEDIR_HOST || '/work/game/VCOP2' }, '/game');
    FS.mkdir('/host');   /* wasm-replay: the whole host fs at /host (recording, per-run install, output dir, e.g. VC2_INPUT=/host/work/recordings/x/input.vc2i) */
    FS.mount(NODEFS, { root: '/' }, '/host');
    for (const k of Object.keys(process.env)) if (/^(VC2_|SDL_)/.test(k) && k !== 'VC2_GAMEDIR_HOST') ENV[k] = process.env[k];
  }
});
