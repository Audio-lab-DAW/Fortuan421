#!/usr/bin/env python3
"""Task LRV (Ilja, 20 Dec 2026, "move busy drawing onto the GPU", item 3: the light engine): the track header room (#hdrin) works out
lights only for the rows in and near the visible part of the header column. Idempotent; run on a fresh index.html.
python3 tools/edits/lrv/lrv_edit.py [index.html]"""
import sys, os
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..', '..', 'index.html')
s = open(P, encoding='utf-8').read()
if 'task LRV' in s:
    print('already applied'); sys.exit(0)
def rep(a, b, n=1):
    global s
    c = s.count(a)
    if c != n: raise SystemExit('anchor found %d times (want %d): %s' % (c, n, a[:90]))
    s = s.replace(a, b)

# 1. the lit window: rows far outside the visible header column are skipped (window = visible part +- one column height, at least 2 x REACH)
A = "rowAt=y=>{let r=-1,d=1e9;for(let i=0;i<RW.length;i++){const q=RW[i];if(y>=q.y&&y<q.y+q.h)return i;const e=Math.min(Math.abs(y-q.y),Math.abs(y-q.y-q.h));if(e<d){d=e;r=i}}return r};"
rep(A, A + """
  /* task LRV (Ilja, 20 Dec 2026): with many tracks the header room relit EVERY row on each pass (82 ms a pass at Heavy in the cloud, the top
     script cost of the 1.761 Mac bench). Only rows in or near the visible part of the column are worked out now; a far row keeps the lights it
     has (dropped when the room's layout changed, so nothing stale can show), and scrolling relights once rows come within reach (lrvScroll). */
  const lrvLay=!!room.flatDirty;let LRF=null;
  if(room.rows&&lrvOn()&&fx.parentElement){const cl=fx.parentElement.getBoundingClientRect(),v0=(cl.top-oy)/k+sy,v1=(cl.bottom-oy)/k+sy,M=Math.max(REACH*2,v1-v0),y0=v0-M,y1=v1+M;
   const far=new Set();let a=-1,b=-1;RW.forEach((q,i)=>{if(q.y+q.h<y0||q.y>y1)far.add(q.el);else{if(a<0)a=i;b=i}});
   room.lrvW={v0,v1,y0,y1,ty:lrvTy(fx)};LRV.n.pass++;LRV.n.rows+=RW.length-far.size;LRV.n.far+=far.size;
   if(far.size){LRF=far;const key=a+':'+b+':'+RW.length;if(key!==room.lrvK){room.lrvK=key;room.flatDirty=true}}else if(room.lrvK){room.lrvK=null;room.flatDirty=true}}else if(room.rows)room.lrvW=null;
  const lrvFar=el=>{if(!LRF)return false;const h=el.closest('.hdr,.lhd');return!!h&&LRF.has(h)};""")

# 2. lamps, things in relief, screens and grain of far rows are not measured
rep("for(const el of els){const pc=el.id==='bLogo'?'':lspPaint(el);", "for(const el of els){if(LRF&&lrvFar(el))continue;/* task LRV */const pc=el.id==='bLogo'?'':lspPaint(el);")
rep("for(const el of fx.querySelectorAll(RCV)){if(el.closest('.lspL')||", "for(const el of fx.querySelectorAll(RCV)){if(LRF&&lrvFar(el))continue;/* task LRV */if(el.closest('.lspL')||")
rep("for(const cv of fx.querySelectorAll('canvas,.mxp[data-k=\"hp\"]')){if(room.cull&&cv.closest(room.cull))continue;", "for(const cv of fx.querySelectorAll('canvas,.mxp[data-k=\"hp\"]')){if(room.cull&&cv.closest(room.cull))continue;if(LRF&&lrvFar(cv))continue;/* task LRV */")
rep("for(const sfE of flats){if(sfE.closest('.lspL'))continue;", "for(const sfE of flats){if(sfE.closest('.lspL'))continue;if(LRF&&LRF.has(sfE))continue;/* task LRV */")

# 3. a far row's light holder is kept as it is, unless the layout changed (then it goes, and comes back when the row is near again)
rep("for(const n of [...lay.children]){if(n._row&&n._row.isConnected&&B.has(n._row)&&!hv.has(n._row))hv.set(n._row,n);else n.remove()}",
    "for(const n of [...lay.children]){if(n._row&&n._row.isConnected&&B.has(n._row)&&!hv.has(n._row))hv.set(n._row,n);else if(LRF&&!lrvLay&&n._row&&n._row.isConnected&&LRF.has(n._row)&&!hv.has(n._row))hv.set(n._row,n);/* task LRV */else n.remove()}")

# 4. helpers + the scroll check, inside the light engine (first LSP_HOOKS assignment)
H = " window.LSP_HOOKS=Object.assign(window.LSP_HOOKS||{},{material(sel,kind){"
rep(H, """ /* task LRV: the header room's lit window (see lspRoom); LRV_HOOKS.stat() for tests; off switch UI.lrv=false (read through window.LRV_ON, set in the main block) */
 const LRV={n:{pass:0,rows:0,far:0,scroll:0}},lrvOn=()=>!(typeof window.LRV_ON==='function'&&!window.LRV_ON()),
  lrvTy=H=>{const m=/translate3d\\([^,]*,\\s*(-?[\\d.]+)px/.exec(H.style.transform||'');return(parseFloat(H.style.top)||0)+(m?+m[1]:0)};
 window.LRV_HOOKS={stat:()=>Object.assign({},LRV.n),scroll(){const r=ROOMS.find(q=>q.rows);if(!r||!r.el||!r.lrvW||r.hot||!r.lrvK)return;const W=r.lrvW,d=lrvTy(r.el)-W.ty;
  if(W.v0-d-REACH<W.y0||W.v1-d+REACH>W.y1){LRV.n.scroll++;lspSoon(r)}}};
""" + H)

# 5. main block: the switch and the scroll hook (the header rows scroll by paSet(hdrin,'transform') in drawArr)
E = "/* ===== end of task MGL ===== */"
rep(E, E + """
/* ===== task LRV (Ilja, 20 Dec 2026): the light engine's header room follows the rows' scroll; see lspRoom in the light engine ===== */
window.LRV_ON=()=>{try{return UI.lrv!==false}catch(e){return true}};
{const _s=paSet;paSet=function(el,prop){const r=_s.apply(this,arguments);if(prop==='transform'&&el&&el.id==='hdrin'&&window.LRV_HOOKS)try{LRV_HOOKS.scroll()}catch(e){}return r}}
/* ===== end of task LRV ===== */""")
open(P, 'w', encoding='utf-8').write(s); print('LRV applied')
