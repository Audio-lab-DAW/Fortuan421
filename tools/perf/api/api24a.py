#!/usr/bin/env python3
"""Task API row 24a (7 Dec 2026, speed row 24 'no garbage in the frame'): the Map strip's change key (lane A's mapKey, asked up to 30
times a second by drawMap) built one long string over every clip of the song each time, the biggest single source of garbage while
playing (heap sampling: ~67 KB a frame). Now (marked block after lane O's H28 block, lane A's code unchanged) the same inputs go into
two 32-bit hashes (numbers by their exact bits, strings by their characters) and the key is one short string. Re-runnable:
python3 tools/perf/api/api24a.py [repo root]"""
import sys, os
R = sys.argv[1] if len(sys.argv) > 1 else '.'
f = os.path.join(R, 'index.html'); s = open(f, encoding='utf-8').read()
if 'task API 24a' in s: print('already in'); sys.exit(0)
a = "/* ===== end task API 26b ===== */\n"
assert s.count(a) == 1, 'anchor (api26b first)'
old = "function mapKey(){let k=map.width+'x'+map.height+'|'+S.tracks.length+'|'+mapLen()+'|'+NVr()+'|'+!!UI.lite;for(const t of S.tracks){k+=t.color;for(const c of t.clips)k+=','+c.start+':'+c.len+':'+(c.mute?1:0)+':'+(c.notes?c.notes.length:c.buf)+(c.warp?warpSig(c):'')}for(const sc of S.sections||[])k+=sc.start+sc.len+sc.color;return k}"
assert s.count(old) == 1, 'mapKey changed: check the inputs below still match'
s = s.replace(a, a + """/* ===== task API 24a (7 Dec 2026, speed row 24 'no garbage in the frame', tools/perf/api/api24a.py): lane A's Map key (mapKey, up to 30
   times a second) built one long string over every clip; now the same inputs go into two 32-bit hashes and the key is a short string. ===== */
const API24={h:new Int32Array(2),f:new Float64Array(1),i:null,n:0};API24.i=new Int32Array(API24.f.buffer);
function apiHm(v){const H=API24.h;H[0]=Math.imul(H[0]^v,0x01000193);H[1]=Math.imul(H[1]^v,0x9E3779B1)+0x7F4A7C15}
function apiHn(x){if(typeof x!=='number'){apiHs(x);return}API24.f[0]=x;apiHm(API24.i[0]);apiHm(API24.i[1])}
function apiHs(x){if(x==null){apiHm(x===null?-11:-12);return}if(typeof x==='number'){apiHn(x);return}const s=typeof x==='string'?x:String(x);apiHm(-13-s.length);for(let i=0;i<s.length;i++)apiHm(s.charCodeAt(i))}
mapKey=function(){const H=API24.h;H[0]=0x811c9dc5;H[1]=0x2545F491;API24.n++;apiHn(map.width);apiHn(map.height);apiHn(S.tracks.length);apiHn(mapLen());apiHn(NVr());apiHm(UI.lite?1:2);
  const T=S.tracks;for(let ti=0;ti<T.length;ti++){const t=T[ti],C=t.clips;apiHm(-1);apiHs(t.color);for(let ci=0;ci<C.length;ci++){const c=C[ci];apiHm(-2);apiHn(c.start);apiHn(c.len);apiHm(c.mute?1:0);if(c.notes)apiHn(c.notes.length);else apiHs(c.buf);if(c.warp)apiHs(warpSig(c))}}
  const Z=S.sections||[];for(let k=0;k<Z.length;k++){const sc=Z[k];apiHm(-3);apiHn(sc.start);apiHn(sc.len);apiHs(sc.color)}return H[0]+'|'+H[1]};
/* ===== end task API 24a ===== */
""", 1)
open(f, 'w', encoding='utf-8').write(s); print('ok')
