// for: task PM
/* Task PM 4b bench: nbMSpec / nbTpSpec of two index.html files, run side by side in Node on the same samples (a mix of tones,
   noise, a decay and silence) for 8192 / 16384 / 2048 points and smoothing 0, .5, .82: counts bins whose Float32 dB differ
   (must be 0) and times a call.  node tools/perf/pm/pm4b_bench.js OLD.html NEW.html [ticks] */
const fs=require('fs');
function load(f){const s=fs.readFileSync(f,'utf8'),grab=n=>{const i=s.indexOf('function '+n+'(');if(i<0)return'';let j=s.indexOf('\nfunction ',i+9),k=s.indexOf('\ntry{',i+9),e=Math.min(j<0?1e12:j,k<0?1e12:k);return s.slice(i,e)};
  const pm=s.includes('const PM4B={}')?'const PM4B={};'+grab('pm4bBuf'):'';
  const src=pm+grab('nbMFFT')+grab('nbMSpec')+grab('nbTpTD')+grab('nbTpSpec')+';return{nbMSpec,nbTpSpec}';
  const NBM={L:new Float32Array(32768),R:new Float32Array(32768),w:0,tick:0};return{NBM,F:new Function('NBM',src)(NBM)}}
const[A,B]=[load(process.argv[2]),load(process.argv[3])],T=+process.argv[4]||120;
let seed=1;const rnd=()=>((seed=(seed*1103515245+12345)&0x7fffffff)/0x7fffffff)-.5;
function feed(tick){for(const X of[A,B]){}const f=800;for(let i=0;i<f;i++){const g=A.NBM.w+i,t=g/48000,ph=tick%40<30?1:0,env=Math.exp(-(g%24000)/6000);
  const l=ph*(.3*Math.sin(2*Math.PI*110*t)+.2*Math.sin(2*Math.PI*1234.5*t)*env+.05*rnd()),r=ph*(.25*Math.sin(2*Math.PI*220*t+.3)+.04*rnd());
  const L=Math.round(l*32767)/32767,R=Math.round(r*32767)/32767;for(const X of[A,B]){X.NBM.L[g&32767]=L;X.NBM.R[g&32767]=R}}for(const X of[A,B]){X.NBM.w+=f;X.NBM.tick++}}
const cfg=[[8192,.82,-1],[8192,0,-1],[16384,.82,0],[2048,.5,1],[4096,.5,-1]];
const ans=X=>cfg.map(([n,sm,c])=>({an:{fftSize:n,smoothingTimeConstant:sm},s:{c}}));
const aA=ans(A),aB=ans(B),tA=cfg.map(()=>0),tB=cfg.map(()=>0);let diff=0,bins=0;
const D={w:0,tick:0,L:A.NBM.L,R:A.NBM.R},DB={w:0,tick:0,L:B.NBM.L,R:B.NBM.R};
for(let k=0;k<T;k++){feed(k);D.w=DB.w=A.NBM.w;D.tick=DB.tick=A.NBM.tick;
  cfg.forEach((_,j)=>{const ord=k&1?[[B,aB,tB],[A,aA,tA]]:[[A,aA,tA],[B,aB,tB]];const out=[];
    for(const[X,a,t]of ord){const q=a[j],h=performance.now();const tp=j===3;const d=tp?X.F.nbTpSpec(q.an,{D:X===A?D:DB,c:q.s.c}):X.F.nbMSpec(q.an,q.s);t[j]+=performance.now()-h;out.push(Float32Array.from(d))}
    const[x,y]=out;for(let i=0;i<x.length;i++){bins++;if(!(Object.is(x[i],y[i])))diff++}})}
console.log('bins compared',bins,'differing',diff);
cfg.forEach(([n,sm,c],j)=>console.log((j===3?'nbTpSpec ':'nbMSpec  ')+n+' sm '+sm+': old '+(tA[j]/T).toFixed(3)+' ms  new '+(tB[j]/T).toFixed(3)+' ms a call'));
