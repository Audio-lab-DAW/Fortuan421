#!/usr/bin/env python3
"""Task PM 5a: the harmonic ruler's piano part comes from a kept list (pm5aKb, pm5aKbDraw) and the peak labels' widths are kept
   (pm5aTw). Pins: while playing (stand-in 421Thalamus feed) the Map strip's ruler draws through the kept list, one list for an
   unchanged box, and its pixels equal the old NI_hrDraw's (embedded below) on the real spectrum box, with and without peaks and
   with the song key's marks; after stop the strip comes to rest (nothing draws).
   python3 tools/ui-tests/taskPM_5a.py [index.html]"""
import sys, os
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PM
FEED = """window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},
 cmd(c,o){return Promise.resolve(c==='caps'?{ok:true}:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}};
 NBE.on=NBE.ready=true;let g=0;window.__pm5aF=setInterval(()=>{let b='';for(let i=0;i<800;i++,g++){const t=g/48000,l=Math.round((.3*Math.sin(2*Math.PI*110*t)+.2*Math.sin(2*Math.PI*1234.5*t)+.05*(Math.random()-.5))*32767),r=Math.round((.25*Math.sin(2*Math.PI*220*t))*32767);
 b+=String.fromCharCode(l&255,(l>>8)&255,r&255,(r>>8)&255)}nbMIn({s:btoa(b),m:[.35,.25,.2,.18,.6],sr:48000,playing:true})},1000/60);1"""
# NI_hrDraw as it was before task PM 5a
REF = r"""window.__pm5aRef=function(g,b,pk,o){o=o||{};const L=INS.look(),K=Math.log(b.hi/b.lo),X=f=>b.x+b.w*Math.log(f/b.lo)/K,sw=b.w*Math.log(2)/12/K,key=NI_hrKey();NI.hr.draws++;
  g.save();g.beginPath();g.rect(b.x,b.y-60,b.w,b.h+60);g.clip();
  g.fillStyle='rgba(5,7,12,.82)';g.fillRect(b.x,b.y,b.w,b.h);
  const m0=Math.floor(NI_midi(b.lo)),m1=Math.ceil(NI_midi(b.hi));
  for(let m=m0;m<=m1;m++){const pc=((m%12)+12)%12,xa=X(NI_hz(m-.5)),xb=X(NI_hz(m+.5));
    if(sw>=1.6){const blk=[1,3,6,8,10].includes(pc);if(blk){g.fillStyle='rgba(0,0,0,.75)';g.fillRect(xa,b.y,xb-xa,b.h*.58)}else{g.fillStyle='rgba(255,255,255,.07)';g.fillRect(xa,b.y,xb-xa,b.h)}}
    if(key&&key.pcs&&key.pcs.includes(pc)&&sw>=1.6){g.fillStyle='rgba(245,200,76,.28)';g.fillRect(xa,b.y+b.h-2,Math.max(1,xb-xa-.5),2)}
    if(pc===0){const x=X(NI_hz(m-.5));g.fillStyle=L.tick;g.fillRect(Math.round(x),b.y,1,b.h);const oc=Math.floor(m/12)-1,ow=sw*12;
      if(ow>=18&&oc>=0){g.font='7px '+L.mono;g.textBaseline='middle';g.textAlign='left';g.fillStyle=L.mut;g.fillText('C'+oc,x+2,b.y+b.h/2+.5)}}}
  g.strokeStyle='rgba(255,255,255,.14)';g.lineWidth=1;g.strokeRect(b.x+.5,b.y+.5,b.w-1,b.h-1);
  /* the peaks: a mark on the strip, the name above it (two rows when names would touch) */
  const list=pk.filter(q=>q.hz>=b.lo&&q.hz<=b.hi).map(q=>({q,x:X(q.hz),c:q.ring?NI_HR_COL.ring:q.out?NI_HR_COL.key:NI_HR_COL.ink})).sort((a,c)=>a.x-c.x);
  g.font=(o.size==='full'?8:7)+'px '+L.mono;g.textBaseline='bottom';g.textAlign='center';const rowH=o.size==='full'?10:9,ends=[-1e9,-1e9];
  for(const it of list){const t=it.q.note.txt+(it.q.ring?' rings':''),tw=g.measureText(t).width+6;let r=it.x-tw/2>ends[0]+2?0:1;if(r===1&&it.x-tw/2<=ends[1]+2)r=0;ends[r]=it.x+tw/2;
    const ly=b.y-2-r*rowH,lx=Math.max(b.x+tw/2,Math.min(b.x+b.w-tw/2,it.x));
    if(o.top!=null&&ly-rowH<o.top)continue;
    g.fillStyle='rgba(5,7,12,.78)';g.fillRect(lx-tw/2,ly-rowH+1,tw,rowH-1);g.fillStyle=it.c;g.fillText(t,lx,ly);
    g.fillRect(Math.round(it.x)-.5,b.y,1.5,b.h);g.beginPath();g.moveTo(it.x,b.y+b.h-1);g.lineTo(it.x-3,b.y+b.h+3);g.lineTo(it.x+3,b.y+b.h+3);g.closePath();g.fill()}
  g.restore();NI.hr.last=list.map(it=>({t:it.q.note.txt+(it.q.ring?' rings':''),c:it.c,hz:it.q.hz}));return list.length}
1"""
CAP = r"""(()=>{const f=NI_hrDraw;window.__pm5aCap=null;NI_hrDraw=function(g,b,pk,o){if(!__pm5aCap&&g.canvas.closest&&g.canvas.closest('#lfMv'))__pm5aCap={g,b:Object.assign({},b),pk:pk.slice(),o:Object.assign({},o),T:g.getTransform()};return f.apply(this,arguments)};window.__pm5aOrig=f;return 1})()"""
CMP = r"""(()=>{const C=__pm5aCap;if(!C)return['no capture'];NI_hrDraw=__pm5aOrig;const src=C.g.canvas,cv=document.createElement('canvas');cv.width=src.width;cv.height=src.height;cv.style.cssText='position:fixed;left:0;top:0;opacity:0;pointer-events:none';document.body.appendChild(cv);
  const g=cv.getContext('2d'),bg=document.createElement('canvas');bg.width=src.width;bg.height=src.height;bg.getContext('2d').drawImage(src,0,0);const out=[];
  const pkN=[{hz:440,db:-10,k:1,note:NI_hrNote(440),ring:false,out:false},{hz:466,db:-12,k:2,note:NI_hrNote(466),ring:true,out:false},{hz:1500,db:-20,k:3,note:NI_hrNote(1500),ring:false,out:true}];
  for(const pk of [C.pk,[],pkN])for(const o of [C.o,{size:'full',top:C.o.top}]){const im=[];for(const fn of [__pm5aRef,NI_hrDraw]){g.setTransform(1,0,0,1,0,0);g.globalCompositeOperation='copy';g.drawImage(bg,0,0);g.globalCompositeOperation='source-over';g.setTransform(C.T);fn(g,C.b,pk,o);im.push(g.getImageData(0,0,cv.width,cv.height).data)}
    let d=0;for(let i=0;i<im[0].length;i++)if(im[0][i]!==im[1][i])d++;out.push(d)}
  cv.remove();return out})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pm5aKb==='function'&&typeof pm5aKbDraw==='function'&&typeof pm5aTw==='function'"), 'PM 5a exists')
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(1500)
    R(FEED); pg.wait_for_timeout(1500)
    ok(R("nbMLive()"), 'the stand-in engine feeds the meters')
    d0 = R("PM5A.draws"); pg.wait_for_timeout(2500)
    ok(R("PM5A.draws") > d0, 'playing: the ruler draws from the kept list', R("PM5A.draws") - d0)
    ok(R("PM5A.kb.size") >= 1 and R("PM5A.builds") <= 8, 'lists kept, not rebuilt each draw', [R("PM5A.kb.size"), R("PM5A.builds")])
    R(REF); R(CAP); pg.wait_for_timeout(1500)
    diffs = R(CMP)
    ok(diffs == [0] * 6, 'same pixels as the old NI_hrDraw (real peaks, none, made-up peaks; mid and full)', diffs)
    ok(R("(()=>{const c=document.createElement('canvas').getContext('2d');c.font='8px monospace';return pm5aTw(c,'A4 +3 c')===c.measureText('A4 +3 c').width&&pm5aTw(c,'A4 +3 c')===c.measureText('A4 +3 c').width})()"), 'kept widths = measureText')
    R("(()=>{clearInterval(window.__pm5aF);NBE.on=false;if(play.on)document.getElementById('bPlay')?.click();return 1})()")
    pg.wait_for_timeout(30000); d1 = R("PM1B.draws"); e1 = R("PM5A.draws"); pg.wait_for_timeout(2500)
    ok(R("PM1B.draws") == d1 and R("PM5A.draws") == e1, 'stopped: the strip and the ruler come to rest', [R("PM1B.draws") - d1, R("PM5A.draws") - e1])
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
