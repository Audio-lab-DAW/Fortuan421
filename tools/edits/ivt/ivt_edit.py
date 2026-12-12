#!/usr/bin/env python3
"""task IVT: touch engine for instrument pictures + Element 115 radiation (Proxima Centauri).
Run from the repository root: python3 tools/edits/ivt/ivt_edit.py [--version X.YYY]
Re-runnable: removes its own block first."""
import re, sys, pathlib
root = pathlib.Path(__file__).resolve().parents[3]
p = root / 'index.html'
s = p.read_text(encoding='utf-8')
block = (pathlib.Path(__file__).parent / 'ivt_block.js').read_text(encoding='utf-8')
A, B = '/* ===== task IVT: one touch engine', '/* ===== end task IVT ===== */\n'
if A in s:
    i = s.index(A); j = s.index(B, i) + len(B); s = s[:i] + s[j:]
anchor = "{const u=document.querySelector('#bUndo')"  # the main block ends just before this line
assert s.count(anchor) == 1, 'anchor'
i = s.index(anchor); j = s.rfind('}', 0, i)  # the main block's closing brace
assert s[j:i].strip() == '}', 'main block end'
s = s[:j] + block + s[j:]

def rep(a, b):
    global s
    if b in s or '/* task PCR 2 applied */' in s: return  # task PCR 2 (tools/edits/pcr) redid the reactor's zone and keeps these calls
    assert s.count(a) == 1, a[:60]
    s = s.replace(a, b)
# reactor zone of the cockpit: radiation joins its signature and its drawing
rep("return Math.round(r.env*48)+f*64+r.nf*16384+",
    "return ivtRadSig(P.e115,r.env,s.t,asLod,asCalm)+(Math.round(r.env*48)+f*64+r.nf*16384+")
rep("(P.mode===5||P.talk>0?r.syl%50:0)*1e13},\n    c=>{const e=r.env;if(e<=0)return;",
    "(P.mode===5||P.talk>0?r.syl%50:0)*1e13)},\n    c=>{const e=r.env;ivtRad(c,q,P.e115,e,s.t,asLod,asCalm,P.stab,asDomePath);if(e<=0)return;")
if '--version' in sys.argv:
    v = sys.argv[sys.argv.index('--version') + 1]
    s = re.sub(r"const VERSION='[0-9.]+'", "const VERSION='%s'" % v, s, count=1)
p.write_text(s, encoding='utf-8')
print('task IVT applied')
