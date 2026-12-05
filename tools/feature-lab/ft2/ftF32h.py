#!/usr/bin/env python3
"""Task FT-F32h (lane I2): track macro panels and macro automation in DAWproject export and import. Re-runnable.
   python3 tools/feature-lab/ft2/ftF32h.py [repo root] [version]
   index.html: marked hook lines in ftF32Build (pid passed to o.ext) and FT-F32e's fold (folds o.song too); block after F32g's
   'Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,lanes:' line."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task FT-F32h, lane I2)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'ftF32h_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'FTF32H'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
def rep(a, b, what):
    global s
    assert s.count(a) == 1, 'anchor ' + what
    s = s.replace(a, b, 1)
# hook 1: the extras hook gets the parameter map
rep("if(o.ext)o.ext({PS,TR,files,R});/* task FT-F32e */", "if(o.ext)o.ext({PS,TR,files,R,pid/* task FT-F32h */});/* task FT-F32e */", 'ext call')
# hook 2: the VCA fold also folds a song another step already folded (macro lanes)
rep("  if(!o.song){try{F=ftF32eFold(S)}catch(e){console.error('Fortuan 4:2:1 DAWproject VCA fold',e);F=null}}",
    "  {try{F=ftF32eFold(o.song||S)/* task FT-F32h */}catch(e){console.error('Fortuan 4:2:1 DAWproject VCA fold',e);F=null}}", 'vca fold')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.6xx (task FT-F32h', '/* v%s (task FT-F32h' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = "Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,lanes:{sends:ftF32gSends,list:ftF32gLanes,read:ftF32gImport}});"
assert s.count(a) == 1, 'anchor F32g hook line'
i = s.index('\n', s.index(a)) + 1
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
