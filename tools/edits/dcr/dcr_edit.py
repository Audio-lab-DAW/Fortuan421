#!/usr/bin/env python3
"""task DCR: insert (or refresh) the double-click-reset block and widen the clip gain hit zone to its dB readout. Idempotent."""
import sys,os
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
blk=open(os.path.join(os.path.dirname(__file__),'dcr_block.js'),encoding='utf-8').read().rstrip('\n')
B='/* task DCR (13 Dec 2026';E='/* ===== end task DCR ===== */'
if B in s:
  a=s.index(B);z=a+s[a:].index(E)+len(E)
  s=s[:a]+blk+s[z:]
else:
  anchor="\n}\n\n{const u=document.querySelector('#bUndo')"
  assert s.count(anchor)==1,'anchor'
  i=s.index(anchor);s=s[:i]+'\n'+blk+s[i:]
old="Math.abs(x-G.x-G.w/2)<7&&Math.abs(y-gy)<7)zone='gain'"
new="Math.abs(y-gy)<7&&(Math.abs(x-G.x-G.w/2)<7||(c.gain&&x>G.x+G.w/2&&x<G.x+G.w/2+54)/* task DCR: the dB readout is part of the handle */))zone='gain'"
if old in s:
  assert s.count(old)==1;s=s.replace(old,new)
else: assert new in s
# render sites that know the default themselves
for o,n in [('<input type="range" data-k="${k}" min="${a}" max="${b}" step="${b-a>50?1:.1}" value="${v}">','<input type="range" data-k="${k}" data-d="${v}" min="${a}" max="${b}" step="${b-a>50?1:.1}" value="${v}">'),
            ('value="${v}" data-va="${k}"${dis?',"data-d=\"${def}\" value=\"${v}\" data-va=\"${k}\"${dis?")]:
  if o in s: assert s.count(o)==1;s=s.replace(o,n)
  else: assert n in s,o
# static Voice sliders already authored with their default; nothing else to patch
open(p,'w',encoding='utf-8').write(s);print('DCR block in place')
