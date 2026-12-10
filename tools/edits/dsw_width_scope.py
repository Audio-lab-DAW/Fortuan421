# task DSW (Ilja, 10 Dec 2026): the dot stereoscope behind the Width slider in the device strip looked "super wide" for every sound.
# Cause: each dot's left/right place was the angle of (mid, side) alone, whatever its level, so the many quiet samples near a zero
# crossing landed anywhere, out to the red ends. Now the place is the side level itself (like a goniometer): mono is a thin line in the
# middle, a sound only on one side reaches the 25 % / 75 % marks at its loudest, only out-of-phase sound goes past them.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task DSW' in s: sys.exit('already applied')
def rep(a,b,n=1):
    global s
    c=s.count(a)
    if c!=n: sys.exit('anchor count %d != %d: %s'%(c,n,a[:80]))
    s=s.replace(a,b)
rep("let pk=0;for(let i=0;i<n;i++){const a=Math.abs(L[i]+R[i]);if(a>pk)pk=a}cv._lfpk=Math.max(pk*.7071,(cv._lfpk||0)*.9);const gain=Math.min(8,.92/Math.max(.02,cv._lfpk));",
    "let pk=0,pr=0;for(let i=0;i<n;i++){const a=Math.abs(L[i]+R[i]),q=Math.sqrt(L[i]*L[i]+R[i]*R[i]);if(a>pk)pk=a;if(q>pr)pr=q}cv._lfpk=Math.max(pk*.7071,(cv._lfpk||0)*.9);const gain=Math.min(8,.92/Math.max(.02,cv._lfpk));"
    "/* task DSW: sideways by the side level against the loudest sample (not the angle), so quiet samples stay near the middle */cv._lfpr=Math.max(pr,(cv._lfpr||0)*.9);const sk=(W/4)/.7071/Math.max(.02,cv._lfpr);")
rep("const a=Math.atan2(s,m)/(Math.PI/2),x=W/2+a*(W/2-ds),y=H/2-Math.max(-1,Math.min(1,m0*gain))*(H/2-ds);g.globalAlpha=Math.abs(a)>.5?.6:.95;g.fillRect(x-ds/2,y-ds/2,ds,ds)}",
    "const dx=Math.max(-(W/2-ds),Math.min(W/2-ds,s*sk)),x=W/2+dx,y=H/2-Math.max(-1,Math.min(1,m0*gain))*(H/2-ds);g.globalAlpha=Math.abs(dx)>W/4?.6:.95;g.fillRect(x-ds/2,y-ds/2,ds,ds)}")
rep("function lfWsClear(cv){cv._lfpk=0;","function lfWsClear(cv){cv._lfpk=0;cv._lfpr=0;")
open(p,'w',encoding='utf-8').write(s)
print('ok')
