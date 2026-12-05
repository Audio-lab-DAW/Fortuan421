#!/usr/bin/env python3
"""Task PM 2a: the Compressor's display keeps its still picture (grid, scale, unity and threshold lines, curve) in a canvas of
   its own and copies it in, drawing only the live part on top. The display moves while playing, the still part is drawn
   once (again on a threshold change), and the picture is pixel for pixel the one the old code drew (time frozen, both ways,
   fresh and reused, after a threshold change). python3 tools/ui-tests/taskPM_2a.py [index.html]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PM
CV = "[...VIZ].find(c=>c.isConnected&&cvVis(c)&&c.dataset.t==='comp')"
HASH = "(()=>{const c=" + CV + ";if(!c)return 0;const d=c.getContext('2d').getImageData(0,0,c.width,c.height).data;let h=0;for(let i=0;i<d.length;i+=3)h=(h*31+d[i])|0;return h})()"
SAME = r"""(()=>{const cv=%s,t=curT(),f=t.fx.find(x=>x.id===cv.dataset.id),pn=performance.now.bind(performance),T0=pn();performance.now=()=>T0;
 const one=on=>{UI.pm2a=on?undefined:false;const{g,w,h}=fit(cv);g.clearRect(0,0,w,h);ingComp(g,w,h,f,null);drawHnd(g,w,h,f);return g.getImageData(0,0,cv.width,cv.height).data};
 const cmp=(a,b)=>{let d=0;for(let i=0;i<a.length;i++)if(a[i]!==b[i])d++;return d};const o={};
 try{one(false);one(false);const A=one(false);PM2A.c=new WeakMap();one(true);{/* the readbacks above made the shown canvas draw on the CPU: the still part's canvas too (GPU and CPU antialias a curve pixel slightly apart) */const q=PM2A.c.get(cv);for(let i=0;i<6;i++)q.c.getContext('2d').getImageData(0,0,q.c.width,q.c.height);q.k=''}const d0=PM2A.draws,B=one(true),C=one(true);o.fresh=cmp(A,B);o.reuse=cmp(A,C);o.drawn=PM2A.draws-d0;
  const T1=f.p.threshold;f.p.threshold=T1-6;const E=one(false),F=one(true);o.thr=cmp(E,F);o.redrawn=PM2A.draws-d0;f.p.threshold=T1}finally{performance.now=pn;delete UI.pm2a}
 return JSON.stringify(o)})()""" % CV
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    R("""(()=>{UI.glassChecked=1;const t=S.tracks.find(t=>t.kind!=='group');t.fx.unshift(mkFx('comp'));selectTrack(t.id);changed();
      const b=document.getElementById('fxHide');if(b&&b.getAttribute('aria-expanded')!=='true')b.click();return 1})()""")
    pg.wait_for_timeout(2000)
    ok(R("!!" + CV + "&&typeof pm2Q==='function'"), 'a Compressor display is shown and ingComp uses pm2Q')
    # playing: the display moves, the still part is drawn once and copied every time
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(2500)
    d0, p0, h1 = R("PM2A.draws"), R("PM2A.puts"), R(HASH); pg.wait_for_timeout(1500); h2 = R(HASH)
    ok(R("play.on") and R("PM2A.puts") - p0 > 10 and R("PM2A.draws") == d0, 'playing: the still part is copied, not drawn again', [R("PM2A.puts") - p0, R("PM2A.draws") - d0])
    ok(h1 != h2, 'playing: the display moves (history scrolls)')
    R("(()=>{document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(800)
    # the same pixels as the old code
    o = json.loads(R(SAME))
    ok(o['fresh'] == 0 and o['reuse'] == 0, 'pixel for pixel the old picture (fresh and reused)', o)
    ok(o['drawn'] == 1 and o['thr'] == 0 and o['redrawn'] == 2, 'a threshold change draws the still part again, same pixels as the old code', o)
    # switched off: the old path
    R("(()=>{UI.pm2a=false;return 1})()"); p1 = R("PM2A.puts"); pg.wait_for_timeout(1200)
    ok(R("PM2A.puts") == p1, 'UI.pm2a=false: the old path (no copies)', R("PM2A.puts") - p1)
    R("(()=>{delete UI.pm2a;return 1})()")
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
