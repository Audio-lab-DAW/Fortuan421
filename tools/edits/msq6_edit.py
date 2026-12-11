# task MSQ 6 (Ilja, 11 Dec 2026, 17:05): scrolling waves keep their steady speed after a slow frame, but the rows of the missed time stay
# empty instead of being filled with a stretched-out ramp (MSQ 3 made long dragged-out shapes that the sound never had). Only real readings
# are drawn, each in its own row: fixed-rate time rows, drop rather than stretch.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MSQ 6' in s: sys.exit('already applied')
a="const j=(i0+q)%200,f=q/k;H0.l[j]=l0+(pl-l0)*f;H0.r[j]=r0+(pr-r0)*f;"
assert s.count(a)==1
s=s.replace(a,"const j=(i0+q)%200;H0.l[j]=0;H0.r[j]=0;/* task MSQ 6: missed time stays empty */")
open(p,'w',encoding='utf-8').write(s);print('ok')
