#!/usr/bin/env python3
"""Task VE3 (the value engine, docs/perf/value-engine-design.md; Ilja, 14 Dec 2026: "a full engine move").
The page's door to 421Thalamus' parameter table (alengine 1.42, native/engine/core/param_table.h): values by handle through the
shell's fire-and-forget channel 'al:native-pv'. ON by default (Ilja, 14 Dec 2026: the whole system fully integrated, nothing half-baked;
UI.vePv=false is only the emergency way back). Nothing calls it yet: task VE4
sends the page's values through VE_HOOKS.pv. An older shell or engine (no channel, no "pv" in status) = can() false = the old
'params' path. Idempotent: python3 tools/edits/ve3/ve3_edit.py [index.html]"""
import sys, os
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()

BLOCK = ("/* ===== task VE3 (the value engine, docs/perf/value-engine-design.md; Ilja, 14 Dec 2026): the page's door to 421Thalamus' parameter table\n"
         "   (alengine 1.42). Values by handle, fire and forget, no answer. ON by default (Ilja, 14 Dec: fully integrated, no lingering off switches); UI.vePv=false is the\n"
         "   emergency way back to 'params'. Task VE4 is its first caller.\n"
         "   VE_HOOKS.pv: can() the shell has the channel and the engine's status has \"pv\"; on() can() and the switch; map(gen,list) the handle table\n"
         "   ('pmap', answered: the handles it could not resolve); send(gen,e) values [h,base,raw,...] (raw null = through the handle's scale map);\n"
         "   hold(gen,h,on) the hand took or let go; stat() the page's counts beside the engine's (the cross-check: page.vals equals engine.values, and\n"
         "   engine.stale, unknown, bad and slow stay 0); the same numbers are in veStat().ve3 (task VE0's counters). ===== */\n"
         "const VEPV={maps:0,msgs:0,vals:0,holds:0,refused:0,missing:0};\n"
         "function vePvCan(){try{const A=nbApi();return !!(A&&typeof A.pv==='function'&&NBE.on&&NBE.st&&NBE.st.pv)}catch(e){return false}}\n"
         "function vePvOn(){let on=true;try{on=UI.vePv!==false}catch(e){}return on&&vePvCan()}\n"
         "function vePvSend(gen,e){if(!vePvOn()||!e||!e.length){VEPV.refused++;return false}try{nbApi().pv({gen,e});VEPV.msgs++;VEPV.vals+=Math.floor(e.length/3);return true}catch(er){VEPV.refused++;return false}}\n"
         "function vePvHold(gen,h,on){if(!vePvOn()){VEPV.refused++;return false}try{nbApi().pv({gen,h,on:!!on});VEPV.holds++;return true}catch(er){VEPV.refused++;return false}}\n"
         "async function vePvMap(gen,list){if(!vePvOn()){VEPV.refused++;return null}try{const r=await nbApi().cmd('pmap',{gen,list:JSON.stringify(list||[])});if(r&&r.ok){VEPV.maps++;VEPV.missing+=(r.missing||[]).length}return r}catch(er){return null}}\n"
         "function vePvStat(){let e=null;try{e=NBE.st&&NBE.st.pv||null}catch(er){}return{on:vePvOn(),can:vePvCan(),page:Object.assign({},VEPV),engine:e}}\n"
         "try{const H=window.VE_HOOKS=window.VE_HOOKS||{};H.pv={can:vePvCan,on:vePvOn,map:vePvMap,send:vePvSend,hold:vePvHold,stat:vePvStat};\n"
         "  /* task VE0's contract: VE_HOOKS.stat is an array of providers that veStat() merges, VE_HOOKS.resets the matching resets */\n"
         "  H.stat=Array.isArray(H.stat)?H.stat:[];H.resets=Array.isArray(H.resets)?H.resets:[];H.stat.push(()=>({ve3:vePvStat()}));H.resets.push(()=>{for(const k in VEPV)VEPV[k]=0})}catch(e){}\n"
         "/* ===== end of task VE3 ===== */\n")
END = "/* ===== end of task PCA ===== */\n"
A, Z = "/* ===== task VE3 (the value engine", "/* ===== end of task VE3 ===== */\n"
if A in s:   # an older copy of the block: put the current one in its place
    i, j = s.index(A), s.index(Z) + len(Z); s = s[:i] + BLOCK + s[j:]
else:
    assert s.count(END) == 1; s = s.replace(END, END + BLOCK)
open(P, 'w', encoding='utf-8').write(s)
print('ve3 ok')
