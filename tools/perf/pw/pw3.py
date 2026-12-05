#!/usr/bin/env python3
"""Task PW 3: the displays of Compressor, Limiter, Gate, OTT and Multiband read 421Thalamus (alengine 0.70's "dr"). Re-runnable.
   python3 tools/perf/pw/pw3.py [repo root] [version]
   index.html: the block after '/* ---- end task PW 4b ---- */' (wraps nbMIn and pwStat) and one condition in PW 2c's own pwcWhy."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PW 3)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'pw3_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'PWG', 'PWG_T'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task PW 3)', '/* ---- v%s (task PW 3)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
for nm in ['function nbMIn(e)', 'function pwStat()', 'const PWZ_DISP=']:
    assert s.count(nm) == 1, 'anchor ' + nm
w = "PWZ_DISP.test(f.type)))return'display'}"
assert s.count(w) == 1, 'anchor pwcWhy display'
s = s.replace(w, "PWZ_DISP.test(f.type)&&!pwgFed(f)))return'display'}/* task PW 3 */")
a = "/* ---- end task PW 4b ---- */\n"
assert s.count(a) == 1, 'anchor end of PW 4b'
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
