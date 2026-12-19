"""Task KST (19 Dec 2026, Ilja): Keystone ('kstone'), the key-aware spectral reverb. It can be added, shows the ring picture on the left
and the parameters on the right in four tabs under the preset row, shows the key controls only where they act, works out the chord
lane and a MIDI track as [beat, bits] timelines (and the song key as bits), plays through its worklet (reports arrive), changes the
sound when on and passes it unchanged when off, renders with no NaN, Strength changes the tail, and Strength is the main dial box.
Measured in headless Chromium in the cloud, not on the Mac.
  python3 tools/ui-tests/taskKST.py [index.html] [shots dir]"""
# for: task KST
import sys, os, json
from playwright.sync_api import sync_playwright
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
IDX = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
SHOTS = sys.argv[2] if len(sys.argv) > 2 else None
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info)
    else: FAIL.append(m); print('FAIL ', m, info)
src = open(IDX, encoding='utf-8').read()
with sync_playwright() as p:
    kw = {"executable_path": "/usr/bin/google-chrome"} if os.path.exists("/usr/bin/google-chrome") and not os.environ.get("CI") else {}
    b = p.chromium.launch(args=["--autoplay-policy=no-user-gesture-required"], **kw)
    pg = b.new_page(viewport={"width": 1800, "height": 1000}); errs = []
    pg.on("pageerror", lambda e: errs.append(str(e)[:300]))
    pg.route("https://app.test/**", lambda r: r.fulfill(body=src, content_type="text/html"))
    pg.goto("https://app.test/"); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000); pg.wait_for_timeout(3000)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    r = json.loads(R("""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));try{if(play.on)stop()}catch(e){}
      S.tracks.length=0;S.bpm=120;PR.root=9;PR.scale='minor';const t=mkTrack('inst','keys','Keys');t.vol=1;t.fx=[mkFx('kstone')];t.fx[0].p.mix=100;
      t.clips=[{id:'c1',start:0,len:16,off:0,name:'K',notes:[[57,0],[60,1],[64,2],[66,3]].map(([n,s])=>({p:n,s,l:.9,v:1}))}];S.tracks.push(t);selT=t.id;changed(true);renderFx();ensureCtx();await ctx.resume();syncGraph();await w(500);
      const d=fxin.querySelector('.dev.kstdev'),dv=d&&{tabs:[...d.querySelectorAll('.acxT')].map(b=>b.textContent),kn:d.querySelectorAll('.gdbk .kn').length,pre:!!d.querySelector('.dfs select[data-x=pre]'),cv:!!d.querySelector('.dfv canvas.viz'),side:!!d.querySelector('.dfc>.spside')};
      const pk=x=>{let m=0;for(let i=0;i<x.length;i++)m=Math.max(m,Math.abs(x[i]));return m},en=x=>{let s=0;for(let i=0;i<x.length;i++)s+=x[i]*x[i];return s};
      const a=await renderMix(48000,0,8,0,false,null,false);t.fx[0].p.strength=0;changed(false);const s0=await renderMix(48000,0,8,0,false,null,false);t.fx[0].p.strength=80;
      t.fx[0].on=false;changed(true);const off=await renderMix(48000,0,8,0,false,null,false);t.fx[0].on=true;changed(true);
      let nan=false;for(const v of a.getChannelData(0))if(!isFinite(v)){nan=true;break}
      const diff=(x,y)=>{const A=x.getChannelData(0),B=y.getChannelData(0);let m=0;for(let i=0;i<A.length;i++)m=Math.max(m,Math.abs(A[i]-B[i]));return m};
      pos=0;start();await w(1500);const X=Object.assign({},[...NODES.get(t.id).fxm.values()][0].m);stop();
      const song=KST_HOOKS.key({src:'song'}),own=KST_HOOKS.key({src:'scale',root:'2',scale:'major'});
      S.chords=[{b:0,l:4,r:0,q:'maj'},{b:4,l:4,r:5,q:'min'}];changed(false);const tlc=KST_HOOKS.timeline(t.fx[0].p=Object.assign({},t.fx[0].p,{src:'chords'}));
      const t2=mkTrack('inst','keys','Bass');t2.clips=[{id:'c2',start:0,len:8,off:0,name:'B',notes:[{p:48,s:0,l:2,v:1},{p:55,s:1,l:2,v:1}]}];S.tracks.push(t2);changed(true);
      const tlt=KST_HOOKS.timeline(Object.assign({},t.fx[0].p,{src:'track',srcT:String(t2.id)}));
      const nf=nbFxP(Object.assign({},t.fx[0],{p:Object.assign({},t.fx[0].p,{src:'chords'})}));
      return JSON.stringify({dv,on:pk(a.getChannelData(0)),off:pk(off.getChannelData(0)),onoff:diff(a,off),str:diff(a,s0),nan,X:{n:(X.r||[]).length,mb:(X.r||[])[0]},song,own,tlc,tlt,nf:{kp:nf.kp,tl:nf.tl},dbx:dbxMap('kstone')})})()"""))
    ok(r['dv'] and r['dv']['tabs'] == ['Reverb', 'Key', 'Freeze', 'Output'], 'Keystone renders with four tabs', r['dv'])
    ok(r['dv'] and r['dv']['pre'] and r['dv']['cv'] and r['dv']['side'] and r['dv']['kn'] >= 6, 'picture left, presets and tab controls right (Reverb tab: 6 dials)', r['dv'])
    ok(not r['nan'] and r['on'] > 0.01, 'renders with sound and no NaN', r['on'])
    ok(r['onoff'] > 1e-3, 'on changes the sound, off passes it', r['onoff'])
    ok(r['str'] > 1e-3, 'Strength changes the tail (A minor song, an F# in the notes)', r['str'])
    ok(r['X']['n'] == 64, 'the worklet reports while playing (64 numbers per hop)', r['X'])
    ok(r['song'] == (1 << 9) | (1 << 11) | 1 | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7), 'song key A minor as bits', r['song'])
    ok(r['own'] == (1 << 2) | (1 << 4) | (1 << 6) | (1 << 7) | (1 << 9) | (1 << 11) | (1 << 1), 'own scale D major as bits', r['own'])
    ok(r['tlc'] == [0, 1 | 16 | 128, 4, 32 | 256 | 1, 8, 0], 'chord lane C then Fm as a timeline, ending in silence', r['tlc'])
    ok(r['tlt'] == [0, 1, 1, 1 | 128, 2, 128, 3, 0], 'a MIDI track C3 then G3 overlapping as a timeline', r['tlt'])
    ok(r['nf']['kp'] == r['song'] and r['nf']['tl'] == r['tlc'], '421Thalamus gets the key bits and the timeline with the knobs', r['nf'])
    ok(r['dbx'] and r['dbx'].get('strength') == 2 and r['dbx'].get('decay') == 1 and r['dbx'].get('mix') == 1, 'dial boxes: Strength main, Decay and Mix boxed', r['dbx'])
    q = json.loads(R("""(()=>{const k=()=>{const d=fxin.querySelector('.dev.kstdev');return{root:!!d.querySelector('[data-x=root]'),scale:!!d.querySelector('[data-x=scale]'),trk:!!d.querySelector('[data-x=srcT]'),hold:!!d.querySelector('[data-x=hold]')}};
      const t=S.tracks[0];t.fx[0].p.src='song';UI.acxTabs.kstone='key';renderFx();const a=k();t.fx[0].p.src='scale';renderFx();const b=k();t.fx[0].p.src='track';renderFx();const c=k();t.fx[0].p.src='song';renderFx();
      return JSON.stringify({a,b,c,on:fxin.querySelector('.kstdev .acxT.on').textContent})})()"""))
    ok(not any(q['a'].values()), 'Song key: no root, scale, track or hold controls', q['a'])
    ok(q['b']['root'] and q['b']['scale'] and not q['b']['trk'], 'Own scale: root and scale shown', q['b'])
    ok(q['c']['trk'] and q['c']['hold'] and not q['c']['root'], 'MIDI track: track and Hold notes shown', q['c'])
    ok(q['on'] == 'Key', 'the Key tab is remembered', q['on'])
    if SHOTS:
        os.makedirs(SHOTS, exist_ok=True)
        R("""(async()=>{const w=ms=>new Promise(r=>setTimeout(r,ms));const t=S.tracks[0];t.fx[0].p.src='song';t.fx[0].p.freeze=false;t.clips[0].notes=[];for(let b=0;b<16;b+=2)for(const [n,s] of [[57,0],[64,.5],[66,1],[69,1.5]])t.clips[0].notes.push({p:n,s:b+s,l:.45,v:1});changed(true);pos=0;start();await w(1800);return 1})()""")
        for tab in ['rev', 'key', 'frz', 'out']:
            R("(()=>{UI.acxTabs.kstone='%s';renderFx();return 1})()" % tab); pg.wait_for_timeout(500)
            el = pg.query_selector('.dev.kstdev')
            if el: el.screenshot(path=os.path.join(SHOTS, 'keystone-%s.png' % tab))
        R("(()=>{stop();return 1})()")
    ok(not errs, 'no page errors', errs[:3])
    b.close()
print('taskKST: %d/%d' % (N[1], N[0])); sys.exit(1 if FAIL else 0)
