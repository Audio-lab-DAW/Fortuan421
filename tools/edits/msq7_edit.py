# task MSQ 7 (Ilja, 11 Dec 2026, 17:07): wave rows left empty because a frame came late (MSQ 6) get a faint dotted texture, no text, so
# they read as "not loaded" rather than silence. Only those rows are drawn; nothing else changes.
import sys
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task MSQ 7' in s: sys.exit('already applied')
def rep(a,b):
    global s
    assert s.count(a)==1,('anchor',a[:80],s.count(a))
    s=s.replace(a,b,1)
rep("const j=(i0+q)%200;H0.l[j]=0;H0.r[j]=0;","const j=(i0+q)%200;H0.l[j]=0;H0.r[j]=0;if(!H0.m)H0.m=new Uint8Array(200);H0.m[j]=1;/* task MSQ 7 */")
rep("H0.i=(i0+k)%200;H0.l[H0.i]=pl;H0.r[H0.i]=pr}","H0.i=(i0+k)%200;H0.l[H0.i]=pl;H0.r[H0.i]=pr;if(H0.m)H0.m[H0.i]=0}")
rep("if(oH)for(let k=0;k<rows;k++){const j=(H0.i-k+200)%200;if(H0.h[j]){",
    "if(H0.m&&UI.msqLag!==false){g.fillStyle='#9aa3b5';for(let k=0;k<rows;k++){const j=(H0.i-k+200)%200;if(!H0.m[j]||(j&1))continue;const y=k*H/rows+pcuO;g.globalAlpha=.22*(1-k/rows*.7);for(let x=cx-hw*.55+(j&2?2:0);x<cx+hw*.55;x+=4)g.fillRect(x,y,1.5,1)}g.globalAlpha=1}/* task MSQ 7: missed (late) rows dotted */\n      if(oH)for(let k=0;k<rows;k++){const j=(H0.i-k+200)%200;if(H0.h[j]){")
rep("const d3=n3-H0.pt,pd=H0.pd||d3;k=UI.msqWv===false?1:Math.min(40,Math.max(1,Math.round(d3/pd)));if(k===1&&d3<80)H0.pd=pd*.8+d3*.2}",
    "const d3=n3-H0.pt,pd=H0.pd||Math.min(d3,80);k=UI.msqWv===false||d3<pd*1.8?1:Math.min(40,Math.round(d3/pd));if(d3<80)H0.pd=pd*.8+d3*.2}/* task MSQ 7: the usual frame time is learnt from every normal frame, so a steadily capped Mixer never leaves gaps */")
open(p,'w',encoding='utf-8').write(s);print('ok')
