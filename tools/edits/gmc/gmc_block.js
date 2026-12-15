/* ===== task GMC (Ilja, 15 Dec 2026: "let's build all of them", the rendering tricks of docs/perf/rendering-tricks-research.md that are
   not baking or light-mode cuts). Part 1: the report header says what the computer really draws with: the WebGL/ANGLE backend (Metal,
   OpenGL, Direct3D), the Skia renderer (Graphite or Ganesh) where the desktop app can tell, the GPU feature status and the start switches.
   Off: UI.gmcRep=false. ===== */
var GMC={gl:'',line:''};
function gmcAngle(r){r=String(r||'');if(/SwiftShader/i.test(r))return'SwiftShader (software, no graphics card)';if(/ANGLE Metal|Metal Renderer/i.test(r))return'ANGLE on Metal';if(/Direct3D11|D3D11/i.test(r))return'ANGLE on Direct3D 11';if(/Direct3D9|D3D9/i.test(r))return'ANGLE on Direct3D 9';if(/Vulkan/i.test(r))return'ANGLE on Vulkan';if(/OpenGL/i.test(r))return/ANGLE/i.test(r)?'ANGLE on OpenGL':'OpenGL';return r?'unknown backend':'no WebGL'}
function gmcGlInfo(){if(GMC.gl)return GMC.gl;try{GMC.gl=String(pr2Gl()).replace(/ · GPU timer queries available$/,'')}catch(e){GMC.gl='?'}return GMC.gl}/* pr2Gl's own short-lived context: no extra canvas */
/* the lines, from the WebGL renderer string (works in every app) and the desktop app's GPU info (fuller from the 15 Dec shell on) */
function gmcLines(gi){const L=[],r=gmcGlInfo(),st=(gi&&gi.status)||{},full=(gi&&gi.full)||null,sw=(gi&&gi.sw)||null;
 L.push('Graphics: '+gmcAngle(r)+' · WebGL renderer '+r);
 let sk='';if(full&&!full.timeout&&!full.error){const k=Object.keys(full).find(k=>/skia.*backend|backend.*skia/i.test(k));if(k)sk=String(full[k])}
 const gk=Object.keys(st).find(k=>/graphite/i.test(k));
 const sw2=sw&&/SkiaGraphite/.test(sw.disableFeatures||'')?'Graphite switched off at start (View > Graphics Renderer: older)':'';
 L.push('Skia renderer: '+(sk?sk+(/graphite/i.test(sk)?' (Graphite)':/ganesh|gl|vulkan/i.test(sk)?' (Ganesh, the older one)':''):gk?'Graphite feature '+st[gk]:'not reported'+(gi?' by this Chromium':' (needs the desktop app)'))+(sw2?' · '+sw2:''));
 if(gi&&Object.keys(st).length)L.push('GPU features: '+Object.keys(st).sort().map(k=>k+' '+st[k]).join(' · '));
 if(sw)L.push('Start switches: ANGLE '+(sw.useAngle||'default')+' · card '+(sw.lowPower?'built-in (low power)':sw.highPerf?'fast (high performance)':'system choice')+(sw.disableFeatures?' · disable-features '+sw.disableFeatures:'')+(sw.enableFeatures?' · enable-features '+sw.enableFeatures:'')+(sw.saved?' · saved '+JSON.stringify(sw.saved):''));
 if(full&&!full.timeout&&!full.error){const ks=Object.keys(full).filter(k=>!/^gpuDevice/.test(k)).slice(0,14);if(ks.length)L.push('GPU details: '+ks.map(k=>k+'='+full[k]).join(' · '))}
 else if(full)L.push('GPU details: '+(full.timeout?'no answer within 4 s':'failed: '+full.error));
 return L}
{const _s=ltpSetup;ltpSetup=async function(){const o=await _s.apply(this,arguments);if(UI.gmcRep===false)return o;try{const D=window.audiolabDesktop;let gi=null;try{if(D&&D.perf&&D.perf.gpuInfo){if(!PR2.gpu)PR2.gpu=await D.perf.gpuInfo();gi=PR2.gpu}}catch(e){}
 const L=gmcLines(gi);GMC.line=L.slice(0,2).join(' · ');const i=o.L.findIndex(l=>/^Screen: /.test(l));o.L.splice(i<0?o.L.length:i+1,0,...L)}catch(e){o.L.push('Graphics: failed '+e)}return o}}
if(typeof bmkHead==='function'){const _h=bmkHead;bmkHead=function(txt){const t=_h.apply(this,arguments);if(UI.gmcRep===false||!GMC.line||t===txt)return t;const a=t.split('\n');a.splice(2,0,GMC.line);return a.join('\n')}}
window.GMC_HOOKS={lines:gmcLines,angle:gmcAngle};
/* ===== end of task GMC ===== */
