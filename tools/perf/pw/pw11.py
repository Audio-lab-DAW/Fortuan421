#!/usr/bin/env python3
"""Task PW 11: Stop no longer wakes a resting web engine. Re-runnable.
   python3 tools/perf/pw/pw11.py [repo root] [version]
   index.html: the block after '/* ---- end task PW 10 ---- */' (VERSION bumped)."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PW 11)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'pw11_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task PW 11)', '/* ---- v%s (task PW 11)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
for n in ('PWST',):
    assert not re.search(r'(const|let|var|function) %s\b' % n, s), 'name taken: ' + n
assert s.count("{const _s=stop;stop=function(){pwWake('stop');PWZ.wakeAt=-1e9;return _s.apply(this,arguments)}}") == 1 and s.count('function pwWake(why){') == 1 and s.count('const PWI={') == 1 and s.count('PWZ.tm=setInterval(pwcTick,250);') == 1 and s.count('function pwcTick(){') == 1, 'anchor PW 2c stop wrapper / pwWake / PWI'
a = "/* ---- end task PW 10 ---- */\n"
assert s.count(a) == 1, 'anchor end of PW 10'
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
