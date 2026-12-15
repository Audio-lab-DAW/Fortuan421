#!/usr/bin/env python3
"""Task NLC (15 Dec 2026): unseen savings in the normal looks, baked blurred shadows. Idempotent: python3 tools/edits/nlc/nlc_edit.py [index.html]
Inserts nlc_block.js right after task XLT and points three draw spots at it (each falls back to the old drawing when its switch is off)."""
import sys, os
H = os.path.dirname(os.path.abspath(__file__))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(H, '..', '..', '..', 'index.html')
B = open(os.path.join(H, 'nlc_block.js'), encoding='utf-8').read()
s = open(P, encoding='utf-8').read()
M, E = '/* ===== task NLC (', '/* ===== end of task NLC ===== */\n'
if M in s:
    a = s.index(M); b = s.index(E, a) + len(E); s = s[:a] + B + s[b:]
else:
    A = '/* ===== end of task XLT ===== */\n'
    assert s.count(A) == 1, 'anchor'
    s = s.replace(A, A + B)
SW = [
 ("g.shadowColor='rgba(0,0,0,.8)';g.shadowBlur=3;g.fillStyle='rgba(236,238,244,.92)';g.fillText((lr?'⟲ ':'')+nm,tx,sy+13);",
  "g.fillStyle='rgba(236,238,244,.92)';if(!(window.nlcSecTxt&&nlcSecTxt(g,(lr?'⟲ ':'')+nm,tx,sy+13,SECH))){g.shadowColor='rgba(0,0,0,.8)';g.shadowBlur=3;g.fillText((lr?'⟲ ':'')+nm,tx,sy+13)}/* task NLC Sec */"),
 ("g.beginPath();for(let k=0;k<n;k++){const y=dy(clamp(20*Math.log10(MT[k]*og),-30,30));k?g.lineTo(k*2,y):g.moveTo(0,y)}g.save();g.shadowColor='rgba(255,210,122,.6)';g.shadowBlur=8;g.strokeStyle='#ffd27a';g.lineWidth=2;g.stroke();g.restore();",
  "if(!(window.nlcEqGlow&&nlcEqGlow(g,f,MT,n,og,dy,w,h))){g.beginPath();for(let k=0;k<n;k++){const y=dy(clamp(20*Math.log10(MT[k]*og),-30,30));k?g.lineTo(k*2,y):g.moveTo(0,y)}g.save();g.shadowColor='rgba(255,210,122,.6)';g.shadowBlur=8;g.strokeStyle='#ffd27a';g.lineWidth=2;g.stroke();g.restore()}/* task NLC Eq */"),
 ("const Z=ZOOM||1,d=window.devicePixelRatio||1,mr=ms.getBoundingClientRect()",
  "const Z=ZOOM||1,d=window.nlcMxD?nlcMxD():window.devicePixelRatio||1/* task NLC Mx15 */,mr=ms.getBoundingClientRect()"),
]
for old, new in SW:
    if new in s: continue
    assert s.count(old) == 1, ('spot', old[:60], s.count(old))
    s = s.replace(old, new)
open(P, 'w', encoding='utf-8').write(s)
print('task NLC applied')
