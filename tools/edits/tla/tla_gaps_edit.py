import sys
p=sys.argv[1]+'/index.html';s=open(p).read()
pre="g.lineTo(bx1,vy(envAt(pts,BX.e,d)));g.strokeStyle=off?'rgba(255,255,255,.25)':col;g.lineWidth=lfAutoLine();"
a=pre+"if(!pts.length)g.setLineDash([3,3]);g.stroke();g.setLineDash([]);"
b=pre+"if(!pts.length){g.beginPath();g.setLineDash([3,3]);const yy=vy(envAt(pts,0,d));for(const[ga,gz]of tlGaps(t,k,c.real||c)){g.moveTo(X0+(ga-V.x)*V.ppb,yy);g.lineTo(X0+(gz-V.x)*V.ppb,yy)}g.stroke();g.setLineDash([])}else{g.stroke()}g.setLineDash([]);"
if b not in s:
    assert s.count(a)==1;s=s.replace(a,b)
open(p,'w').write(s)
