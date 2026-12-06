#!/usr/bin/env python3
"""Task EQS S3: the analyser's settings (page only). Re-runnable.
   python3 tools/feature-lab/eqs/eqs3.py [repo root] [version]
   index.html: the block eqs3_block.js after '/* ---- end task EQS S2 ---- */' (wraps openMenu for the EQ's empty-graph menu and
   eqDev's HTML for the '...' button; never rewrites them)."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task EQS S3)' in s:
    print('already in'); sys.exit(0)
assert '(task EQS S2)' in s, 'S2 first'
blk = open(os.path.join(H, 'eqs3_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'EQS3'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
for nm in ['function eqDev(t,f,kn)', 'function openMenu(cx,cy,items)', '<div class="seg eqan" title="Spectrum analyser">']:
    assert s.count(nm) == 1, 'anchor ' + nm
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* ---- v0.7xx (task EQS S3)', '/* ---- v%s (task EQS S3)' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = "/* ---- end task EQS S2 ---- */\n"
assert s.count(a) == 1
i = s.index(a) + len(a)
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
