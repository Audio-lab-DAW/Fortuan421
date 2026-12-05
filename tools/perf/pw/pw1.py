#!/usr/bin/env python3
"""Task PW 1: the web engine rests while 421Brain plays (the scheduler skips tracks nothing on screen reads from it). Re-runnable.
   python3 tools/perf/pw/pw1.py [repo root] [version]
   index.html: one marked hook in schedule()'s track loop; the block after nbToggle's 'window.nbToggle=nbToggle;' line."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PW 1)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'pw1_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'PWR', 'PWLV', 'PW_HOOKS'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
# hook: the scheduler's track loop asks pwWeb (the needed set is taken once per call)
a = "  for(const t of S.tracks){if(play.only&&t!==play.only)continue;const N=NODES.get(t.id);if(!N)continue;"
assert s.count(a) == 1, 'anchor schedule loop'
s = s.replace(a, "  const pwN=typeof pwNeed==='function'?pwNeed():null;/* task PW 1 */\n"
              "  for(const t of S.tracks){if(play.only&&t!==play.only)continue;if(pwN&&!pwWeb(t,pwN))continue;/* task PW 1 */const N=NODES.get(t.id);if(!N)continue;", 1)
# the background freezer (BGF, task E) renders no new clips for the web engine while 421Brain plays them
a = "  if(BGF.busy||!want.length||document.visibilityState!=='visible'||"
assert s.count(a) == 1, 'anchor bgfTick'
s = s.replace(a, "  if(BGF.busy||!want.length||(typeof pwOn==='function'&&pwOn())/* task PW 1 */||document.visibilityState!=='visible'||", 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task PW 1)', '/* ---- v%s (task PW 1)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = "window.nbToggle=nbToggle;\n"
assert s.count(a) == 1, 'anchor nbToggle line'
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
