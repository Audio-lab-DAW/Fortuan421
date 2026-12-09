#!/usr/bin/env python3
"""Task MWJ: Map wave scroll jitter. While playing with Follow on, each new wave frame must be the previous one moved by a
   whole number of device pixels, with no column changing shape (left 8 px edge not counted) (before: ~1-6% of columns flipped content every frame).
   python3 tools/ui-tests/taskMWJ.py [index.html]   (AL_CHROME=/usr/bin/google-chrome)"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
exec(compile(src[:src.index('# for: task FT-F25a')], 'taskFT_F25a_head', 'exec'))
REC = r"""(()=>{window.__wj=[];let prev=null;const cv=document.querySelector('#lfMv [data-m=wave] canvas');
 const f=()=>{try{const W=cv.width,H=cv.height,d=cv.getContext('2d').getImageData(0,0,W,H).data,lim=Math.floor(W*.8);
  if(prev&&prev.W===W){let best=1e9,bs=0;for(let s=0;s<=14;s++){let m=0;for(let y=0;y<H;y+=2)for(let x=8;x<lim;x++){const a=(y*W+x)*4,b=(y*W+x+s)*4;if(d[a+3]!==prev.d[b+3]||d[a]!==prev.d[b])m++}if(m<best){best=m;bs=s}}
   if(bs>0)__wj.push([bs,best/(lim*H/2)])}prev={W,d}}catch(e){__wj.push(['err',String(e)])}window.__wjr=requestAnimationFrame(f)};f();return 1})()"""
with sync_playwright() as p:
    _l = p.chromium.launch; p.chromium.launch = lambda **k: _l(executable_path=os.environ.get('AL_CHROME') or None, **k)
    b, pg, logs, R = boot(p)
    R("openDemoFractals();0"); pg.wait_for_timeout(7000)
    pg.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}document.getElementById('mapw').style.height='200px'}")
    pg.wait_for_timeout(1500)
    ok(R("LFMV.on===true"), 'Map strip views on')
    for sty in ('bars', 'line'):
        R("(()=>{UI.lfWv=Object.assign({},UI.lfWv||{},{fol:true,z:1,style:'%s'});return 1})()" % sty)
        R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(5000)
        R(REC); pg.wait_for_timeout(3000); R("(()=>{cancelAnimationFrame(__wjr);return 1})()")
        S = json.loads(R("JSON.stringify(__wj)"))
        errs = [q for q in S if q[0] == 'err']; S = [q for q in S if q[0] != 'err']
        worst = max([q[1] for q in S] or [1])
        ok(not errs and len(S) > 10 and worst < 0.0005, '%s: every moved frame is the last one shifted by whole pixels (%d moves, worst %.4f%% pixels differ)' % (sty, len(S), worst * 100), errs[:2])
        R("(()=>{if(play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(800)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
