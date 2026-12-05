#!/usr/bin/env python3
"""Task FT-F32i (lane I2): track modulators in DAWproject export and import. Re-runnable.
   python3 tools/feature-lab/ft2/ftF32i.py [repo root] [version]
   index.html: no hook lines; block after F32h's
   'Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,macros:' line."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task FT-F32i, lane I2)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'ftF32i_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'FTF32I'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.6xx (task FT-F32i', '/* v%s (task FT-F32i' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = "Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,macros:{fold:ftF32hFold,read:ftF32hImport}});"
assert s.count(a) == 1, 'anchor F32h hook line'
i = s.index('\n', s.index(a)) + 1
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
