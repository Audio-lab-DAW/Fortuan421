/* ===== task SNG7 (19 Dec 2026): Sing on the Push 1. docs/sing/sing-plan.md stage 7.
   While Sing listens on a track the Push plays, the display's 4th line ends with what Sing plays (its last box, 17 characters:
   "Sing D#4 +2" with the number of harmony voices, or "Sing Kick" in Drums), and in Note mode the pads of the notes Sing plays
   light up like held pads (the sung note and its harmony). Painted only when Sing starts or ends a note or a hit: no loop, no timer.
   The Push's own rules stay: the line goes through p1Line (sent only when it changed), the pads through p1Pads. */
const SG7={notes:new Set(),txt:''};
function sg7On(d){try{return!!(SGD.f&&SGD.t&&p1Track().includes(SGD.t))}catch(e){return false}}
function sg7Paint(){const C=SGD.cur,f=SGD.f,ns=new Set();let tx='';
 if(f&&SGD.t){if(sg6Drums(f)){const h=SG6.hits[SG6.hits.length-1];tx='Sing '+(h&&ctx.currentTime-h.t<1?(VXK_NM[h.cls]||h.cls):'drums')}
  else if(C){ns.add(C.q);for(const x of C.hh||[])ns.add(x.q);tx='Sing '+sg4NoteName(C.q)+(C.hh&&C.hh.length?' +'+C.hh.length:'')}else tx='Sing listening'}
 const same=tx===SG7.txt&&ns.size===SG7.notes.size&&[...ns].every(n=>SG7.notes.has(n));SG7.notes=ns;SG7.txt=tx;if(same)return;
 try{for(const d of CTL.devs.values())if(d&&d.p1&&d.prof&&d.prof.id==='push1'&&!ctlOff(d)){p1Pads(d);p1Disp(d)}}catch(e){}}
{const _l=p1Line;p1Line=function(d,i,txt){if(i===3&&SG7.txt&&d&&d.p1&&!d.p1.scales&&sg7On(d)){const s=String(txt||'').replace(/[^\x00-\x7F]/g,'?').padEnd(68).slice(0,68);txt=s.slice(0,51)+SG7.txt.slice(0,17).padEnd(17)}return _l.call(this,d,i,txt)}}
{const _c=p1PadCol;p1PadCol=function(x,y,o,held,tc){if(SG7.notes.size&&sg7On()){const p=p1Pad(x,y,o);if(SG7.notes.has(p.m))return tc===21?3:21}return _c.apply(this,arguments)}}
{const _on=sgdNoteOn;sgdNoteOn=function(){const r=_on.apply(this,arguments);sg7Paint();return r}}
{const _off=sgdNoteOff;sgdNoteOff=function(){const r=_off.apply(this,arguments);sg7Paint();return r}}
{const _h=sg6Hit;sg6Hit=function(){const r=_h.apply(this,arguments);sg7Paint();return r}}
{const _s=sgdStart;sgdStart=async function(){const r=await _s.apply(this,arguments);sg7Paint();return r}}
{const _x=sgdStop;sgdStop=function(){const r=_x.apply(this,arguments);SG7.notes=new Set();SG7.txt='x';sg7Paint();return r}}
FT_HOOKS.singPush={state:SG7,paint:sg7Paint};
/* ===== end task SNG7 ===== */
