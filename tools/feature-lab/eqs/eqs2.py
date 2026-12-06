#!/usr/bin/env python3
"""Task EQS S2: the Pro EQ's spectrum in motion (page only). Re-runnable.
   python3 tools/feature-lab/eqs/eqs2.py [repo root] [version]
   index.html: vizEQ2's spectrum part becomes one call to eqsSpec (lane EQS owns that part), one hover line at vizEQ2's end
   (eqsHover), and the block eqs2_block.js after '/* ---- end task EQS S1 ---- */' (wraps S1's eqsIn, adds to PX_HOOKS.busy)."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task EQS S2)' in s:
    print('already in'); sys.exit(0)
assert '(task EQS S1)' in s, 'S1 first'
blk = open(os.path.join(H, 'eqs2_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'EQS2'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task EQS S2)', '/* ---- v%s (task EQS S2)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
assert s.count('function vizEQ2(g,w,h,f,X)') == 1
i0 = s.index("if(X&&p.an!=='off'&&ctx){const eqsE=eqsGet(f,p.an);")
end = "sp(X.an,gr,'rgba(150,215,255,.9)',eqsE&&eqsE.post)/* live fix: a stronger live spectrum */;ineAnaScale(g,w,h)}"
i1 = s.index(end, i0) + len(end)
assert i1 - i0 < 2500 and s.count(end) == 1
s = s[:i0] + "if(p.an!=='off'&&(X&&ctx||eqsOn()))eqsSpec(g,w,h,f,X);/* task EQS S2: the spectrum in motion (S1's sp drawer moved there) */" + s[i1:]
old = "g.fillText(`auto gain ${X.auto>0?'+':''}${X.auto.toFixed(1)} dB`,8,h-16)}}\nconst EQH=new WeakMap();"
assert s.count(old) == 1, 'anchor end of vizEQ2'
s = s.replace(old, "g.fillText(`auto gain ${X.auto>0?'+':''}${X.auto.toFixed(1)} dB`,8,h-16)}eqsHover(g,w,h,f)/* task EQS S2 */}\nconst EQH=new WeakMap();")
a = "/* ---- end task EQS S1 ---- */\n"
assert s.count(a) == 1
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
