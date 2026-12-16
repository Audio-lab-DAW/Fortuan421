/* ===== task PRM (Ilja 16 Dec 2026, 05:09 Brussels): a repeated clip is ONE clip in the piano roll too.
   "It's technically one but doubled, so it should just show the piano roll until the half, and then it should show the clip ...
   you are editing one and the other ones are just mirroring." A chain of repeats (task CRP: c.rg / c.rgL / c.rgO) opens in the
   clip piano roll (task PIC) on ONE full repeat, the master; every other repeat mirrors it live and is drawn as a copy.
   Fixes:
   - the edited repeat is always the first whole repeat (the original, like Logic's loops): double-click on any repeat (or a cut-off
     end piece) opens it, a click on another repeat of the same chain keeps editing it (no refit)
   - the clip piano roll follows the master while the chain is pulled longer or shorter with the repeat tabs: the tabs rebuild
     the chain from a pool of clip objects, so a left-tab pull handed the edited clip object to a tiny cut-off piece at the
     left; the box shrank to a stub and then hid (Ilja's 4th screenshot). Now the master is found again by place each redraw.
   - an edit never makes one repeat longer than its seam: fitClip (grows a clip to whole bars when a note ends past it) skips
     repeats, which broke the chain into overlapping clips (the 9-bar clip of the 1st screenshot)
   - the loop follows the master when the chain moves
   - live mirror: while a note is dragged in the master, every other repeat draws the master's notes in the same frame (LK copies
     them for real on the edit's end)
   Look (Logic loops, Ableton/Bitwig loop marks, FL pattern repeats): repeats after the first are drawn slightly dimmer, each
   seam has a small notch, each later repeat shows its number (2, 3, ...) in the header, and the last one shows the count (×2.2).
   All of it is drawn inside the clip picture (task CLC cache), so it costs nothing per frame; no loop, timer, canvas or observer.
   Off: UI.prmX=false. Test: tools/ui-tests/taskPRM.py. */
const PRM={s:null,rg:null,n:0,hf:-1,h:0};
function prmOn(){return UI.prmX!==false}
/* the master of a chain: a whole repeat (length rgL, content offset rgO): the first one, or the one nearest `near` (a beat) while following */
function prmFull(m){return m.rg&&m.rgL>0&&Math.abs(m.len-m.rgL)<1e-6&&Math.abs((+m.off||0)-(+m.rgO||0))<1e-6}
function prmMaster(t,c,near){if(!t||!c||!c.rg)return c;const ms=crpChain(t,c);if(ms.length<2)return c;const F=ms.filter(prmFull);if(!F.length)return ms.slice().sort((p,q)=>q.len-p.len)[0];
  if(near==null)return F[0];const b=near;let best=F[0],bd=1e9;for(const m of F){const d=Math.abs(m.start-b);if(d<bd){bd=d;best=m}}return best}
/* the chain the clip piano roll edits (empty when it is not a chain) */
function prmMates(){if(!PIC.on||!PIC.c||!PIC.c.rg||!PIC.t)return null;const ms=crpChain(PIC.t,PIC.c);return ms.length>1?ms:null}
/* re-find the master after the repeat tabs rebuilt the chain (pool objects change role), or after the chain moved */
function prmFollow(){if(!prmOn()||!PIC.on||!PIC.t)return;const t=PIC.t;let c=PIC.c;
  if(!c||!t.clips.includes(c)){const rg=PRM.rg;c=rg?t.clips.find(q=>q.rg===rg):null;if(!c)return}
  if(!c.rg){PRM.rg=null;PRM.s=c.start;if(c!==PIC.c)prmSwitch(c);prmLoop(c);return}
  const m=prmMaster(t,c,PRM.s!=null&&PRM.rg===c.rg?PRM.s:null);PRM.rg=m.rg;PRM.s=m.start;if(m!==PIC.c)prmSwitch(m);prmLoop(m)}
function prmSwitch(m){PIC.c=m;PR.cid=m.id;PIC.k='';PRM.n++;try{const el=$('#pr');if(el)el.style.setProperty('--picC',m.color||PIC.t.color||'#5a9bff')}catch(e){}dirty=true}
function prmLoop(c){if(!PIC.lp||UI.picLoop===false||!S.loopRange)return;const a=c.start,b=c.start+c.len;if(Math.abs(S.loopRange.a-a)<1e-9&&Math.abs(S.loopRange.b-b)<1e-9)return;
  S.loopRange={a,b};S.loop=true;if(play.on){play.la=loopA();play.lb=loopB();play.lo=true;play.past=false}try{syncTransportUI()}catch(e){}}
{const _e=picEnter;picEnter=function(t,c){if(prmOn()&&t&&c&&c.rg){const m=prmMaster(t,c);if(PIC.on&&PIC.t===t&&PIC.c===m){selC=m.id;dirty=true;return true}c=m;
    if(!UI.prmTold&&crpChain(t,c).length>1){UI.prmTold=1;try{saveUI()}catch(e){}setTimeout(()=>{try{toast('A repeated clip: you edit one repeat, and every other repeat mirrors it. Right-click › Make this repeat a single clip to edit one on its own.')}catch(er){}},60)}}
  const r=_e.call(this,t,c);if(r&&PIC.c){PRM.rg=PIC.c.rg||null;PRM.s=PIC.c.start}return r}}
{const _d=drawArr;drawArr=function(){if(PIC.on)try{prmFollow()}catch(e){console.error('task PRM',e)}return _d.apply(this,arguments)}}
/* an edit never pushes a repeat past its seam */
{const _f=fitClip;fitClip=function(c){if(prmOn()&&c&&c.rg){const f=findClip(c.id);if(f&&crpIsGrp(f.t,c))return}return _f.apply(this,arguments)}}
/* live mirror: the other repeats of the edited chain draw the master's notes (a hash of them keys their cached picture) */
function prmHash(){if(PRM.hf===FRN)return PRM.h;let h=0;for(const n of PIC.c.notes||[])h=(h*31+n.s*977+n.p*13+n.l*71+n.v*5)%1e9;PRM.hf=FRN;PRM.h=h;return h}
function prmMirror(t,c){return prmOn()&&PIC.on&&PIC.c&&c&&c!==PIC.c&&c.notes&&c.rg&&c.rg===PIC.c.rg&&t===PIC.t&&PIC.c.notes}
/* where a clip sits in its chain: {i: repeat number from 1, n: repeats, x: count text for the last one} */
function prmPos(t,c){if(!c||!c.rg||!t)return null;const e=crpIdx(t).get(c.id);if(!e||!e.f)return null;const ms=e.ch.ms,i=ms.indexOf(c);if(i<0)return null;
  const L=c.rgL>0?c.rgL:c.len,A=ms[0].start,B=ms[ms.length-1].start+ms[ms.length-1].len,r=(B-A)/L,q=Math.round(r);return{i:i+1,n:ms.length,last:i===ms.length-1,x:'×'+(Math.abs(r-q)<.03?q:r.toFixed(1))}}
{const _s=clipSig;clipSig=function(t,c){let r=_s.apply(this,arguments);if(!prmOn()||!c||!c.rg)return r;try{const p=prmPos(t,c);if(p)r+='|prm'+p.i+(p.last?p.x:'');if(prmMirror(t,c))r+='|pm'+prmHash()}catch(e){}return r}}
{const _d=drawClip;drawClip=function(g,t,c,G,w){if(!prmOn()||!c||!c.rg)return _d.apply(this,arguments);const mi=prmMirror(t,c),own=c.notes;if(mi)c.notes=PIC.c.notes;let r;
  try{r=_d.apply(this,arguments)}finally{if(mi)c.notes=own}try{prmMarks(g,t,c,G)}catch(e){console.error('task PRM',e)}return r}}
/* the copies look: dimmer body, a notch at the seam, the repeat number, the count on the last one */
function prmMarks(g,t,c,G){const p=prmPos(t,c);if(!p||G.h<10)return;const top=G.top>0?G.top:0,x=Math.round(G.x)+.5,e=crpIdx(t).get(c.id),sel=!!(e&&e.ch.sel)||c.id===selC||SELCS.has(c.id);
  let ink='rgba(255,255,255,.66)';try{ink=cetFill(g,t,c,sel).ink||ink}catch(er){}g.save();
  if(p.i>1){g.globalAlpha=1;g.fillStyle=LOOK.tm&&LOOK.tm.mode==='light'?'rgba(255,255,255,.22)':'rgba(6,7,10,.2)';g.fillRect(G.x,G.y+top,G.w,G.h-top);
    const s=Math.min(5,Math.max(3,top*.4));g.fillStyle=ink;g.globalAlpha=.75;g.beginPath();g.moveTo(x-s,G.y);g.lineTo(x+s,G.y);g.lineTo(x,G.y+s*1.1);g.closePath();g.fill();
    if(top>=9&&G.w>=26){const fs=Math.max(7,Math.min(10,top*.62));g.font='600 '+fs.toFixed(1)+'px Inter,system-ui,sans-serif';g.textBaseline='middle';g.fillStyle=ink;g.globalAlpha=.7;g.textAlign='left';
      g.fillText('↻'+p.i,G.x+s+3,G.y+top/2+.5)}}
  if(p.last&&top>=9&&G.w>=60){const fs=Math.max(7,Math.min(10,top*.62));g.font='600 '+fs.toFixed(1)+'px Inter,system-ui,sans-serif';g.textBaseline='middle';g.textAlign='right';g.fillStyle=ink;g.globalAlpha=.75;g.fillText(p.x,G.x+G.w-22,G.y+top/2+.5)}
  g.restore()}
window.PRM_HOOKS={state:()=>({on:PIC.on,cid:PIC.c&&PIC.c.id,rg:PRM.rg,s:PRM.s,sw:PRM.n,mates:(prmMates()||[]).map(q=>q.id)}),master:(id)=>{const f=findClip(id);return f?prmMaster(f.t,f.c).id:null}};
/* ===== end task PRM ===== */
