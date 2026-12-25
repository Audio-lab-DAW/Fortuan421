# Fortuan's own drawings: outlines by a smooth curve through points, in a box about 400 high, x = 0 the middle
import math
def spline(p,closed=True,t=1.0):
    n=len(p); o='M%.1f %.1f'%p[0]; g=lambda i: p[i%n] if closed else p[max(0,min(n-1,i))]
    for i in range(n if closed else n-1):
        a,b,c,d=g(i-1),g(i),g(i+1),g(i+2); k=t/6
        o+='C%.1f %.1f %.1f %.1f %.1f %.1f'%(b[0]+(c[0]-a[0])*k,b[1]+(c[1]-a[1])*k,c[0]-(d[0]-b[0])*k,c[1]-(d[1]-b[1])*k,c[0],c[1])
    return o+('Z' if closed else '')
def mirror(right):  # from the top middle down the right side to the bottom middle
    return right+[(-x,y) for x,y in reversed(right[1:-1])]
def rr(cx,cy,w,h,r=None,rot=0):
    r=min(w,h)/2 if r is None else min(r,w/2,h/2); x,y=cx-w/2,cy-h/2; k=0.5523*r
    pts=[('M',x+r,y),('L',x+w-r,y),('C',x+w-r+k,y,x+w,y+r-k,x+w,y+r),('L',x+w,y+h-r),('C',x+w,y+h-r+k,x+w-r+k,y+h,x+w-r,y+h),('L',x+r,y+h),('C',x+r-k,y+h,x,y+h-r+k,x,y+h-r),('L',x,y+r),('C',x,y+r-k,x+r-k,y,x+r,y)]
    c,s=math.cos(math.radians(rot)),math.sin(math.radians(rot)); o=''
    for q in pts:
        o+=q[0]
        for i in range(1,len(q),2): dx,dy=q[i]-cx,q[i+1]-cy; o+='%.1f %.1f '%(cx+dx*c-dy*s,cy+dx*s+dy*c)
    return o+'Z'
def disc(cx,cy,r): return rr(cx,cy,2*r,2*r)
def tube(p,w,closed=False):  # a band along a curve
    L,R=[],[]
    for i,(x,y) in enumerate(p):
        a=p[max(0,i-1)]; b=p[min(len(p)-1,i+1)]; d=math.hypot(b[0]-a[0],b[1]-a[1]) or 1; nx,ny=-(b[1]-a[1])/d,(b[0]-a[0])/d
        ww=(w[i] if isinstance(w,list) else w)/2; L.append((x+nx*ww,y+ny*ww)); R.append((x-nx*ww,y-ny*ww))
    return spline(L+R[::-1],True,.7)
# the two big buttons: everything above a line that sinks to the outside, cut to the body, with a gap for the wheel
def mains(yb,drop=18,gap=2,gw=0,role='P'):
    g=gap+gw
    return [(role,0,f'M-260 -60L{-g} -60L{-g} {yb}C-60 {yb} -100 {yb+drop} -260 {yb+drop}Z',1),(role,1,f'M260 -60L{g} -60L{g} {yb}C60 {yb} 100 {yb+drop} 260 {yb+drop}Z',1)]
def wheel(y=82,w=20,h=46,slot=6): return [('T',-1,rr(0,y,w+slot,h+slot*2)),('W',2,rr(0,y,w,h,5))]

def ambi(w=104,waist=94,back=108,length=400,yb=190,side=2,both=False,wy=86,dpi=1,split=True,flat=0,extra=()):
    top=[(0,2),(w*.5,5+flat),(w*.84,22),(w*.985,66),(waist+3,140),(waist,200),(back,length*.67),(back*.93,length*.82),(back*.55,length*.965),(0,length)]
    o=[('B',-1,spline(mirror(top)))]
    def sides(sx,b0):
        for i in range(side):
            y=176+i*50-(side-1)*8; x=sx*(waist-1)
            o.append(('S',b0+side-1-i,tube([(x+sx*2,y-22),(x+sx*1,y),(x+sx*2,y+22)],[7,11,7])))
    if side: sides(-1,3)
    if side and both: sides(1,3+side)
    if split: o+=mains(yb)
    o+=wheel(wy)
    for i in range(dpi): o.append(('S',3+side*(2 if both else 1)+i,rr(0,wy+62+i*29,14,22,4)))
    return o+list(extra)
def side2(o,rev): return o
def ergo(side=2,rest=False,dpi=1,yb=196,wy=84,scale=1.0,flare=0,extra=(),bn=(4,3)):
    # the right hand's shape: a hollow for the thumb on the left, a bulge at the back right
    p=[(-6,2),(48,2),(86,16),(104,58),(103,120),(100,180),(108,250),(105,322),(66,384),(6,400),(-52,387),(-94,334),(-107,264),(-97,196),(-92,140),(-99,70),(-88,18),(-50,2)]
    o=[]
    if rest: o.append(('G',-1,spline([(-84,120),(-112,150),(-140,205),(-150,262),(-136,318),(-104,352),(-70,350),(-60,200)])))
    o.append(('B',-1,spline([(x*scale,y) for x,y in p])))
    for i in range(side):
        y=150+i*52; x=-94*scale-(0 if i==0 else 3)
        o.append(('S',bn[i] if i<len(bn) else 3+i,tube([(x-1,y-24),(x-2,y),(x-5,y+24)],[8,13,8])))
    o+=mains(yb)+wheel(wy)
    for i in range(dpi): o.append(('S',3+side+i,rr(0,wy+56+i*30,14,22,4)))
    return o+list(extra)
def pad(cols,rows,first,x0=-262,y0=150,cw=36,rh=34,skew=5,plate='G'):
    # the thumb side, folded out beside the mouse, its rows running from the front (above) to the back
    W,H=cols*cw+16,rows*rh+16; o=[(plate,-1,rr(x0,y0+H/2-8,W,H,14))]; n=first
    for r in range(rows):
        for c in range(cols):
            o.append(('S',n,rr(x0+(c-(cols-1)/2)*cw,y0+(r+.5)*rh,cw-5,rh-5,6))); n+=1
    o.append(('L',-1,f'M{x0+W/2} {y0+20}L-104 {y0+4}M{x0+W/2} {y0+H-36}L-108 {y0+H-6}'))
    return o
def magic():
    top=[(0,0),(66,3),(100,24),(112,90),(115,200),(112,310),(100,376),(66,397),(0,400)]
    b=spline(mirror(top)); return [('B',-1,b),('H',0,'M-260 -60L0 -60L0 460L-260 460Z',1),('H',1,'M260 -60L0 -60L0 460L260 460Z',1)]
def trackpad(w=400,h=290):
    return [('B',-1,rr(0,h/2,w,h,20)),('H',0,f'M{-w} -60L0 -60L0 {h+60}L{-w} {h+60}Z',1),('H',1,f'M{w} -60L0 -60L0 {h+60}L{w} {h+60}Z',1)]
def thumbball(ball_y=196,side=2):
    b=[(10,4),(62,8),(98,34),(112,90),(112,170),(122,260),(112,340),(66,392),(0,400),(-70,392),(-122,356),(-150,290),(-152,216),(-132,150),(-98,110),(-84,60),(-66,16),(-30,4)]
    o=[('B',-1,spline(b))]
    o+=[('P',0,'M-260 -60L10 -60L10 176C-20 178 -60 170 -92 118L-260 100Z',1),('P',1,'M260 -60L14 -60L14 176C60 180 100 176 260 168Z',1)]
    o+=[('T',-1,rr(12,88,26,60)),('W',2,rr(12,88,20,48,5)),('T',-1,disc(-98,ball_y+18,50)),('O',-1,disc(-98,ball_y+18,44))]
    for i in range(side): o.append(('S',4-i,rr(-70+i*6-(i*4),62+i*40,13,32,5,4)))
    return o
def bigball(ring=True,four=True):
    o=[('B',-1,rr(0,200,330,380,60))]
    if four: o+=[('S',0,'M-150 214C-150 214 -84 196 -60 330L-40 372L-104 372C-140 372 -150 346 -150 330Z'),('S',1,'M150 214C150 214 84 196 60 330L40 372L104 372C140 372 150 346 150 330Z'),
                 ('S',2,'M-150 40C-146 22 -120 28 -104 28L-34 28L-48 58C-76 74 -98 120 -104 168L-150 176Z'),('S',3,'M150 40C146 22 120 28 104 28L34 28L48 58C76 74 98 120 104 168L150 176Z')]
    if ring: o.append(('T',-1,disc(0,176,108))); 
    o+=[('T',-1,disc(0,176,88)),('O',-1,disc(0,176,80))]
    return o
def cutbox(role,b,x0,y0,x1,y1): return (role,b,f'M{x0} {y0}L{x1} {y0}L{x1} {y1}L{x0} {y1}Z',1)
def vertical(rows=((3,2),),dpi=1,lean=0):
    # a vertical mouse for the right hand, seen from the front left: the thumb's side is turned to you, the two big buttons and
    # the wheel lie on the far slope. rows: the thumb's buttons as (first number, how many) from above
    body=[(20,0),(66,6),(112,40),(142,100),(156,180),(160,262),(150,330),(112,372),(40,392),(-50,396),(-128,384),(-168,346),(-176,300),(-150,268),(-104,240),(-72,196),(-52,140),(-38,76),(-14,20)]
    o=[('B',-1,spline(body))]
    ridge=[(20,0),(48,60),(62,130),(66,210),(56,300),(30,392)]
    o+=[('P',0,'M20 -20L44 52L58 110L300 60L300 -40Z',1),('P',1,'M59 118L64 186L66 214L300 214L300 68Z',1)]
    o+=[('T',-1,rr(104,98,30,62,10,-14)),('W',2,rr(104,98,22,50,6,-14))]
    o.append(('L',-1,spline(ridge,False)))
    for i in range(dpi): o.append(('S',90+i,rr(20-i*8,60+i*34,16,24,6,14)))
    return o
