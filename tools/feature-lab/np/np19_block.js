/* v0.000 (task NP 19, lane V): script devices (XT-EX6: a device file with a "script" in the small language) play in 421Brain.
   Before, npXuFx left them out (they played dry with 421Brain on). Now a script EFFECT goes to the engine as its device "xs"
   (alengine 0.66, native/engine/core/dev_xs.h): p.c the script compiled HERE into a list of numbers for a small stack machine
   (npXsGen: the page's own xtScLex and xtScParser, the same names, sections and rules as xtScCompile; only a script xtScGet
   accepts is converted), p.v the knob values (xtDvVals: clamped), p.rs the Reset safety count (NP_XU.rs, NP 16's). The
   engine checks the list before it runs it and runs no user text; its safety stage is always on. A knob turn changes p.v
   (live knob path); another script changes the structure (npXuSig gains the script's hash: the whole project goes again).
   Script INSTRUMENTS (XT-EX10) are not in 421Brain yet (the page plays them). The web engine is unchanged. NP_XS, npXs*. */
const NP_XS={FN:['sin','cos','tan','tanh','atan','abs','sqrt','exp','log','floor','ceil','round','sign','min','max','pow','clamp','blend','db','noise'],
  OP:{'+':16,'-':17,'*':18,'/':19,'%':20,'<':21,'>':22,'<=':23,'>=':24,'==':25,'!=':26,'&&':27,'||':28},code:new Map()};
/* the script as {nv,np,k,i,b,s} (JSON text), or '' when it is not a script effect this converts */
function npXsGen(src){src=String(src);if(NP_XS.code.has(src))return NP_XS.code.get(src);let out='';
  try{const r=xtScGet(src);if(r&&r.ok&&!r.inst){const lines=src.split('\n');let i=0;
    for(;i<lines.length;i++){const raw=lines[i].replace(/\/\/.*$/,'').trim();if(/^(init|block|sample|note)\s*:$/.test(raw))break}
    const secs={init:'',block:'',sample:''},start={};let cur=null;
    for(;i<lines.length;i++){const m=/^\s*(init|block|sample|note)\s*:\s*(\/\/.*)?$/.exec(lines[i]);if(m){cur=m[1];start[cur]=i+2;continue}if(cur in secs)secs[cur]+=lines[i]+'\n'}
    const pidx=Object.create(null);r.params.forEach((p,k)=>{pidx[p.id]=k});const vars=Object.create(null),K=[],kix=new Map();let nv=0;
    const kc=x=>{const key=Object.is(x,-0)?'-0':String(x);if(!kix.has(key)){kix.set(key,K.length);K.push(x)}return kix.get(key)};
    const vref=n=>{if(!(n in vars)){if(nv>=256)throw new Error('vars');vars[n]=nv++}return vars[n]};
    const gen=sec=>{const P=xtScParser(xtScLex(secs[sec],start[sec]||1)),c=[],inS=sec==='sample';let depth=0;
      const ex=a=>{switch(a.t){case'num':c.push(1,kc(a.v));return;
        case'id':{const n=a.n;if(n in pidx){c.push(4,pidx[n]);return}if(n==='sr'){c.push(11);return}if(n==='pi'){c.push(1,kc(Math.PI));return}
          if(n==='in0'||n==='in1'||n==='out0'||n==='out1'){if(!inS)throw new Error(n);c.push({in0:5,in1:6,out0:7,out1:8}[n]);return}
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
        if(n==='out0'||n==='out1'){if(!inS)throw new Error(n);st=[n==='out0'?9:10]}else if(n in pidx||XT_SC.RES.includes(n)||XT_SCFN[n])throw new Error(n);else st=[3,vref(n)];
        ex(P.expr());P.eat(';');c.push(...st)};
      while(!P.is('end'))stmt();return c};
    const I=gen('init'),B=gen('block'),Sx=gen('sample');
    if(K.some(x=>!isFinite(x)))throw new Error('const');
    out=JSON.stringify({nv:Math.max(1,nv),np:r.params.length,k:K,i:I,b:B,s:Sx})}}
  catch(e){console.warn('Fortuan 4:2:1 script device (421Thalamus): not converted',e&&e.message||e);out=''}
  if(NP_XS.code.size>64)NP_XS.code.clear();NP_XS.code.set(src,out);return out}
function npXsFx(f){if(!f||typeof f.type!=='string'||f.type.slice(0,3)!=='xu_'||typeof XTU==='undefined')return f;const d=XTU.dev[f.type];
  if(!d||typeof d.script!=='string'||d.kind==='instrument')return f;const c=npXsGen(d.script);if(!c)return f;const v=xtDvVals(d,f.p||{});
  return{type:'xs',id:f.id,p:{c,v:d.params.map(q=>Math.round(v[q.id]*1e9)/1e9),rs:NP_XU.rs[f.id]|0,xu:f.type}}}
{const _x=npXuFx;npXuFx=function(f){const r=_x.apply(this,arguments);if(r!==f)return r;try{return npXsFx(f)}catch(e){console.warn('Fortuan 4:2:1 script device (421Thalamus)',e);return f}}}
{const _g=npXuSig;npXuSig=function(sc){let s='';const a=L=>{for(const f of L||[])if(f&&f.type==='xs')s+='|'+f.p.xu+':'+xtScHash(f.p.c)};
  try{a(sc&&sc.masterFx);for(const n of(sc&&sc.nodes)||[])a(n.fx)}catch(e){}return _g.apply(this,arguments)+(s?'#xs'+s:'')}}
/* end of task NP 19 */
