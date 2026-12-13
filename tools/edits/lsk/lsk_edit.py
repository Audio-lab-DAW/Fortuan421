#!/usr/bin/env python3
"""task LSK (Ilja, 13 Dec 2026): right-click on the loop band turns the loop off (no menu); the Skip part feature is switched off
behind UI.skipX (default off; set UI.skipX=true to bring it back). Saved songs with S.skipR still load and never skip. Idempotent."""
import sys,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
def rep(old,new):
    global s
    assert s.count(old)==1,(s.count(old),old[:90]);s=s.replace(old,new)
if '/*LSK*/' not in s:
    rep("function lgfSkipX(){const R=S.skipR;if(!R||","function lgfSkipX(){/*LSK*/if(UI.skipX!==true)return null;const R=S.skipR;if(!R||")
    rep("try{const R=S.skipR;if(R&&play.on&&!play.counting&&R.b>R.a){","try{const R=UI.skipX===true&&S.skipR;if(R&&play.on&&!play.counting&&R.b>R.a){")
    rep("try{const R=S.skipR;LGF.skipArm=!!(R&&pos<R.a-.05)}","try{const R=UI.skipX===true&&S.skipR;LGF.skipArm=!!(R&&pos<R.a-.05)}")
    # loop band right-click: toggle the loop, no menu
    i=s.index("const P=loopX();if(!(P&&S.loopRange&&x>=P.x1-8&&x<=P.x2+8))return;e.preventDefault();e.stopImmediatePropagation();\n  openMenu(")
    j=s.index("arr.addEventListener('contextmenu',lgfRulerCtx,true);",i)
    s=s[:i]+"const P=loopX();if(!(P&&S.loopRange&&x>=P.x1-8&&x<=P.x2+8))return;e.preventDefault();e.stopImmediatePropagation();\n  {const b=$('#bLoop');if(b)b.click();toast(S.loop?'Loop on.':'Loop off.')}}\n"+s[j:]
    # range menu: skip entry only when the flag is on
    rep(",\n    {label:'Skip this range when playing',act:()=>{pushUndo();S.skipR={a:R.b0,b:R.b1};changed(false);dirty=true}}])}",
        ",\n    ...(UI.skipX===true?[{label:'Skip this range when playing',act:()=>{pushUndo();S.skipR={a:R.b0,b:R.b1};changed(false);dirty=true}}]:[])])}")
    s=s.replace("const VERSION='1.296'","const VERSION='1.297'")
open(p,'w',encoding='utf-8').write(s)
