#!/usr/bin/env python3
"""Task VE7 (the value engine, docs/perf/value-engine-design.md; Ilja, 14 Dec 2026: fully integrated, nothing half-baked).
The page's door to 421Thalamus' modulation graph (alengine 1.45, native/engine/core/mod_graph.h): lanes, sources, routes and macros
by handle ('pgraph'), external sources' numbers ('px'), and the same three things given with an export. ON by default; UI.vePg=false
is only the emergency way back to 'auto'. Nothing calls it yet: task VE9 moves the page's lanes, modulators and macros onto it
through VE_HOOKS.pg. An older shell or engine (no "pg" in status) = can() false = the old 'auto' path.
Idempotent: python3 tools/edits/ve7/ve7_edit.py [index.html]"""
import sys, os
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()

BLOCK = ("/* ===== task VE7 (the value engine, docs/perf/value-engine-design.md; Ilja, 14 Dec 2026): the page's door to 421Thalamus' modulation graph\n"
         "   (alengine 1.45): lanes, LFO/Random/Steps and external sources, routes and macros by handle; the engine adds them to the base the hand set.\n"
         "   ON by default (Ilja, 14 Dec: fully integrated, no lingering off switches); UI.vePg=false is the emergency way back to 'auto'. Task VE9 is its first caller.\n"
         "   VE_HOOKS.pg: can() the engine's status has \"pg\" and the shell has the value channel; on() can() and the switch; set(gen,graph) the graph\n"
         "   {lanes:[{h,pts,b}],src:[{id,t,node,...}],routes:[{s,h,d}],macros:[{h,routes:[{h,a,b,inv}]}],idle} ('pgraph', answered: what it could not resolve);\n"
         "   px(gen,e) external sources' numbers [x,v,...]; bounce(gen,list,e,graph) the three texts an export takes ({pmap,pgen,pv,pgraph} for nativeEngine.bounce);\n"
         "   stat() the page's counts beside the engine's (engine.noBase and px.unknown stay 0); the same numbers are in veStat().ve7. ===== */\n"
         "const VEPG={sets:0,px:0,pxVals:0,refused:0,missing:0};\n"
         "function vePgCan(){try{const A=nbApi();return !!(A&&typeof A.pv==='function'&&NBE.on&&NBE.st&&NBE.st.pg&&NBE.st.pv)}catch(e){return false}}\n"
         "function vePgOn(){let on=true;try{on=UI.vePg!==false}catch(e){}return on&&vePgCan()}\n"
         "async function vePgSet(gen,graph){if(!vePgOn()){VEPG.refused++;return null}try{const r=await nbApi().cmd('pgraph',{gen,g:JSON.stringify(graph||{})});if(r&&r.ok){VEPG.sets++;VEPG.missing+=(r.missing||[]).length}return r}catch(er){return null}}\n"
         "function vePgPx(gen,e){if(!vePgOn()||!e||!e.length){VEPG.refused++;return false}try{nbApi().pv({gen,x:e});VEPG.px++;VEPG.pxVals+=Math.floor(e.length/2);return true}catch(er){VEPG.refused++;return false}}\n"
         "function vePgBounce(gen,list,e,graph){const o={pmap:JSON.stringify(list||[]),pgen:gen};if(e&&e.length){let t='';for(let i=0;i+2<e.length;i+=3)t+=(t?' ':'')+e[i]+' '+e[i+1]+' '+(e[i+2]==null?'-':e[i+2]);o.pv=t}if(graph)o.pgraph=JSON.stringify(graph);return o}\n"
         "function vePgStat(){let e=null;try{e=NBE.st&&NBE.st.pg||null}catch(er){}return{on:vePgOn(),can:vePgCan(),page:Object.assign({},VEPG),engine:e}}\n"
         "try{const H=window.VE_HOOKS=window.VE_HOOKS||{};H.pg={can:vePgCan,on:vePgOn,set:vePgSet,px:vePgPx,bounce:vePgBounce,stat:vePgStat};\n"
         "  H.stat=Array.isArray(H.stat)?H.stat:[];H.resets=Array.isArray(H.resets)?H.resets:[];H.stat.push(()=>({ve7:vePgStat()}));H.resets.push(()=>{for(const k in VEPG)VEPG[k]=0})}catch(e){}\n"
         "/* ===== end of task VE7 ===== */\n")
END = "/* ===== end of task VE3 ===== */\n"
A, Z = "/* ===== task VE7 (the value engine", "/* ===== end of task VE7 ===== */\n"
if A in s:   # an older copy of the block: put the current one in its place
    i, j = s.index(A), s.index(Z) + len(Z); s = s[:i] + BLOCK + s[j:]
else:
    assert s.count(END) == 1; s = s.replace(END, END + BLOCK)
open(P, 'w', encoding='utf-8').write(s)
print('ve7 ok')
