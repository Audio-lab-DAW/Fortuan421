/* ---- v0.7xx (task PW 3b): the Ducker's display reads 421Thalamus. alengine 0.71's meter line carries the Ducker in "dr" too
   ({k: the trigger's peak, g: the lowest gain}, per 512 frames, as the web worklet posts). While the web engine rests, each report
   goes into the Ducker's own handler (X.node.port.onmessage), so its display and the sidechain window draw with their own code.
   With an engine whose 'caps' says devDuck, a shown Ducker no longer keeps the web engine awake (pwcWhy's 'display'); Focus 'spec'
   (the web Ducker's 32 bands) still does. UI.pwGr===false, an older engine, 421Thalamus off or the web engine running: as before. ---- */
const PWD={caps:null,busy:false,ix:new Map(),ixAt:0,fed:0,miss:0};
function pwdCaps(){if(!NBE.on){PWD.caps=null;return false}if(PWD.caps!==null||PWD.busy)return PWD.caps===true;const A=nbApi();if(!A)return false;PWD.busy=true;
  Promise.resolve().then(()=>A.cmd('caps')).then(r=>{PWD.caps=!!(r&&r.ok&&r.devDuck)}).catch(()=>{PWD.caps=false}).finally(()=>{PWD.busy=false});return false}
function pwdX(id){let o=PWD.ix.get(id);const now=performance.now();if(o||now-PWD.ixAt<500)return o;PWD.ixAt=now;PWD.ix=new Map();
  try{for(const t of S.tracks){const N=NODES.get(t.id);if(!N||!N.fxm)continue;for(const f of t.fx||[])if(f&&f.type==='duck'){const X=N.fxm.get(f.id);if(X)PWD.ix.set(String(f.id),X)}}}catch(e){}return PWD.ix.get(id)}
function pwdIn(e){if(UI.pwGr===false||!e.dr||!PWZ.on)return;
  for(const id in e.dr){const v=e.dr[id];if(!Array.isArray(v)||v.length!==3)continue;const X=pwdX(id),h=X&&X.node&&X.node.port&&X.node.port.onmessage;if(!h)continue;
    const n=Math.max(1,Math.min(16,v[0]|0)),d={k:+v[1]||0,g:Number.isFinite(+v[2])?+v[2]:1};try{for(let k=0;k<n;k++)h.call(X.node.port,{data:d});PWD.fed+=n}catch(err){PWD.miss++}}}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{if(e&&e.dr)pwdIn(e)}catch(err){}return r}}
{const _pf=pwgFed;pwgFed=function(f){if(f&&f.type==='duck')return!!(UI.pwGr!==false&&!(f.p&&f.p.fo==='spec')&&pwdCaps());return _pf.apply(this,arguments)}}
PW_HOOKS.duck=()=>({caps:PWD.caps,fed:PWD.fed,miss:PWD.miss});
/* ---- end task PW 3b ---- */
