#!/usr/bin/env python3
"""Task PM 1b: lfMvTick at rest and the stereo field's dots. The Map strip's analyser views stop redrawing once nothing they
   show changes (after 60 rest redraws, 300 ms apart), and what they show is then the same as a fresh redraw; a change
   (a peak hold, playing) draws again at once; the level view moves while playing and settles when stopped; the stereo
   field's dots (lfMvDots, one pass by colour) draw exactly the pixels of the old 24-pass loop.
   python3 tools/ui-tests/taskPM_1b.py [index.html]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PM
OLD = r"""(L,R,o,len,cx,cy,r,k,g,noHeat)=>{const n=len-o,B=new Uint8Array(n);
  for(let i=0;i<n;i++){const l=L[o+i],rr=R[o+i],sd=(rr-l)*.7071,m=(l+rr)*.7071,a=Math.max(sd<0?-sd:sd,m<0?-m:m);B[i]=a<1e-4?255:Math.min(23,Math.floor(Math.pow(Math.min(1,a),.7)*24))}
  for(let q=0;q<24;q++){g.fillStyle=noHeat?'#e8ecf4':LFHC[q];for(let i=0;i<n;i++){if(B[i]!==q)continue;const l=L[o+i],rr=R[o+i],sd=(rr-l)*.7071,m=(l+rr)*.7071;g.fillRect(cx+clamp(sd*k,-r,r)-.6,cy-clamp(m*k,-r,r)-.6,1.3,1.3)}}}"""
DOTS = "(()=>{const old=" + OLD + r""";let bad=0,tot=0;for(const seed of[1,2,3]){let x=seed*9301;const rnd=()=>{x=(x*16807)%2147483647;return x/2147483647};const len=2048,L=new Float32Array(len),R=new Float32Array(len);
  for(let i=0;i<len;i++){const s=Math.sin(i*.05*seed)*(.2+.8*rnd());L[i]=s*(seed===3?.0001:1)+(rnd()-.5)*.3;R[i]=s*.7+(rnd()-.5)*.4;if(i%97===0)L[i]=R[i]=0}
  const mk=()=>{const c=document.createElement('canvas');c.width=c.height=240;const g=c.getContext('2d');g.setTransform(1.5,0,0,1.5,0,0);return g};
  for(const noHeat of[false,true]){const a=mk(),b=mk();old(L,R,1024,len,80,80,70,87.5,a,noHeat);lfMvDots(b,L,R,1024,len,80,80,70,87.5,{},{noHeat});
    const A=a.getImageData(0,0,240,240).data,Bd=b.getImageData(0,0,240,240).data;for(let i=0;i<A.length;i++){tot++;if(A[i]!==Bd[i])bad++}}}return[bad,tot]})()"""
SNAP = r"""(()=>{const out=[];for(const c of LFMV.el.querySelectorAll('.anzb canvas')){const g=c.getContext('2d'),d=g.getImageData(0,0,c.width,c.height).data;let h=0;const a=[];for(let i=0;i<d.length;i+=4){a.push(d[i]+d[i+1]*3+d[i+2]*7+d[i+3]*11)}out.push(a)}window.__snap=out;return out.length})()"""
DIFF = r"""(()=>{let mx=0,n=0,k=0;for(const c of LFMV.el.querySelectorAll('.anzb canvas')){const d=c.getContext('2d').getImageData(0,0,c.width,c.height).data,a=__snap[k++];for(let i=0,j=0;i<d.length;i+=4,j++){const v=d[i]+d[i+1]*3+d[i+2]*7+d[i+3]*11;if(v!==a[j]){n++;mx=Math.max(mx,Math.abs(v-a[j]))}}}return[n,mx]})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    bad, tot = R(DOTS)
    ok(tot > 0 and bad == 0, 'lfMvDots draws exactly the old pixels (3 signals, heat and white)', [bad, tot])
    ok(R("LFMV.on===true&&typeof pmMvRest==='function'"), 'the analyser views are shown and gated by pmMvRest', R("LFMV.on"))
    # at rest: after the settle redraws, nothing draws
    pg.wait_for_timeout(21000)
    d0, s0 = R("PM1B.draws"), R("PM1B.skip"); pg.wait_for_timeout(3000); d1, s1 = R("PM1B.draws"), R("PM1B.skip")
    ok(d1 == d0 and s1 > s0, 'at rest: no redraws, the gate skips them', [d1 - d0, s1 - s0])
    # what they show equals a fresh redraw (the old code redrew every 300 ms forever)
    R(SNAP); R("(()=>{LFMV.force=2;lfMvFrame(LFMV.ov,performance.now(),.008);return 1})()")
    n, mx = R(DIFF)
    ok(mx <= 6, 'at rest the views equal a fresh redraw (pixels, at most a rounding step off)', [n, mx])
    # a change draws again
    R("(()=>{MT2.hl=-12.5;return 1})()"); pg.wait_for_timeout(800)
    ok(R("PM1B.draws") > d1, 'a changed peak hold draws again at once', R("PM1B.draws") - d1)
    R("(()=>{MT2.hl=-90;return 1})()")
    # playing: the level view moves; stopped: settles, then rests again
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(2500)
    lv = "(()=>{const c=LFMV.el.querySelector('[data-m=level] canvas'),d=c.getContext('2d').getImageData(0,0,c.width,c.height).data;let h=0;for(let i=0;i<d.length;i+=7)h=(h*31+d[i])|0;return h})()"
    a1 = R(lv); pg.wait_for_timeout(600); a2 = R(lv)
    ok(R("play.on") and a1 != a2, 'the level view moves while playing')
    R("(()=>{document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(5000)
    a3 = R(lv); pg.wait_for_timeout(1500); a4 = R(lv)
    ok(not R("play.on") and a3 == a4, 'stopped: the level view settles')
    # after playing: once settled, rest again, and what is shown equals a fresh redraw (stereo fade, holds, waveform)
    pg.wait_for_timeout(30000); d5 = R("PM1B.draws"); pg.wait_for_timeout(2000)
    ok(R("PM1B.draws") == d5, 'after playing and settling: at rest again')
    R(SNAP); R("(()=>{LFMV.force=2;lfMvFrame(LFMV.ov,performance.now(),.008);return 1})()")
    n, mx = R(DIFF)
    ok(mx <= 6, 'after playing, at rest the views equal a fresh redraw', [n, mx])
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
