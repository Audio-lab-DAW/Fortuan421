#!/usr/bin/env python3
"""Task PW 10: Play no longer wakes a resting web engine. Re-runnable.
   python3 tools/perf/pw/pw10.py [repo root] [version]
   index.html: the block after '/* ---- end task PW 9 ---- */' (VERSION bumped)."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PW 10)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'pw10_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task PW 10)', '/* ---- v%s (task PW 10)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
for n in ('PWP', 'pwpGo', 'pwpAct'):
    assert not re.search(r'(const|let|var|function) %s\b' % n, s), 'name taken: ' + n
assert s.count("for(const e of['pointerdown','keydown'])window.addEventListener(e,pwiAct,{capture:true,passive:true});") == 1, 'anchor pwiAct listener'
assert s.count('function pwcWhy(){') == 1 and s.count('c.resume=function(){pwWake(\'resume\');return c.resume()};') == 1 and s.count('function pwOn(){') == 1, 'anchor pwcWhy / resume'
a = "/* ---- end task PW 9 ---- */\n"
assert s.count(a) == 1, 'anchor end of PW 9'
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
