#!/usr/bin/env python3
"""Task FT-F32e (lane I2): VCA faders in DAWproject export (folded for other apps, fortuan/vca.json for Fortuan) and import. Re-runnable.
   python3 tools/feature-lab/ft2/ftF32e.py [repo root] [version]
   index.html: two marked hook lines in ftF32Build and ftF32Import, block after F23n's 'if(FT_HOOKS.slicer)FT_HOOKS.slicer.nb=ftF23nInst;' line."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task FT-F32e, lane I2)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'ftF32e_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'FTF32E'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
for nm in ['async function ftF32Build(o){', 'function ftF27bBaked(', 'function ftF27Lin(', 'function ftF32Report(', 'function ftF32ImpReport(', 'const FT32B=']:
    assert s.count(nm) == 1, 'anchor ' + nm
# hook 1: the song to export (o.song) and the extra-file hook (o.ext)
a = "async function ftF32Build(o){o=o||{};const PS=S,"
assert s.count(a) == 1, 'anchor build head'
s = s.replace(a, "async function ftF32Build(o){o=o||{};const PS=o.song||S/* task FT-F32e */,", 1)
a = "  return{xml:head+ftF32Ser(proj),meta:head+ftF32Ser(meta),files,report:R}}"
assert s.count(a) == 1, 'anchor build return'
s = s.replace(a, "  if(o.ext)o.ext({PS,TR,files,R});/* task FT-F32e */\n" + a, 1)
# hook 2: after the import's build (S restored), FT32B.ext reads extra files
i = s.index('async function ftF32Import(file){')
a = "  }finally{S=keep}\n"
j = s.index(a, i)
assert j - i < 40000, 'finally too far'
s = s[:j + len(a)] + "  try{if(FT32B.ext)await FT32B.ext({P,Z,NS,TRM,R})}catch(e){console.error('Fortuan 4:2:1 DAWproject extras',e)}/* task FT-F32e */\n" + s[j + len(a):]
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.6xx (task FT-F32e', '/* v%s (task FT-F32e' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = "if(FT_HOOKS.slicer)FT_HOOKS.slicer.nb=ftF23nInst;"
assert s.count(a) == 1, 'anchor F23n hook line'
i = s.index('\n', s.index(a)) + 1
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
