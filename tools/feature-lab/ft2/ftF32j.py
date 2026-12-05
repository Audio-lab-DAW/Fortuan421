#!/usr/bin/env python3
"""Task FT-F32j (lane I2): Clip launcher scenes and clip slots in DAWproject export and import. Re-runnable.
   python3 tools/feature-lab/ft2/ftF32j.py [repo root] [version]
   index.html: two marked hook lines (ftF32Build before the Project element, ftF32Import after the markers);
   block after F32i's 'Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,mods:' line."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task FT-F32j, lane I2)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'ftF32j_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'FTF32J'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.6xx (task FT-F32j', '/* v%s (task FT-F32j' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
# hook 1: ftF32Build, the Scenes element after the Arrangement
a1 = "  const proj=ftF32E('Project',{version:FT32.V},ftF32E('Application',{name:'Fortuan 4:2:1',version:typeof VERSION==='string'?VERSION:'0'}),ftF32E('Transport',{},tempo,sigE),ftF32E('Structure',{},struct),arr);"
assert s.count(a1) == 1, 'anchor ftF32Build proj'
s = s.replace(a1, "  const scn=FT32.scenes?await FT32.scenes({PS,TR,clipE,ID,R,files}):null;/* task FT-F32j */\n" + a1[:-2] + ",scn);", 1)
# hook 2: ftF32Import, after the markers (S is still the new song)
a2 = "    marks.forEach((m,i)=>{const nx=i+1<marks.length?marks[i+1].b:m.b+Math.ceil(Math.max(end-m.b,16)/4)*4;"
assert s.count(a2) == 1, 'anchor ftF32Import markers'
i = s.index('\n', s.index(a2)) + 1
s = s[:i] + "    if(FT32B.scenes)try{await FT32B.scenes({P,Z,NS,TRM,R,clipIn,AU})}catch(e){console.error('Fortuan 4:2:1 DAWproject scenes',e)}/* task FT-F32j */\n" + s[i:]
a = "Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,mods:{read:ftF32iImport,plain:ftF32iPlain}});"
assert s.count(a) == 1, 'anchor F32i hook line'
i = s.index('\n', s.index(a)) + 1
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
