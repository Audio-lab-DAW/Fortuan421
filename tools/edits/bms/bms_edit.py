#!/usr/bin/env python3
"""Task BMS (14 Dec 2026): benchmark / report fixes after B1 1.455. Idempotent: python3 tools/edits/bms/bms_edit.py [index.html]
1 engine per step (header, steps table, comparison) + loud fall-back line, 2 '421Thalamus:' line says since when it counts,
3 'page switches' lists fxmin (Lightest), 4 'this report is saved as' names this report, 5 page memory per second and per step."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
def rep(a, b, label):
    global s
    if b in s: return
    assert s.count(a) == 1, label + ' anchor x' + str(s.count(a))
    s = s.replace(a, b)
if '/* ===== task BMS (14 Dec 2026' not in s:
    A = '/* ===== end of task BMA2 ===== */\n}'
    assert s.count(A) == 1, 'block anchor'
    s = s.replace(A, '/* ===== end of task BMA2 ===== */\n' + open(os.path.join(H, 'bms_block.js'), encoding='utf-8').read() + '}')
# 3 Lightest in the page switches
rep("['fxstill','pxex','prfull','lite'].filter", "['fxstill','fxmin','pxex','prfull','lite'].filter", 'switches')
# 4 saved-as line names this report (PR2.file was still the previous report's when the text was built)
rep("PR2.on=false;PR2.pend=0;clearInterval(PR2.smIv);const D=window.audiolabDesktop,stamp=", "PR2.on=false;PR2.pend=0;clearInterval(PR2.smIv);PR2.file='';const D=window.audiolabDesktop,stamp=", 'file0')
rep("name=(typeof bmkName==='function'&&bmkName(stamp))||'Fortuan perf '+VERSION+' '+stamp;\n", "name=(typeof bmkName==='function'&&bmkName(stamp))||'Fortuan perf '+VERSION+' '+stamp;PR2.nm0=name;\n", 'nm0')
rep("PR2.file='';try{if(D&&D.perf&&D.perf.save)PR2.file=await D.perf.save(name,txt,false);else pr2Download(name+'.txt',txt)}catch(e){}\n  pr2Labels();",
    "PR2.file='';try{if(D&&D.perf&&D.perf.save){PR2.file=await D.perf.save(name,txt,false);if(PR2.file){const t2=txt.replace('this report is saved as: '+name+'.txt','this report is saved as: '+PR2.file);if(t2!==txt){txt=t2;await D.perf.save(name,txt,false)}}}else pr2Download(name+'.txt',txt)}catch(e){}\n  pr2Labels();", 'save')
rep(" if(PR2.file)L.push('  this report is saved as: '+PR2.file);", " if(PR2.nm0)L.push('  this report is saved as: '+PR2.nm0+'.txt');", 'savedline')
# 5 page memory per second
rep("', CPU % of one core: page, GPU process, audio, all':'')+')');", "', CPU % of one core: page, GPU process, audio, all, then page process memory MB':'')+')');", 'sechead')
rep("cpuRows.push(r);cp='  cpu '+r.map(v=>pr2F(v,0).padStart(3)).join('/')}", "cpuRows.push(r);const pm=typeof bmsPageMB==='function'?bmsPageMB(s):null;cp='  cpu '+r.map(v=>pr2F(v,0).padStart(3)).join('/')+(pm!=null?'  mem '+pr2F(pm,0).padStart(5)+' MB':'')}", 'secrow')
# 1 engine + memory in the benchmark rows
rep("rows.push({k:s.k,nm:s.nm,fps:K.length/secs,", "rows.push({...bmsMem(s),eng:bmsEng(s),k:s.k,nm:s.nm,fps:K.length/secs,", 'rows')
rep("CPU page  GPU  audio  all  drops/late/ovl  Push ms (max, n)');", "CPU page  GPU  audio  all  drops/late/ovl  Push ms (max, n)  engine  page MB start>end');", 'th')
rep(":'–'));\n if(R.miss)L.push('  Push: '", ":'–').padEnd(18)+'  '+bmsEngName(r.eng).padEnd(8)+(r.mem0!=null?Math.round(r.mem0)+'>'+Math.round(r.mem1):'–'));\n if(R.miss)L.push('  Push: '", 'tr')
rep("+pct(r.cpuAll,p.cpuAll):'–'))}", "+pct(r.cpuAll,p.cpuAll):'–')+bmsWarn(r,p))}", 'cmp')
rep("rows:rows.map(r=>({k:r.k,fps:r.fps,", "rows:rows.map(r=>({eng:r.eng,mem1:r.mem1,k:r.k,fps:r.fps,", 'store')
rep("  'test '+BMK.TEST+(r.o&&r.o.std", "  bmsHeadLine(R),\n  'test '+BMK.TEST+(r.o&&r.o.std", 'head')
open(P, 'w', encoding='utf-8').write(s)
print('task BMS applied')
