// for: task NB
// The bridge in the real desktop app (task NB, N2c), on Linux: Electron with desktop/main.js, the engine (alengine) on
// its null device (AL_ENGINE_TEST=1), the Fractals song. The switch on, Play: the engine plays the song (status says
// playing, sound reaches its device), the web output is muted; Stop stops the engine; the switch off brings the web
// output back and stops the engine. 'Does it work' checks only.
// Quitting (the user's report of 30 Nov: the test app did not quit): while the engine plays, Quit ends the app and the
// engine within 2 s; with unsaved changes the save question comes and a second Quit quits; a hung engine (SIGSTOP) is
// killed; a page that does not answer is not waited for; closing the last window ends both too.
//   xvfb-run -a node tools/native-lab/nb_electron_check.js <electron> <alengine> [desktop dir]
// The PACKAGED app (task NB, 30 Nov: native-app-9 had no bridge): <the packaged app's executable> - --packaged
//   runs the built app as it is (its own app.asar, Resources/bin/alengine), no repo paths, and checks first that
//   'al:native-available' says engine, bridge and feeder, and that the settings folder is '<appData>/AudioLab Studio'.
const { _electron } = require('playwright');
const path = require('path'), os = require('os'), fs = require('fs');
const [exe, eng, dirArg] = process.argv.slice(2);
const ROOT = path.join(__dirname, '..', '..'), PACKAGED = dirArg === '--packaged', DIR = PACKAGED ? null : path.resolve(dirArg || path.join(ROOT, 'desktop'));
// the repo layout: electron <desktop dir>, the engine named by AL_ENGINE; packaged: the app alone, it finds its own engine
const launch = ud => _electron.launch({ executablePath: exe, args: PACKAGED ? ['--no-sandbox'] : ['--no-sandbox', DIR],
  env: Object.assign({ ...process.env, XDG_CONFIG_HOME: ud, HOME: ud, AL_ENGINE_TEST: '1' }, PACKAGED ? {} : { AL_ENGINE: path.resolve(eng) }) });
const sleep = ms => new Promise(r => setTimeout(r, ms));
const { execSync } = require('child_process');
const alive = pid => { if (!pid) return false; try { process.kill(pid, 0); } catch (e) { return false; } try { return !/^Z/.test(execSync('ps -o stat= -p ' + pid).toString().trim()); } catch (e) { return false; } };
const engPids = () => { try { return execSync('pgrep -x alengine').toString().trim().split(/\s+/).map(Number).filter(Boolean); } catch (e) { return []; } };
async function bothGone(mainPid, pids, ms) { const t0 = Date.now(); while (Date.now() - t0 < ms && (alive(mainPid) || pids.some(alive))) await sleep(50); return { ms: Date.now() - t0, main: alive(mainPid), engine: pids.filter(alive) }; }
// starts the app with Fractals, the native engine on and playing; returns { app, page, R, mainPid, pids }
async function startPlaying(ud) {
  const app = await launch(ud);
  const page = await app.firstWindow();
  await page.waitForFunction(() => window.AudioLab && window.audiolabHost && window.audiolabHost.ready && window.audiolabHost.ready(), null, { timeout: 120000 });
  const R = c => page.evaluate(c => AudioLab.run(c), c);
  await R('ensureCtx()'); await page.evaluate(() => window.nbToggle());
  for (let i = 0; i < 60 && !(await R('NBE.on&&NBE.info?1:0')); i++) await sleep(250);
  await R('pos=0;toggle()'); await sleep(1500);
  const st = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status'));
  return { app, page, R, mainPid: app.process().pid, pids: engPids(), playing: !!(st && st.playing) };
}
const res = []; const check = (ok, what, x) => { res.push(!!ok); console.log((ok ? 'ok   ' : 'FAIL ') + what + (x === undefined ? '' : '  ' + JSON.stringify(x).slice(0, 500))); };
(async () => {
  if (!PACKAGED) {
    fs.mkdirSync(path.join(DIR, 'app'), { recursive: true });
    fs.copyFileSync(path.join(ROOT, 'index.html'), path.join(DIR, 'app', 'index.html'));
    fs.copyFileSync(path.join(ROOT, 'native', 'bridge', 'engine-bridge.js'), path.join(DIR, 'app', 'engine-bridge.js'));   // as sync-app.js does
  }
  const ud = fs.mkdtempSync(path.join(os.tmpdir(), 'alnb-'));
  const app = await launch(ud);
  try {
    const page = await app.firstWindow(); const errs = [];
    // what the packaged app can load, and where its settings are (they must not move with a new app name)
    const av = await page.evaluate(() => window.audiolabDesktop && window.audiolabDesktop.nativeEngine && window.audiolabDesktop.nativeEngine.available()).catch(e => ({ error: String(e) }));
    const where = await app.evaluate(({ app }) => ({ userData: app.getPath('userData'), appData: app.getPath('appData'), name: app.getName(), packaged: app.isPackaged, resources: process.resourcesPath }));
    check(av && av.engine && av.bridge && av.feeder, (PACKAGED ? 'packaged app' : 'repo layout') + ": 'al:native-available' says engine, bridge and feeder", { av, name: where.name, packaged: where.packaged });
    // task RN (5 Dec 2026): the app 'Fortuan 4:2:1 Alpha' has its own folder (a copy of '<appData>/AudioLab Studio' on its first start); any other name keeps the old one
    const rnF = /^fortuan( 4[-:]2[-:]1 alpha)?$/i.test(String(where.name || '').trim())   /* 14 Dec 2026: the shown name is just 'Fortuan' (desktop/rn-rename.js) */ ? 'Fortuan 4-2-1 Alpha' : 'AudioLab Studio';
    check(where.userData === path.join(where.appData, rnF), 'the settings folder is <appData>/' + rnF + ' (task RN: Fortuan 4-2-1 Alpha for the new app, AudioLab Studio before)', where);
    page.on('pageerror', e => errs.push(String(e).slice(0, 300)));
    await app.context().addInitScript(require(path.join(ROOT, 'tools', 'test-songs', 'alsong.js')).initScript());
    await page.reload();
    await page.waitForFunction(() => window.AudioLab && window.AudioLab.version && window.audiolabHost && window.audiolabHost.ready && window.audiolabHost.ready(), null, { timeout: 120000 });
    const R = c => page.evaluate(c => AudioLab.run(c), c);
    await page.evaluate(() => { const r = document.getElementById('liteNote'); if (r) r.remove(); return AudioLab.run('openDemoFractals()'); });
    await sleep(9000);
    check(await page.evaluate(() => !!(window.audiolabDesktop && window.audiolabDesktop.nativeEngine)), 'the shell offers the native engine (test mode)');
    await R('ensureCtx()');
    await page.evaluate(() => window.nbToggle());
    for (let i = 0; i < 60 && !(await R('NBE.on&&NBE.info?1:0')); i++) await sleep(250);
    const info = await R('JSON.stringify(NBE.info)');
    check(await R('NBE.on?1:0') && info && JSON.parse(info).ok, 'the switch: the engine starts and takes the song', info && JSON.parse(info));
    await R('pos=16;toggle()'); await sleep(4000);
    const st = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status'));
    check(st && st.playing && st.peak > 0.02 && st.beat > 16, 'Play: the engine plays the song from the playhead', st && { playing: st.playing, beat: st.beat, peak: st.peak, source: st.source });
    check(await R('MON.out.gain.value<0.01?1:0'), 'the web output is muted while the engine plays');
    // task NB, meters from the engine (alengine 0.14): while it plays, the track and master analysers answer with the engine's data
    {
      await sleep(500);
      const mj = await R("(()=>{const r={lines:NBM.lines,live:nbMLive(),port:typeof NBEP==='object'?NBEP.n:-1};let best=null,bp=0;for(const[id,v]of NBM.t){const p=Math.max(v[0],v[1]);if(p>bp&&NODES.get(id)){bp=p;best=id}}r.track=best;r.enginePk=bp;" +
        "if(best){const N=NODES.get(best),a=new Float32Array(N.aL.fftSize),b=new Float32Array(N.aR.fftSize);N.aL.getFloatTimeDomainData(a);N.aR.getFloatTimeDomainData(b);const v=NBM.t.get(best);let pa=0,pb=0;for(const x of a)pa=Math.max(pa,Math.abs(x));for(const x of b)pb=Math.max(pb,Math.abs(x));r.readL=pa;r.readR=pb;r.wantL=v[0];r.wantR=v[1]}" +
        "const m=new Float32Array(anL.fftSize);anL.getFloatTimeDomainData(m);let pm=0;for(const x of m)pm=Math.max(pm,Math.abs(x));r.masterRead=pm;" +
        "const z=ctx.createAnalyser();z.fftSize=4096;z.smoothingTimeConstant=0;outBus.connect(z);const f=new Float32Array(2048);z.getFloatFrequencyData(f);let fm=-1e9;for(const x of f)if(x>fm)fm=x;r.specMaxDb=Math.round(fm);try{outBus.disconnect(z)}catch(e){}" +
        "r.hook=NB_HOOKS.meters&&NB_HOOKS.meters();if(r.hook){r.lufsM=r.hook.lufsM;r.tp=r.hook.truePeakDb;delete r.hook.tracks}return JSON.stringify(r)})()");
      const m = mj ? JSON.parse(mj) : {};
      check(m.lines > 10 && m.port > 10 && m.live && m.track && Math.abs(m.readL - m.wantL) < 1e-6 && Math.abs(m.readR - m.wantR) < 1e-6 && m.masterRead > 0.01 && m.specMaxDb > -60 && m.lufsM > -60,
        'meters from the engine: a track\'s analysers read its engine peak, the master\'s read the engine\'s samples and spectrum, LUFS comes through, the meter events come on the page\'s own port (task NB evport)', m);
    }
    // for: task NB H29 (alengine 0.24): lane J's timing nudge goes into the scene (nudgeUs per node, the early shift as nudgeLeadUs)
    {
      const nj = await R("(()=>{const T=S.tracks.filter(t=>t.kind!=='group'&&t.kind!=='return');if(T.length<2)return '{}';const a=T[0],b=T[1],o0=a.ltNg,o1=b.ltNg;a.ltNg=0;b.ltNg=-5;let r={};try{const sc=nbScene().scene,f=t=>(sc.nodes.find(n=>n.id===String(t.id))||{}).nudgeUs;r={a:f(a),b:f(b),lead:sc.nudgeLeadUs};b.ltNg=3;const s2=nbScene().scene;r.late=(s2.nodes.find(n=>n.id===String(b.id))||{}).nudgeUs;r.lead2=s2.nudgeLeadUs}finally{a.ltNg=o0;b.ltNg=o1}return JSON.stringify(r)})()");
      const n = nj ? JSON.parse(nj) : {};
      check(n.a === 5000 && n.b === undefined && n.lead === 5000 && n.late === 3000 && n.lead2 === undefined, 'timing nudge: 5 ms early gives the others 5000 us and the lead, 3 ms late gives that track 3000 us', n);
    }
    console.log('     the knob check costs ' + await R("(()=>{const t=performance.now();for(let i=0;i<20;i++){const sc=nbScene(true).scene;nbSkel(sc);nbVals(sc)}return ((performance.now()-t)/20).toFixed(2)})()") + ' ms on the page per run (Fractals)');
    // task NB knob limit (4 Dec): 250 ms end to end on a normal machine; on 2 pinned cores (the cloud check) the check's own
    // status polling adds 150 to 200 ms, so 400 ms there (the engine's own path stays 55 to 85 ms either way)
    const knobMaxMs = (process.env.NB_CORES ? +process.env.NB_CORES : require('os').cpus().length) <= 2 ? 400 : 250;
    // task NB, live knobs: a volume, an effect's knob and an instrument's knob from the page to the engine's sound
    // (status paramsDone: applied by the device's thread), without a reload (projectLoads stays)
    for (const [what, code] of [['a track volume', "(()=>{const t=S.tracks.find(t=>t.inst&&['kick','psyb','acid','drums','pad','al-poly'].includes(t.inst.preset))||S.tracks[0];t.vol=(+t.vol||0)*0.9+0.01;return 1})()"],
                                ['an effect knob', "(()=>{for(const t of S.tracks)for(const f of t.fx||[])if(f&&f.on!==false&&f.p&&f.type!=='vst3'){const k=Object.keys(f.p).find(k=>typeof f.p[k]==='number');if(k){f.p[k]=f.p[k]*0.98+0.001;return 1}}return 0})()"],
                                ['an instrument knob', "(()=>{for(const t of S.tracks)if(t.inst&&t.inst.preset!=='vst3'){const k=Object.keys(t.inst).find(k=>typeof t.inst[k]==='number'&&k!=='v');if(k){t.inst[k]=t.inst[k]*0.98+0.001;return 1}}return 0})()"]]) {
      const s0 = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status'));
      const t0 = Date.now(); const did = await R('(()=>{window.__nbT=performance.now();const x=' + code + ';try{changed(false)}catch(e){}return x})()'); let s1 = s0;
      // task VE4 (14 Dec 2026): the page sends values by handle ('pv', alengine 1.42); the engine counts those in status.pv.applied, 'params' in paramsDone
      const pvA = s => (s && s.pv && s.pv.applied) || 0, took = () => s1.paramsDone > s0.paramsDone || pvA(s1) > pvA(s0);
      while (Date.now() - t0 < 3000) { s1 = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status')); if (took() || s1.projectLoads > s0.projectLoads) break; await sleep(2); }
      const ms = Date.now() - t0, lp = JSON.parse(await R('JSON.stringify(NBE.lastParam||{})'));
      const pt0 = await R('window.__nbT'), sent = lp.at ? Math.round((lp.at - pt0) * 10) / 10 : null, ipc = lp.ms ? Math.round(lp.ms * 10) / 10 : null;
      check(did && took() && s1.projectLoads === s0.projectLoads && ms < knobMaxMs, 'a knob reaches the engine without a reload: ' + what, { ms, limitMs: knobMaxMs, pageToSendMs: sent, sendToQueuedMs: ipc, paramsDone: s1.paramsDone, pv: [s0.pv, s1.pv], loads: [s0.projectLoads, s1.projectLoads] });
    }
    // task NB, automation in the engine: lanes drawn in the page (a track's volume, an effect's knob) reach the engine
    // as its 'auto' list, once, without a reload; the engine reads them every quantum while it plays
    {
      const st = () => page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status'));
      const s0 = await st(), t0 = Date.now();
      const made = await R("(()=>{const solo=S.tracks.some(t=>t.solo),t=S.tracks.find(t=>trkAudible(t,solo)&&t.kind!=='group'&&t.kind!=='return');if(!t)return 0;S.pauto=S.pauto||{};S.pauto['t:'+t.id+':vol']=[{b:0,v:.6},{b:8,v:.4,c:.5},{b:16,v:.7}];let n=1;"
        + "for(const u of S.tracks){const f=(u.fx||[]).find(f=>f&&f.on!==false&&f.type&&f.type!=='vst3'&&FXDEF[f.type]&&FXDEF[f.type].p&&Object.keys(FXDEF[f.type].p).some(k=>typeof f.p[k]==='number'));if(f){const k=Object.keys(FXDEF[f.type].p).find(k=>typeof f.p[k]==='number');S.pauto['f:'+u.id+':'+f.id+':'+k]=[{b:0,v:.3},{b:32,v:.8}];n++;break}}"
        + "try{changed(false)}catch(e){}return n})()");
      let s1 = s0; while (Date.now() - t0 < 3000) { s1 = await st(); if (s1.autoLanes >= made) break; await sleep(5); }
      const ms = Date.now() - t0; await sleep(300); const s2 = await st();
      check(made >= 2 && s1.autoLanes === made && s1.projectLoads === s0.projectLoads && s2.autoQuanta > s1.autoQuanta, 'automation lanes from the page play in the engine (no reload)', { made, autoLanes: s1.autoLanes, ms, quanta: [s1.autoQuanta, s2.autoQuanta], loads: [s0.projectLoads, s1.projectLoads] });
      await R("(()=>{S.pauto={};changed(false);return 1})()"); let s3 = s2; const t1 = Date.now();
      while (Date.now() - t1 < 3000) { s3 = await st(); if (s3.autoLanes === 0) break; await sleep(5); }
      check(s3.autoLanes === 0, 'removing the lanes clears them in the engine', { autoLanes: s3.autoLanes });
    }
    // task NB, item 6: the performance report and Settings' strip name the engine's own output device; the report its slow blocks
    { let o = ''; for (let i = 0; i < 30; i++) { o = await R("(()=>NBE.st&&NBE.st.device?JSON.stringify({out:ltpOutDev(),rep:window.NB_HOOKS.report(),dev:NBE.st.device}):'')()"); if (o) break; await sleep(100); }
      const x = o ? JSON.parse(o) : {};
      check(x.dev && x.out.includes(x.dev) && /421(Brain|Thalamus)/.test(x.out) && /slow blocks in the engine: \d+/.test(x.rep), 'the report names the engine\'s output device and its slow blocks', { out: x.out, dev: x.dev, slow: (x.rep || '').match(/slow blocks[^;]*/) }); }
    await R('toggle()'); await sleep(600);
    const st2 = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status'));
    check(st2 && !st2.playing, 'Stop: the engine stops', st2 && { playing: st2.playing });
    check(await R('MON.out.gain.value>0.99?1:0'), 'the web output is back when stopped');
    // live notes (alengine 0.13): with the transport standing, a key on an armed instrument track plays in the engine
    {
      const n0 = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status'));
      const tid = await R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&t.inst);if(!t)return'';for(const x of S.tracks)x.arm=false;t.arm=true;noteOn(36,0.9,'nbk');return String(t.id)})()");
      await sleep(400);
      const n1 = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status'));
      await R("noteOff('nbk');for(const x of S.tracks)x.arm=false"); await sleep(200);
      const n2 = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status'));
      const a0 = (n0.live || {}).applied || 0, a2 = (n2.live || {}).applied || 0;
      check(tid && !n1.playing && a2 - a0 >= 2 && n1.peak > 0.001 && n2.projectLoads === n0.projectLoads, 'live notes: a key on an armed instrument track sounds in the engine with the transport standing (no reload)', { track: tid, applied: a2 - a0, peak: n1.peak, live: n2.live });
    }
    // export through the engine (alengine 0.11 'bounce'): the Export dialog's render step, at 48 kHz and at 44.1 kHz
    for (const sr of [48000, 44100]) {
      const ex = await R("(async()=>{EXR={};const t0=performance.now();try{const b=await renderMixChunked(" + sr + ",0,8,0.5,false,null,null,false);let pk=0,nan=0;for(let c=0;c<2;c++){const d=b.getChannelData(c);for(let i=0;i<d.length;i++){const v=d[i];if(v!==v)nan++;else pk=Math.max(pk,Math.abs(v))}}return JSON.stringify({len:b.length,sr:b.sampleRate,pk,nan,ms:Math.round(performance.now()-t0),last:NBX.last,want:Math.ceil((secSpan(0,8)+.5)*" + sr + ")})}finally{EXR=null}})()");
      const x = ex ? JSON.parse(ex) : {}; const est = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status'));
      check(x.last && x.sr === sr && Math.abs(x.len - x.want) <= 2 && x.pk > 0.01 && !x.nan && est && !est.exporting && est.exports >= 1, 'Export renders through the native engine at ' + sr + ' Hz', x);
    }
    // task NB, recording (alengine 0.12): an armed audio track records through the engine's input while it plays (here the
    // null device's input: a loop-back of its own output, so the take holds the song), placed at the play's beat
    {
      const made = await R("(()=>{const t=mkTrack('audio',null,'NB rec');S.tracks.push(t);t.arm=true;window.__nbRec=t.id;changed(true);pos=8;recStart();return 1})()");
      // task NB (10 Dec): the times count from when the ENGINE plays: on a busy 2-core box the page's play reaches it late (the
      // new track's project goes first) and the engine joins at the playhead (nbTick): the take then starts at that beat, b0
      let b0 = 8; for (let i = 0; i < 100; i++) { const s = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status')); if (s && s.playing) { b0 = s.beat; break; } await sleep(50); }
      await sleep(2500);
      // alengine 0.16: the take shows while it records (peak blocks from the engine), with no false "has no input" count
      const live = JSON.parse(await R("(()=>{const k=NBR.k.get(String(window.__nbRec));const P=k&&k.passes.get(k.cur);return JSON.stringify({on:NBR.on,tiles:P?P.tiles.length:0,lastB:LTR.lastB,err:typeof ltErrN==='function'?ltErrN():-1,why:typeof LTRE!=='undefined'?{drop:LTRE.drop,input:LTRE.input,stall:LTRE.stall,rs:LTRE.rs,wait:LTRE.wait,err:LTRE.err,disk:LTRE.disk,ls:LTRE.ls.slice(0,4),eng:NBR.cnt,u:urNow(),u0:LTRE.u0,cpu:CPU.drop,d0:LTRE.d0}:null})})()"));
      check(live.on && live.tiles >= 1 && live.lastB > 8.5 && live.err === 0, 'Record: the take shows at once and its waveform grows while recording (R7 count 0)', live);
      await sleep(1000);
      await R('recStop()'); await sleep(800);
      const rl = await page.evaluate(() => window.audiolabDesktop.nativeEngine.recList());
      check(rl && rl.ok && rl.takes.length === 0, 'Record (R1): the take was closed on disk (nothing to put back)', rl);
      // R1 after a crash: a take left open on disk is listed, read back and then not listed again
      const ud = await app.evaluate(({ app }) => app.getPath('userData'));
      { const d = path.join(ud, 'Recordings', 'crashed'); fs.mkdirSync(d, { recursive: true }); const n = 48000, b = Buffer.alloc(44 + n * 8);
        b.write('RIFF', 0); b.writeUInt32LE(36, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(3, 20); b.writeUInt16LE(2, 22); b.writeUInt32LE(48000, 24); b.writeUInt32LE(384000, 28); b.writeUInt16LE(8, 32); b.writeUInt16LE(32, 34); b.write('data', 36); b.writeUInt32LE(0, 40);
        for (let i = 0; i < n * 2; i++) b.writeFloatLE(0.25, 44 + i * 4);
        fs.writeFileSync(path.join(d, 'take-1-x.wav'), b); fs.writeFileSync(path.join(d, 'take-1-x.json'), JSON.stringify({ id: 'x', name: 'Vocal', beat: 4, rate: 48000, open: true })); }
      const cl = await page.evaluate(() => window.audiolabDesktop.nativeEngine.recList());
      const ld = cl && cl.takes && cl.takes[0] ? await page.evaluate(w => window.audiolabDesktop.nativeEngine.recLoad(w).then(r => ({ ok: r.ok, n: r.L && r.L.length, v: r.L && r.L[100] })), cl.takes[0].wav) : null;
      const cl2 = await page.evaluate(() => window.audiolabDesktop.nativeEngine.recList());
      check(cl && cl.takes.length === 1 && cl.takes[0].name === 'Vocal' && cl.takes[0].frames === 48000 && ld && ld.ok && ld.n === 48000 && ld.v === 0.25 && cl2.takes.length === 0, 'Record (R1): a take a crash left open is offered, read back whole (its sizes unwritten), then not again', { list: cl && cl.takes, load: ld, after: cl2 && cl2.takes.length });
      const x = JSON.parse(await R("(()=>{const t=S.tracks.find(t=>t.id===window.__nbRec);const c=t&&t.clips[0];const e=c&&BUFS.get(c.buf),b=e&&e.buf;let pk=0;if(b){const d=b.getChannelData(0);for(let i=0;i<d.length;i+=7)pk=Math.max(pk,Math.abs(d[i]))}return JSON.stringify({clips:t?t.clips.length:-1,start:c&&c.start,len:c&&c.len,dur:c&&c.dur,pk,buf:!!b})})()"));
      const est = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status'));
      check(made && x.clips === 1 && x.dur > 2 && x.start > 8 - 0.05 && x.start < Math.max(8.5, b0 + 0.05) && (x.pk > 0.01 || !x.buf) && est && !est.recArmed && est.takes >= 1, 'Record: an armed audio track records a take through the native engine, at the play\'s beat', Object.assign(x, { engineFrom: b0, takes: est && est.takes, recFrames: est && est.recFrames }));
      await R("(()=>{S.tracks=S.tracks.filter(t=>t.id!==window.__nbRec);changed(true);return 1})()");
    }
    // R4 pre-roll (lane J's setting, v0.425): Record from a stopped song at bar 3 with 1 bar of pre-roll: the engine plays
    // from a bar earlier, the take's clip starts exactly at the record point, and Stop returns the playhead there
    {
      await R("(()=>{if(play.on)stop();const t=mkTrack('audio',null,'NB pre');S.tracks.push(t);t.arm=true;window.__nbPre=t.id;UI.preRoll=1;changed(true);return 1})()"); await sleep(800);
      await R("(()=>{pos=8;recStart();return 1})()"); await sleep(600);
      const st = JSON.parse(await R("JSON.stringify({from:LTPR.from,at:LTPR.at,on:NBR.on})"));
      await sleep(4000); await R('stop()'); await sleep(1500);   // the Stop button (it ends the take too)
      const x = JSON.parse(await R("(()=>{const t=S.tracks.find(t=>t.id===window.__nbPre);const c=t&&t.clips[0];return JSON.stringify({clips:t?t.clips.length:-1,start:c&&c.start,dur:c&&c.dur,pos,playing:play.on})})()"));
      check(st.on && st.at === 8 && st.from < 8 - 1 && x.clips === 1 && Math.abs(x.start - 8) < 1e-6 && x.dur > 0.5 && !x.playing && Math.abs(x.pos - 8) < 1e-6, 'Pre-roll (R4): the engine plays a bar earlier, the take starts at the record point, Stop returns there', Object.assign(x, st));
      await R("(()=>{UI.preRoll=0;S.tracks=S.tracks.filter(t=>t.id!==window.__nbPre);changed(true);return 1})()");
    }
    // R2 take lanes (lane J's v0.434 design): loop recording through the engine keeps every pass as a take lane under the
    // track (t.tk, rows 'tk:<k>' in t.lanes), the clip on the loop plays the last full pass and is the comp
    {
      await R("(()=>{if(play.on)stop();UI.preRoll=0;UI.countIn=false;S.loopRange={a:0,b:4};S.loop=true;const t=mkTrack('audio',null,'NB loop');S.tracks.push(t);t.arm=true;window.__nbLp=t.id;changed(true);return 1})()"); await sleep(800);
      await R("(()=>{pos=0;recStart();return 1})()"); await sleep(4000 + 4 * 60000 / (await R('S.bpm')));
      await R('stop()'); await sleep(1500);
      const x = JSON.parse(await R("(()=>{const t=S.tracks.find(t=>t.id===window.__nbLp);const T=t&&t.tk;const c=t&&t.clips.find(c=>T&&c.ltTk===T.id);return JSON.stringify({clips:t?t.clips.length:-1,lanes:T?T.P.length:0,rows:t?(t.lanes||[]).filter(k=>/^tk:/.test(k)).length:0,comp:T&&T.comp,n:c&&c.ltLoop&&c.ltLoop.n,pass:c&&c.ltPass,start:c&&c.start,len:c&&c.len,L:T&&T.L})})()"));
      check(x.lanes >= 3 && x.rows === x.lanes && x.comp && x.comp.length === 1 && x.comp[0].k === x.n && x.pass === x.n && x.n >= 2 && Math.abs(x.start) < 1e-6 && Math.abs(x.len - 4) < 1e-6, 'Loop recording (R2): every pass through the engine is a take lane, the comp plays the last full pass', x);
      await R("(()=>{S.loop=false;S.tracks=S.tracks.filter(t=>t.id!==window.__nbLp);changed(true);return 1})()");
    }
    // alengine 0.17 (R3): input monitoring through the engine (the track at volume 0: the null input is a loop-back)
    {
      await R("(()=>{const t=mkTrack('audio',null,'NB mon');t.vol=0;t.mon='in';S.tracks.push(t);window.__nbMon=t.id;changed(true);return 1})()");
      await sleep(1500);
      const m1 = JSON.parse(await R("JSON.stringify({hook:NB_HOOKS.monitors(S.tracks.find(t=>t.id===window.__nbMon)),ms:NBMO.ms})"));
      const s1 = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status'));
      await R("(()=>{S.tracks.find(t=>t.id===window.__nbMon).mon='off';return 1})()"); await sleep(1200);
      const m2 = JSON.parse(await R("JSON.stringify({hook:NB_HOOKS.monitors(S.tracks.find(t=>t.id===window.__nbMon))})"));
      const s2 = await page.evaluate(() => window.audiolabDesktop.nativeEngine.cmd('status'));
      check(m1.hook && m1.ms > 0 && s1 && s1.monitor && s1.monitor.live && !m2.hook && s2 && s2.monitor && !s2.monitor.live, 'Monitoring (R3): a track set to In hears its input through the engine; Off ends it', { on: m1, live1: s1 && s1.monitor, off: m2, live2: s2 && s2.monitor });
      await R("(()=>{S.tracks=S.tracks.filter(t=>t.id!==window.__nbMon);changed(true);return 1})()");
    }
    if (await R('nbN2Nt()?1:0')) {
      // task NB N2: the Native Test app has no switch: 421Brain stays on; it falls back to the web engine only when it
      // cannot start (one sentence + Retry), and Retry starts it again
      await page.evaluate(() => window.nbToggle()); await sleep(800);
      check(await R('NBE.on?1:0'), 'N2: in the Native Test app the old switch does not turn 421Brain off');
      const f = JSON.parse(await R("(()=>{const na=nbApi,A=Object.assign({},na());A.start=async()=>({ok:false,error:'test: no engine'});const o={};return nbSet(false).then(()=>{nbApi=()=>A;return nbN2Retry()}).then(()=>{nbApi=na;o.on=NBE.on;o.failed=NBE.failed;o.mute=MON.out.gain.value;const c=OVN.list.find(x=>x.id==='nb-n2');o.card=c&&c.text;o.retry=!!(c&&c.el&&[...c.el.querySelectorAll('button')].some(b=>b.textContent==='Retry'));return JSON.stringify(o)})})()"));
      check(!f.on && f.failed && /^421Thalamus could not start \(test: no engine\), so the web engine plays for now\.$/.test(f.card || '') && f.retry && f.mute > 0.01, 'N2: 421Brain cannot start: the web engine plays, one sentence why and a Retry', f);
      await sleep(1600);
      check(!(await R('NBE.on?1:0')), 'N2: after a failure it does not start again by itself');
      await R("(()=>{const c=OVN.list.find(x=>x.id==='nb-n2');const b=c&&[...c.el.querySelectorAll('button')].find(b=>b.textContent==='Retry');if(b)b.click();return 1})()");
      for (let i = 0; i < 40 && !(await R('NBE.on&&NBE.ready?1:0')); i++) await sleep(250);
      check(await R('NBE.on&&NBE.ready?1:0'), 'N2: Retry starts 421Brain again');
      for (let i = 0; i < 40 && (await R('NBE.busy?1:0')); i++) await sleep(250);
      await R("(()=>{NBN2.quiet=true;return nbSet(false).then(()=>{NBE.failed=true;return 1})})()"); await sleep(800);   // off for the browser checks below
      check(!(await R('NBE.on?1:0')), 'N2: off for the checks below');
    } else {
      await page.evaluate(() => window.nbToggle()); await sleep(1500);
      check(!(await R('NBE.on?1:0')) && !(await R('UI.nbNative?1:0')), 'the switch off: the web engine plays again');
    }
    // task NB, items 4 and 5 (engine off here): the last scan's VST3 plug-ins are entries of the instrument and effects
    // browsers, added like the built-in ones; their device panel shows name, maker, Open window and Bypass, no stand-in knobs
    {
      const x = JSON.parse(await R("(()=>{const keep=NBV.list;NBV.list={at:Date.now(),plugins:[{name:'Zeta Synth',vendor:'Acme Audio',uid:'U1',path:'/L/Zeta.vst3',instrument:true,effect:false},{name:'Wide Verb',vendor:'Echo Co',uid:'U2',path:'/L/Verb.vst3',instrument:false,effect:true}],bad:[]};nbVbSync();"
        + "const o={};const n0=S.tracks.length;openBrowser(null,S.tracks.length);DSB.q='acme';dsB1List&&dsB1List();o.instRows=[...document.querySelectorAll('#dsbRows .dsbr b,#ibPlane .ibc b')].map(b=>b.textContent);const ki=IBG.find(g=>g[0]==='VST3 plug-ins');o.instGrp=ki?ki[2].length:0;"
        + "ib.sel=ki&&ki[2][0];o.desc=ibDesc(ib.sel);chooseIB();const t=S.tracks[S.tracks.length-1];o.added=S.tracks.length-n0;o.preset=t.inst&&t.inst.preset;o.key=!!(t.inst&&t.inst.vst3&&t.inst.vst3.key);o.name=t.name;"
        + "const h=instDevHtml(t,null);o.panel=/Zeta Synth/.test(h)&&/Acme Audio/.test(h)&&/Open window|data-vrcw=/.test(h)&&/Bypass/.test(h);o.stand=/Resonance|data-s=\"wave\"|Cutoff/.test(h);"
        + "DSB.q='';openFxBrowser(t);const kf=FBG.find(g=>g[0]==='VST3 plug-ins');o.fxGrp=kf?kf[2].length:0;ib.sel=kf&&kf[2][0];chooseIB();const f=t.fx[t.fx.length-1];o.fxType=f&&f.type;o.fxName=f&&f.p&&f.p.name;"
        + "const fh=fxDevHtml(t,f,null);o.fxPanel=/Wide Verb/.test(fh)&&/Echo Co/.test(fh)&&/Bypass/.test(fh);"
        + "selT=t.id;renderFx();const bb=document.querySelector('[data-nbvb][data-nbvf=\"inst\"]');if(bb)bb.click();o.byp=!!t.inst.byp;o.skel=/\"byp\":true/.test(nbSkel(nbScene(true).scene));"
        + "S.tracks=S.tracks.filter(x=>x!==t);NBV.list=keep;nbVbSync();changed(true);DSB.q='';return JSON.stringify(o)})()"));
      check(x.instGrp === 1 && x.instRows.includes('Zeta Synth') && /only through 421Thalamus/.test(x.desc) && x.added === 1 && x.preset === 'vst3' && x.key && x.name === 'Zeta Synth', 'VST3: a scanned instrument is in the instrument browser (search by maker) and becomes a VST3 track', x);
      check(x.fxGrp === 1 && x.fxType === 'vst3' && x.fxName === 'Wide Verb', 'VST3: a scanned effect is in the effects browser and goes into the chain', x);
      check(x.panel && !x.stand && x.fxPanel && x.byp && x.skel, 'VST3 device panel: name, maker, Open window (or the header window button, task VRC), Bypass (sent to the engine), no stand-in synth knobs', x);
      // task NB RL1: the panel says 'Plays in the native engine' only when the engine reports that instance processing
      const y = JSON.parse(await R("(()=>{const k={on:NBE.on,ready:NBE.ready,st:NBE.st,info:NBE.info};const o={},sp={name:'Zeta'};NBE.on=NBE.ready=true;"
        + "NBE.st={plugins:[{key:'a',instance:3,active:true,processing:true,blocks:900,idleMs:20}]};o.ok=nbVbRun('a',sp,true);"
        + "NBE.st={plugins:[{key:'a',instance:3,active:true,processing:false,blocks:0,idleMs:-1,why:'the plug-in refused setProcessing(true): kResultFalse'}]};o.off=nbVbRun('a',sp,true);"
        + "NBE.st={plugins:[{key:'a',instance:3,active:true,processing:true,blocks:10,idleMs:5000}]};o.idle=nbVbRun('a',sp,true);"
        + "NBE.st={plugins:[]};NBE.info={skipped:['plug-in Zeta (track 4): could not load Zeta']};o.miss=nbVbRun('a',sp,true);"
        + "Object.assign(NBE,k);return JSON.stringify(o)})()"));
      check(y.ok.t === 'Plays in 421Thalamus.' && !y.ok.bad && /Instance 3/.test(y.ok.tip) && y.off.bad && /^Not processing yet: the plug-in refused/.test(y.off.t)
        && y.idle.bad && /has not called it for 5 s/.test(y.idle.t) && y.miss.bad && /could not load Zeta/.test(y.miss.t),
        'VST3 panel (RL1): "Plays in the native engine" only when the engine reports the instance processing, else "Not processing yet: <reason>" with Try again', y);
    }
    check(!errs.length, 'no page errors', errs.slice(0, 3));
  } catch (e) { check(false, 'harness: ' + String(e).slice(0, 300)); }
  finally { const pid = app.process().pid; await Promise.race([app.close().catch(() => {}), sleep(3000)]); try { process.kill(pid, 'SIGKILL'); } catch (e) { /* gone */ } for (const p of engPids()) try { process.kill(p, 'SIGKILL'); } catch (e) { /* gone */ } }
  // ---- quitting ----
  for (const how of ['quit', 'dirty', 'hung', 'page', 'close']) {
    const ud = fs.mkdtempSync(path.join(os.tmpdir(), 'alnbq-')); let S = null;
    try {
      S = await startPlaying(ud);
      if (how === 'dirty') await S.R('PJ.list.forEach(p=>p.dirty=true)');
      if (how === 'page') await S.page.evaluate(() => { setTimeout(() => { const t = Date.now(); while (Date.now() - t < 60000); }, 50); });   // the page stops answering
      if (how === 'hung') for (const p of S.pids) process.kill(p, 'SIGSTOP');
      const ask = () => S.app.evaluate(({ app }) => { app.quit(); }).catch(() => {});
      if (how === 'close') S.app.evaluate(({ BrowserWindow }) => BrowserWindow.getAllWindows().forEach(w => w.close())).catch(() => {});
      else ask();
      if (how === 'dirty') {
        await sleep(1200);
        const q = await S.page.evaluate(() => !document.getElementById('cdlg').hidden && /before quitting/.test(document.getElementById('cdT').textContent)).catch(() => false);
        // task RSV (v1.467): closing never asks to save; every open song comes back as it was, so no question is shown
        check(!q, 'quit with unsaved changes: no save question (task RSV), the app just quits');
        ask();
      }
      const g = await bothGone(S.mainPid, S.pids, 4000);
      check(S.playing && S.pids.length && !g.main && !g.engine.length && g.ms < (how === 'hung' ? 2500 : how === 'page' ? 5000 : 2000),
        { quit: 'Quit while the engine plays: the app and the engine end', dirty: 'Quit with unsaved changes: both end', hung: 'Quit with a hung engine: the engine is killed, both end', page: 'Quit with a page that does not answer: both end', close: 'closing the last window: the app and the engine end' }[how], { playing: S.playing, engines: S.pids.length, ...g });
    } catch (e) { check(false, 'quit harness (' + how + '): ' + String(e).slice(0, 300)); }
    finally { if (S) { try { process.kill(S.mainPid, 'SIGKILL'); } catch (e) { /* gone */ } for (const p of S.pids) try { process.kill(p, 'SIGCONT'); process.kill(p, 'SIGKILL'); } catch (e) { /* gone */ } } }
  }
  console.log(JSON.stringify({ passed: res.filter(Boolean).length, of: res.length }));
  process.exit(res.every(Boolean) ? 0 : 1);
})();
