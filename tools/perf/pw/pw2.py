#!/usr/bin/env python3
"""Task PW 2: tracks 421Brain plays sleep in the web engine (their worklets rest). Re-runnable.
   python3 tools/perf/pw/pw2.py [repo root] [version]
   index.html: one marked line in slpTick (v0.201's) before it plugs tracks in or out; the block after '/* ---- end task PW 1 ---- */'."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PW 2)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'pw2_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'PWS'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
a = "    let n=0;for(const t of S.tracks){const N=NODES.get(t.id);if(!N)continue;const want=act.get(t);if(!want)n++;\n      if(!!N.slp===!want){slzSinks(N,want);continue}"
assert s.count(a) == 1, 'anchor slpTick (v0.201)'
s = s.replace(a, "    try{if(typeof pwSleep==='function')pwSleep(act)}catch(e){}/* task PW 2 */\n" + a, 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task PW 2)', '/* ---- v%s (task PW 2)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = "/* ---- end task PW 1 ---- */\n"
assert s.count(a) == 1, 'anchor end of PW 1'
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
