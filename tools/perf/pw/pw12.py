#!/usr/bin/env python3
"""Task PW 12: an audio engine restart no longer keeps the web engine awake. Re-runnable.
   python3 tools/perf/pw/pw12.py [repo root] [version]
   index.html: the block after '/* ---- end task PW 11 ---- */' (VERSION bumped)."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PW 12)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'pw12_block.js'), encoding='utf-8').read().rstrip('\n')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task PW 12)', '/* ---- v%s (task PW 12)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
for n in ('PWRS',):
    assert not re.search(r'(const|let|var|function) %s\b' % n, s), 'name taken: ' + n
assert s.count('function pwWake(why){') == 1 and s.count('const PWI={') == 1 and s.count('function mkFxNode(c,type){') == 1 and s.count('function restartAudio(quiet){') == 1 and s.count('function pwOn(){') == 1, 'anchor pwWake / PWI / mkFxNode / restartAudio / pwOn'
assert 'function pwrsOn' not in s, 'name taken: pwrsOn'
a = "/* ---- end task PW 11 ---- */\n"
assert s.count(a) == 1, 'anchor end of PW 11'
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
