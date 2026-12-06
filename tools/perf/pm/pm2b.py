#!/usr/bin/env python3
"""Task PM 2b: the Pro EQ's display keeps its still picture. Re-runnable edit of index.html with asserted anchors.
  python3 tools/perf/pm/pm2b.py [index.html]   (needs task PM 2a's pm2Q/pm2Put)
vizEQ2 (the Pro EQ's display, every frame while playing) drew its whole background each time: the vertical gradient, twelve
frequency lines with seven labels and seven gain lines with seven labels. That part changes only with the display's size,
zoom or the look; now it is drawn once into pm2Q's canvas and copied in; the spectrum, curves, dots and read-outs are drawn
on top as before. The still pictures' canvases now live in a hidden box in the page (pm2Host): outside the
page a canvas drew the Inter labels in another face. UI.pm2a===false: as before. Checked pixel for pixel by tools/ui-tests/taskPM_2b.py."""
import sys
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(F, encoding='utf-8').read()
assert 'function pm2Q(' in s, 'task PM 2a missing'
def rep(old, new, tag, mark=None):
    global s
    if (mark or new) in s: print(tag, 'already applied'); return
    assert s.count(old) == 1, (tag, s.count(old)); s = s.replace(old, new); print(tag, 'applied')
rep("let q=PM2A.c.get(cv);if(!q){const c=document.createElement('canvas');q={c,g:null,k:''};PM2A.c.set(cv,q)}",
    "let q=PM2A.c.get(cv);if(!q){const c=document.createElement('canvas');pm2Host(c,cv);q={c,g:null,k:''};PM2A.c.set(cv,q)}",
    'host', 'pm2Host(c,cv)')
rep("if(q.k===k){q.fresh=false;return q}if(q.c.width", "if(!q.c.isConnected){pm2Host(q.c,cv);q.k=''}/* task PM 2b */if(q.k===k){q.fresh=false;return q}if(q.c.width", 'rehost', 'pm2Host(q.c,cv)')
rep("function pm2Put(g,q){", """/* task PM 2b: a canvas outside the page resolves fonts its own way (Inter labels came out in another face), so the still pictures'
   canvases live in one hidden box in the page (#pm2Host, no layout, no paint); one whose display left the page is taken out again. */
function pm2Host(c,cv){let H=document.getElementById('pm2Host');if(!H){H=document.createElement('div');H.id='pm2Host';H.setAttribute('aria-hidden','true');H.style.cssText='position:fixed;left:-99999px;top:0;width:0;height:0;overflow:hidden;visibility:hidden;pointer-events:none;contain:strict';document.body.appendChild(H)}
  for(const k of[...H.children])if(!k.pmOwn||!k.pmOwn.isConnected){k.pmOwn=null;k.remove();k.width=k.height=0}c.pmOwn=cv;H.appendChild(c)}
function pm2Put(g,q){""", 'hostfn', 'function pm2Host(')
rep("""INSE.bw=[];INSE.cal=[];INSE.corner=[];/* IN-E */
  const bg=g.createLinearGradient(0,0,0,h);bg.addColorStop(0,'#0b0d14');bg.addColorStop(1,'#06070a');g.fillStyle=bg;g.fillRect(0,0,w,h);
  const L=lkT(),dd=INS.dpr(g);g.font='9px Inter,system-ui,sans-serif';for(const fr of""",
"""INSE.bw=[];INSE.cal=[];INSE.corner=[];/* IN-E */
  const pmL=lkT(),pmI=INS.look(),pmQ=pm2Q(g,'eq|'+pmL.gMaj+'|'+pmL.gMin+'|'+INSE.gain+'|'+pmI.ink,w,h,pmI),pmG=g;/* task PM 2b: the still part below is drawn into pmQ only when it changed */if(pmQ)g=pmQ.g;
  if(!pmQ||pmQ.fresh){const bg=g.createLinearGradient(0,0,0,h);bg.addColorStop(0,'#0b0d14');bg.addColorStop(1,'#06070a');g.fillStyle=bg;g.fillRect(0,0,w,h)}
  const L=lkT(),dd=INS.dpr(g);if(!pmQ||pmQ.fresh){g.font='9px Inter,system-ui,sans-serif';for(const fr of""", 'open', 'task PM 2b: the still part')
rep("""g.fillText(INS.num(db,0,true),3,y-2)}/* IN-E: the gain scale on the left, in its colour */
""", """g.fillText(INS.num(db,0,true),3,y-2)}/* IN-E: the gain scale on the left, in its colour */
  }if(pmQ){g=pmG;pm2Put(g,pmQ);g.font='9px Inter,system-ui,sans-serif';g.fillStyle=INSE.gain}/* task PM 2b: the state the still part leaves */
""", 'close', 'task PM 2b: the state')
open(F, 'w', encoding='utf-8').write(s)
