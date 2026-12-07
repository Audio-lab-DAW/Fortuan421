#!/usr/bin/env python3
"""Task API row 29 (7 Dec 2026, speed row 29 'GPU timers per glass pass', the measuring tool for row 15): while a performance report
records (Performance > Record), every glass engine's render is timed on the graphics card with EXT_disjoint_timer_query_webgl2
(one query per render, per engine; nothing at all when not recording). The report (PR2's sections) gets a 'GLASS ON THE GRAPHICS
CARD' part: per engine (arrangement glass, floating windows' layers, ...) renders, GPU ms a second, ms per render, longest.
Where the browser has no timer queries the part says so and still counts the renders. PR2's code is unchanged (wrappers after its block).
Re-runnable: python3 tools/perf/api/api29a.py [repo root]"""
import sys, os
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html'); s = open(f, encoding='utf-8').read()
if 'task API 29a' in s: print('already in'); sys.exit(0)
assert 'APIGT' not in s and 'apiGt' not in s
a = "/* ===== end task PR2 ===== */\n"
assert s.count(a) == 1, 'anchor'
s = s.replace(a, a + r"""/* ===== task API 29a (7 Dec 2026, speed row 29, tools/perf/api/api29a.py): glass engines timed on the graphics card while a performance
   report records (EXT_disjoint_timer_query_webgl2, one query per render; nothing when not recording); the report gets a part
   'GLASS ON THE GRAPHICS CARD'. Engines made before this block (the arrangement's) are wrapped when a recording starts. ===== */
const APIGT={on:false,E:[],t0:0};
function apiGtName(c){try{if(!c)return'?';if(c.id)return'#'+c.id;const k=String(c.className||'').trim().split(/\s+/)[0];return k?'.'+k:'canvas'}catch(e){return'?'}}
function apiGtWrap(g,c){if(!g||typeof g.render!=='function'||g.__apiGt)return;let gl=null,X=null;try{gl=c&&c.getContext&&c.getContext('webgl2');X=gl&&gl.getExtension('EXT_disjoint_timer_query_webgl2')}catch(e){}
  const E={name:c&&c.id==='glassCv'?'arrangement glass (#glassCv)':c&&String(c.className).includes('glfCv')?'floating windows layer (.glfCv)':c&&String(c.className).includes('dvgCv')?'devices panel glass (.dvgCv)':apiGtName(c),gl,X,P:[],n:0,ms:0,max:0,q:0,lost:0,cv:c};APIGT.E.push(E);g.__apiGt=E;const r=g.render;
  g.render=function(){if(!APIGT.on)return r.apply(this,arguments);E.n++;if(!E.X||E.P.length>8)return r.apply(this,arguments);apiGtPoll(E);let q=null;
    try{q=gl.createQuery();gl.beginQuery(X.TIME_ELAPSED_EXT,q)}catch(e){q=null}try{return r.apply(this,arguments)}finally{if(q){try{gl.endQuery(X.TIME_ELAPSED_EXT);E.P.push(q)}catch(e){}}}}}
function apiGtPoll(E){const gl=E.gl,X=E.X;if(!gl||!X||!E.P.length)return;let dis=false;try{dis=gl.getParameter(X.GPU_DISJOINT_EXT)}catch(e){}
  while(E.P.length){const q=E.P[0];let ok=false;try{ok=gl.getQueryParameter(q,gl.QUERY_RESULT_AVAILABLE)}catch(e){ok=true}if(!ok)break;E.P.shift();
    if(dis)E.lost++;else{try{const ms=gl.getQueryParameter(q,gl.QUERY_RESULT)/1e6;E.q++;E.ms+=ms;if(ms>E.max)E.max=ms}catch(e){}}try{gl.deleteQuery(q)}catch(e){}}}
try{const A=window.AudioLabGlass;if(A&&A.create){const c0=A.create;A.create=function(c){const g=c0.apply(this,arguments);try{apiGtWrap(g,c)}catch(e){}return g};for(const k in c0)if(!(k in A.create))A.create[k]=c0[k]}}catch(e){console.error('task API 29a',e)}
function apiGtLines(){const L=[];try{for(const E of APIGT.E)apiGtPoll(E);const secs=Math.max(.001,(performance.now()-APIGT.t0)/1000),live=APIGT.E.filter(E=>E.n);
   L.push('','== GLASS ON THE GRAPHICS CARD (task API, speed row 29; GPU time of each glass engine\'s render, timer queries)');
   if(!live.length)L.push('  no glass engine rendered while recording');
   for(const E of live)L.push('  '+E.name+(E.cv&&!E.cv.isConnected?' (removed)':'')+': '+E.n+' renders ('+(E.n/secs).toFixed(1)+' a second)'+(E.X?(E.q?' · GPU '+(E.ms/secs).toFixed(1)+' ms a second · '+(E.ms/E.q).toFixed(2)+' ms a render (longest '+E.max.toFixed(2)+')'+(E.lost?' · '+E.lost+' lost (GPU disjoint)':''):' · no timer results yet'):' · this browser has no GPU timer queries'));
  }catch(e){L.push('  glass GPU timers failed: '+e)}return L}
{const _s=pr2Sections;pr2Sections=function(rec){const L=_s.apply(this,arguments);try{L.push(...apiGtLines())}catch(e){}APIGT.on=false;return L}}
function apiGtStart(){try{if(GLE.g)apiGtWrap(GLE.g,GLE.cv);if(DVG.g)apiGtWrap(DVG.g,DVG.cv);for(const L of GLF.L)if(L&&L.g)apiGtWrap(L.g,L.cv)}catch(e){}APIGT.t0=performance.now();APIGT.E=APIGT.E.filter(E=>!E.cv||E.cv.isConnected);for(const E of APIGT.E){for(const q of E.P)try{E.gl.deleteQuery(q)}catch(e){}E.P.length=0;E.n=E.ms=E.max=E.q=E.lost=0}APIGT.on=true}
{let was=false;setInterval(()=>{try{const on=!!(typeof PR2==='object'&&PR2.on);if(on&&!was)apiGtStart();else if(!on&&was)APIGT.on=false;was=on}catch(e){}},250)}
window.API29={st:APIGT,start:apiGtStart,lines:apiGtLines};/* for tools/ui-tests/taskAPI_29a.py */
/* ===== end task API 29a ===== */
""", 1)
open(f, 'w', encoding='utf-8').write(s); print('ok')
