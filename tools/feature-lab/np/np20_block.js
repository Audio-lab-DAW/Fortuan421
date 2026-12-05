/* v0.000 (task NP 20, lane V): script INSTRUMENTS (XT-EX10: a device file whose script says "kind instrument") play in 421Brain.
   Before, such a track reached the engine with its preset 'xi_<id>', which 421Brain does not know (the track stayed silent there).
   Now niSmpInst hands the engine its instrument "xsi" (alengine 0.68, native/instruments/xs_inst.cpp): c the script compiled HERE
   into the numbers of NP 19's stack machine (npXsiGen: the page's own xtScLex and xtScParser, the same names and rules as
   xtScCompile; note: goes as "i", freq pitch vel gate age rel as op 44 0..5; inst 1, mono when the script never sets out1,
   voices, tail, pn the knobs' ids for automation lanes), _k0.._k15 the knob values (xsiVec: clamped; numbers, so a knob turn
   takes the live params path), _rs the Reset safety count (xsiReset raises it). The engine checks the list before it runs it
   and runs no user text; its safety stage is always on. The web engine is unchanged. NP_XSI, npXsi*. */
const NP_XSI={IV:{freq:0,pitch:1,vel:2,gate:3,age:4,rel:5},rs:new WeakMap(),code:new Map()};
/* the instrument script as {nv,np,k,i,b,s,inst,mono,voices,tail,pn} (JSON text), or '' when this does not convert it */
function npXsiGen(src){src=String(src);if(NP_XSI.code.has(src))return NP_XSI.code.get(src);let out='';
  try{const r=xtScGet(src);if(r&&r.ok&&r.inst){const lines=src.split('\n');let i=0;
    for(;i<lines.length;i++){const raw=lines[i].replace(/\/\/.*$/,'').trim();if(/^(init|block|sample|note)\s*:$/.test(raw))break}
    const secs={note:'',block:'',sample:''},start={};let cur=null;
    for(;i<lines.length;i++){const m=/^\s*(init|block|sample|note)\s*:\s*(\/\/.*)?$/.exec(lines[i]);if(m){cur=m[1];start[cur]=i+2;continue}if(cur in secs)secs[cur]+=lines[i]+'\n'}
    const pidx=Object.create(null);r.params.forEach((p,k)=>{pidx[p.id]=k});const vars=Object.create(null),K=[],kix=new Map();let nv=0;
    const kc=x=>{const key=Object.is(x,-0)?'-0':String(x);if(!kix.has(key)){kix.set(key,K.length);K.push(x)}return kix.get(key)};
    const vref=n=>{if(!(n in vars)){if(nv>=256)throw new Error('vars');vars[n]=nv++}return vars[n]};
    const gen=sec=>{const P=xtScParser(xtScLex(secs[sec],start[sec]||1)),c=[],inS=sec==='sample';let depth=0;
      const ex=a=>{switch(a.t){case'num':c.push(1,kc(a.v));return;
        case'id':{const n=a.n;if(n in pidx){c.push(4,pidx[n]);return}if(n in NP_XSI.IV){if(sec==='note'&&NP_XSI.IV[n]>2)throw new Error(n);c.push(44,NP_XSI.IV[n]);return}
          if(n==='sr'){c.push(11);return}if(n==='pi'){c.push(1,kc(Math.PI));return}
          if(n==='out0'||n==='out1'){if(!inS)throw new Error(n);c.push(n==='out0'?7:8);return}
          if(XT_SC.RES.includes(n)||XT_SCFN[n])throw new Error(n);c.push(2,vref(n));return}
        case'un':ex(a.a);c.push(a.op==='-'?14:15);return;
        case'mem':ex(a.a);c.push(12);return;
        case'call':{const f=NP_XS.FN.indexOf(a.n);if(f<0||!XT_SCFN[a.n]||a.args.length!==XT_SCFN[a.n][0])throw new Error(a.n);a.args.forEach(ex);c.push(30,f);return}
        case'bin':{const o=NP_XS.OP[a.op];if(!o)throw new Error(a.op);ex(a.a);ex(a.b);c.push(o);return}}throw new Error('node')};
      const block=()=>{P.eat('{');while(!P.is('}')){if(P.is('end'))throw new Error('{');stmt()}P.eat('}')};
      const stmt=()=>{const k=P.peek();if(k.t!=='id')throw new Error('stmt');
        if(k.v==='if'){P.next();P.eat('(');ex(P.expr());P.eat(')');c.push(40,-1);const jz=c.length-1;block();
          if(P.is('id')&&P.peek().v==='else'){P.next();c.push(41,-1);const jm=c.length-1;c[jz]=c.length;if(P.is('id')&&P.peek().v==='if')stmt();else block();c[jm]=c.length}else c[jz]=c.length;return}
        if(k.v==='loop'){P.next();P.eat('(');const n=P.next();if(n.t!=='num'||n.v!==Math.floor(n.v)||n.v<1||n.v>64)throw new Error('loop');P.eat(')');if(++depth>3)throw new Error('depth');
          c.push(42,depth,n.v);const top=c.length;block();c.push(43,depth,top);depth--;return}
        if(k.v==='mem'){P.next();P.eat('[');ex(P.expr());P.eat(']');P.eat('=');ex(P.expr());P.eat(';');c.push(13);return}
        P.next();const n=k.v;P.eat('=');let st;
        if(n==='out0'||n==='out1'){if(!inS)throw new Error(n);st=[n==='out0'?9:10]}else if(n in pidx||n in NP_XSI.IV||XT_SC.RES.includes(n)||XT_SCFN[n])throw new Error(n);else st=[3,vref(n)];
        ex(P.expr());P.eat(';');c.push(...st)};
      while(!P.is('end'))stmt();return c};
    const I=gen('note'),B=gen('block'),Sx=gen('sample');
    if(K.some(x=>!isFinite(x)))throw new Error('const');
    out=JSON.stringify({nv:Math.max(1,nv),np:r.params.length,k:K,i:I,b:B,s:Sx,inst:1,mono:/\bout1\s*=/.test(secs.sample)?0:1,voices:r.voices,tail:r.tail,pn:r.params.map(p=>p.id)})}}
  catch(e){console.warn('Fortuan 4:2:1 script instrument (421Thalamus): not converted',e&&e.message||e);out=''}
  if(NP_XSI.code.size>64)NP_XSI.code.clear();NP_XSI.code.set(src,out);return out}
/* the engine's object for a script instrument (the same in the lite and the full scene), or I itself */
function npXsiInst(I){if(!I||typeof xsiOK!=='function'||!xsiOK(I))return I;const r=xtScGet(I.xs);if(!r||!r.ok||!r.inst)return I;const c=npXsiGen(I.xs);if(!c)return I;
  const o={preset:'xsi',c,xi:I.preset,_rs:NP_XSI.rs.get(I)|0};if(I.byp)o.byp=true;xsiVec(I,r).forEach((v,j)=>{o['_k'+j]=Math.round(v*1e9)/1e9});return o}
{const _ni=niSmpInst;niSmpInst=function(I){const r=_ni.apply(this,arguments);try{if(I&&r&&typeof I.preset==='string'&&I.preset.startsWith('xi_')&&r.preset===I.preset)return npXsiInst(I)}catch(e){console.warn('Fortuan 4:2:1 script instrument (421Thalamus)',e)}return r}}
{const _r=xsiReset;xsiReset=function(I){try{if(I){NP_XSI.rs.set(I,(NP_XSI.rs.get(I)|0)+1);if(typeof nbKnobs==='function')nbKnobs()}}catch(e){}return _r.apply(this,arguments)}}
/* end of task NP 20 */
