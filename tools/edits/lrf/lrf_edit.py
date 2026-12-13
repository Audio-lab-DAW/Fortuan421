#!/usr/bin/env python3
"""task LRF (Ilja, 13 Dec 2026): quieter loop read-out (no line, no arrows, no ticks, fainter text), darker time row, and the
Apple (Logic) system font on both ruler rows at one size. Idempotent: run on a fresh index.html."""
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
def rep(old,new):
    global s
    n=s.count(old);assert n==1,(n,old[:90]);s=s.replace(old,new)
if '/*LRF*/' not in s:
    # 1) loop read-out: while a loop is drawn (C.top) no line, arrows, ticks; text fainter
    rep("g.strokeStyle=LFG;g.fillStyle=LFG;g.lineWidth=hp;g.beginPath();\n  for(const x of[xa,xb])",
        "g.strokeStyle=LFG;g.fillStyle=LFG;g.lineWidth=hp;g.beginPath();\n  /*LRF*/if(!C.top){for(const x of[xa,xb])")
    rep("g.moveTo(ya,y);g.lineTo(yb,y);g.stroke();\n  /* arrowheads, where the end is in view */\n  const ah=(x,dir)=>{g.beginPath();g.moveTo(x,y);g.lineTo(x+dir*3.5,y-1.7);g.lineTo(x+dir*3.5,y+1.7);g.closePath();g.fill()};if(xb-xa>14){if(xa>=X0)ah(px(xa),1);if(xb<=w)ah(px(xb),-1)}",
        "g.moveTo(ya,y);g.lineTo(yb,y);g.stroke();\n  /* arrowheads, where the end is in view */\n  const ah=(x,dir)=>{g.beginPath();g.moveTo(x,y);g.lineTo(x+dir*3.5,y-1.7);g.lineTo(x+dir*3.5,y+1.7);g.closePath();g.fill()};if(xb-xa>14){if(xa>=X0)ah(px(xa),1);if(xb<=w)ah(px(xb),-1)}}/* task LRF: the loop read-out is the text alone */")
    rep("if(V.ppb>=6&&C.b-C.a<=512){g.globalAlpha=.45;","if(!C.top&&V.ppb>=6&&C.b-C.a<=512){g.globalAlpha=.45;")
    rep("const LFG='rgba(170,177,192,.3)',LFN='rgba(190,196,208,.72)',LFU='rgba(150,157,172,.58)';",
        "const LFG='rgba(170,177,192,.3)',LFN='rgba(190,196,208,.72)',LFU='rgba(150,157,172,.58)';")
    rep("g.fillStyle='rgba(8,10,14,.42)';g.beginPath();if(g.roundRect)g.roundRect(lx-3,ly-5.5,tw+6,11,3)",
        "if(C.top)g.globalAlpha=.55;/* task LRF: fainter loop text */g.fillStyle='rgba(8,10,14,.42)';g.beginPath();if(g.roundRect)g.roundRect(lx-3,ly-5.5,tw+6,11,3)")
    rep("lx+=s[3]}\n  g.restore()}\n{const _dmd=drawArr","lx+=s[3]}\n  g.globalAlpha=1;g.restore()}\n{const _dmd=drawArr")
    # 2) ruler: Apple system font, one size, both rows; the time row a little dimmer
    rep("function dsA1Ruler(g,w,b0,b1){","/*LRF*/const LRF_FONT='10px system-ui,-apple-system,BlinkMacSystemFont,\"SF Pro Text\",\"SF Pro\",\"Segoe UI Variable Text\",\"Segoe UI\",Inter,sans-serif';/* the font Logic uses on the Mac; set once per ruler draw */\nfunction dsA1Ruler(g,w,b0,b1){")
    rep("g.font='10px Inter,system-ui,sans-serif';g.textBaseline='alphabetic';\n  const flat=sigFlat();","g.font=LRF_FONT;g.textBaseline='alphabetic';\n  const flat=sigFlat();")
    rep("g.globalAlpha=.55;g.font='9px Inter,system-ui,sans-serif';const a=Math.max(0,Math.floor(b0));","g.globalAlpha=.55;const a=Math.max(0,Math.floor(b0));")
    rep("g.fillStyle=ink;g.font='9px ui-monospace,Menlo,Consolas,monospace';\n    for(let m=","g.fillStyle=ink;/* task LRF: same font and size as the bar numbers (set above) */\n    for(let m=")
    rep("g.fillStyle=txt;g.globalAlpha=.6;g.fillText(str,x+3,by-3)","g.fillStyle=txt;g.globalAlpha=.42;g.fillText(str,x+3,by-3)")
open(p,'w',encoding='utf-8').write(s)
