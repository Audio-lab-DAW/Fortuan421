#!/usr/bin/env python3
"""Task FT-F32g (lane I2): send automation and instrument knob automation in DAWproject export and import. Re-runnable.
   python3 tools/feature-lab/ft2/ftF32g.py [repo root] [version]
   index.html: marked hook lines in ftF32Build's chan (FT32.sends, FT32.sendId) and ftF32Import (send Volume -> PM); block after F32f's
   'Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,curves:' line."""
import sys, os, re
R = sys.argv[1] if len(sys.argv) > 1 else '.'
VER = sys.argv[2] if len(sys.argv) > 2 else None
H = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(R, 'index.html')
s = open(f, encoding='utf-8').read()
if '(task FT-F32g, lane I2)' in s:
    print('already in'); sys.exit(0)
blk = open(os.path.join(H, 'ftF32g_block.js'), encoding='utf-8').read().rstrip('\n')
for nm in sorted(set(re.findall(r'^(?:async )?function (\w+)', blk, re.M)) | {'FTF32G'}):
    assert not re.search(r'(function|const|let|var) ' + nm + r'\b', s), nm + ' already defined'
def rep(a, b, what):
    global s
    assert s.count(a) == 1, 'anchor ' + what
    s = s.replace(a, b, 1)
# hook 1: which sends are written (also automated-only ones)
rep("if(t.kind!=='return')for(const[r,lv]of Object.entries(t.sends||{})){if(!(lv>0)||!CH.has(r))continue;",
    "if(t.kind!=='return')for(const[r,lv]of(FT32.sends?FT32.sends(t,PS)/* task FT-F32g */:Object.entries(t.sends||{}))){if(!(lv>0||FT32.sends&&lv===0)||!CH.has(r))continue;", 'sends loop')
# hook 2: the send's Volume id is the target of its lane
rep("ftF32E('Volume',{id:ID(),name:'Send',unit:'linear',value:lv,min:0,max:2})",
    "ftF32E('Volume',{id:FT32.sendId?FT32.sendId(pid,t,r,ID(),PS,R)/* task FT-F32g */:ID(),name:'Send',unit:'linear',value:lv,min:0,max:2})", 'send volume')
# hook 3: import keeps the send's Volume id and maps it once the return is known
rep("sendQ.push({t,dest:str(sd,'destination'),pre:str(sd,'type')==='pre',lv:v?clamp(lin(v,num(v,'value',0)),0,2):0})",
    "sendQ.push({t,dest:str(sd,'destination'),pre:str(sd,'type')==='pre',lv:v?clamp(lin(v,num(v,'value',0)),0,2):0,pm:v&&idOf(v)?{id:idOf(v),n:x=>SPEC_SEND.n(clamp(lin(v,x),0,2))}:null/* task FT-F32g */})", 'sendQ push')
rep("for(const q of sendQ){const r=CHM.get(q.dest);if(!r||r==='master'||r.kind!=='return'||!(q.lv>0))continue;",
    "for(const q of sendQ){const r=CHM.get(q.dest);if(q.pm&&r&&r!=='master'&&r.kind==='return')PM.set(q.pm.id,{aid:'t:'+q.t.id+':sd-'+r.id,n:q.pm.n})/* task FT-F32g */;if(!r||r==='master'||r.kind!=='return'||!(q.lv>0))continue;", 'sendQ loop')
m = re.search(r"const VERSION='(\d\.\d{3})'", s); cur = m.group(1)
if not VER: VER = '0.%03d' % (int(cur[2:]) + 1)
blk = blk.replace('/* v0.6xx (task FT-F32g', '/* v%s (task FT-F32g' % VER, 1)
s = s.replace("const VERSION='%s'" % cur, "const VERSION='%s'" % VER, 1)
a = "Object.assign(FT_HOOKS.dawproject,{report:ftF32Report,importReport:ftF32ImpReport,curves:{points:ftF32fPts,bake:ftF32fBake,read:ftF32fImport}});"
assert s.count(a) == 1, 'anchor F32f hook line'
i = s.index('\n', s.index(a)) + 1
s = s[:i] + blk + '\n' + s[i:]
open(f, 'w', encoding='utf-8').write(s)
print('ok', cur, '->', VER)
