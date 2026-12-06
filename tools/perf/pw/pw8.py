#!/usr/bin/env python3
"""Task PW 8: a looped playback no longer wakes the web engine at every loop pass. Re-runnable.
   python3 tools/perf/pw/pw8.py [repo root] [version]
   index.html: pwcWhy's 'count' check (task PW 2c's block) and the block after '/* ---- end task PW 7 ---- */'."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PW 8)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'pw8_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task PW 8)', '/* ---- v%s (task PW 8)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
old = "if(play.counting||ctx.currentTime<play.t0+.6)return'count';"
new = "if(play.counting||(play.pass===PWZ.p1&&ctx.currentTime<play.t0+.6))return'count';/* task PW 8: only in the pass Play started */"
assert s.count(old) == 1, 'anchor count check'
assert s.count('function pwcWhy(){') == 1 and s.index(old) > s.index('function pwcWhy(){'), 'anchor pwcWhy'
s = s.replace(old, new, 1)
assert 'PWZ.p1' not in s.replace(new, ''), 'PWZ.p1 used elsewhere'
a = "/* ---- end task PW 7 ---- */\n"
assert s.count(a) == 1, 'anchor end of PW 7'
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
