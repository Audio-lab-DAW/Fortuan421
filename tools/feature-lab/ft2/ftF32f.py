#!/usr/bin/env python3
"""Task FT-F32f (lane I2): curved automation in DAWproject export (short straight pieces, hold points, fortuan/curves.json) and import. Re-runnable.
   python3 tools/feature-lab/ft2/ftF32f.py [repo root] [version]
   index.html: marked hook lines in ftF32Build's points and ftF32Import (hold points, PM to FT32B.ext); block after F32e's
   'Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,vca:' line."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task FT-F32f, lane I2)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'ftF32f_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'FTF32F'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
for nm in ['async function ftF32Build(o){', 'const crvF=', 'function ftF32Report(', 'function ftF32ImpReport(', 'const FT32B=', 'const FT32=']:
    assert s.count(nm) == 1, 'anchor ' + nm
# hook 1: the points of a lane go through FT32.pts (curves baked, holds kept)
a = "const pts=P.slice().sort((a,b)=>a.b-b.b).map(q=>{if(q.c)R.curves++;R.points++;return ftF32E('RealPoint',{time:+q.b||0,value:T.v(+q.v||0),interpolation:'linear'})});"
assert s.count(a) == 1, 'anchor points'
s = s.replace(a, "const pts=FT32.pts?FT32.pts(P,T,R,o.keepCurves)/* task FT-F32f */:" + a[len('const pts='):], 1)
# hook 2: import reads 'hold' points as steps
a = "pts.push({b:Math.max(0,cv(num(q,'time',0),u)),v:clamp(M.n(v),0,1)})}"
assert s.count(a) == 1, 'anchor import points'
s = s.replace(a, "pts.push(Object.assign({b:Math.max(0,cv(num(q,'time',0),u)),v:clamp(M.n(v),0,1)},str(q,'interpolation')==='hold'?(R.holdPts=(R.holdPts||0)+1,{c:5}):{}))/* task FT-F32f */}", 1)
# hook 3: the extras hook also gets the parameter map
a = "try{if(FT32B.ext)await FT32B.ext({P,Z,NS,TRM,R})}"
assert s.count(a) == 1, 'anchor ext'
s = s.replace(a, "try{if(FT32B.ext)await FT32B.ext({P,Z,NS,TRM,R,PM/* task FT-F32f */})}", 1)
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.6xx (task FT-F32f', '/* v%s (task FT-F32f' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = "Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,vca:{fold:ftF32eFold,read:ftF32eImport}});"
assert s.count(a) == 1, 'anchor F32e hook line'
i = s.index('\n', s.index(a)) + 1
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
