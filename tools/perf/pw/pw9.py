#!/usr/bin/env python3
"""Task PW 9: the web engine rests while stopped too (421Thalamus on, the page idle). Re-runnable.
   python3 tools/perf/pw/pw9.py [repo root] [version]
   index.html: the block after '/* ---- end task PW 8 ---- */' (VERSION bumped)."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PW 9)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'pw9_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task PW 9)', '/* ---- v%s (task PW 9)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
for n in ('PWI', 'pwiAct', 'pwiWhy'):
    assert not re.search(r'(const|let|var|function) %s\b' % n, s), 'name taken: ' + n
assert s.count('function pwcWhy(){') == 1 and s.count('function pwcRest(){') == 1 and s.count("if(!play.on)return'stopped';") == 1, 'anchor pwcWhy stopped'
a = "/* ---- end task PW 8 ---- */\n"
assert s.count(a) == 1, 'anchor end of PW 8'
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
