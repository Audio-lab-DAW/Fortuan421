#!/usr/bin/env python3
"""Task CUL (14 Dec 2026, Ilja: "let's add some extra culling", all three levels approved 04:23Z).
Level 1: track header meters of rows scrolled out of view skip their page writes (bar mask, peak mark, colour, RMS veil).
The level is still read for every track (clip detection, LV), so nothing is lost; a row coming into view is written on the next frame.
UI.culX=false = old behaviour. Idempotent: python3 tools/edits/cul/cul_edit.py [index.html]"""
import sys, os
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
def rep(a, b, n=1):
    global s
    if b in s: return
    if a not in s and 'function culOccTick(' in s: return  # a level-1 step already rewritten by level 3
    assert s.count(a) == n, (a[:80], s.count(a)); s = s.replace(a, b)

# 0. the shared "is this row near the screen" check: one IntersectionObserver, no box reads in the frame. A margin of half a screen
#    above and below keeps rows that are about to scroll in live, so they are already right when they appear.
HELP = ("/* task CUL: culling. culVis(el) = el is on screen or within half a screen of it (one shared IntersectionObserver, no layout read).\n"
        "   Unknown elements count as visible until the observer answers. A row that comes into view wakes the idle meter pass once. */\n"
        "const CUL={io:null,v:new WeakMap(),n:0};\n"
        "function culVis(el){if(UI.culX===false||!el)return true;const v=CUL.v.get(el);if(v!==undefined)return v;if(typeof IntersectionObserver!=='function')return true;\n"
        "  if(!CUL.io)CUL.io=new IntersectionObserver(es=>{let on=false;for(const e of es){CUL.v.set(e.target,e.isIntersecting);if(e.isIntersecting)on=true}if(on){try{trackMeters.z=0;inmHeaders.t=0}catch(x){}}},{rootMargin:'50% 0px 50% 0px'});\n"
        "  CUL.v.set(el,true);CUL.io.observe(el);CUL.n++;return true}\n")
A = 'const LV=new Map();\nfunction trackMeters(dt){'
if 'const CUL={io:null' not in s:
    assert s.count(A) == 1; s = s.replace(A, HELP + A)

# 1. trackMeters: read every track, write only rows near the screen
rep("for(const{h,id,bars} of trackMeters.L){const N=NODES.get(id);if(!N||!N.aL)continue;\n    [N.aL,N.aR].forEach((an,ci)=>{",
    "for(const{h,id,bars} of trackMeters.L){const N=NODES.get(id);if(!N||!N.aL)continue;const cv=culVis(h);/* task CUL */\n    [N.aL,N.aR].forEach((an,ci)=>{")
rep("const hs=ltMh(bars[ci],v);/* task LT H15 B3: half-pixel steps */if(bars[ci]&&bars[ci]._h!==hs){bars[ci]._h=hs;pr3Hb(bars[ci],hs)}\n      if(bars[ci])mPk(bars[ci],db);",
    "const hs=ltMh(bars[ci],v);/* task LT H15 B3: half-pixel steps */if(!cv){const b=bars[ci];if(b&&b._u){const n=performance.now();if(db>=b._pv||n-b._pt>mtrHold()){b._pv=db;b._pt=n}}}/* task CUL: off screen = keep the peak hold, no writes */\n      else{if(bars[ci]&&bars[ci]._h!==hs){bars[ci]._h=hs;pr3Hb(bars[ci],hs)}\n      if(bars[ci])mPk(bars[ci],db)}")
# 2. the meters' colour pass (hfdCss) and the RMS veil (inmHeaders): rows near the screen only
rep("if(hfdCss.dyn&&trackMeters.L&&trackMeters.z<3)for(const{id,bars} of trackMeters.L)for(let ci=0;ci<2;ci++){const b=bars[ci];if(!b)continue;",
    "if(hfdCss.dyn&&trackMeters.L&&trackMeters.z<3)for(const{h,id,bars} of trackMeters.L)for(let ci=0;ci<2;ci++){const b=bars[ci];if(!b||!culVis(h))continue;")
rep("for(const{id,bars} of L){const N=NODES.get(id);if(!N||!N.aL)continue;if(bars[0])INM.hdVeil(bars[0],N.aL);",
    "for(const{h,id,bars} of L){const N=NODES.get(id);if(!N||!N.aL)continue;if(culVis(h)){/* task CUL */if(bars[0])INM.hdVeil(bars[0],N.aL);")
rep("if(bars[1])INM.hdVeil(bars[1],N.aR);\n    if(id===selT){const tb=trackMeters.tb;",
    "if(bars[1])INM.hdVeil(bars[1],N.aR)}\n    if(id===selT){const tb=trackMeters.tb;")
# Level 3 (CUL 3): header rows whose meter sits fully under the Mixer window (opaque, open, settled) skip the same writes.
#    culRow(h) = near the screen and not covered. The covered set is measured once 150 ms after anything that could move it settles
#    (scroll, row height, Mixer moved/resized/opened/closed, window size, rows added); any such change empties it at once, so rows
#    that come out from under the Mixer are live on the same frame.
OCC = ("/* task CUL 3: rows whose meter box lies fully under an opaque window (the Mixer) count as hidden. culOccTick() runs once a frame from\n"
       "   trackMeters: a cheap key of everything that can move a row or the window; when it changes the covered set is emptied at once and measured\n"
       "   again 150 ms after it settles (in the frame's read phase). UI.culOcc=false = off. */\n"
       "CUL.oc=new Set();CUL.ok='';CUL.due=0;CUL.done=true;\n"
       "function culKey(){const m=document.getElementById('mixWin');return(m&&m.isConnected?m.className+'|'+m.style.cssText+'|'+m.hidden:'-')+'|'+V.y+'|'+V.th+'|'+innerWidth+'x'+innerHeight+'|'+ZOOM+'|'+hdrin.childElementCount+'|'+(UI.tracksRight?1:0)}\n"
       "function culOccTick(){if(UI.culX===false||UI.culOcc===false){if(CUL.oc.size)CUL.oc.clear();return}const k=culKey(),now=performance.now();\n"
       "  if(k!==CUL.ok){CUL.ok=k;CUL.due=now+150;CUL.done=false;if(CUL.oc.size){CUL.oc.clear();trackMeters.z=0;inmHeaders.t=0}return}\n"
       "  if(!CUL.done&&now>=CUL.due){CUL.done=true;const k0=k;(window.pcuFirst||requestAnimationFrame)(()=>{try{culOccCheck(k0)}catch(e){}})}}\n"
       "function culOccCheck(k0){if(culKey()!==k0)return;const m=document.getElementById('mixWin'),L=trackMeters.L;if(!m||!m.isConnected||!L)return;const cs=getComputedStyle(m);\n"
       "  if(cs.display==='none'||cs.visibility!=='visible'||cs.opacity!=='1'||!/^rgb\\(/.test(cs.backgroundColor))return;/* opaque and settled only */\n"
       "  const r=m.getBoundingClientRect(),i=14;/* inset: the rounded corners and the border */if(r.width<40||r.height<40)return;const S2=new Set();\n"
       "  for(const{h} of L){if(!culVis(h))continue;const v=h._culV&&h._culV.isConnected?h._culV:(h._culV=h.querySelector('.vm'));if(!v)continue;const b=v.getBoundingClientRect();\n"
       "    if(b.width>0&&b.left>=r.left+i&&b.right<=r.right-i&&b.top>=r.top+i&&b.bottom<=r.bottom-i)S2.add(h)}\n"
       "  if(culKey()===k0)CUL.oc=S2}\n"
       "function culRow(h){return culVis(h)&&!CUL.oc.has(h)}\n")
A2 = 'const LV=new Map();\nfunction trackMeters(dt){'
if 'function culOccTick(' not in s:
    assert s.count(A2) == 1; s = s.replace(A2, OCC + A2)
rep("const N=NODES.get(id);if(!N||!N.aL)continue;const cv=culVis(h);/* task CUL */", "const N=NODES.get(id);if(!N||!N.aL)continue;const cv=culRow(h);/* task CUL */")
rep("const fe=hdrin.firstElementChild;if(!trackMeters.L||", "try{culOccTick()}catch(e){}/* task CUL 3 */const fe=hdrin.firstElementChild;if(!trackMeters.L||")
rep("const b=bars[ci];if(!b||!culVis(h))continue;", "const b=bars[ci];if(!b||!culRow(h))continue;")
rep("if(culVis(h)){/* task CUL */if(bars[0])INM.hdVeil(bars[0],N.aL);", "if(culRow(h)){/* task CUL */if(bars[0])INM.hdVeil(bars[0],N.aL);")
# CUL 4: automation playback skips the song-edit work in changed(); knobs of rows out of view skip repaints (block after task MGL)
BLOCK = open(os.path.join(os.path.dirname(__file__), 'cul_block.js'), encoding='utf-8').read().strip()
A4 = '/* ===== end of task MGL ===== */\n'
if '/* ===== task CUL 4 ' not in s:
    assert s.count(A4) == 1; s = s.replace(A4, A4 + BLOCK + '\n')
else:
    i = s.index('/* ===== task CUL 4 '); j = s.index('/* ===== end of task CUL 4 ===== */', i) + len('/* ===== end of task CUL 4 ===== */')
    s = s[:i] + BLOCK + s[j:]
# the row-in-view callback also repaints that row's knobs; the meter frame runs the after-Stop Map check
rep("if(e.isIntersecting)on=true}if(on){try{trackMeters.z=0;inmHeaders.t=0}catch(x){}}}",
    "if(e.isIntersecting){on=true;try{if(typeof culKnobRow==='function'&&UI.culPa!==false)culKnobRow(e.target)}catch(x){}}}if(on){try{trackMeters.z=0;inmHeaders.t=0}catch(x){}}}")
rep("try{culOccTick()}catch(e){}/* task CUL 3 */", "try{culOccTick();if(typeof culPaTail==='function')culPaTail()}catch(e){}/* task CUL 3, 4 */")
# CUL 5: Live mode meter rate (2B) and no frames at rest (3B), block after CUL 4
B5 = open(os.path.join(os.path.dirname(__file__), 'cul5_block.js'), encoding='utf-8').read().strip()
A5 = '/* ===== end of task CUL 4 ===== */\n'
if '/* ===== task CUL 5 ' not in s:
    assert s.count(A5) == 1; s = s.replace(A5, A5 + B5 + '\n')
else:
    i = s.index('/* ===== task CUL 5 '); j = s.index('/* ===== end of task CUL 5 ===== */', i) + len('/* ===== end of task CUL 5 ===== */')
    s = s[:i] + B5 + s[j:]
rep("const N=NODES.get(id);if(!N||!N.aL)continue;const cv=culRow(h);/* task CUL */",
    "const N=NODES.get(id);if(!N||!N.aL)continue;const cv=culRow(h)&&(typeof culRate!=='function'||culRate(h,id));/* task CUL, CUL 5 */")
rep("try{culOccTick();if(typeof culPaTail==='function')culPaTail()}catch(e){}/* task CUL 3, 4 */",
    "try{culOccTick();if(typeof culPaTail==='function')culPaTail();CUL.lv=UI.culLv!==false&&UI.culX!==false&&document.body.classList.contains('lvmL')}catch(e){}/* task CUL 3, 4, 5 */")
# CUL 6 (Ilja's pick 1A): at the smallest track heights (V.th < 20 px) header meters drop the peak mark and the RMS veil (a plain bar);
#   the selected track keeps them. Plus culling: the stereoscope engine skips the rect read of header screens in rows out of view.
rep("try{culOccTick();if(typeof culPaTail==='function')culPaTail();CUL.lv=",
    "try{culOccTick();if(typeof culPaTail==='function')culPaTail();CUL.sm=UI.culLod!==false&&UI.culX!==false&&V.th<20;/* task CUL 6 */CUL.lv=")
rep("      if(bars[ci])mPk(bars[ci],db)}",
    "      if(bars[ci]){if(CUL.sm&&id!==selT)culPkOff(bars[ci],db);else mPk(bars[ci],db)}}/* task CUL 6: small rows, plain bar */")
rep("if(culRow(h)){/* task CUL */if(bars[0])INM.hdVeil(bars[0],N.aL);if(bars[1])INM.hdVeil(bars[1],N.aR)}",
    "if(culRow(h)&&!(CUL.sm&&id!==selT)){/* task CUL */if(bars[0]){bars[0]._culVz=0;INM.hdVeil(bars[0],N.aL)}if(bars[1]){bars[1]._culVz=0;INM.hdVeil(bars[1],N.aR)}}\n    else if(CUL.sm)for(const b of bars)if(b&&b._culVz!==1){b._culVz=1;INM.veil(b,0)}/* task CUL 6: no veil on small rows */")
HELP6 = ("/* task CUL 6: a small row's meter is a plain bar: its peak mark is cleared once and the peak hold keeps counting, so the mark is right\n"
         "   again as soon as the rows grow. UI.culLod=false = off. */\n"
         "CUL.sm=false;\nfunction culPkOff(b,db){const u=b._u;if(!u)return;const n=performance.now();if(db>=b._pv||n-b._pt>mtrHold()){b._pv=db;b._pt=n}if(u._b!==''){u._b='';pr3HPk(u,'',b)}}\n")
A6 = 'function culRow(h){return culVis(h)&&!CUL.oc.has(h)}\n'
if 'function culPkOff(' not in s:
    assert s.count(A6) == 1; s = s.replace(A6, A6 + HELP6)
rep("for(const p of H.querySelectorAll('.hdr .zw>.lfpw:not(.lfpf)')){const id=p.dataset.id;if(!id)continue;const r=p.getBoundingClientRect();",
    "for(const p of H.querySelectorAll('.hdr .zw>.lfpw:not(.lfpf)')){const id=p.dataset.id;if(!id)continue;{const hw=p._culH||(p._culH=p.closest('.hdr'));if(hw&&UI.culX!==false&&CUL.v.get(hw)===false)continue}/* task CUL 6: row out of view, no box read */const r=p.getBoundingClientRect();")
open(P, 'w', encoding='utf-8').write(s)
print('task CUL edits applied')
