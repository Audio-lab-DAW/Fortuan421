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
def soft(p,r=7):  # straight sides, round corners
    n=len(p); o=''
    for i in range(n):
        a,b,c=p[i-1],p[i],p[(i+1)%n]; q=[]
        for e in (a,c):
            d=math.hypot(e[0]-b[0],e[1]-b[1]) or 1; k=min(r/d,.5); q.append((b[0]+(e[0]-b[0])*k,b[1]+(e[1]-b[1])*k))
        o+='%s%.1f %.1f'%('L' if i else 'M',*q[0])+'Q%.1f %.1f %.1f %.1f'%(*b,*q[1])
    return o+'Z'
def pts(s): v=[float(x) for x in s.replace(',',' ').split()]; return list(zip(v[::2],v[1::2]))
def e9():
    # the Solakaka E9, a vertical mouse, from two sides as its maker shows it: the thumb's side with the ten buttons, and from above
    o=[('B',-1,spline(pts('300,62 390,80 470,140 540,240 585,340 600,420 594,480 560,545 510,625 420,730 335,808 302,850 285,910 250,970 190,1015 130,1045 90,1035 50,980 28,900 15,780 15,660 28,540 55,400 95,280 150,185 215,115 262,75')))]
    o.append(('B',-1,spline(pts('1035,83 1120,92 1210,135 1300,185 1370,215 1430,290 1475,400 1490,520 1475,660 1425,815 1370,900 1300,960 1200,998 1120,998 1040,965 985,890 950,810 920,735 890,670 885,610 895,565 890,545 865,505 852,430 835,300 838,215 870,180 890,130 950,95'))))
    # the thumb's side
    o.append(('G',-1,spline(pts('125,245 190,188 262,176 335,204 390,262 428,345 446,430 468,505 470,565 385,625 290,690 190,740 112,765 105,600 98,420'))))
    o.append(('P',-1,spline(pts('380,190 420,160 470,180 530,265 572,360 580,440 570,500 530,535 490,520 468,470 440,360 400,265'))))
    side=['198,215 262,190 273,210 235,264 212,240','243,265 280,258 319,330 285,364 265,340','292,370 330,355 359,455 325,476 305,440','333,490 370,475 404,570 380,594 350,570','283,228 318,208 369,282 340,317 315,290','345,322 380,305 414,395 375,432 358,395','386,442 425,428 454,545 425,562 400,530',
          '402,205 425,180 465,205 503,270 495,290 445,300 415,250','455,325 520,300 551,395 540,415 485,428 462,370']
    for i,p in enumerate(side): o.append(('S',3+i,soft(pts(p),12)))
    o.append(('S',12,disc(525,480,38)))
    # from above
    o.append(('P',0,spline(pts('886,150 950,98 1040,83 1034,150 1048,260 1062,420 1094,456 1095,487 1000,481 898,475 886,380 880,240'),True,.7)))
    o.append(('P',1,spline(pts('1044,83 1120,92 1205,135 1250,210 1280,330 1276,430 1250,498 1175,493 1097,487 1098,456 1138,430 1128,280 1108,150'),True,.7)))
    o.append(('T',-1,spline(pts('1028,135 1062,112 1105,145 1122,260 1140,420 1120,455 1080,453 1058,420 1045,260'))))
    o+=[('W',2,rr(1086,195,56,132,12,-5)),('S',13,rr(1097,333,52,62,9,-3)),('S',14,rr(1099,406,54,62,9,-3))]
    o+=[('S',10,soft(pts('842,216 868,204 876,295 852,306'),9)),('S',11,soft(pts('856,318 880,315 887,420 866,421'),9)),('S',12,rr(872,480,32,70,16))]
    holes=['125,790 165,775 165,835 140,850 112,840','185,765 235,748 240,770 215,788','265,735 315,715 318,745 290,775 262,765','335,705 385,682 400,690 370,740 340,735','400,675 440,655 430,690 410,700','445,645 495,630 470,665 440,690','172,800 215,800 225,830 195,860 172,850','237,790 285,785 285,825 247,835',
           '110,865 160,862 165,905 110,912','180,880 225,855 235,880 205,925 180,915','242,860 290,845 280,885 252,900','115,930 160,920 150,965 130,975','165,945 195,935 200,965 155,988','215,920 262,905 240,950 215,965',
           '945,615 975,615 990,640 965,645','982,610 1022,617 1020,637 1000,640','1005,655 1045,650 1050,680 1010,682','1060,690 1090,680 1110,700 1085,727','1010,700 1050,695 1070,730 1040,747 1010,727','960,740 990,745 1005,790 990,812 970,780','1012,755 1042,762 1042,792 1015,792','1060,745 1095,755 1100,787 1060,792',
           '1175,750 1210,755 1225,790 1190,815 1170,790','1235,770 1285,790 1270,830 1235,815','1300,802 1350,820 1335,845 1300,838','1000,815 1042,810 1055,850 1050,875 1020,870','1062,808 1105,808 1130,850 1100,877 1067,850','1145,812 1190,828 1200,860 1160,885 1140,850','1217,832 1260,847 1290,862 1280,895 1230,900 1212,870','1305,858 1335,858 1322,890 1302,885',
           '1030,890 1060,887 1080,915 1070,935 1040,920','1088,892 1130,887 1145,925 1110,947 1090,930','1160,897 1200,888 1215,940 1180,945 1152,925','1230,912 1275,912 1262,945 1235,955']
    for h in holes: o.append(('T',-1,soft(pts(h),9)))
    o.append(('A',-1,soft(pts('1118,742 1155,756 1150,796 1114,784'),8)))
    # seams and ribs
    for l in ('290,72 380,90 460,150 530,250 575,345 588,420 582,480','80,772 200,745 330,690 440,630 520,616','98,300 99,420 110,640 86,780 76,900 110,1000','935,608 1060,650 1200,740 1310,790 1422,818'): o.append(('L',-1,spline(pts(l),False)))
    for i in range(9): o.append(('L',-1,'M%d %dC%d %d %d %d %d %d'%(1296-i*5,330+i*42,1345,350+i*42,1400,392+i*42,1474-i*3,436+i*40)))
    for i in range(9): o.append(('L',-1,'M%d %dC%d %d %d %d %d %d'%(112,330+i*40,140,372+i*37,190,392+i*35,232+i*9,392+i*34)))
    return o
