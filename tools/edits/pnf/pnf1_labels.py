#!/usr/bin/env python3
# task PNF 1 (Ilja, 13 Dec 2026 07:58): the "E6 outside G harmonic minor" texts drawn next to out-of-scale notes piled up
# over each other and over notes. They are no longer drawn; hovering such a note shows the same words as a tooltip.
# UI.pnfLbl=true brings the drawn texts back.
import os
p=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','..','index.html');s=open(p,encoding='utf-8').read()
if 'task PNF 1' in s: print('already applied');raise SystemExit
A="function dsP1Labels(g,DQ,w){if(!DQ.on||!DQ.out.length)return;"
B="const was=DSP1.hov;DSP1.hov=n;\n"
assert s.count(A)==1 and s.count(B)==1
s=s.replace(A,"function dsP1Labels(g,DQ,w){if(UI.pnfLbl!==true)return;/* task PNF 1: no drawn texts, a tooltip instead */if(!DQ.on||!DQ.out.length)return;")
s=s.replace(B,"const was=DSP1.hov;DSP1.hov=n;{const tp=n&&!dsP1In(sc,n.p)?dsNN(n.p)+' is outside '+NN[PR.root].replace('#','♯')+' '+PR.scale:'';if(prc.title!==tp)prc.title=tp}/* task PNF 1 */\n")
C="prc.addEventListener('pointerleave',()=>{if(DSP1.hov){"
assert s.count(C)==1
s=s.replace(C,"prc.addEventListener('pointerleave',()=>{if(prc.title)prc.title='';if(DSP1.hov){")
open(p,'w',encoding='utf-8').write(s);print('ok')
