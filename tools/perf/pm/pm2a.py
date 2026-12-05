#!/usr/bin/env python3
"""Task PM 2a: the Compressor's display keeps its still picture. Re-runnable edit of index.html with asserted anchors.
  python3 tools/perf/pm/pm2a.py [index.html]
ingComp (the Compressor's display, up to 64 times a second while playing) drew its whole background every time: the 6 dB
grid, eight scale numbers, 'IN dBFS', the dashed unity line, the threshold line and the 121-point curve (2 px, antialiased),
all of which change only with the threshold, ratio, knee, the display's size or zoom, or the look. Now that part is drawn
once into a canvas of its own (same pixel size and transform) and copied in one drawImage ('copy', identity transform) when
nothing of it changed; the live part (dots, point, GR bar, history, numbers, title) is drawn on top as before. Pixel for
pixel the same picture (the still part has no Inter text: a canvas outside the page draws JetBrains Mono the same; checked by
tools/ui-tests/taskPM_2a.py). UI.pm2a===false: as before.
Tried first and dropped (no gain): drawing the displays in task PX's read phase (the forced style recalculation that the
display's first font change paid moved to the next canvas font change, the meters'), and a twin canvas in a display:none box
(still forced)."""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
def rep(old, new, tag, mark=None):
    global s
    if (mark or new) in s: print(tag, 'already applied'); return
    assert s.count(old) == 1, (tag, s.count(old)); s = s.replace(old, new); print(tag, 'applied')

BLOCK = r"""/* ===== task PM 2a (lane PM): a display's still picture, drawn once. tools/perf/pm/pm2a.py, docs/backlog-log.md 'task PM 2a' =====
   pm2Q(g,key,w,h,L): a canvas of the shown canvas's pixel size and transform that keeps the still part of a display; .fresh = it has
   to be drawn now (first time, or the key, size, zoom or look changed); null when switched off (UI.pm2a===false).
   pm2Put(g,q): copies it into the shown canvas (identity transform, 'copy': exactly its pixels). */
const PM2A={c:new WeakMap(),draws:0,puts:0};
function pm2Q(g,key,w,h,L){if(UI.pm2a===false)return null;const cv=g.canvas,t=g.getTransform(),k=key+'|'+cv.width+'x'+cv.height+'|'+w+'x'+h+'|'+t.a+','+t.b+','+t.c+','+t.d+','+t.e+','+t.f+'|'+L.gMid+'|'+L.mut+'|'+L.mono+'|'+L.lwGrid;
  let q=PM2A.c.get(cv);if(!q){const c=document.createElement('canvas');q={c,g:null,k:''};PM2A.c.set(cv,q)}
  if(q.k===k){q.fresh=false;return q}if(q.c.width!==cv.width||q.c.height!==cv.height){q.c.width=cv.width;q.c.height=cv.height}
  q.g=q.c.getContext('2d');q.g.setTransform(1,0,0,1,0,0);q.g.clearRect(0,0,q.c.width,q.c.height);q.g.setTransform(t);q.k=k;q.fresh=true;PM2A.draws++;return q}
function pm2Put(g,q){g.save();g.setTransform(1,0,0,1,0,0);g.globalCompositeOperation='copy';g.globalAlpha=1;g.drawImage(q.c,0,0);g.restore();PM2A.puts++}
/* ===== end of task PM 2a ===== */
"""
rep("function ingComp(g,w,h,f,X){", BLOCK + "function ingComp(g,w,h,f,X){", 'block', 'const PM2A=')
rep("""  g.fillStyle='#07070a';g.fillRect(0,0,w,h);
  g.lineWidth=lw;for(const m of[0,1]){g.strokeStyle=m?'rgba(255,255,255,.1)':L.gMid;""",
    """  const pmQ=pm2Q(g,'comp|'+T+'|'+R+'|'+K,w,h,L),pmG=g;/* task PM 2a: the still part below is drawn into pmQ only when it changed */if(pmQ)g=pmQ.g;if(!pmQ||pmQ.fresh){
  g.fillStyle='#07070a';g.fillRect(0,0,w,h);
  g.lineWidth=lw;for(const m of[0,1]){g.strokeStyle=m?'rgba(255,255,255,.1)':L.gMid;""",
    'open')
rep("""g.strokeStyle='#ffd27a';g.lineWidth=2;g.beginPath();for(let i=0;i<=120;i++){const d=-60+i/2,y=my(cv.y[i]);i?g.lineTo(mx(d),y):g.moveTo(mx(d),y)}g.stroke();g.lineWidth=1;
""",
    """g.strokeStyle='#ffd27a';g.lineWidth=2;g.beginPath();for(let i=0;i<=120;i++){const d=-60+i/2,y=my(cv.y[i]);i?g.lineTo(mx(d),y):g.moveTo(mx(d),y)}g.stroke();g.lineWidth=1;
  }if(pmQ){g=pmG;pm2Put(g,pmQ);g.lineWidth=1;g.strokeStyle='#ffd27a';g.fillStyle=L.mut;g.textAlign='left';g.textBaseline='alphabetic';g.setLineDash([])}/* task PM 2a: the state the still part leaves */
""",
    'close')
open(F, 'w', encoding='utf-8').write(s)
