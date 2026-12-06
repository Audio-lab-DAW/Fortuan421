#!/usr/bin/env python3
"""Task PW 6: an armed instrument track whose keys 421Thalamus plays no longer keeps the web engine awake. Re-runnable.
   python3 tools/perf/pw/pw6.py [repo root] [version]
   index.html: the block after '/* ---- end task PW 5 ---- */'; pwcWhy's 'armed' asks pwaEng(t)."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PW 6)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'pw6_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M))):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task PW 6)', '/* ---- v%s (task PW 6)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
for nm in ['function pwcWhy()', 'function nbLiveOk(t)', 'const LTF=']:
    assert s.count(nm) == 1, 'anchor ' + nm
old = "for(const t of S.tracks)if(t.arm||t.rec)return'armed';"
assert s.count(old) == 1, 'anchor pwcWhy armed'
s = s.replace(old, "for(const t of S.tracks)if((t.arm||t.rec)&&!pwaEng(t))return'armed';/* task PW 6 */", 1)
a = "/* ---- end task PW 5 ---- */\n"
assert s.count(a) == 1, 'anchor end of PW 5'
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
