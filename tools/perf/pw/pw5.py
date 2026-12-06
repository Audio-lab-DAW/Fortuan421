#!/usr/bin/env python3
"""Task PW 5: the metronome's click from 421Thalamus (alengine 0.76's {"cmd":"click"}). Re-runnable.
   python3 tools/perf/pw/pw5.py [repo root] [version]
   index.html: the block after '/* ---- end task PW 3b ---- */'; pwcWhy's 'click' asks pwkLive()."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PW 5)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'pw5_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'PWCK'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task PW 5)', '/* ---- v%s (task PW 5)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
for nm in ['function clickSound(c,dest,w,lvl,kind)', 'function pwcWhy()', 'function mapSongEnd()', 'const pat=()=>']:
    assert s.count(nm) == 1, 'anchor ' + nm
old = "if(S.click&&UI.clickPlay!==false)return'click';"
assert s.count(old) == 1, 'anchor pwcWhy click'
s = s.replace(old, "if(S.click&&UI.clickPlay!==false&&!pwkLive())return'click';/* task PW 5 */", 1)
a = "/* ---- end task PW 3b ---- */\n"
assert s.count(a) == 1, 'anchor end of PW 3b'
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
