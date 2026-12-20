#!/usr/bin/env python3
"""task CPP: insert tools/edits/cpp/cpp_block.js at the end of the app's main block in index.html (just before the closing brace
   that comes before the #bUndo move), so it shares the app's scope (UI, NBE, peaks, dsBandJob...). Re-runnable."""
import os, sys, re
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
F = sys.argv[1] if len(sys.argv) > 1 else os.path.join(R, 'index.html')
s = open(F, encoding='utf-8').read()
blk = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cpp_block.js'), encoding='utf-8').read()
s = re.sub(r'/\* ===== task CPP \(Ilja.*?/\* ===== end task CPP ===== \*/\n', '', s, flags=re.S)
a = s.index("\n}\n\n{const u=document.querySelector('#bUndo')")
s = s[:a + 1] + blk + s[a + 1:]
# stage 2: mapAnalyze asks cppMapCells for a piece's cells first (its own loop only when that answers null)
A1 = "const L=buf.getChannelData(0),R=buf.getChannelData(buf.numberOfChannels>1?1:0),KL=kFilter(L,sr),KR=buf.numberOfChannels>1?kFilter(R,sr):KL,off=(ci*MAPCH-b0)*60/bpm*sr,n=qN-q0;"
B1 = "const cc=typeof cppMapCells==='function'?await cppMapCells(buf,sr,(ci*MAPCH-b0)*60/bpm*sr,spq,qN-q0,k1,k2):null;if(MAP.d!==D)break;/* task CPP: 421Thalamus measures the cells */const L=buf.getChannelData(0),R=buf.getChannelData(buf.numberOfChannels>1?1:0),KL=cc?L:kFilter(L,sr),KR=cc?L:buf.numberOfChannels>1?kFilter(R,sr):KL,off=(ci*MAPCH-b0)*60/bpm*sr,n=qN-q0;"
A2 = "let l1=0,l2=0;\n        for(let i=Math.max(0,Math.floor(off-spq*2));i<L.length;i++){"
B2 = "let l1=0,l2=0;\n        if(cc){mn.set(cc.mn);mx.set(cc.mx);lo.set(cc.lo);md.set(cc.md);hi.set(cc.hi);ms.set(cc.ms);pk.set(cc.pk);cn.set(cc.cn)}else for(let i=Math.max(0,Math.floor(off-spq*2));i<L.length;i++){"
if B1 not in s:
    assert s.count(A1) == 1 and s.count(A2) == 1, 'mapAnalyze anchors changed'
    s = s.replace(A1, B1).replace(A2, B2)
open(F, 'w', encoding='utf-8').write(s)
print('CPP block inserted at', a + 1)
