#!/usr/bin/env python3
"""Task PM 5b: the Map strip's spectrum skips a draw when 421Thalamus sent no new samples (pm5bSkip), and the next draw takes the
   skipped time with it (pm5bN). Pins: while playing with a stand-in feed the spectrum draws (it moves) and, called twice for one
   engine line, the second call keeps the picture (same pixels, counted as a skip); a new line draws again; without the feed
   (web engine) nothing is skipped; pm5bN equals the per-draw estimate stepped n times; after stop the strip comes to rest.
   python3 tools/ui-tests/taskPM_5b.py [index.html]"""
import sys, os
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PM
FEED = """window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},
 cmd(c,o){return Promise.resolve({ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}};
 NBE.on=NBE.ready=true;let g=0;window.__pm5bLine=()=>{let b='';for(let i=0;i<800;i++,g++){const t=g/48000,l=Math.round((.3*Math.sin(2*Math.PI*110*t)+.2*Math.sin(2*Math.PI*1234.5*t))*32767),r=Math.round((.25*Math.sin(2*Math.PI*220*t))*32767);
 b+=String.fromCharCode(l&255,(l>>8)&255,r&255,(r>>8)&255)}nbMIn({s:btoa(b),m:[.35,.25,.2,.18,.6],sr:48000,playing:true})};window.__pm5bF=setInterval(__pm5bLine,1000/60);1"""
STEP = r"""(()=>{clearInterval(window.__pm5bF);const cv=document.querySelector('#lfMv .anzb [data-m=spec] canvas');if(!cv)return['no spectrum box'];const g=cv.getContext('2d'),px=()=>g.getImageData(0,0,cv.width,cv.height).data,eq=(a,b)=>{for(let i=0;i<a.length;i++)if(a[i]!==b[i])return false;return true};
  let t=performance.now();const fr=()=>{t+=1000/120;lfMvFrame(LFMV.ov,t,1/120)};__pm5bLine();fr();const s0=PM5B.skip,d0=PM5B.draws,A=px();fr();const s1=PM5B.skip,B=px();__pm5bLine();__pm5bLine();fr();const d2=PM5B.draws,C=px();
  NBE.on=false;fr();fr();const s3=PM5B.skip,d3=PM5B.draws;NBE.on=true;return[s1-s0,eq(A,B),d2-d0,eq(B,C),s3-s1,d3-d2]})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pm5bSkip==='function'&&typeof pm5bN==='function'&&typeof PM5B==='object'"), 'PM 5b exists')
    ok(R("(()=>{let a=.01;for(let i=0;i<3;i++)a=a*.9+.02/3*.1;return Math.abs(pm5bN(.01,.02,3)-a)<1e-12&&pm5bN(.01,.02,1)===.01*.9+.02*.1&&pm5bN(0,.02,3)===.02})()"), 'pm5bN = the estimate stepped n times')
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(1500)
    R(FEED); pg.wait_for_timeout(2000)
    ok(R("nbMLive()"), 'the stand-in engine feeds the meters')
    d0 = R("PM5B.draws"); pg.wait_for_timeout(2500)
    ok(R("PM5B.draws") > d0, 'playing: the spectrum draws (moves)', R("PM5B.draws") - d0)
    r = R(STEP)
    ok(r[0] == 1 and r[1] is True, 'one engine line, a second frame: kept picture, one skip', r)
    ok(r[2] >= 1, 'a new engine line draws again', r)
    ok(r[4] == 0 and r[5] >= 1, 'web engine (no feed): nothing skipped', r)
    R("(()=>{NBE.on=false;if(play.on)document.getElementById('bPlay')?.click();return 1})()")
    pg.wait_for_timeout(30000); d1 = R("PM1B.draws"); e1 = R("PM5B.draws"); pg.wait_for_timeout(2500)
    ok(R("PM1B.draws") == d1 and R("PM5B.draws") == e1, 'stopped: the strip comes to rest', [R("PM1B.draws") - d1, R("PM5B.draws") - e1])
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
