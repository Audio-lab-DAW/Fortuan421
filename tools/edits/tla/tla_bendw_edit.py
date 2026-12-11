import sys
p=sys.argv[1]+'/index.html';s=open(p).read()
def rep(a,b):
    global s
    if b in s:return
    assert s.count(a)==1,(s.count(a),a[:50]);s=s.replace(a,b)
rep("else if(kind==='bend'){const c=clamp(.5+(W.tl.bendc||0)/250,.1,.9),w=x=>x<=c?.5*x/c:.5+.5*(x-c)/(1-c);R=asmFlatten(seg).map(q=>({...q,v:clamp(q.v+T.bend/100*.5*Math.sin(Math.PI*w(u(q))),0,1)}))}",
"else if(kind==='bend'){/* Bend = amount (pad up/down), peak position (pad left/right) and width (slider: how much of the range the bend covers, 100 = all, small = only a little around the peak, Ilja 11 Dec) */const c=clamp(.5+(W.tl.bendc||0)/250,.1,.9),bw=clamp((W.tl.bendw??100)/100,.05,1),lo=c-bw*c,hi=c+bw*(1-c),w=x=>x<=c?.5*(x-lo)/(c-lo):.5+.5*(x-c)/(hi-c);R=asmFlatten(seg).map(q=>{const x=u(q);return{...q,v:x<lo||x>hi?q.v:clamp(q.v+T.bend/100*.5*Math.sin(Math.PI*w(x)),0,1)}})}")
rep('<div class="asmpw"><span>Bend</span>','<div class="asmbd"><div class="asmpw"><span>Bend</span>')
rep("<output>${tl.bend}%</output></div></div>","<output>${tl.bend}%</output></div>${sl('t_bendw','Width',5,100,tl.bendw??100,'%')}</div></div>")
rep("if(p&&ASM.w){asmPadSet(ASM.w,p,0,0);asmStep()}","if(p&&ASM.w){ASM.w.tl.bendw=100;const sw=p.closest('.asmbd').querySelector('[data-ag=t_bendw]');if(sw){sw.value=100;sw.nextElementSibling.textContent='100%'}asmPadSet(ASM.w,p,0,0);asmStep()}")
rep("asmpw{grid-column:1/-1;","asmbd{grid-column:1/-1;display:grid;gap:4px;padding:6px 8px;border:1px solid rgba(255,255,255,.1);border-radius:8px}#asmWin .asmpw{")
open(p,'w').write(s)
