# task MSQ 2 (Ilja, 11 Dec 2026, 16:49): the square is only the SMALLEST size of a Mixer channel picture. A taller Mixer makes the picture
# taller again (full channel width, more of the picture shows) instead of giving the room to the faders; smaller than square it shrinks
# square down to 24 and then snaps to compact (MSQ).
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MSQ 2' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
rep("w.classList.remove('msqM');w.style.setProperty('--msq',S+'px');const ex=Math.floor(av-S);",
    "w.classList.remove('msqM');w.style.setProperty('--msq',S+'px');w.style.setProperty('--msqh',Math.max(S,Math.floor(av))+'px');/* task MSQ 2: taller than square when there is room */const ex=0;")
rep("width:var(--msq,40px)!important;height:var(--msq,40px)!important","width:var(--msq,40px)!important;height:var(--msqh,var(--msq,40px))!important")
open(p,'w',encoding='utf-8').write(s);print('ok')
