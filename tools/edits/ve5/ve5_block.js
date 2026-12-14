/* ===== task VE5 (Ilja, 14 Dec 2026: the value engine, docs/perf/value-engine-design.md section 4 row VE5, notes in docs/perf/value-engine-ve5.md) =====
   Recording, override and learn from events. Write recording (paRec), Touch / Latch, "automation off because you moved it" (aqoOverride), macro
   learn and follow (macLearn, macFollow), the "last moved" stamps (AAPT) and MIDI learn's target listen to task VE1's set / touch events instead of
   guessing from pmScan's 30-a-second value loop and the 1.5 s "a hand was near" window (aqoUser). Wrappers only; no loop, timer, canvas or box read.
   EVENTS    a set from a hand source (user, wheel, midi, push, mackie, osc, plugin; a 'link' set inside one of those) acts at once, exactly as the old
             loop would have one tick later, and writes PALAST so the loop sees nothing. Program sets (automation, modulators, macros) are ignored:
             they write PALAST themselves, as before.
   TOUCH     a parameter moved by an event is held while its gesture is open (pointer down to pointer up, a timed wheel / controller gesture, or
             veTouch from a real touch sensor, task VE6). Touch mode releases and glides back at the gesture's end, not 400 ms after the last move.
             Until VE6 a Push encoder that is still touched (tlPush) keeps a controller-moved parameter held.
   THE LOOP  pmScan's value loop stays as a counted cross-check: whatever it still finds moved went round the registry (macro knobs, instrument
             pictures, EQ dots, presets, undo). It keeps doing the old work for those (record, follow, learn, stamps), except "automation off",
             which now needs a hand on something at that moment (pointer down, a wheel or key in the last 150 ms, a controller message in the
             last 300 ms) instead of anything in the last 1.5 s: no false "automation off" after a click elsewhere. While a hand gesture on a
             registered control is open the events are the truth: what the loop finds meanwhile is a program writer and is not recorded,
             learned or switched off (sSkip; the old loop could link macro learn to a value something else moved during or just after your
             drag, so macro learn also ignores the loop for 1 s after a hand event).
   SWITCH    ON by default since task VE4 (Ilja, 14 Dec: fully integrated; needs UI.veReg on); UI.veEvt=false is the emergency fallback. Off = nothing subscribed, every wrapper passes straight through (one flag read).
   COUNTERS  veStat().ve5: hand events and what they did (rec, ovr, learn, follow, rel = Touch releases at gesture end, hold), what the loop still
             found (sRec, sFollow, sLearn, sStamp, sOvr, ovrSkip = false "automation off" avoided) and the cross-check: miss = the loop found a moved
             value while a hand was active and no edit ran (should stay 0 for registered controls), edit = same with an edit (presets, undo),
             prog = moved with no hand (program writers that go round the registry). Also VE_HOOKS.cross('ve5.miss', ..). */
const VE5={hc:0,xhc:0,on:false,off:[],ev:new Set(),lk:new Map(),ps:new Set(),sk:new Set(),scan:0,act:0,hd:false,ed:false,xchg:0,mt:-1e9,ht:-1e9,missIds:[],progIds:[],
  n:{set:0,hand:0,rec:0,ovr:0,learn:0,follow:0,stamp:0,rel:0,hold:0,ml:0,sRec:0,sFollow:0,sLearn:0,sStamp:0,sOvr:0,ovrSkip:0,sSkip:0,miss:0,edit:0,prog:0,err:0}};
function ve5On(){try{return UI.veEvt!==false&&UI.veReg!==false}catch(e){return false}}   /* ON by default since task VE4 (Ilja's 14 Dec rule); UI.veEvt=false = emergency fallback */
/* subscribe while the switch is on, nothing while it is off (VE1 emits nothing without subscribers) */
function ve5Arm(){const on=ve5On();if(on===VE5.on)return on;VE5.on=on;
  if(on)VE5.off.push(veOn('set',ve5Set),veOn('touch',ve5Touch));else{for(const f of VE5.off)f();VE5.off=[];VE5.ev.clear();VE5.lk.clear();VE5.ps.clear()}return on}
/* the hand behind a set: its own source, or for a 'link' set (a setter called by another setter) the outer control's source */
function ve5Hand(src){if(VE_HAND[src])return src;if(src==='link'){const c=VE.ctx;if(c&&VE_HAND[c.src])return c.src}return null}
/* a set from a hand: what pmScan's loop did one tick later, now at once */
function ve5Set(rec,src){const N=VE5.n;N.set++;if(VE5.act)return;const h=ve5Hand(src),e=rec.e;if(!h||!e)return;
  let raw;try{raw=e.get()}catch(er){return}if(typeof raw!=='number'||!isFinite(raw))return;
  const id=rec.pid,n=e.spec.n(raw),now=performance.now();let last=PALAST.get(id);if(last===undefined)last=rec.g&&rec.g.n0!=null?rec.g.n0:n;
  PALAST.set(id,n);N.hand++;VE5.hc++;VE5.ht=now;
  if(src==='link'){const c=VE.ctx;if(c&&c.rec&&c.rec!==rec)VE5.lk.set(id,c.rec)}
  if(h==='midi'||h==='push')VE5.ps.add(id);else VE5.ps.delete(id);
  if(Math.abs(n-last)<1e-4)return;
  VE5.act=1;try{
    if(MAC.learn){N.learn++;try{macLearn(e,last,n)}catch(er){N.err++}}
    if(!id.startsWith('x:')){N.follow++;try{macFollow(e,n)}catch(er){N.err++}}
    Map.prototype.set.call(AAPT,id,now);N.stamp++;
    if(paArmed(e.owner)){N.rec++;VE5.ev.add(id);paRec(id,n,now)}
    else if(S.pauto&&S.pauto[id]&&S.pauto[id].length&&!aqoOff(id)){N.ovr++;aqoOverride(id)}}
  catch(er){N.err++;console.error('task VE5',er)}finally{VE5.act=0}}
/* gesture begin: the value before the first move; MIDI learn follows a wheel turn too. Gesture end: Touch releases now. */
function ve5Touch(rec,on,src){try{
  if(on){if(rec.g){try{rec.g.n0=rec.e.spec.n(rec.e.get())}catch(e){}}
    if(ML.on&&!ML.sel&&src==='wheel'&&VE.hand&&VE.hand.cid){VE5.n.ml++;ML.last=ctlBid(VE.hand.cid)}return}
  if(!play.on||tlMode()!=='touch'||!TL.a.size)return;
  const ids=[rec.pid];for(const[id,o]of VE5.lk)if(o===rec&&!ids.includes(id))ids.push(id);const now=performance.now(),push=tlPush();
  for(const id of ids){const a=TL.a.get(id);if(!a||!VE5.ev.has(id))continue;if(push&&VE5.ps.has(id))continue;/* a Push encoder still touched: the tick releases it */
    const e=PAREG.get(id);if(e&&paArmed(e.owner)&&S.pauto&&S.pauto[id]){try{const n=e.spec.n(e.get());PALAST.set(id,n);TL.in=1;paRec(id,n,now)}catch(er){}finally{TL.in=0}}
    TL.a.delete(id);VE5.ev.delete(id);VE5.lk.delete(id);VE5.n.rel++;tlGlide(id,a)}}catch(e){VE5.n.err++;console.error('task VE5 touch',e)}}
/* Touch / Latch tick: a parameter moved by events is held by its gesture (or a touched Push encoder after a controller move);
   one moved round the registry keeps the old guess (mouse down anywhere, any encoder touched, or moved in the last 0.4 s) */
function ve5TlTick(now){const m=tlMode();if(!play.on||m==='write'){if(TL.a.size)TL.a.clear();if(VE5.ev.size){VE5.ev.clear();VE5.lk.clear()}return}if(!TL.a.size)return;
  const push=tlPush();
  for(const[id,a]of TL.a){const e=PAREG.get(id),n=PALAST.get(id);if(!e||n==null||!S.pauto||!S.pauto[id]||!paArmed(e.owner)){TL.a.delete(id);VE5.ev.delete(id);continue}
    let held;if(VE5.ev.has(id)){const r=VE.reg.get(id),L=VE5.lk.get(id);held=!!(r&&r.g)||!!(L&&L.g)||(push&&VE5.ps.has(id));if(held)VE5.n.hold++}
    else held=TL.ptr||push||now-a.t<400;
    if(m==='latch'||held){if(now-a.t>=25){TL.in=1;try{paRec(id,n,now)}finally{TL.in=0}}}
    else{TL.a.delete(id);VE5.ev.delete(id);VE5.lk.delete(id);tlGlide(id,a)}}}
{const _t=tlTick;tlTick=function(now){if(!VE5.on)return _t.apply(this,arguments);return ve5TlTick(now)}}
/* the old loop as a cross-check: what it still finds went round the registry */
function ve5Miss(id){if(VE5.sk.has(id))return;VE5.sk.add(id);const N=VE5.n;
  if(!VE5.hd){N.prog++;if(VE5.progIds.length<12&&!VE5.progIds.includes(id))VE5.progIds.push(id)}else if(VE5.ed)N.edit++;else{N.miss++;if(VE5.missIds.length<12&&!VE5.missIds.includes(id))VE5.missIds.push(id)}}
/* a hand gesture on a registered control is open: the events say what the hand moved, so what the loop finds meanwhile is a program writer */
function ve5Busy(){return VE.open.size>0}
function ve5HandNow(){const now=performance.now();return MPDOWN||now-MINP<150||now-VE5.mt<300}
{const _ps=pmScan;pmScan=function(now){if(!ve5Arm())return _ps.apply(this,arguments);
  VE5.sk.clear();VE5.hd=aqoUser(now==null?performance.now():now);VE5.ed=VE.chg!==VE5.xchg||VE5.hc!==VE5.xhc;VE5.xchg=VE.chg;VE5.xhc=VE5.hc;/* task VE4: with value versus edit on (default), a hand set is the edit for its follow-ups (macro targets moved by macFollow/macApply) */const m0=VE5.n.miss;VE5.scan=1;
  try{return _ps.apply(this,arguments)}finally{VE5.scan=0;if(VE5.hd)try{if(VE_HOOKS.cross)VE_HOOKS.cross('ve5.miss',VE5.n.miss===m0,VE5.missIds[VE5.missIds.length-1])}catch(e){}}}}
{const _f=macFollow;macFollow=function(e,n){if(VE5.scan&&e&&e.id){ve5Miss(e.id);VE5.n.sFollow++}return _f.apply(this,arguments)}}
{const _l=macLearn;macLearn=function(e,last,n){if(VE5.scan&&e&&e.id){ve5Miss(e.id);if(ve5Busy()||performance.now()-VE5.ht<1000){VE5.n.sSkip++;return}VE5.n.sLearn++}return _l.apply(this,arguments)}}
{const _r=paRec;paRec=function(id,n,now){if(VE5.scan){ve5Miss(id);if(ve5Busy()){VE5.n.sSkip++;return}VE5.n.sRec++}return _r.apply(this,arguments)};try{Object.defineProperty(paRec,'name',{value:'paRec'})}catch(e){}}
{const _o=aqoOverride;aqoOverride=function(id){if(VE5.scan){ve5Miss(id);if(!ve5HandNow()||ve5Busy()){VE5.n.ovrSkip++;return}VE5.n.sOvr++}return _o.apply(this,arguments)}}
AAPT.set=function(k,v){if(VE5.scan){ve5Miss(k);VE5.n.sStamp++}return Map.prototype.set.call(this,k,v)};
{const _m=ctlMsg;ctlMsg=function(){VE5.mt=performance.now();return _m.apply(this,arguments)}}
{const H=window.VE_HOOKS=window.VE_HOOKS||{};H.stat=H.stat||[];H.resets=H.resets||[];
  H.ve5={arm:ve5Arm,on:ve5On};
  H.stat.push(()=>({ve5:Object.assign({on:VE5.on,subs:VE5.off.length,held:VE5.ev.size,missIds:VE5.missIds.slice(),progIds:VE5.progIds.slice()},VE5.n)}));
  H.resets.push(()=>{for(const k in VE5.n)VE5.n[k]=0;VE5.missIds=[];VE5.progIds=[]})}
/* ===== end of task VE5 ===== */
