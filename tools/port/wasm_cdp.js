// droplet only (node from emsdk): drive headless Chrome over the DevTools protocol in REAL time (no virtual time), for the wasm port.
// usage: node wasm_cdp.js <cdp-port> <url> <seconds> <outdir> [shotEverySecs]
// writes <outdir>/console.log, <outdir>/page_<n>.png (Page.captureScreenshot) and every PNG the game wrote into MEMFS /shots (VC2_SHOT_DIR=/shots).
const fs = require('fs');
const [port, url, secs, outdir, every] = [process.argv[2], process.argv[3], +process.argv[4], process.argv[5], +(process.argv[6] || 0)];
fs.mkdirSync(outdir, { recursive: true });
const clog = fs.createWriteStream(outdir + '/console.log');
const sleep = ms => new Promise(r => setTimeout(r, ms));
(async () => {
  let tgt;
  for (let i = 0; i < 100 && !tgt; i++) { try { tgt = await (await fetch(`http://127.0.0.1:${port}/json/new?about:blank`, { method: 'PUT' })).json(); } catch (e) { await sleep(200); } }
  const ws = new WebSocket(tgt.webSocketDebuggerUrl);
  await new Promise(r => ws.onopen = r);
  let id = 0; const pend = {};
  ws.onmessage = ev => {
    const m = JSON.parse(ev.data);
    if (m.id && pend[m.id]) { pend[m.id](m); delete pend[m.id]; }
    else if (m.method === 'Runtime.consoleAPICalled') clog.write(m.params.args.map(a => a.value !== undefined ? a.value : a.description).join(' ') + '\n');
    else if (m.method === 'Runtime.exceptionThrown') clog.write('EXCEPTION ' + JSON.stringify(m.params.exceptionDetails.exception && m.params.exceptionDetails.exception.description || m.params.exceptionDetails.text) + '\n');
  };
  const send = (method, params = {}) => new Promise(r => { const i = ++id; pend[i] = r; ws.send(JSON.stringify({ id: i, method, params })); });
  const ev = async expr => { const r = await send('Runtime.evaluate', { expression: expr, returnByValue: true, awaitPromise: true }); return r.result && r.result.result && r.result.result.value; };
  await send('Runtime.enable'); await send('Page.enable');
  await send('Emulation.setDeviceMetricsOverride', { width: 800, height: 700, deviceScaleFactor: 1, mobile: false });
  await send('Page.navigate', { url });
  const t0 = Date.now(); let n = 0, next = every ? every * 1000 : 1e18;
  const grab = async name => { const r = await send('Page.captureScreenshot', { format: 'png' }); fs.writeFileSync(`${outdir}/${name}.png`, Buffer.from(r.result.data, 'base64')); };
  while (Date.now() - t0 < secs * 1000) {
    await sleep(500);
    if (Date.now() - t0 >= next) { await grab('page_' + (n++)); next += every * 1000; }
    if (await ev('window.vc2_exited === true')) break;
  }
  await grab('page_final');
  const list = await ev(`(()=>{try{return Module.FS.readdir('/shots').filter(f=>f.endsWith('.png'))}catch(e){return []}})()`) || [];
  for (const f of list) {
    const b64 = await ev(`(()=>{const d=Module.FS.readFile('/shots/${f}');let s='';for(let i=0;i<d.length;i+=32768)s+=String.fromCharCode.apply(null,d.subarray(i,i+32768));return btoa(s)})()`);
    if (b64) fs.writeFileSync(`${outdir}/${f}`, Buffer.from(b64, 'base64'));
  }
  const extra = await ev('window.vc2_stats ? JSON.stringify(window.vc2_stats()) : ""');
  if (extra) clog.write('STATS ' + extra + '\n');
  clog.end(); ws.close(); process.exit(0);
})().catch(e => { console.error(e); process.exit(1); });
