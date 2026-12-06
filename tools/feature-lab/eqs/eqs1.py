#!/usr/bin/env python3
"""Task EQS S1: the Pro EQ's live spectrum from 421Thalamus, the page side. Re-runnable.
   python3 tools/feature-lab/eqs/eqs1.py [repo root] [version]
   index.html: vizEQ2's spectrum part reads eqsGet/eqsAt (lane EQS owns that part), and the block eqs1_block.js after
   '/* ---- end task PW 5 ---- */' (wraps nbFxP, nbMIn and PW 3's pwgFed; never rewrites them)."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task EQS S1)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'eqs1_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'EQSN', 'EQS_HOOKS'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task EQS S1)', '/* ---- v%s (task EQS S1)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
for nm in ['function nbMIn(e)', 'function pwgFed(f)', 'function nbFxP(f)', 'function vizEQ2(g,w,h,f,X)']:
    assert s.count(nm) == 1, 'anchor ' + nm
# vizEQ2's spectrum part
pairs = [
 ("if(X&&p.an!=='off'&&ctx){const sp=(an,fill,line)=>{if(!SPEC||SPEC.length!==an.frequencyBinCount)SPEC=new Float32Array(an.frequencyBinCount);INS.fft(an,SPEC);const ny=ctx.sampleRate/2,N=SPEC.length;g.beginPath();g.moveTo(0,h);for(let x=0;x<=w;x+=2){const fr=xF(x,w),k=Math.min(N-1,Math.round(fr/ny*N)),v=SPEC[k]+4.5*Math.log2(fr/1000);",
  "if(X&&p.an!=='off'&&ctx){const eqsE=eqsGet(f,p.an);/* task EQS S1: 421Thalamus's spectrum while it sends one */const sp=(an,fill,line,ed)=>{if(!ed){if(!SPEC||SPEC.length!==an.frequencyBinCount)SPEC=new Float32Array(an.frequencyBinCount);INS.fft(an,SPEC)}const ny=ctx.sampleRate/2,N=SPEC?SPEC.length:1;g.beginPath();g.moveTo(0,h);for(let x=0;x<=w;x+=2){const fr=xF(x,w),v=(ed?eqsAt(ed,fr):SPEC[Math.min(N-1,Math.round(fr/ny*N))])+4.5*Math.log2(fr/1000);"),
 ("if(p.an==='prepost')sp(X.pre,'rgba(150,155,170,.16)','rgba(190,195,210,.5)');",
  "if(p.an==='prepost')sp(X.pre,'rgba(150,155,170,.16)','rgba(190,195,210,.5)',eqsE&&eqsE.pre);"),
 ("sp(X.an,gr,'rgba(150,215,255,.9)')/* live fix: a stronger live spectrum */",
  "sp(X.an,gr,'rgba(150,215,255,.9)',eqsE&&eqsE.post)/* live fix: a stronger live spectrum */"),
]
for old, new in pairs:
    assert s.count(old) == 1, 'anchor ' + old[:70]
    s = s.replace(old, new)
a = "/* ---- end task PW 5 ---- */\n"
assert s.count(a) == 1, 'anchor end of PW 5'
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
