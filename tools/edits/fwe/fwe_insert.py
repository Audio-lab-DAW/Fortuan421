#!/usr/bin/env python3
"""task FWE (15 Dec 2026): Filament ('fila') in the web engine. Puts the block (fwe_atab.js + fwe_core.js + fwe_page.js) after
'end task PHY3 P3' in index.html and makes the small anchored changes in the physical family's page code (the picture and the
Preview/Hear buttons play here instead of saying 'plays in 421Thalamus only'). Idempotent: run it again on a fresh index.html
after a rebase.   python3 tools/edits/fwe/fwe_insert.py [index.html]"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read()
A, Z = '/* ===== task FWE: Filament in the web engine', '/* ===== end task FWE ===== */'
if A in s:
    a = s.index(A); z = s.index(Z) + len(Z) + 1; s = s[:a] + s[z:]
rd = lambda n: open(os.path.join(HERE, n), encoding='utf-8').read().strip() + '\n'
block = (A + ' (fila.cpp and phy_kit.h line for line, the same samples as 421Thalamus; tests tools/native-lab/fwe_check.py,\n'
         '   tools/ui-tests/taskFWE.py; edit tools/edits/fwe/ and re-run fwe_insert.py). Before: Filament played in 421Thalamus only and the web\n'
         '   engine stayed silent. Off switch UI.fweOn=false. ===== */\n' + rd('fwe_atab.js') + rd('fwe_core.js') + rd('fwe_page.js') + Z + '\n')
anchor = '/* ===== end task PHY3 P3 ===== */\n'
assert s.count(anchor) == 1, 'anchor'
s = s.replace(anchor, anchor + block)
G = "(typeof fweIs==='function'&&fweIs(%s))"
EDITS = [
    ("||(typeof xsiOK==='function'&&xsiOK(I));", "||(typeof xsiOK==='function'&&xsiOK(I))||(typeof fweOK==='function'&&fweOK(I));", 1),
    ("live=!!(phyNative()&&s&&now-s.at<1500)", "live=!!((phyNative()||" + G % 'r.type' + ")&&s&&now-s.at<1500)", 1),
    ("if(!phyNative()){g.fillStyle='rgba(7,8,12,.74)';g.fillRect(0,h-30,w,30);", "if(!phyNative()&&!" + G % 'r.type' + "){g.fillStyle='rgba(7,8,12,.74)';g.fillRect(0,h-30,w,30);", 1),
    ("if(!phyNative()){const T=(window.LOOK||{}).tm||{};cg.fillStyle", "if(!phyNative()&&!" + G % 'f.type' + "){const T=(window.LOOK||{}).tm||{};cg.fillStyle", 1),
    ("function phiHearOn(r,t){if(!phiOK(t&&t.inst,r.type))return;phiHearOff();if(!phyNative()){", "function phiHearOn(r,t){if(!phiOK(t&&t.inst,r.type))return;phiHearOff();if(!phyNative()&&!" + G % 'r.type' + "){", 1),
    ("function phiWeb(r){if(PHYI.warned.has(r.type)||phyNative())return;", "function phiWeb(r){if(PHYI.warned.has(r.type)||phyNative()||" + G % 'r.type' + ")return;", 1),
    ("e.preventDefault();e.stopPropagation();off();if(!phyNative()){try{toast((PRESETS[ty]||{}).name", "e.preventDefault();e.stopPropagation();off();if(!phyNative()&&!" + G % 'ty' + "){try{toast((PRESETS[ty]||{}).name", 1),
]
for old, new, n in EDITS:
    if new in s: continue
    c = s.count(old)
    if c < n: raise SystemExit('anchor not found: ' + old[:70])
    s = s.replace(old, new, n)
open(P, 'w', encoding='utf-8').write(s)
print('task FWE block in', P, len(block), 'chars')
