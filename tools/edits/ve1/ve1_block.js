/* ===== task VE1 (Ilja, 14 Dec 2026: "one consolidated engine"; the value engine, docs/perf/value-engine-design.md section 4 row VE1, notes in docs/perf/value-engine-ve1.md) =====
   The page side of the one parameter system: registry, gestures, value versus edit. Wrappers only; nothing here draws, runs a loop or reads a box.
   REGISTRY  VE.reg: one record per parameter id (pid = the PAREG id: m:master, t:<track>:vol|pan|sd-<return>, f:<track>:<fx>:<key>,
             i:/c:<track>:<key>, x:<track>:<macro>), kept across paEnum's rebuilds: {pid, e (the current PAREG entry), ver (counts every set),
             g (the open gesture or null)}. Every CT control resolves to its pid (vePid) through the wrapped setter, so CT is a view of the registry.
   EVENTS    every set through a CT control or a PAREG entry is noted (ver++, VE.dirty, veOn('set')) with its source: user, wheel, midi, link,
             prog (automation, modulators, anything else). veOn('touch') fires at real begin and end of a hand gesture, veOn('edit') when the
             song is marked edited after one.
   GESTURES  pointer down to pointer up on a control; a wheel step or a controller message (inside ctlMsg) opens one that ends 300 ms after the
             last message; veTouch(pid,on,src) for real touch sensors (Push encoders, Mackie faders: task VE6).
   VALUE VS EDIT (ON by default since task VE4; UI.veGest=false = the emergency fallback): while a gesture is open, the changed(false) a control's setter calls is a VALUE: it is
             counted, the value work runs (VE_HOOKS.onValue: 421Thalamus knob send, web engine graph, controller feedback) and the edit chain
             (Map, warp, crossfades, glass scene, clip envelope merge, save timer, the other ~35 wrappers) is skipped. At the end of the
             gesture, or after the hand rested 1 s, changed(false) runs ONCE. Every other changed() call passes untouched. UI.veGest off = as before.
   SWITCHES  UI.veReg=false: the wrappers pass straight through (no registry, no events). UI.veGest=false: no value versus edit (fallback). UI.veX=false: no cross-check.
   COUNTERS  veStat().ve1: sets by source, gestures, held / passed / flushed changed() calls, controls without a pid, and the cross-check:
             4 times a second every registered value is compared with the last one seen; miss = it moved with no set event and no changed()
             (a writer that goes round the registry), missEdit = it moved with a changed() but no event (presets, undo, paste). */
const VE={reg:new Map(),gen:0,ctx:null,src:null,sc:null,hand:null,open:new Set(),pend:0,pendT:0,tm:0,seat:0,wf:null,dirty:new Set(),S:null,xk:0,chg:0,xchg:0,ccMs:300,restMs:1000,
  subs:{set:[],touch:[],edit:[]},by:{},unk:{},missBy:{},missIds:[],
  n:{set:0,tb:0,te:0,late:0,held:0,pass:0,struct:0,flush:0,rest:0,unk:0,noreg:0,miss:0,missEdit:0,seen:0,scan:0,sync:0,err:0}};
const VE_HAND={user:1,wheel:1,midi:1,mackie:1,push:1,osc:1,plugin:1};
function veRegOn(){try{return UI.veReg!==false}catch(e){return false}}
function veGestOn(){try{return UI.veGest!==false&&UI.veReg!==false}catch(e){return false}}   /* ON by default since task VE4 (v1.43x, Ilja's 14 Dec rule: fully integrated); UI.veGest=false = emergency fallback */
/* the parameter id of a control id (CT), or null when the control is not a registered parameter */
function vePid(cid){if(typeof cid!=='string')return null;
  if(cid==='ms'||cid==='hp:master'||cid==='mx:master')return'm:master';
  if(cid.startsWith('hd:'))return't:'+cid.slice(3)+':vol';
  if(cid.startsWith('hp:'))return't:'+cid.slice(3)+':pan';
  if(cid.startsWith('mx:')){const p=cid.split(':');if(p[2]==='s'&&p[3])return't:'+p[1]+':sd-'+p.slice(3).join(':');return p[2]==='vol'||p[2]==='pan'?'t:'+p[1]+':'+p[2]:null}
  let t=null;try{t=curT()}catch(e){}if(!t)return null;try{return ct2pa(cid,t)}catch(e){return null}}
function veRec(pid){return VE.reg.get(pid)||null}
function veOn(ev,fn){const a=VE.subs[ev];if(!a||typeof fn!=='function')return()=>{};a.push(fn);return()=>{const i=a.indexOf(fn);if(i>=0)a.splice(i,1)}}
function veEmit(ev,a,b,c){const L=VE.subs[ev];for(let i=0;i<L.length;i++){try{L[i](a,b,c)}catch(e){VE.n.err++;console.error('task VE1',ev,e)}}}
function veNote(rec,src){rec.ver++;rec.t=1;VE.n.set++;VE.by[src]=(VE.by[src]||0)+1;VE.dirty.add(rec);if(VE.subs.set.length)veEmit('set',rec,src)}
/* the consumer of the dirty set (task VE2's painter, VE4's sender): fn(rec) for every parameter set since the last drain */
function veDrain(fn){const D=VE.dirty;if(!D.size)return 0;const n=D.size;if(fn)for(const r of D){try{fn(r)}catch(e){VE.n.err++}}D.clear();return n}
/* registry: paEnum's entries carry the records. Runs when paEnum runs (a structure change, and pmScan's one rebuild a second). */
function veSync(out){const g=++VE.gen,R=VE.reg;VE.n.sync++;
  for(const e of out){let r=R.get(e.id);if(!r){r={pid:e.id,e,ver:0,t:0,n:NaN,g:null,st:g};R.set(e.id,r)}else{r.e=e;r.st=g}
    e._vr=r;if(!e._ve&&typeof e.set==='function'){const s0=e.set;e._ve=1;e._s0=s0;
      e.set=function(v){const rec=e._vr;if(!rec||!veRegOn())return s0.apply(this,arguments);const k=rec.ver,prev=VE.ctx;let src=prev?(prev.rec===rec?prev.src:'link'):(VE.src||'prog');
        try{if(!prev&&VE_HAND[src]){veAuto(rec,src,null);if(VE.sc)VE.sc.n++}}catch(er){VE.n.err++}
        VE.ctx={rec,src,cid:null,hold:prev?prev.hold:false,ne:prev?prev.ne:0,h:0};
        try{return s0.apply(this,arguments)}finally{VE.ctx=prev;if(rec.ver===k)veNote(rec,src)}}}}
  if(R.size>out.length)for(const[k,r]of R)if(r.st!==g){if(r.g)veEnd(r);R.delete(k);VE.dirty.delete(r)}}
{const _pe=paEnum;paEnum=function(){const out=_pe.apply(this,arguments);try{if(veRegOn())veSync(out)}catch(e){VE.n.err++;console.error('task VE1 registry',e)}return out}}
/* gestures */
function veBegin(rec,src,kind,C){const now=performance.now();rec.g={src,kind,C:C||null,t0:now,until:now+VE.ccMs,undo:0};VE.open.add(rec);VE.n.tb++;if(VE.subs.touch.length)veEmit('touch',rec,true,src);veArm()}
function veEnd(rec){const g=rec.g;if(!g)return;rec.g=null;VE.open.delete(rec);VE.n.te++;if(VE.subs.touch.length)veEmit('touch',rec,false,g.src);veFlush()}
function veAuto(rec,src,C){if(src==='user'){if(!rec.g)veBegin(rec,src,'ptr',C);return}if(!rec.g)veBegin(rec,src,'time',null);if(rec.g.kind==='time')rec.g.until=performance.now()+VE.ccMs}
function veArm(){if(VE.tm||(!VE.open.size&&!VE.pend))return;VE.tm=setTimeout(veTick,100)}
/* runs only while a gesture is open or an edit is pending: ends timed gestures, ends a pointer gesture whose pointer-up never arrived, and marks the edit when the hand rested */
function veTick(){VE.tm=0;const now=performance.now();try{
  for(const rec of[...VE.open]){const g=rec.g;if(!g){VE.open.delete(rec);continue}
    if(g.kind==='time'){if(now>=g.until)veEnd(rec)}else if(g.kind==='ptr'){if(!(cd&&cd.C===g.C)){VE.n.late++;veEnd(rec)}}}
  if(VE.pend&&(now-VE.pendT>=VE.restMs||!VE.open.size)){if(VE.open.size)VE.n.rest++;veFlush()}}catch(e){VE.n.err++}veArm()}
function veFlush(){if(!VE.pend)return;VE.pend=0;VE.n.flush++;if(VE.subs.edit.length)veEmit('edit');try{changed(false)}catch(e){console.error('task VE1 edit',e)}}
/* the value work of one held changed(false) */
function veValue(c){const L=VE_HOOKS.onValue;for(let i=0;i<L.length;i++){try{L[i].f(c.rec,c)}catch(e){VE.n.err++}}}
function veHold(c){c.h++;VE.n.held++;if(!c.ne){VE.pend++;VE.pendT=performance.now()}veValue(c);veArm()}
function veNoHold(cid){if(/^fx:(cdv|cpe|cdg|cdf|csl)(:|$)/.test(cid))return true;const L=VE_HOOKS.noHold;for(let i=0;i<L.length;i++){try{if(L[i](cid))return true}catch(e){}}return false}
/* who is moving this control right now: the pointer drag (cd), a wheel step or double-click on it, a controller message, or nobody (a program) */
function veHandSrc(cid,C){if(cd&&cd.C===C)return'user';const h=VE.hand;if(h&&h.cid===cid){if(performance.now()-h.t<80)return h.k;VE.hand=null}return VE.src}
/* controls: every CT entry's setter goes through the registry */
function veCtWrap(cid,C){if(!C||C._ve||typeof C.set!=='function')return;const s0=C.set;C._ve=1;
  C.set=function(v){const prev=VE.ctx;if((prev&&prev.cid===cid)||!veRegOn())return s0.apply(this,arguments);/* the same control wrapped twice (a copied CT entry): once is enough */let rec=null,src=null,hold=false;
    try{let pid=C._vp;if(pid===undefined)pid=C._vp=vePid(cid);rec=pid?VE.reg.get(pid)||null:null;
      if(prev){src=prev.rec&&prev.rec===rec?prev.src:'link';hold=prev.hold}
      else{src=veHandSrc(cid,C);
        if(src&&VE_HAND[src]||src==='dbl'){if(!rec){if(pid)VE.n.noreg++;else{VE.n.unk++;const k=cid.split(':')[0];VE.unk[k]=(VE.unk[k]||0)+1}}
          else if(src==='dbl')src='user';
          else{veAuto(rec,src,C);if(VE.sc)VE.sc.n++;hold=!!rec.g&&veGestOn()&&!veNoHold(cid)}}
        if(!src)src='prog'}}catch(e){VE.n.err++}
    const k=rec?rec.ver:0,c=VE.ctx={rec,src:src||'prog',cid,hold,ne:prev?prev.ne:0,h:0};
    try{return s0.apply(this,arguments)}finally{VE.ctx=prev;if(rec&&rec.ver===k)veNote(rec,c.src)}}}
{const _set=CT.set;CT.set=function(k,v){try{veCtWrap(k,v)}catch(e){VE.n.err++}return _set.call(this,k,v)};for(const[k,C]of CT){try{veCtWrap(k,C)}catch(e){}}}
/* the outermost changed(): holds the value calls of an open gesture, passes everything else. veSeat() again if a later block wrapped changed after this one. */
function veSeat(){const _c=changed,my=++VE.seat;const f=function(struct){if(my!==VE.seat)return _c.apply(this,arguments);
    if(!struct){const c=VE.ctx;if(c){if(c.hold){veHold(c);return}}else{const s=VE.sc;if(s&&s.n>0&&veGestOn()){veHold(s);return}}}
    if(struct)VE.n.struct++;else VE.n.pass++;VE.chg++;VE.pend=0;return _c.apply(this,arguments)};
  VE.wf=f;changed=f}
veSeat();addEventListener('load',()=>{try{if(changed!==VE.wf)veSeat()}catch(e){}});
/* the hand: pointer gesture begin and end, wheel and double-click marks, controller messages */
document.addEventListener('pointerdown',()=>{try{if(!cd||!veRegOn())return;const C=cd.C,cid=cd.el&&cd.el.dataset?cd.el.dataset.c:null;if(!C||!cid)return;
  let pid=C._vp;if(pid===undefined)pid=C._vp=vePid(cid);const rec=pid?VE.reg.get(pid):null;if(rec&&!rec.g)veBegin(rec,'user','ptr',C)}catch(e){VE.n.err++}},true);
for(const ev of['pointerup','pointercancel'])addEventListener(ev,()=>{if(!VE.open.size)return;try{for(const rec of[...VE.open])if(rec.g&&rec.g.kind==='ptr'&&!(cd&&cd.C===rec.g.C))veEnd(rec)}catch(e){VE.n.err++}});
for(const[ev,k]of[['wheel','wheel'],['dblclick','dbl']])addEventListener(ev,e=>{try{const el=e.target&&e.target.closest&&e.target.closest('[data-c]');if(el&&CT.has(el.dataset.c))VE.hand={cid:el.dataset.c,k,t:performance.now()}}catch(er){}},{capture:true,passive:true});
{const _m=ctlMsg;ctlMsg=function(){if(VE.sc)return _m.apply(this,arguments);VE.src='midi';VE.sc={rec:null,src:'midi',cid:null,hold:true,ne:0,h:0,n:0};try{return _m.apply(this,arguments)}finally{VE.src=null;VE.sc=null}}}
/* API for the other VE tasks and for controllers with real touch sensors */
function veTouch(pid,on,src){const rec=VE.reg.get(pid);if(!rec)return false;if(on){if(!rec.g)veBegin(rec,src||'user','api',null)}else veEnd(rec);return true}
/* veSet(pid, n 0..1, source): the one way to set a parameter. A hand source inside a gesture is a value (edit at the end), outside one it is one edit; a program source is a value. It does not repaint the control (task VE2). */
function veSet(pid,n,src){const rec=VE.reg.get(pid);if(!rec||!rec.e)return false;src=src||'prog';const e=rec.e,hand=!!VE_HAND[src],G=veGestOn();n=n<0?0:n>1?1:n;
  if(hand){if(src!=='user')veAuto(rec,src,null);const g=rec.g;if(g&&!g.undo){g.undo=1;try{pushUndo()}catch(er){}}}
  /* some setters (instrument knobs) call changed(false) themselves: with value versus edit on it is held here, as a value for a program source */
  const prev=VE.ctx,chg=VE.chg,k=rec.ver,c=VE.ctx={rec,src,cid:null,hold:G,ne:hand?0:1,h:0};try{(e._s0||e.set).call(e,e.spec.v(n))}finally{VE.ctx=prev}if(rec.ver===k)veNote(rec,src);
  if(!G){if(hand&&VE.chg===chg)changed(false);return true}
  if(!c.h){if(hand){VE.n.held++;VE.pend++;VE.pendT=performance.now()}veValue(c)}
  if(hand&&!rec.g)veFlush();else veArm();return true}
/* cross-check: values that moved without a set event (every 8th pmScan, about 4 a second) */
function veCross(E){const R=VE.reg,N=VE.n,m0=N.miss;N.scan++;const fresh=VE.S!==S;VE.S=S;const ed=VE.chg!==VE.xchg;VE.xchg=VE.chg;
  for(const e of E){const r=R.get(e.id);if(!r)continue;let v;try{v=e.get()}catch(er){continue}if(typeof v!=='number'||v!==v)continue;const n=e.spec.n(v);N.seen++;
    if(!fresh&&r.n===r.n&&!r.t&&Math.abs(n-r.n)>1e-4){if(ed)N.missEdit++;else{N.miss++;const k=e.id[0];VE.missBy[k]=(VE.missBy[k]||0)+1;if(VE.missIds.length<12&&!VE.missIds.includes(e.id))VE.missIds.push(e.id)}}
    r.n=n;r.t=0}
  try{if(VE_HOOKS.cross)VE_HOOKS.cross('ve1.miss',N.miss===m0,VE.missIds[VE.missIds.length-1])}catch(e){}}
{const _ps=pmScan;pmScan=function(){const E=_ps.apply(this,arguments);try{if((++VE.xk&7)===0&&E&&veRegOn()&&UI.veX!==false)veCross(E)}catch(e){VE.n.err++}return E}}
/* hooks. onValue: the value work of a held changed(false), by name so a later task can replace one (VE4: 'nb', VE6: 'ctl', VE13: 'web'). */
{const H=window.VE_HOOKS=window.VE_HOOKS||{};H.stat=H.stat||[];H.resets=H.resets||[];H.noHold=H.noHold||[];
  H.onValue=[
    {k:'nb',f(){PWKN.gen++;if(NBE.on&&NBE.ready)queueMicrotask(nbKnobs)}},
    {k:'web',f(){sgSoon();if(LIVEK.size)liveKeysRevoice();if(ctx){if(play.on&&LIVEN.length){const now=ctx.currentTime,seen=new Set();for(const e of LIVEN)if(e.end>now&&!seen.has(e.t)){seen.add(e.t);liveRevoice(e.t)}}
      sndLvAll();const m=GRWS.get(ctx);if(m)for(const st of m.values())if(st.I)grwSendP(st,st.I,ctx,st.noOg)}}},
    {k:'ctl',f(){if(!CTL.devs.size)return;clearTimeout(P1.chT);P1.chT=setTimeout(p1All,60);if(mcDevs().length)mcSoon();lpSoon();if(FT39B.on)ftF39bFb(false)}},
    {k:'ui',f(){dirty=true;mdHgPaint()}}];
  H.set=veSet;H.touch=veTouch;H.sub=veOn;H.rec=veRec;H.pid=vePid;H.drain=veDrain;H.seat=veSeat;
  H.stat.push(()=>({ve1:Object.assign({reg:VE.reg.size,regOn:veRegOn(),gest:veGestOn(),outer:changed===VE.wf,open:VE.open.size,pend:VE.pend,dirty:VE.dirty.size,by:Object.assign({},VE.by),unkBy:Object.assign({},VE.unk),missBy:Object.assign({},VE.missBy),missIds:VE.missIds.slice()},VE.n)}));
  H.resets.push(()=>{for(const k in VE.n)VE.n[k]=0;VE.by={};VE.unk={};VE.missBy={};VE.missIds=[]});
  if(typeof window.veStat!=='function')window.veStat=function(reset){const o={};for(const f of H.stat){try{Object.assign(o,f())}catch(e){}}if(reset)for(const f of H.resets){try{f()}catch(e){}}return o}}
/* ===== end of task VE1 ===== */
