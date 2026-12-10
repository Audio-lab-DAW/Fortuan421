#!/usr/bin/env python3
"""Task MWG: the Map wave has no gaps while playing, even when the page stalls (busy main thread for 0.25-1.3 s every ~1.5 s) or
   the Map strip is hidden. Every song column between the first and the last one played must be recorded.
   Also feeds fake 421Thalamus meter lines to check the engine ring (filled frames, 5 s reach).
   python3 tools/ui-tests/taskMWG.py [index.html]   (AL_CHROME=/usr/bin/google-chrome)"""
# for: task MWG
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
exec(compile(src[:src.index('# for: task FT-F25a')], 'taskFT_F25a_head', 'exec'))
CLEAR = "(()=>{const s=lfSgSt();s.ch.clear();s.lo=Infinity;s.hi=-Infinity;LFSG.lc=-1;return 1})()"
HOLES = """(()=>{const s=lfSgSt();let miss=0,run=0,maxRun=0;for(let c=s.lo;c<s.hi;c++){const ck=s.ch.get(c>>12);if(ck&&ck.f[c&4095]){run=0;continue}miss++;run++;if(run>maxRun)maxRun=run}
  return JSON.stringify({lo:s.lo,hi:s.hi,cols:s.hi-s.lo,miss,maxRunBeats:maxRun/LFSG.K})})()"""
STALL = "(()=>{window.__st=setInterval(()=>{const d=250+Math.random()*1050,t=performance.now();while(performance.now()-t<d){}},1500);return 1})()"
with sync_playwright() as p:
    _l = p.chromium.launch; p.chromium.launch = lambda **k: _l(executable_path=os.environ.get('AL_CHROME') or None, **k)
    b, pg, logs, R = boot(p)
    R("openDemoFractals();0"); pg.wait_for_timeout(7000)
    pg.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}document.getElementById('mapw').style.height='200px'}")
    pg.wait_for_timeout(1500)
    new = R("typeof MWG==='object'")
    for name, setup in (('stalls', STALL), ('stalls + 12/s frames', STALL + ";UI.__x=1"), ):
        R(CLEAR); R(setup)
        if '12/s' in name: R("(()=>{window.__raf=window.requestAnimationFrame;let last=0;window.requestAnimationFrame=f=>window.__raf(t=>{if(t-last<80){window.requestAnimationFrame(f);return}last=t;f(t)});return 1})()")
        R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(12000)
        R("(()=>{if(play.on)document.getElementById('bPlay')?.click();clearInterval(window.__st);if(window.__raf)window.requestAnimationFrame=window.__raf;return 1})()"); pg.wait_for_timeout(600)
        H = json.loads(R(HOLES))
        ok(H['cols'] > 3000 and H['miss'] == 0, '%s: no gaps in the wave (%d columns, %d missing, longest hole %.2f beats)' % (name, H['cols'], H['miss'], H['maxRunBeats']), H)
        R("(()=>{pos=0;return 1})()"); pg.wait_for_timeout(300)
    if new:
        # fake engine lines: 4096 sent of 6000 new frames (the engine skipped 1904): the ring keeps all 6000
        r = R("""(()=>{const w0=MWG.w,f0=MWG.fill;const n=4096,b=new Uint8Array(n*4);for(let i=0;i<n;i++){const v=Math.round(Math.sin(i/9)*12000)&65535;b[i*4]=v&255;b[i*4+1]=v>>8;b[i*4+2]=v&255;b[i*4+3]=v>>8}
          let s='';for(const x of b)s+=String.fromCharCode(x);nbMIn({ev:'meters',sr:48000,n:6000,playing:true,m:[0,0,0,0,0,0,0,0,0],s:btoa(s)});return JSON.stringify([MWG.w-w0,MWG.fill-f0])})()""")
        ok(json.loads(r) == [6000, 1904], 'engine line: 4096 samples sent of 6000 new frames: the ring keeps 6000 (1904 filled in)', r)
        ok(R("MWG.L.length/48000>5"), 'engine ring reaches back more than 5 s')
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', [l for l in logs if 'pageerror' in l][:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
