/* ===== task CVP (Ilja 15 Dec 2026): a loop started in the loop dock plays on its own, and switching loops carries on in time ===== */
/* Ilja 15 Dec, 21:05 Brussels: "When you're playing in the clip view, it shouldn't be playing the whole song as well." 21:06: switching from one
   looping clip to another "doesn't continue the playhead on the clip where the previous clip was".
   Ableton for comparison: launching a Session clip with the transport stopped starts the whole Set (every other track plays its Arrangement
   clips), the launched track leaves the Arrangement until Back to Arrangement, and Legato mode lets the newly launched clip take over the
   position of the clip that was playing on that track. Fortuan's dock is meant for trying loops, so here:
   1) Clip only: starting a dock loop while the transport is stopped plays ONLY the dock loops. The other tracks are silent (web scheduler,
      render ahead and 421Thalamus all get no clips for them), the song playhead stays where it was (not drawn, Follow paused), the song loop
      is paused so the loops never jump, and the song end does not stop the loops. Play shows a ring and a tooltip while it lasts.
   2) Back to the song: Play (button) plays the song from where it was; Stop or Space stops and the song playhead is back where it was; stopping the
      last loop stops the transport. The tracks the loops took over play their song clips again.
   3) Legato: a loop launched on a track that is already playing a loop (or, in Clip only, while another loop plays) starts at the same place in
      the bar as the loop it replaces (anchor stored per launch in CVP.an; the launcher's copies are just shifted, ids stay stable).
   Joins the existing engines only (launcher FTL8B, scheduler wrapper, arrangement redraw): no loop, timer, canvas or light of its own.
   Off: UI.cvpX=false (old behaviour). Hooks: window.CVP_HOOKS. */
const CVP={on:false,want:false,leg:0,tk:0,pos0:0,loop0:false,fol0:false,pre:null,an:new Map(),tip:false};
function cvpOk(){return UI.cvpX!==false}
function cvpLen(tid,sc){const c=ftF8Slot(tid,sc);return c?Math.max(1/64,+c.len||0):0}
function cvpAnchor(B){if(!B)return null;const a=CVP.an.get(B.id);return a==null?B.q:a}
/* the loop playing now (the one a new loop takes its place from): the same track first, in Clip only any other playing loop */
function cvpRef(tid,sc){const z=FTL8B.st.get(String(tid));if(z&&z.cur&&z.cur.k==='slot'&&z.cur.sc!==sc)return[tid,z.cur];
  if(!CVP.on)return null;for(const[k,o] of FTL8B.st){if(k===String(tid))continue;if(o.cur&&o.cur.k==='slot'&&(!o.nx||o.nx.k==='slot'))return[k,o.cur]}return null}
/* 3) legato: the queued launch keeps the place in the loop of the loop it replaces */
{const _s=ftF8bSet;ftF8bSet=function(tid,B){const ref=cvpOk()&&CVP.leg&&B&&B.k==='slot'&&play.on?cvpRef(tid,B.sc):null,r=_s.apply(this,arguments);
  try{if(ref){const z=FTL8B.st.get(String(tid)),nx=z&&z.nx;if(nx&&nx.k==='slot'){const L0=cvpLen(ref[0],ref[1].sc),L1=cvpLen(tid,nx.sc);if(L0&&L1){const ph=(((nx.q-cvpAnchor(ref[1]))%L0)+L0)%L0;CVP.an.set(nx.id,nx.q-(ph%L1))}}}}catch(e){}return r}}
{const _l=ftF8bLaunch;ftF8bLaunch=function(){CVP.leg++;try{return _l.apply(this,arguments)}finally{CVP.leg--}}}
{const _b=ftF8bBeh;ftF8bBeh=function(t,B){if(B&&B.k==='slot'&&CVP.an.has(B.id)){const a=arguments;a[1]=Object.assign({},B,{q:CVP.an.get(B.id)});return _b.apply(this,a)}return _b.apply(this,arguments)}}
{const _f=ftF8bFollow;ftF8bFollow=function(tid,B){if(B&&CVP.an.has(B.id)){const a=CVP.an.get(B.id),L=cvpLen(tid,B.sc);if(L){/* the follow action counts whole loops from the anchor, never before the switch */const k=Object.assign({},B,{q:a+Math.ceil((B.q-a)/L-1e-9)*L});return _f.call(this,tid,k)}}return _f.apply(this,arguments)}}
/* drawings that read a loop's start (sweep lines, launcher progress) see the anchor */
function cvpSwapQ(fn,self,args){const sw=[];for(const z of FTL8B.st.values()){const c=z.cur;if(c&&CVP.an.has(c.id)){sw.push([c,c.q]);c.q=CVP.an.get(c.id)}}try{return fn.apply(self,args)}finally{for(const[c,q] of sw)c.q=q}}
{const _w=odkSweep;odkSweep=function(){return CVP.an.size?cvpSwapQ(_w,this,arguments):_w.apply(this,arguments)}}
{const _r=ftF8bRun;ftF8bRun=function(){return CVP.an.size?cvpSwapQ(_r,this,arguments):_r.apply(this,arguments)}}
/* 1) Clip only */
function cvpEnter(){if(CVP.on)return;CVP.on=true;CVP.pos0=pos;CVP.loop0=!!S.loop;CVP.fol0=!!UI.follow;if(S.loop){S.loop=false;try{syncTransportUI()}catch(e){}}UI.follow=false;
  const b=$('#bPlay');if(b){b.classList.add('cvp');b.dataset.cvpT=b.title||'';b.title='Playing only the dock loops. Click to play the song from where it was; Space stops.'}
  if(!CVP.tip){CVP.tip=true;toast('Only the loop plays. Play goes back to the song, Space stops.')}dirty=true}
function cvpLeave(){if(!CVP.on)return;CVP.on=false;pos=CVP.pos0;if(CVP.loop0&&!S.loop){S.loop=true;try{syncTransportUI()}catch(e){}}UI.follow=CVP.fol0;
  const pre=CVP.pre||new Set();CVP.pre=null;for(const tid of[...FTL8B.st.keys()])if(!pre.has(tid))ftF8bSet(tid,{k:'arr'});
  if(!FTL8B.st.size)CVP.an.clear();const b=$('#bPlay');if(b){b.classList.remove('cvp');if(b.dataset.cvpT!=null){b.title=b.dataset.cvpT;delete b.dataset.cvpT}}
  try{if(PHL.w)PHL.wh=''}catch(e){}ftF8bChanged();dirty=true}
{const _t=odkToggle;odkToggle=function(){const go=cvpOk()&&!play.on&&!CVP.on&&!REC.on&&!(typeof FTL8C!=='undefined'&&FTL8C.arm);
  if(go){CVP.want=true;CVP.pre=new Set(FTL8B.st.keys())}try{return _t.apply(this,arguments)}finally{CVP.want=false;if(!CVP.on)CVP.pre=null}}}
{const _g=ftF8bGo;ftF8bGo=function(){if(CVP.want&&!play.on)cvpEnter();return _g.apply(this,arguments)}}
/* the other tracks play nothing while Clip only lasts: the web scheduler, render ahead and 421Thalamus */
function cvpMute(fn,self,args){const sw=[];for(const t of S.tracks){if(FTL8B.st.has(String(t.id)))continue;sw.push([t,t.clips]);t.clips=[]}try{return fn.apply(self,args)}finally{for(const[t,c] of sw)t.clips=c}}
{const _sc=schedule;schedule=function(){return CVP.on&&play.on?cvpMute(_sc,this,arguments):_sc.apply(this,arguments)}}
{const _ns=nbScene;nbScene=function(lite){return CVP.on&&!lite?cvpMute(_ns,this,arguments):_ns.apply(this,arguments)}}
{const _ok=ltRaOk;ltRaOk=function(t){if(CVP.on&&t&&!FTL8B.st.has(String(t.id)))return false;return _ok.apply(this,arguments)}}
/* the song end does not stop the loops (tick's stop past the song end is skipped) */
{const _tk=tick;tick=function(){CVP.tk++;try{return _tk.apply(this,arguments)}finally{CVP.tk--}}}
{const _st=stop;stop=function(){if(CVP.on&&CVP.tk&&play.on)return;const r=_st.apply(this,arguments);if(CVP.on)cvpLeave();return r}}
/* the song playhead is not drawn (it stays where it was); the dock's sweep lines are */
{const _ph=arrPH;arrPH=function(g,w,h){if(!CVP.on||!play.on)return _ph.apply(this,arguments);try{if(PHL.w&&PHL.w.style.display!=='none'){PHL.w.style.display='none';PHL.wh=''}}catch(e){}FB=null;FBJ=null;try{odkSweep(g,w)}catch(e){}}}
/* 2) back to the song: Play plays the song from where it was; the last loop stopping stops the transport */
function cvpSong(){if(!CVP.on)return false;if(play.on)stop();else cvpLeave();start();return true}
document.addEventListener('click',e=>{const b=e.target&&e.target.closest&&e.target.closest('#bPlay');if(!b||!CVP.on)return;e.preventDefault();e.stopImmediatePropagation();cvpSong()},true);
FTL8.subs.push(()=>{if(!CVP.on||!play.on)return;for(const z of FTL8B.st.values())if((z.cur&&z.cur.k==='slot')||(z.nx&&z.nx.k==='slot'))return;setTimeout(()=>{if(CVP.on&&play.on)stop()},0)});
{const st=document.createElement('style');st.textContent='#bPlay.cvp{outline:1.5px solid rgba(255,210,122,.9);outline-offset:-3px}';document.head.appendChild(st)}
window.CVP_HOOKS={st:CVP,enter:cvpEnter,leave:cvpLeave,song:cvpSong,anchor:cvpAnchor};
/* ===== end task CVP ===== */
