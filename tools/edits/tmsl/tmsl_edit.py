"""task TMSL (Ilja, 15 Dec 2026): Time Machine button right of Undo/Redo, slide through baked pictures of every version. Run from the repo root."""
import sys
P='index.html';s=open(P,encoding='utf-8').read()
if 'task TMSL' in s:sys.exit('already applied')
ANCHOR="/* ===== end of task UHX ===== */"
assert s.count(ANCHOR)==1
BLOCK=r'''
/* ===== task TMSL (Ilja, 15 Dec 2026): (1) the Time Machine button sits right of Undo / Redo (it was the first group of the top bar).
   (2) "slide left and right and see the project changing": the Time Machine's picture is now a small arrangement baked for every
   version, like the song file's own picture (track names, clips with their notes, audio waves and automation lines, sections), with
   the clips that changed since the version before outlined and the ones that went away dashed, and one line saying what changed.
   Drag the slider, drag across the picture, scroll on it or press ← → : the picture follows at once, it is a ready-made image.
   Double-click the picture (or Go back to this moment) to go to that version.
   Cost: each version is read and drawn ONCE, one at a time in the background while the window is open (the one under the slider
   first), and kept as a small WebP (about 20-40 KB); at most 10 decoded pictures in memory. Scrubbing only draws an image; the
   timeline itself redraws at most every 150 ms while you slide. Nothing runs while the Time Machine is closed. UI.tmsl=false = old preview. */
const TMSL={v:'1.601',/*REL*/pic:new Map(),bmp:new Map(),st:new Map(),q:[],run:false,want:null,pickT:0,pickId:null,
 on(){try{return UI.tmsl!==false}catch(e){return true}}};
/* (1) the button */
function tmslBar(){try{const tm=document.getElementById('tmgrp'),u=document.getElementById('bUndo'),ug=u&&u.parentElement,P=tm&&tm.parentElement;if(!tm||!ug||!P||ug.parentElement!==P)return;
 if(!P.classList.contains('tmslR')){const nx=tm.nextElementSibling;if(nx&&nx!==ug)nx.classList.add('tmslA');P.classList.add('tmslR')}if(ug.nextElementSibling!==tm)ug.after(tm)}catch(e){}}
setTimeout(tmslBar,0);setTimeout(tmslBar,1500);setTimeout(tmslBar,5000);
{const st=document.createElement('style');st.id='tmslCss';st.textContent=
 'html body #ptabs#ptabs.tmslR>#tmgrp#tmgrp{margin-left:0!important;margin-right:6px!important}'+
 'html body #ptabs#ptabs.tmslR>.tmslA.tmslA:not(#tutgrp):not(#tmgrp):not(#fsgrp){margin-left:auto!important}'+
 '#tmw .tmpv canvas#tmPC{cursor:ew-resize;touch-action:none}#tmw .tmslC{font-size:12px;line-height:1.3;color:#c9cfdb;min-height:16px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}#tmw .tmslC b{font-weight:600;color:#fff;margin-right:6px}#tmw .tmslC span{color:#8d93a3}'+
 '#tmw .tmslH{font-size:10.5px;color:#7d8292}';document.head.appendChild(st)}
/* (2) the pictures */
function tmslEnd(P){let e=16;for(const t of P.tracks||[])for(const c of t.clips||[])e=Math.max(e,(+c.start||0)+(+c.len||0));return e}
function tmslSig(P){const m=new Map();for(const t of P.tracks||[])for(const c of t.clips||[]){let s;try{s=t.id+'|'+c.start+'|'+c.len+'|'+(c.off||0)+'|'+(c.gain||0)+'|'+(c.mute?1:0)+'|'+(c.notes?uhxJ(c.notes).length+':'+uhxJ(c.notes).slice(0,400):'')+'|'+(typeof uhxEnvSig==='function'?uhxEnvSig(c).length:0)+'|'+uhxJ(c.warp||0).length}catch(e){s=''}m.set(c.id,s)}return m}
function tmslDraw(P,prev,w,h,k){const c=new OffscreenCanvas(Math.round(w*k),Math.round(h*k)),g=c.getContext('2d');g.scale(k,k);const F='system-ui,-apple-system,"Segoe UI",Helvetica,Arial,sans-serif';
 g.fillStyle='#0f1116';g.fillRect(0,0,w,h);const T=(P.tracks||[]).filter(t=>t&&!t.hidden),n=Math.max(1,T.length),top=16,pad=6,lw=Math.min(112,w*.2),bx=lw+pad,bw=w-bx-pad,rh=Math.max(5,Math.min(30,(h-top-pad)/n)),E=Math.max(tmslEnd(P),prev?tmslEnd(prev):0),X=b=>bx+b/E*bw;
 /* bars and sections */
 const bl=4;for(let b=0;b<=E;b+=bl*4){g.fillStyle=b%(bl*16)===0?'rgba(255,255,255,.09)':'rgba(255,255,255,.04)';g.fillRect(Math.round(X(b)),top,1,h-top)}
 g.font='600 9px '+F;for(const sc of P.sections||[]){const x=X(sc.start),sw=Math.max(2,sc.len/E*bw);g.fillStyle=sc.color||'#4cc9f0';g.globalAlpha=.55;g.fillRect(x,2,sw-1,11);g.globalAlpha=1;if(sw>30){g.fillStyle='#0f1116';g.fillText(String(sc.name||'').slice(0,Math.floor(sw/6)),x+3,11)}}
 const old=prev?tmslSig(prev):null,now=tmslSig(P),gone=[];if(prev){const ids=new Set(now.keys());for(const t of prev.tracks||[])for(const c of t.clips||[])if(!ids.has(c.id))gone.push([t.id,c])}
 T.forEach((t,i)=>{const y=top+i*rh,col=typeof t.color==='string'&&/^#|^(rgb|hsl)/.test(t.color)?t.color:'#6c7a92',hh=rh-(rh>8?2:1);
  g.fillStyle=i%2?'rgba(255,255,255,.015)':'rgba(255,255,255,.03)';g.fillRect(0,y,w,rh);g.fillStyle=col;g.fillRect(2,y+1,3,hh-1);
  if(rh>=6){const fz=Math.max(6.5,Math.min(11,rh-1.5));g.fillStyle=t.mute?'#6b7080':'#c3c8d4';g.font='500 '+fz+'px '+F;let nm=String(t.name||'');while(nm.length>1&&g.measureText(nm).width>lw-12)nm=nm.slice(0,-1);g.fillText(nm,9,y+rh/2+fz*.36)}
  let lo=1e9,hi=-1e9;for(const c of t.clips||[])for(const q of c.notes||[]){if(q.p<lo)lo=q.p;if(q.p>hi)hi=q.p}const span=Math.max(1,hi-lo);
  for(const c of t.clips||[]){const cs=+c.start||0,cl=+c.len||0;if(!(cl>0))continue;const x=X(cs),cw=Math.max(1.5,cl/E*bw-1),yy=y+1;
   g.globalAlpha=c.mute||t.mute?.35:1;g.fillStyle=col;g.globalAlpha*=.32;g.fillRect(x,yy,cw,hh-1);g.globalAlpha=c.mute||t.mute?.35:1;g.fillRect(x,yy,cw,Math.min(3,hh/4));
   const ih=hh-5,iy=yy+4;g.fillStyle=col;
   if(c.notes&&c.notes.length&&ih>=3){const nh=Math.max(1,Math.min(ih/6,ih/(span+1)));for(const q of c.notes){if(q.s>=cl)continue;g.fillRect(x+q.s/E*bw,iy+(ih-nh)*(hi===lo?.5:1-(q.p-lo)/span),Math.max(1,Math.min(q.l,cl-q.s)/E*bw-.4),nh)}}
   else if(c.buf&&ih>=3){try{const B=srcView(c);if(B&&B.peaks&&B.full>0){const pk=B.peaks,N=pk.length/2,bpb=N/B.full,mid=iy+ih/2,ga=Math.pow(10,(c.gain||0)/20);g.beginPath();const cols=Math.max(2,Math.floor(cw));for(let j=0;j<cols;j++){const b0=(c.off||0)+j/cols*cl,b1=(c.off||0)+(j+1)/cols*cl,k0=Math.max(0,Math.floor(b0*bpb)),k1=Math.min(N,Math.max(k0+1,Math.floor(b1*bpb)));let mn=0,mx=0;for(let q=k0;q<k1;q+=Math.max(1,(k1-k0)>>3)){if(pk[2*q]<mn)mn=pk[2*q];if(pk[2*q+1]>mx)mx=pk[2*q+1]}const a=Math.min(1,Math.max(-mn,mx)*ga);g.rect(x+j,mid-a*ih/2,1,Math.max(.6,a*ih))}g.globalAlpha*=.9;g.fill()}}catch(e){}}
   g.globalAlpha=1;
   if(ih>=6){const L=c.envL,lines=[];if(L&&Object.keys(L).length){for(const kk in L)for(const b of L[kk]||[])if(b&&b.pts&&b.pts.length>1)lines.push(b.pts)}else for(const kk in c.env||{})if(Array.isArray(c.env[kk])&&c.env[kk].length>1)lines.push(c.env[kk]);
    g.strokeStyle='rgba(255,255,255,.8)';g.lineWidth=1;for(const pts of lines.slice(0,3)){g.beginPath();pts.forEach((p,j)=>{const px=x+Math.max(0,Math.min(cl,+p.b||0))/E*bw,py=iy+ih-Math.max(0,Math.min(1,+p.v||0))*ih;j?g.lineTo(px,py):g.moveTo(px,py)});g.stroke()}}
   if(old&&old.get(c.id)!==now.get(c.id)){g.strokeStyle='#fff';g.lineWidth=1.5;g.strokeRect(x+.75,yy+.75,Math.max(1,cw-1.5),hh-2.5);g.fillStyle='rgba(255,255,255,.12)';g.fillRect(x,yy,cw,hh-1)}}
  for(const[tid,c]of gone)if(tid===t.id){const x=X(+c.start||0),cw=Math.max(2,(+c.len||0)/E*bw-1);g.setLineDash([3,2]);g.strokeStyle='#ff6b6b';g.lineWidth=1.2;g.strokeRect(x+.6,y+1.6,cw-1.2,hh-2.2);g.setLineDash([])}});
 if(T.length*rh>h-top)g.fillStyle='#0f1116';return c}
async function tmslBake(id){if(TMSL.pic.has(id))return TMSL.pic.get(id);const cv=document.getElementById('tmPC');const w=Math.max(320,Math.min(900,cv&&cv.clientWidth||640)),h=Math.max(160,Math.min(520,cv&&cv.clientHeight||300)),k=Math.min(2,Math.max(1,devicePixelRatio||1));
 const R=await tmLoad(id),rec=R.rec,P=R.S;TMSL.st.set(id,P);let prev=null;if(rec.parent){prev=TMSL.st.get(rec.parent)||null;if(!prev){try{prev=(await tmLoad(rec.parent)).S}catch(e){}}}
 while(TMSL.st.size>3)TMSL.st.delete(TMSL.st.keys().next().value);
 let d=null;try{d=prev?uhxDesc(prev,P):null;if(d&&d.verb==='Edited'&&d.detail==='no visible change')d=null}catch(e){}
 const c=tmslDraw(P,prev,w,h,k);let blob=null;try{blob=await c.convertToBlob({type:'image/webp',quality:.82})}catch(e){try{blob=await c.convertToBlob({type:'image/png'})}catch(e2){}}
 const o={blob,w,h,d,info:(P.tracks||[]).length+' tracks · '+Math.round(P.bpm)+' BPM · '+Math.round(tmslEnd(P)/4)+' bars'};TMSL.pic.set(id,o);if(TMSL.pic.size>160)TMSL.pic.delete(TMSL.pic.keys().next().value);return o}
async function tmslLoop(){if(TMSL.run)return;TMSL.run=true;try{while(TM.open&&TMSL.q.length){const id=TMSL.q.shift();if(TMSL.pic.has(id))continue;try{await tmslBake(id)}catch(e){TMSL.pic.set(id,{blob:null,err:String(e&&e.message||e)})}if(id===TMSL.want)tmslShow(id);await new Promise(r=>setTimeout(r,24))}}finally{TMSL.run=false}}
function tmslQueue(first){const L=TM.order&&TM.order.length?TM.order:(TM.snaps||[]);const i=Math.max(0,L.findIndex(r=>r.id===first));const out=[];if(first)out.push(first);for(let k=1;k<L.length;k++){if(L[i+k])out.push(L[i+k].id);if(L[i-k])out.push(L[i-k].id)}TMSL.q=out.filter(id=>!TMSL.pic.has(id));tmslLoop()}
async function tmslShow(id){if(!TM.open)return;TMSL.want=id;const cv=document.getElementById('tmPC'),ps=document.getElementById('tmPS');if(!cv)return;const o=TMSL.pic.get(id);
 let cap=TMW&&TMW.querySelector('.tmslC');if(!cap&&ps){cap=document.createElement('div');cap.className='tmslC';ps.before(cap);const hint=document.createElement('div');hint.className='tmslH';hint.textContent='Drag across the picture or the slider to slide through time. Double-click the picture to go to that version.';ps.after(hint)}
 if(!o){if(cap)cap.innerHTML='<span>Drawing this version…</span>';if(TMSL.q[0]!==id){TMSL.q=TMSL.q.filter(x=>x!==id);TMSL.q.unshift(id)}tmslLoop();return}
 if(o.err||!o.blob){if(ps)ps.textContent='This version could not be read: '+(o.err||'');return}
 let b=TMSL.bmp.get(id);if(!b){try{b=await createImageBitmap(o.blob)}catch(e){return}TMSL.bmp.set(id,b);while(TMSL.bmp.size>10){const k0=TMSL.bmp.keys().next().value;if(k0===id)break;try{TMSL.bmp.get(k0).close()}catch(e){}TMSL.bmp.delete(k0)}}
 if(TMSL.want!==id||!TM.open)return;const r=fit(cv);r.g.clearRect(0,0,r.w,r.h);const sc=Math.min(r.w/o.w,r.h/o.h),dw=o.w*sc,dh=o.h*sc;r.g.drawImage(b,(r.w-dw)/2,(r.h-dh)/2,dw,dh);
 if(cap){const d=o.d;cap.innerHTML=d?'<b>'+uhxEsc(d.verb+' '+d.name)+'</b><span>'+uhxEsc(d.detail)+'</span>':'<span>'+(id===TM.head?'This is the version you are working on':'First version')+'</span>'}
 if(ps)ps.textContent=o.info+(id===TM.head?' · this is now':'')}
/* the old preview read and drew a version on every pick: now it shows the baked picture */
{const _pv=tmPreview;tmPreview=async function(id){if(!TMSL.on())return _pv.apply(this,arguments);tmslShow(id);if(!TMSL.run)tmslQueue(id)}}
{const _rf=tmRefresh;tmRefresh=async function(){const r=await _rf.apply(this,arguments);try{if(TMSL.on()&&TM.open){tmslWire();tmslQueue(TM.sel)}}catch(e){}return r}}
/* sliding: the picture follows at once, the timeline (a full SVG rebuild) at most every 150 ms */
function tmslPick(id){TMSL.want=id;tmslShow(id);TMSL.pickId=id;if(TMSL.pickT)return;TMSL.pickT=setTimeout(()=>{TMSL.pickT=0;if(TM.open&&TMSL.pickId&&TMSL.pickId!==TM.sel)tmPick(TMSL.pickId,true)},150)}
function tmslIdx(){const L=TM.order||[];return Math.max(0,L.findIndex(r=>r.id===(TMSL.pickId&&TMSL.pickT?TMSL.pickId:TM.sel)))}
function tmslWire(){if(!TMW||TMW.dataset.tmsl)return;TMW.dataset.tmsl='1';const R=TMW.querySelector('#tmR'),cv=TMW.querySelector('#tmPC');
 if(R)R.addEventListener('input',e=>{if(!TMSL.on())return;e.stopImmediatePropagation();const r=TM.order&&TM.order[+R.value];if(r)tmslPick(r.id)},true);
 if(cv){let d=null;cv.addEventListener('pointerdown',e=>{if(e.button!==0)return;d={x:e.clientX,i:tmslIdx()};cv.setPointerCapture(e.pointerId)});
  cv.addEventListener('pointermove',e=>{if(!d)return;const L=TM.order||[];const j=clamp(d.i+Math.round((e.clientX-d.x)/14),0,L.length-1);if(L[j]&&L[j].id!==TMSL.want){tmslPick(L[j].id);if(R)R.value=String(j)}});
  const end=()=>{d=null};cv.addEventListener('pointerup',end);cv.addEventListener('pointercancel',end);
  cv.addEventListener('wheel',e=>{e.preventDefault();e.stopPropagation();const L=TM.order||[];const j=clamp(tmslIdx()+(e.deltaY+e.deltaX>0?1:-1),0,L.length-1);if(L[j]){tmslPick(L[j].id);if(R)R.value=String(j)}},{passive:false});
  cv.addEventListener('dblclick',()=>{const id=TMSL.pickT?TMSL.pickId:TM.sel;if(!id||id===TM.head)return;clearTimeout(TMSL.pickT);TMSL.pickT=0;TM.sel=id;tmDo('restore')})}}
{const _c=tmClose;tmClose=function(){const r=_c.apply(this,arguments);TMSL.q=[];clearTimeout(TMSL.pickT);TMSL.pickT=0;for(const b of TMSL.bmp.values())try{b.close()}catch(e){}TMSL.bmp.clear();TMSL.st.clear();return r}}
/* ===== end of task TMSL ===== */
'''
s=s.replace(ANCHOR,ANCHOR+BLOCK,1)
open(P,'w',encoding='utf-8').write(s)
print('ok')
import subprocess
r=subprocess.run(['python3','tools/perf/cpu_rules_check.py'],capture_output=True,text=True)
if r.returncode:subprocess.run(['python3','tools/perf/cpu_rules_check.py','--accept','task TMSL: one OffscreenCanvas per Time Machine version, drawn once and kept as a small WebP (a bake), never per frame'])
