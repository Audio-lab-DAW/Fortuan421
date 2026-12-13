// Runs the app's SGMW worker source in Node: extracts it from index.html by evaluating the page's function definitions it needs.
const fs=require('fs'),vm=require('vm');const html=fs.readFileSync('/home/user/audio-lab-daw/fortuan421/index.html','utf8');
const grab=n=>{let i=html.indexOf('function '+n+'(');if(html.slice(i-6,i)==='async ')i-=6;let d=0,j=html.indexOf('{',i);for(let k=j;;k++){if(html[k]==='{')d++;else if(html[k]==='}'){d--;if(!d)return html.slice(i,k+1)}}};
const src=['sgColsOf','sgColEnds','sgmFFT','sgmSetup','sgmStft','sgmIstft','sgmSep'].map(grab).join('\n');
const wb=html.slice(html.indexOf("let ortm=null,sess=null,cur='';\nasync function getModel",html.indexOf('const SGMW=')),html.indexOf('`;\nlet SGMWK=null;'));
const msgs=[];const ctx={console,Math,Date,Float32Array,Float64Array,Uint8Array,Uint32Array,Int16Array,Array,Object,Promise,Error,String,Number,JSON,Response:class{constructor(b){this.b=b}},
 postMessage:(m)=>{msgs.push(m);if(m.t!=='cols')console.log('msg',m.t,m.m||m.p||'');if(m.t==='done'||m.t==='err')ctx.__done(m)},
 caches:{open:async()=>({match:async()=>null,put:async()=>{}})},
 fetch:async(u)=>{const f='/tmp/hf/'+process.argv[2];const b=fs.readFileSync(f);let sent=false;return{ok:true,headers:{get:()=>b.length},body:{getReader:()=>({read:async()=>sent?{done:true}:(sent=true,{done:false,value:new Uint8Array(b.buffer,b.byteOffset,b.length)})})}}},
 importScripts:()=>{const o=require('onnxruntime-node');ctx.self.ort={env:{wasm:{}},Tensor:o.Tensor,InferenceSession:{create:(m,opt)=>o.InferenceSession.create(Buffer.from(m.buffer,m.byteOffset,m.byteLength),{executionProviders:['cpu']})}}},crossOriginIsolated:false};
ctx.self=ctx;vm.createContext(ctx);vm.runInContext(src+'\n'+wb,ctx);
const raw=new Float32Array(fs.readFileSync('clip.f32').buffer.slice(0)),n=raw.length/2,L=new Float32Array(n),R=new Float32Array(n);for(let i=0;i<n;i++){L[i]=raw[2*i];R[i]=raw[2*i+1]}
const M=JSON.parse(process.argv[3]);const t=Date.now();
new Promise(r=>ctx.__done=r).then(m=>{console.log('ms',Date.now()-t,m.t,m.m||'');if(m.t==='done'){const cols=msgs.filter(x=>x.t==='cols');console.log('cols msgs',cols.length,'last fin',cols.at(-1).fin,cols.at(-1).prov);
 const tot=new Float32Array(m.out.length*2*n);m.out.forEach((O,k)=>{if(O){tot.set(O[0],(k*2)*n);tot.set(O[1],(k*2+1)*n)}});fs.writeFileSync(process.argv[4],Buffer.from(tot.buffer))}});
ctx.onmessage({data:{base:'/tmp/sw/node_modules/onnxruntime-web/dist/',url:'x',ep:'webgpu',M,L,R,keep:Array(M.comp?2:M.ns).fill(true),cores:4,cw:400}});
