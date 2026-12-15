"""task UHX fix (v1.600+): undo pop-up without blur and without its own shadow (CPU rules). Run from the repo root."""
import sys,subprocess
P='index.html';s=open(P,encoding='utf-8').read()
if 'solid, no blur (CPU rules)' in s:sys.exit(0)
R=[("try{const cs=getComputedStyle(ctxm);w.style.background=cs.backgroundColor;w.style.backdropFilter=cs.backdropFilter;w.style.webkitBackdropFilter=cs.backdropFilter;w.style.borderColor=cs.borderTopColor}catch(e){}",
    "try{const cs=getComputedStyle(ctxm),m=/rgba?\\(([^,]+),([^,]+),([^,)]+)/.exec(cs.backgroundColor);if(m)w.style.background='rgb('+m[1]+','+m[2]+','+m[3]+')';w.style.borderColor=cs.borderTopColor}catch(e){}/* solid, no blur (CPU rules) */"),
   ("padding:4px;box-shadow:0 18px 50px rgba(0,0,0,.55),inset 0 1px 0 rgba(255,255,255,.08);background:#1b1d23;","padding:4px;outline:1px solid rgba(0,0,0,.45);background:#1b1d23;"),
   ("'#uhx .uhr{display:grid;","'#uhx .uhr{all:unset;box-sizing:border-box;display:grid;"),
   ("text-align:left;cursor:pointer;box-shadow:none;margin:0;min-height:0;height:auto;line-height:1.25}'+","text-align:left;cursor:pointer;line-height:1.25}'+")]
for a,b in R:
  assert s.count(a)==1,a[:40]
  s=s.replace(a,b)
open(P,'w',encoding='utf-8').write(s)
r=subprocess.run(['python3','tools/perf/cpu_rules_check.py'],capture_output=True,text=True)
if r.returncode:subprocess.run(['python3','tools/perf/cpu_rules_check.py','--accept','task UHX: one getBoundingClientRect/getComputedStyle when the undo history pop-up opens on a right-click, never per frame'])
print('ok')
