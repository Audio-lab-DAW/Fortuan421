#!/usr/bin/env python3
"""Task PM 3c: the pans' stereoscope while playing (w9PanTick, every 4th mixer pass). Re-runnable edit of index.html
with asserted anchors. python3 tools/perf/pm/pm3c.py [index.html]
- w9PanTick listed every strip (querySelectorAll) and searched each strip for its pan (querySelector) on every pass; now
  it keeps the list (pm3cList), rebuilt after w9PanSync (renderMixer, mxsApply: PM3C.gen), a changed strip count or a
  removed pan;
- w9PanDraw read p.clientWidth on every draw to see whether the pan changed size: after the mixer's meter writes that
  forced a style and layout pass in the middle of the frame (twice a frame: once here, once at paint). Now a shared
  ResizeObserver marks a pan whose box changed (p._pm3cD) and the geometry is measured again only then.
Same pictures: the drawing code is untouched. UI.pm3c===false goes back to the old per-draw width read."""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
def rep(old, new, tag, mark=None):
    global s
    if (mark or new) in s: print(tag, 'already applied'); return
    assert s.count(old) == 1, (tag, s.count(old)); s = s.replace(old, new); print(tag, 'applied')

# 1. geometry only when the pan's box changed
rep("function w9PanDraw(p,F,col,fa){fa=fa==null?1:fa;const cv=p._w9c;if(!cv)return;let g=p._w9g;if(!g||g.k!==p.dataset.k||g.pw!==p.clientWidth){g=w9PanGeo(p);if(!g)return;g.k=p.dataset.k;g.pw=p.clientWidth;p._w9g=g}",
    "function w9PanDraw(p,F,col,fa){fa=fa==null?1:fa;const cv=p._w9c;if(!cv)return;let g=p._w9g;if(!g||g.k!==p.dataset.k||pm3cResized(p,g)){g=w9PanGeo(p);if(!g)return;g.k=p.dataset.k;g.pw=PM3C.on()?-1:p.clientWidth;p._pm3cD=0;p._w9g=g}/* task PM 3c: no width read per draw */",
    'PM3C w9PanDraw')

# 2. the strip list kept between passes
rep("for(const mx of w.querySelectorAll('.mx[data-id]:not(.master)')){if(ltMxOff(mx,sl,cw))continue;/* task LT H15 A */const p=mx.querySelector('.mxp');if(!p||!p._w9c||!p._w9c.isConnected)continue;\n    const id=mx.dataset.id,N=NODES.get(id);let F=p._w9f;",
    "for(const [mx,p] of pm3cList(w,ms)){if(ltMxOff(mx,sl,cw))continue;/* task LT H15 A; task PM 3c: kept list */if(!p||!p._w9c||!p._w9c.isConnected)continue;\n    const id=mx.dataset.id,N=NODES.get(id);let F=p._w9f;",
    'PM3C w9PanTick')

# 3. the helpers, and w9PanSync bumps the list's generation
ANCH = "{const _dm=drawMixer;drawMixer=function(){const r=_dm.apply(this,arguments);try{const w=document.getElementById('mixWin');if(w&&!w.hidden&&MXV&&!(FRN%4))w9PanTick(w);"
HELP = ("/* task PM 3c: the pans' strip list kept between passes; a pan's geometry measured again only when its box changed (ResizeObserver) */\n"
  "const PM3C={gen:0,L:null,lg:-1,ln:-1,ms:null,ro:null,obs:new Set(),builds:0,geo:0,on:()=>UI.pm3c!==false&&typeof ResizeObserver==='function'};\n"
  "function pm3cList(w,ms){const n=ms.childElementCount;let L=PM3C.L;\n"
  "  if(L&&PM3C.lg===PM3C.gen&&PM3C.ln===n&&PM3C.ms===ms){for(const e of L)if(!e[0].isConnected||(e[1]&&!e[1].isConnected)){L=null;break}}else L=null;\n"
  "  if(!L){L=[];for(const mx of w.querySelectorAll('.mx[data-id]:not(.master)'))L.push([mx,mx.querySelector('.mxp')]);PM3C.L=L;PM3C.lg=PM3C.gen;PM3C.ln=n;PM3C.ms=ms;PM3C.builds++;\n"
  "    for(const q of PM3C.obs)if(!q.isConnected){PM3C.obs.delete(q);q._pm3cO=0;try{PM3C.ro.unobserve(q)}catch(e){}}}\n"
  "  return L}\n"
  "function pm3cResized(p,g){if(!PM3C.on())return g.pw!==p.clientWidth;\n"
  "  if(!PM3C.ro)PM3C.ro=new ResizeObserver(es=>{for(const e of es)e.target._pm3cD=1});\n"
  "  if(!p._pm3cO){p._pm3cO=1;PM3C.obs.add(p);PM3C.ro.observe(p);return true}\n"
  "  if(p._pm3cD){PM3C.geo++;return true}return false}\n"
  "{const _ps=w9PanSync;w9PanSync=function(){PM3C.gen++;return _ps.apply(this,arguments)}}\n")
rep(ANCH, HELP + ANCH, 'PM3C helpers', mark='const PM3C={gen:0')
open(F, 'w', encoding='utf-8').write(s)
