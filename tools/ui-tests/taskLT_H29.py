"""Task LT H29 (lane J): per-channel timing nudge in the mixer. Two tracks play the same click (one hard left, one hard right); one is
nudged 5 ms later, then 5 ms earlier: the offset between them is measured in samples in the export (renderMix), in a stem and while the
song plays (the master output captured live), with delay compensation on and off. Saving and reopening keeps the nudge, undo works, the
compact and the full mixer show the row (‹ number ›, bar), typing a value works, the command exists. Dark and Light screenshots.
Measured in headless Chromium in the cloud, not on the Mac.
  python3 tools/ui-tests/taskLT_H29.py [index.html] [out dir]"""
# for: task LT H29 (lane J)
# for: task SDL
import sys, os, json
from playwright.sync_api import sync_playwright
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info)
    else: FAIL.append(m); print('FAIL ', m, info)
src = open(IDX, encoding='utf-8').read()
SETUP = """(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));try{if(play.on)stop()}catch(e){}S.loop=false;S.bpm=120;UI.ltRa=false;UI.ltPlayBuf=0;delete UI.pdc;
  S.tracks.length=0;const mk=(nm,pan)=>{const t=mkTrack('inst','kick',nm);t.pan=pan;t.vol=1;t.fx=[];t.clips=[{id:'c'+nm,start:0,len:16,off:0,name:nm,notes:[0,4,8,12].map(s=>({p:36,s,l:.25,v:1}))}];S.tracks.push(t);return t};
  const A=mk('A',-1),B=mk('B',1);selT=B.id;UI.kbPiano=false;pos=0;changed(true);ensureCtx();await ctx.resume();syncGraph();await w(300);
  /* onset of a channel: first sample above a quarter of its peak */
  window.__on=(x)=>{let m=0;for(let i=0;i<x.length;i++)m=Math.max(m,Math.abs(x[i]));const th=m*.25;for(let i=0;i<x.length;i++)if(Math.abs(x[i])>th)return i;return -1};
  window.__exp=async(only)=>{const sr=48000,b=await renderMix(sr,0,1.5,0,false,only||null,false);return{L:__on(b.getChannelData(0)),R:__on(b.getChannelData(1)),sr}};
  /* live: the master captured from Play, the two onsets of the first click compared */
  window.__live=async()=>{const sr=ctx.sampleRate,sp=ctx.createScriptProcessor(4096,2,2),L=[],R=[];let n=0;sp.onaudioprocess=e=>{if(n++>40)return;L.push(new Float32Array(e.inputBuffer.getChannelData(0)));R.push(new Float32Array(e.inputBuffer.getChannelData(1)))};
    const z=ctx.createGain();z.gain.value=0;master.connect(sp);sp.connect(z);z.connect(ctx.destination);pos=0;start();await w(1600);stop();await w(200);try{master.disconnect(sp)}catch(e){}sp.disconnect();
    const cat=a=>{const o=new Float32Array(a.reduce((s,x)=>s+x.length,0));let k=0;for(const x of a){o.set(x,k);k+=x.length}return o};const l=cat(L),r=cat(R);return{L:__on(l),R:__on(r),sr}};
  return JSON.stringify({A:A.id,B:B.id})})()"""
with sync_playwright() as p:
    b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required"])
    cx = b.new_context(viewport={"width": 1600, "height": 900})
    pg = cx.new_page(); errs = []; pg.on("pageerror", lambda e: errs.append(str(e)[:300]))
    pg.route("https://app.test/**", lambda r: r.fulfill(body=src, content_type="text/html"))
    pg.goto("https://app.test/"); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=60000); pg.wait_for_timeout(3000)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    W = lambda ms: pg.wait_for_timeout(ms)
    print('version', R("VERSION"))
    ids = json.loads(R(SETUP)); A, B = ids['A'], ids['B']
    E = lambda only='null': json.loads(R("(async()=>JSON.stringify(await __exp(%s)))()" % only))
    L = lambda: json.loads(R("(async()=>JSON.stringify(await __live()))()"))
    e0 = E(); d0 = e0['R'] - e0['L']
    ok(e0['L'] >= 0 and abs(d0) <= 1, 'no nudge: both clicks start together in the export', e0)
    l0 = L(); ld0 = l0['R'] - l0['L']
    ok(l0['L'] > 0 and abs(ld0) <= 1, 'no nudge: both clicks start together while playing', l0)
    # B 5 ms later
    R("ltNgSet(trkById('%s'),5);0" % B); W(300)
    e1 = E(); want = int(0.005 * 48000 + 0.5)
    ok(e1['R'] - e1['L'] - d0 == want and e1['L'] == e0['L'], 'B nudged 5 ms later: B is %d samples late in the export, A unmoved' % want, e1)
    l1 = L(); lw = int(0.005 * l1['sr'] + 0.5)
    ok(l1['R'] - l1['L'] - ld0 == lw, 'B nudged 5 ms later: the same offset while playing (%d samples at %d Hz)' % (lw, l1['sr']), l1)
    m = json.loads(R("JSON.stringify((()=>{const sr=ctx.sampleRate,M=pdcMap(sr,false);return{a:Math.round(NODES.get('%s').pdcV*sr),b:Math.round(NODES.get('%s').pdcV*sr),ma:M.get('%s')||0,mb:M.get('%s')||0}})())" % (A, B, A, B)))
    ok(m['a'] == m['ma'] and m['b'] == m['mb'], 'the live graph delays equal the render map, sample for sample', m)
    s1 = E("'%s'" % B)
    ok(s1['R'] == e1['R'], 'the stem of B starts where B starts in the mix', {'stem': s1['R'], 'mix': e1['R']})
    # B 5 ms earlier: A waits
    R("ltNgSet(trkById('%s'),-5);0" % B); W(300)
    e2 = E()
    ok(e2['R'] - e2['L'] - d0 == -want and e2['R'] == e0['R'], 'B nudged 5 ms earlier: A waits %d samples, B unmoved (extra latency)' % want, e2)
    l2 = L()
    ok(l2['R'] - l2['L'] - ld0 == -lw, 'B nudged 5 ms earlier: the same offset while playing', l2)
    tg = json.loads(R("JSON.stringify({t:pdcMap(48000,false).target,c:CPU.pdc})"))
    ok(tg['t'] == want, 'the early shift shows as extra latency (delay target %d samples)' % tg['t'], tg)
    # compensation off
    R("UI.pdc=false;changed(false);0"); W(300)
    e3 = E()
    ok(e3['R'] - e3['L'] - d0 == -want, 'Delay compensation off: the nudge still applies', e3)
    R("delete UI.pdc;changed(false);0"); W(300)
    # freeze renders without the nudge
    fz = json.loads(R("(async()=>{const t=trkById('%s');const r=await trackRender(t,'post');return JSON.stringify({on:__on(r.buf.getChannelData(1)),sr:r.buf.sampleRate})})()" % B))
    ok(abs(fz['on'] - e0['R'] * fz['sr'] / 48000) <= 2, 'freeze records the track without its nudge (the frozen track keeps it)', fz)
    # undo, save and reopen
    u = json.loads(R("(()=>{const t=trkById('%s');ltNgStep(t,1,false);const a=ltNgMs(t);undo();return JSON.stringify({a,b:ltNgMs(trkById('%s'))})})()" % (B, B)))
    ok(u['a'] == -4 and u['b'] == -5, 'undo puts the nudge back', u)
    sv = json.loads(R("(()=>{const j=JSON.stringify(S);S.tracks.forEach(t=>delete t.ltNg);restore(j);return JSON.stringify({b:ltNgMs(trkById('%s')),inJ:j.includes('\"ltNg\":-5')||j.includes('\"type\":\"sdly\"')})})()" % B))
    ok(sv['b'] == -5 and sv['inJ'], 'the nudge is saved with the song (ltNg in ms) and comes back on reopen', sv)
    # UI (task SDL, 12 Dec 2026): the mixer strips have no nudge row any more; the nudge is the Sample Delay device
    R("openMixer();0"); W(900)
    ok(R("document.querySelectorAll('#mixWin .ltng').length") == 0, 'task SDL: no nudge row on the mixer strips')
    R("(()=>{const t=trkById('%s');delete t.ltNg;ltNgSet(t,-5);selT=t.id;renderMixer();renderFx();return 0})()" % B); W(400)
    d = json.loads(R("(()=>{const t=trkById('%s'),f=t.fx.find(q=>q.type==='sdly');return JSON.stringify({f:!!f,ms:f&&f.p.ms,tot:ltNgMs(t),slot:[...document.querySelectorAll('#mixWin .mx[data-id=\"%s\"] .mxi .sfn')].map(x=>x.textContent),tb:!!document.querySelector('#fxin .sdltb')})})()" % (B, B)))
    ok(d['f'] and d['ms'] == -5 and d['tot'] == -5 and 'SmplDly' in d['slot'] and d['tb'], 'task SDL: the nudge command puts a Sample Delay on the track; the mixer slot says SmplDly', d)
    R("document.getElementById('mixWin').hidden=true;0")
    W(300)
    pg.click('#fxin .sdltb [data-sds="1"]'); W(150)
    pg.keyboard.down('Shift'); pg.click('#fxin .sdltb [data-sds="1"]'); pg.keyboard.up('Shift'); W(150)
    ok(abs(R("ltNgMs(trkById('%s'))" % B) - 6) < 1e-6, 'task SDL: the › button: 1 ms later, with Shift 10 ms (−5 → −4 → +6)', R("ltNgMs(trkById('%s'))" % B))
    pg.click('#fxin .sdltb [data-sdu=smp]'); W(200)
    pg.fill('#fxin .sdltb .sdlv', '-96'); pg.keyboard.press('Enter'); W(300)
    v = R("ltNgMs(trkById('%s'))*ctx.sampleRate/1000" % B)
    ok(abs(v + 96) < 0.6, 'task SDL: Samples unit, typing −96 sets 96 samples earlier', v)
    os.makedirs(OUT, exist_ok=True)
    try:
        el = pg.query_selector('#fxin .sdltb').evaluate_handle("e=>e.closest('.dev')").as_element(); el.screenshot(path=os.path.join(OUT, 'sdl_device_dark.png'))
    except Exception as e: print('screenshot', e)
    ok(R("['lt.nudgeEarly','lt.nudgeLate','lt.nudgeReset'].every(k=>SCM.has(k))"), 'the commands are in the command list')
    R("selT='%s';SCM.get('lt.nudgeReset').run();0" % A)
    ok(R("ltNgMs(trkById('%s'))===0" % A), 'the reset command puts the selected channel back to 0')
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('%d/%d' % (N[1], N[0]))
sys.exit(1 if FAIL else 0)
