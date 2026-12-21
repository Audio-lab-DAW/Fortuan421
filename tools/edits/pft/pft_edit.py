#!/usr/bin/env python3
"""Task PFT: applies the direct edits and appends tools/edits/pft/pft_block.js to index.html (idempotent: re-running replaces the block)."""
import os,sys,re
HERE=os.path.dirname(os.path.abspath(__file__)); ROOT=os.path.abspath(os.path.join(HERE,'..','..','..')); IDX=os.path.join(ROOT,'index.html')
s=open(IDX,encoding='utf-8').read(); blk=open(os.path.join(HERE,'pft_block.js'),encoding='utf-8').read().rstrip('\n')+'\n'
def rep(old,new,what):
    global s
    if new in s: return
    if s.count(old)!=1: sys.exit('PFT edit: anchor not found exactly once: '+what+' ('+str(s.count(old))+')')
    s=s.replace(old,new)
# 1 the poll: rebuild interval, the rebuilt mark, the sliced list
rep("if(!P.E||d||now-P.t>1000||now<P.t){P.E=paEnum();P.t=now;P.n++;PAREG.clear();for(const e of P.E)PAREG.set(e.id,e)}\n  const E=P.E;\n  for(const e of E){let raw;",
    "if(!P.E||d||now-P.t>pftRebMs(now)||now<P.t){P.E=paEnum();P.t=now;P.n++;PAREG.clear();for(const e of P.E)PAREG.set(e.id,e);pftRebDone()}\n  const E=P.E,EL=pftScanList(E,now,d);/* task PFT: all of it when something may need the poll, else a rotating eighth */\n  for(const e of EL){let raw;",'pmScan')
# 3 style: the clock's grey line has one writer when the live line owns it
rep("if(tx!==DST1.tx){DST1.tx=tx;DST1.sub.textContent=tx}","if(tx!==DST1.tx){DST1.tx=tx;if(DST1.lf==null||!pftOn('Sty'))DST1.sub.textContent=tx/* task PFT: the T- line (lfT1Line) owns this element; two writers overwrote each other every 16th */}",'dsT1Tick')
rep("const on=mdHgOn()&&mdHgP().g<-.005;e.hidden=!on;","const on=mdHgOn()&&mdHgP().g<-.005;if(e.hidden!==!on||!pftOn('Sty'))e.hidden=!on;",'mdHgExLine')
rep("document.body.classList.toggle('lfhr',on);if(!on){if(el.style.display!=='none')el.style.display='none';return}","document.body.classList.toggle('lfhr',on);if(!on){if(el.style.display!=='none'){el.style.display='none';LFHR.pftCs=''}return}",'lfHrFeed off')
rep("if(el.width!==cw||el.height!==ch){el.width=cw;el.height=ch}el.style.cssText='display:block;top:'+t0+'px;height:'+hh+'px';","if(el.width!==cw||el.height!==ch){el.width=cw;el.height=ch}{const cs='display:block;top:'+t0+'px;height:'+hh+'px';if(LFHR.pftCs!==cs||LFHR.pftEl!==el||!pftOn('Sty')){LFHR.pftCs=cs;LFHR.pftEl=el;el.style.cssText=cs}}/* task PFT: was written again every frame */",'lfHrFeed cssText')
rep("MGLH.clip=C;MGLH.H=H;C.classList.add('mglH');","MGLH.clip=C;MGLH.H=H;if(!C.classList.contains('mglH'))C.classList.add('mglH');/* task PFT: add() writes the class attribute again even when it is there */",'mglHPrep')
# the block, before the end of the main script
a=s.find('/* ===== task PFT (bench B1'); 
if a>=0:
    b=s.index('/* ===== end of task PFT ===== */',a)+len('/* ===== end of task PFT ===== */\n'); s=s[:a]+s[b:]
# the main script is one big block that ends before the last small blocks: the PFT block goes inside it, at its end (consts like VE, PM1 live there)
anchor="\n}\n\n{const u=document.querySelector('#bUndo')"
if s.count(anchor)!=1: sys.exit('PFT edit: end-of-main-block anchor')
s=s.replace(anchor,'\n'+blk.rstrip('\n')+anchor)
open(IDX,'w',encoding='utf-8').write(s); print('PFT edit applied')
