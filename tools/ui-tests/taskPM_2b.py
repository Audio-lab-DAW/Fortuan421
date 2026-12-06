#!/usr/bin/env python3
"""Task PM 2b: the Pro EQ's display keeps its still picture (gradient, frequency and gain grids with their labels) in a
   canvas of its own and copies it in, drawing the spectrum, curves and dots on top. The display keeps drawing while playing,
   the still part is drawn once, and the picture is pixel for pixel the one the old code drew (fresh, reused, after a look
   change). python3 tools/ui-tests/taskPM_2b.py [index.html]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PM
CV = "[...VIZ].find(c=>c.isConnected&&cvVis(c)&&c.dataset.t==='eq')"
SAME = r"""(()=>{const cv=%s,t=curT(),f=t.fx.find(x=>x.id===cv.dataset.id);
 const one=on=>{UI.pm2a=on?undefined:false;const{g,w,h}=fit(cv);g.clearRect(0,0,w,h);vizEQ2(g,w,h,f,null);return g.getImageData(0,0,cv.width,cv.height).data};
 const cmp=(a,b)=>{let d=0;for(let i=0;i<a.length;i++)if(a[i]!==b[i])d++;return d};const o={};
 try{one(false);one(false);const A=one(false);PM2A.c=new WeakMap();one(true);{const q=PM2A.c.get(cv);for(let i=0;i<6;i++)q.c.getContext('2d').getImageData(0,0,q.c.width,q.c.height);q.k=''}const d0=PM2A.draws,B=one(true),C=one(true);o.fresh=cmp(A,B);o.reuse=cmp(A,C);o.drawn=PM2A.draws-d0;
  const G=INSE.gain;INSE.gain='#a0c0e0';const E=one(false),F2=one(true);o.look=cmp(E,F2);o.redrawn=PM2A.draws-d0;INSE.gain=G}finally{delete UI.pm2a}
 return JSON.stringify(o)})()""" % CV
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    R("""(()=>{UI.glassChecked=1;const t=S.tracks.find(t=>t.kind!=='group'&&(t.clips||[]).length)||S.tracks.find(t=>t.kind!=='group');t.fx.unshift(mkFx('eq'));selectTrack(t.id);changed();
      const b=document.getElementById('fxHide');if(b&&b.getAttribute('aria-expanded')!=='true')b.click();return 1})()""")
    pg.wait_for_timeout(2000)
    ok(R("!!" + CV + "&&typeof pm2Q==='function'&&/task PM 2b/.test(vizEQ2.toString())"), 'a Pro EQ display is shown and vizEQ2 uses pm2Q')
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(2500)
    d0, p0 = R("PM2A.draws"), R("PM2A.puts"); pg.wait_for_timeout(1500)
    for _ in range(8):  # slow machines draw fewer frames: wait until enough copies were seen
        if R("PM2A.puts") - p0 > 10: break
        pg.wait_for_timeout(1000)
    ok(R("play.on") and R("PM2A.puts") - p0 > 10 and R("PM2A.draws") == d0, 'playing: the display keeps drawing; its still part is copied, not drawn again', [R("PM2A.puts") - p0, R("PM2A.draws") - d0])
    R("(()=>{document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(800)
    o = json.loads(R(SAME))
    ok(o['fresh'] == 0 and o['reuse'] == 0, 'pixel for pixel the old picture (fresh and reused)', o)
    ok(o['drawn'] == 1 and o['look'] == 0 and o['redrawn'] == 2, 'a look change draws the still part again, same pixels as the old code', o)
    R("(()=>{UI.pm2a=false;return 1})()"); pg.wait_for_timeout(300); p1 = R("PM2A.puts")
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(1200)
    ok(R("PM2A.puts") == p1, 'UI.pm2a=false: the old path (no copies)', R("PM2A.puts") - p1)
    R("(()=>{document.getElementById('bPlay')?.click();delete UI.pm2a;return 1})()")
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
