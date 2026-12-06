/* automation, modulators, macros and the parameter preview write a Proxima Centauri knob through paEnum's set (PAREG): when that track's
   cockpit is shown, the changed ids are kept and taken in at the next cockpit frame (ck.changed(id) redraws only what shows them);
   nothing happens for a hidden or plain panel */
AS4CK.dirty=new Set();
function as4cMark(tid,k){if(!AS4CK.ck||AS4CK.tid!==tid)return;if(!AS4CK.dirty.has(k)){AS4CK.dirty.add(k);if(AS4CK.dirty.size===1)as4cKick()}}
{const _pe=paEnum;paEnum=function(){const out=_pe.apply(this,arguments);try{for(const e of out){if(e.as4w||typeof e.id!=='string'||e.id.indexOf(':acen:')<0)continue;
  const m=/^c:(.+):acen:([A-Za-z0-9_]+)$/.exec(e.id);if(!m)continue;const s0=e.set,tid=m[1],k=m[2];e.as4w=1;e.set=function(v){const r=s0.apply(this,arguments);try{as4cMark(tid,k)}catch(x){}return r}}}catch(x){}return out}}
function as4cTakeDirty(){const c=AS4CK.ck;if(!c||!AS4CK.dirty.size)return;const t=S.tracks.find(x=>String(x.id)===AS4CK.tid),I=t&&t.inst,V=AS4CK.V;
  if(!I||!V||!as4OK(I)){AS4CK.dirty.clear();return}
  for(const k of AS4CK.dirty){if(AS4.p[k])V[k]=+(I[k]??AS4.p[k][2]);else if(k==='abd')V.abd=+I.abd?1:0;else continue;try{c.changed(k)}catch(e){}}AS4CK.dirty.clear()}
{const _t=as4cTick;as4cTick=function(){if(AS4CK.dirty.size&&AS4CK.vis){AS4CK.want=1;as4cTakeDirty()}return _t.apply(this,arguments)}}
{const _b=as4cBusy;as4cBusy=function(now){return!!(AS4CK.dirty.size&&AS4CK.ck&&AS4CK.vis)||_b(now)};
  setTimeout(()=>{try{const B=PX_HOOKS.busy,j=B.indexOf(_b);if(j>=0)B[j]=as4cBusy;else if(!B.includes(as4cBusy))B.push(as4cBusy)}catch(e){}},0)}
{const _u=as4cUnmount;as4cUnmount=function(){AS4CK.dirty.clear();return _u.apply(this,arguments)}}
window.AS4_HOOKS=Object.assign(window.AS4_HOOKS||{},{dirty:()=>[...AS4CK.dirty],tick:()=>as4cTick()});
