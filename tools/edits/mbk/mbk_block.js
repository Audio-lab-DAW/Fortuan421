/* ===== task MBK (Ilja, 15 Dec 2026): MacBook Pro 2017 B1 Light reports (page 1.533). Three costs that hit a slow Mac in every look.
   1. krwScan (device dial screens) froze 0.75-1.5 s per track select on the MacBook (37-61 ms/s in every look, Lightest too): krwLamp measured each
      dial right after writing the previous dial's lamps, so the browser laid the page out again once per dial. mbkLampAll does the same lamps in two
      passes: every dial is measured first, then everything is written. The writes are lamps and reflections (absolutely placed, clip paths, box
      reflections), which never move what is measured, so the result is the same. Off: UI.mbkKrw=false.
   2. uvPRun (glass page copies, the biggest cost with the Mixer open: 71 ms/s, single copies 200-250 ms): a copy that takes long to paint waits
      longer before the next one, so copies never take more than about 6 % of the time on a slow machine. A copy under 8 ms (fast Macs) keeps its
      old rate. Off: UI.mbkUvp=false.
   3. vizFrame (the Visualizer, top cost in Lightest and Live Maximum: 49 ms/s): it drew at devicePixelRatio x zoom (2.7x on the MacBook). In the light
      looks (body.fxmin) it draws at 1x. Off: UI.mbkViz=false.
   MBK_HOOKS.n() = counters. UI.mbkX=false = all off. ===== */
const MBK={n:{lampBatch:0,lamps:0,uvpWait:0,uvpMs:0,vizLo:0}};
function mbkOn(k){try{if(UI.mbkX===false)return false;return UI['mbk'+k]!==false}catch(e){return true}}
/* 1. the dial lamps of a whole krwScan in two passes (same maths as krwLamp, split into read and write) */
function mbkLampAll(J){MBK.n.lampBatch++;const D=[];
  for(const [k,row,vrow,sp2] of J){const v=k.querySelector(':scope>svg');if(!v)continue;MBK.n.lamps++;
    const sp=k.querySelector(':scope>span'),op=k.querySelector(':scope>output'),W=k.offsetWidth,kr=k.getBoundingClientRect(),ks=krwZ(k),
      yy=e=>{const r=e.getBoundingClientRect();return[(r.top-kr.top)/ks,(r.bottom-kr.top)/ks,(r.left-kr.left)/ks,(r.right-kr.left)/ks]},
      RR=row&&row.isConnected?yy(row):null,RV=vrow&&vrow.isConnected?yy(vrow):RR,two=!!sp2,
      t0=sp?sp.offsetTop+sp.offsetHeight:0,t1=op?op.offsetTop:k.offsetHeight,
      txt=(e,pw)=>{const w=Math.min(e.offsetWidth,W-4,(e.textContent||'').trim().length*pw+4);return[(W-w)/2,e.offsetTop+2,w,e.offsetHeight-4]};
    const d={k,row,vrow,sp,op,v,W,RR,RV,two,t0,t1};
    if(!two&&sp&&sp.offsetHeight>5){const cs=krwCs(sp);d.lt={col:cs.color,fs:parseFloat(cs.fontSize)||10,box:txt(sp,5.4),Y:RR?yy(sp):null}}
    if(op&&op.offsetHeight>5){const cs=krwCs(op);d.lo={col:cs.color,fs:parseFloat(cs.fontSize)||10,box:txt(op,6.2),Y:RV?yy(op):null,font:cs.font,ls:cs.letterSpacing,ta:cs.textAlign}}
    d.X=RR?yy(v):null;d.first=k.classList.contains('krwF');d.last=k.classList.contains('krwL');d.c=krwCs(k).getPropertyValue('--c').trim()||'#ff9d2e';D.push(d)}
  for(const d of D){const {k,row,vrow,sp,op,v,W,RR,RV,two,t0,t1}=d;
    const a=krwMk(k,'krwLa',row);if(!a.dataset.lspLive)a.dataset.lspLive='krw'+(++KRW.n);{const q=Math.max(8,t1-t0-2);krwBox(a,(W-q)/2,(t0+t1-q)/2,q,q)}
    if(two&&sp){const l=k.querySelector(':scope>i.krwLt');if(l)l.remove();sp.style.clipPath=''}
    if(d.lt){const l=krwMk(k,'krwLt',row);l.dataset.lspPow='.17';l.style.background=d.lt.col;krwBox(l,...d.lt.box);
      if(RR){const fs=d.lt.fs,Y=d.lt.Y,H=Y[1]-Y[0],pt=Math.max(0,(H-fs)/2+fs*.03),dd=Math.round(Y[0]-pt-RR[0]-KRWW);
        sp.style.setProperty('--krwRd',dd+'px');sp.style.setProperty('--krwRp',pt.toFixed(2)+'px');sp.style.clipPath=krwCut(W,[RR[0]-Y[0],RR[0]-Y[0]+KRWW],[Math.max(pt-.4,RR[0]-Y[0]+KRWW),H+20],0)}}
    if(d.lo){const o=d.lo,l=krwMk(k,'krwLo',vrow||row);l.dataset.lspPow='.22';l.style.background=o.col;krwBox(l,...o.box);
      if(RV){const fs=o.fs,Y=o.Y,H=Y[1]-Y[0],feet=Y[1]-((H-fs)/2+fs*.2),wt=RV[1]-KRWW;op.style.clipPath='';
        let w=k.querySelector(':scope>i.krwMw');if(!w){w=document.createElement('i');w.className='krwMw';w.setAttribute('aria-hidden','true');w.innerHTML='<b></b>';k.append(w)}
        const m=w.firstChild,L=Y[2]-8,ws=w.style,ms=m.style;ws.left=L.toFixed(2)+'px';ws.top=wt.toFixed(2)+'px';ws.width=(Y[3]-Y[2]+16).toFixed(2)+'px';ws.height=KRWW+'px';
        ms.left='8px';ms.top=(Y[0]-wt).toFixed(2)+'px';ms.width=(Y[3]-Y[2]).toFixed(2)+'px';ms.height=H.toFixed(2)+'px';ms.font=o.font;ms.letterSpacing=o.ls;ms.color=o.col;ms.textAlign=o.ta;
        ms.transformOrigin='50% '+(feet-Y[0]).toFixed(2)+'px';ms.transform='translateY('+(wt-feet+.2).toFixed(2)+'px) scale(1.05,-.55)';
        k._krwM=m;k._krwO=op;m._h=null;krwMirror(k)}}
    {const X=d.X,q=2;let side='',cut='';
      if(X&&d.first&&X[2]+q-(RR[2]+KRWW)<4){side='left';v.style.setProperty('--krwSd',Math.round(X[2]-q-KRWW-RR[2])+'px');
        cut=krwCut(X[1]-X[0],[RR[2]-X[2],RR[2]-X[2]+KRWW],[Math.min(q-.4,RR[2]-X[2]+KRWW),X[3]-X[2]+20],1)}
      else if(X&&d.last&&RR[3]-KRWW-(X[3]-q)<4){side='right';v.style.setProperty('--krwSd',Math.round(RR[3]-KRWW-X[3]-q)+'px');
        const w=X[3]-X[2];cut=krwCut(X[1]-X[0],[-20,Math.max(w-q+.4,RR[3]-KRWW-X[2])],[RR[3]-KRWW-X[2],RR[3]-X[2]],1)}
      if(side){v.dataset.krwS=side;v.style.clipPath=cut}else if(v.dataset.krwS){delete v.dataset.krwS;v.style.clipPath=''}}
    k._krwC=d.c;k._krwS=-1;krwLv(k)}}
/* 2. glass page copies: a slow copy waits in proportion to its cost (about 6 % of the time at most) */
try{const _p=uvPPaint;uvPPaint=function(T,regs){const t=performance.now(),r=_p.apply(this,arguments);try{const ms=performance.now()-t;if(mbkOn('Uvp')&&T&&ms>8){T.t=Math.max(T.t||0,t)+ms*15;MBK.n.uvpWait++;MBK.n.uvpMs=Math.round(MBK.n.uvpMs+ms)}}catch(e){}return r};
  try{Object.defineProperty(uvPPaint,'name',{value:'uvPPaint'})}catch(e){}window.uvPPaint=uvPPaint}catch(e){}
/* 3. the Visualizer at 1x in the light looks */
try{const _d=vzDp;vzDp=function(){try{if(mbkOn('Viz')&&document.body.classList.contains('fxmin')){MBK.n.vizLo++;return 1}}catch(e){}return _d.apply(this,arguments)};window.vzDp=vzDp}catch(e){}
window.MBK_HOOKS={n:()=>Object.assign({},MBK.n),lampAll:mbkLampAll,on:mbkOn};
/* ===== end of task MBK ===== */
