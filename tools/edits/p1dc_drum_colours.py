# task P1DC (10 Dec 2026): Push 1 drum pads in the drum kit's own pad colours (DTYPE colours, as the app's pad grid shows them)
import sys,re
p=sys.argv[1] if len(sys.argv)>1 else 'index.html'
s=open(p,encoding='utf-8').read()
if 'task P1DC' in s: print('already'); sys.exit(0)
old_start='function p1bPads(d,t){'
i=s.index(old_start); j=s.index('\n',s.index('if(st.led.get(n)!==c){st.led.set(n,c);p1Send(d,[0x90,n,c])}}}',i))
new='''/* task P1DC: each kit pad lights in its own colour, the one the app's pad grid shows (kick red, snare orange, hats green...):
   idle = full colour, selected = the pale shade of it, hit = white, muted = dim, empty = off; the step lane takes the selected pad's colour */
function p1dcCol(pd,tc){if(!pd||pd.type==='off')return 0;const c=p1Col((DTYPE[pd.type]||DTYPE.smp)[1]);return c>=4&&c<=63?c:tc}
function p1bPads(d,t){const st=d.p1,b=p1b(d),I=t.inst;ensurePads(I);const tc=p1Col(t.color),L=p1bLane(t),ps=I.psel|0,sc=p1dcCol(I.pads[ps],tc)||tc;
  for(let y=0;y<8;y++)for(let x=0;x<8;x++){const n=36+y*8+x;let c=0;
    if(x<4&&y<4){const i=y*4+x,pd=I.pads[i],pc=p1dcCol(pd,tc);c=b.dh.has(i)?3:!pc?0:pd.mute?1:i===ps?pc-((pc-4)%4):pc}else if(y>=6){const k=(7-y)*8+x;c=L.on[k]?sc:k%4===0?2:1}
    if(st.led.get(n)!==c){st.led.set(n,c);p1Send(d,[0x90,n,c])}}}'''
s=s[:i]+new+s[j:]
open(p,'w',encoding='utf-8').write(s); print('ok')
