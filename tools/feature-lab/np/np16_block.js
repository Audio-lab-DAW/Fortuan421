/* v0.000 (task NP 16, lane V): user devices (XT-EX4's 'xu_<id>' devices from .audiolabdevice files) play in 421Brain. Before, the
   engine left them out (they played dry). Now every user device in the scene (tracks, returns, groups, the master, rack chains)
   goes to the engine as its device "xu" (alengine 0.60, native/engine/core/dev_xu.h): p.g the file's blocks and wires (JSON text,
   blocks by index), p.v every block's settings ALREADY worked out here with the file's own formulas (b.fn of xtDvCheck, the same
   clamps as xtDvBuild's set), p.rs the Reset safety count. The engine runs no user text; its own copy of the safety stage
   (XT_SG) is always on. A knob turn changes p.v (the live knob path, no reload); another file changes the structure (wrapped
   nbSkel: the whole project goes again). Script devices (XT-EX6) are not converted yet. The web engine, the file format and XT-EX4's block are unchanged. NP_XU, npXu*. */
const NP_XU={TY:{gain:['gain'],delay:['time'],filter:['freq','q','gain'],drive:['amount'],pan:['pan'],comp:['threshold','ratio','attack','release'],reverb:['size'],lfo:['rate','depth']},rs:{}};
function npXuG(d){const ix={};d.blocks.forEach((b,i)=>{ix[b.id]=i});
  return JSON.stringify({b:d.blocks.map(b=>[b.type,b.type==='filter'?(b.mode||'lowpass'):b.type==='lfo'?(b.shape||'sine'):'']),w:d.wires.map(w=>[w[0]==='in'?-1:ix[w[0]],w[1]==='out'?-2:ix[w[1]],w[2]||''])})}
function npXuV(d,vals){const v=[];for(const b of d.blocks)for(const k of NP_XU.TY[b.type]||[]){let x;try{x=+b.fn[k](vals)}catch(e){x=NaN}const r=b.props[k];if(!isFinite(x))x=r[0];x=Math.min(r[1],Math.max(r[0],x));
    if(b.type==='drive')x=Math.round(x);else if(b.type==='reverb')x=Math.round(x*5)/5;v.push(Math.round(x*1e7)/1e7)}return v}
function npXuFx(f){if(!f||typeof f.type!=='string'||f.type.slice(0,3)!=='xu_'||typeof XTU==='undefined')return f;const d=XTU.dev[f.type];if(!d||d.script||!Array.isArray(d.blocks))return f;   /* a script device (XT-EX6) is not in 421Brain yet: left out as before */
  return{type:'xu',id:f.id,p:{g:npXuG(d),v:npXuV(d,xtDvVals(d,f.p||{})),rs:NP_XU.rs[f.id]|0,xu:f.type}}}
function npXuScene(sc){if(!sc)return sc;const m=L=>Array.isArray(L)?L.map(npXuFx):L;sc.masterFx=m(sc.masterFx);for(const n of sc.nodes||[])n.fx=m(n.fx);return sc}
function npXuSig(sc){let s='';const a=L=>{for(const f of L||[])if(f&&f.type==='xu')s+='|'+f.p.xu+':'+f.p.g};a(sc&&sc.masterFx);for(const n of(sc&&sc.nodes)||[])a(n.fx);return s?'#xu'+s:''}
{const _ns=nbScene;nbScene=function(lite){const r=_ns.apply(this,arguments);try{npXuScene(r&&r.scene)}catch(e){console.error('Fortuan 4:2:1 user devices (421Thalamus)',e)}return r}}
{const _sk=nbSkel;nbSkel=function(sc){const s=_sk.apply(this,arguments);try{return s+npXuSig(sc)}catch(e){return s}}}
/* Reset safety also resets the engine's safety stage: the device's count goes up, the knob path sends it */
function npXuRst(type){const A=typeof NACT!=='undefined'&&NACT[type];if(!A||!A.rst||A.rst._np)return;const o=A.rst;A.rst=function(f){if(f&&f.id!=null)NP_XU.rs[f.id]=(NP_XU.rs[f.id]|0)+1;try{if(typeof nbKnobs==='function')nbKnobs()}catch(e){}return o.apply(this,arguments)};A.rst._np=1}
try{const _rg=xtuReg;xtuReg=function(){const t=_rg.apply(this,arguments);try{npXuRst(t)}catch(e){}return t};for(const t of Object.keys(XTU.dev))npXuRst(t)}catch(e){console.warn('Fortuan 4:2:1 user devices (421Thalamus)',e)}
/* end of task NP 16 */
