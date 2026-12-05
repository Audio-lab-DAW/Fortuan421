#!/usr/bin/env python3
"""Task PW 2c: the web engine's AudioContext is suspended while 421Brain plays (the transport keeps its own clock). Re-runnable.
   python3 tools/perf/pw/pw2c.py [repo root] [version]
   index.html: the block after '/* ---- end task PW 4a ---- */' (pw2c_block.js); VERSION + 0.001 unless given."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task PW 2c)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'pw2c_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'PWZ', 'PWZ_DISP'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
for a in ['function tick(){', '\nfunction stop(){if(!play.on)return;', 'function nbMute(m){', 'function voiceOn(t,p,v){', 'function preview(t,p,v){',
          'function pwNeed(){', 'function pwWeb(t,need){', 'const CLK={t:null,p:0};let DISP_T=null;', 'let KDET=null,KLAST=-9;']:
    assert s.count(a) == 1, 'anchor ' + a
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task PW 2c)', '/* ---- v%s (task PW 2c)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = "/* ---- end task PW 4a ---- */\n"
assert s.count(a) == 1, 'anchor end of PW 4a'
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
