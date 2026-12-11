# task MSQ 4 (Ilja, 11 Dec 2026, 17:00): in the full Mixer the channel picture never gets smaller than the full-width square; below the
# height that square needs, the Mixer snaps to compact (the snap height now counts the real square instead of 40 points).
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MSQ 4' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
rep("S=Math.max(MSQ.min,Math.min(pw,Math.floor(av)));",
    "cmp=w.classList.contains('mxcmp'),S=cmp||UI.msqFull===false?Math.max(MSQ.min,Math.min(pw,Math.floor(av))):pw;/* task MSQ 4: full Mixer = never below the full-width square */if(!cmp&&pw>20)w._msqPw=pw;")
rep("if(av<MSQ.min-1&&!w.classList.contains('mxcmp'))","if(av<(UI.msqFull===false?MSQ.min:pw)-1&&!cmp)")
rep("+40+128","+((typeof w!=='undefined'&&w&&w._msqPw)||40)/* task MSQ 4 */+128")
open(p,'w',encoding='utf-8').write(s);print('ok')
