# reads a piper drawing: its Device layer as (role, button, absolute path of M L C Z), one unit = 1/10 of a point at 400 high
import re, math, sys, xml.etree.ElementTree as ET
def mul(a,b): return (a[0]*b[0]+a[2]*b[1],a[1]*b[0]+a[3]*b[1],a[0]*b[2]+a[2]*b[3],a[1]*b[2]+a[3]*b[3],a[0]*b[4]+a[2]*b[5]+a[4],a[1]*b[4]+a[3]*b[5]+a[5])
I=(1,0,0,1,0,0)
def tf(s):
    m=I
    for n,a in re.findall(r'(\w+)\s*\(([^)]*)\)',s or ''):
        v=[float(x) for x in re.split(r'[\s,]+',a.strip())]
        if n=='matrix': t=tuple(v)
        elif n=='translate': t=(1,0,0,1,v[0],v[1] if len(v)>1 else 0)
        elif n=='scale': t=(v[0],0,0,v[1] if len(v)>1 else v[0],0,0)
        elif n=='rotate':
            c,s2=math.cos(math.radians(v[0])),math.sin(math.radians(v[0])); t=(c,s2,-s2,c,0,0)
            if len(v)>1: t=mul(mul((1,0,0,1,v[1],v[2]),t),(1,0,0,1,-v[1],-v[2]))
        elif n=='skewX': t=(1,0,math.tan(math.radians(v[0])),1,0,0)
        elif n=='skewY': t=(1,math.tan(math.radians(v[0])),0,1,0,0)
        m=mul(m,t)
    return m
def arc(x1,y1,rx,ry,phi,fa,fs,x2,y2):
    if rx==0 or ry==0 or (x1==x2 and y1==y2): return [(x1,y1,x2,y2,x2,y2)]
    p=math.radians(phi); c,s=math.cos(p),math.sin(p); rx,ry=abs(rx),abs(ry)
    dx,dy=(x1-x2)/2,(y1-y2)/2; a,b=c*dx+s*dy,-s*dx+c*dy
    l=a*a/rx/rx+b*b/ry/ry
    if l>1: rx*=math.sqrt(l); ry*=math.sqrt(l)
    q=max(0,(rx*rx*ry*ry-rx*rx*b*b-ry*ry*a*a)/(rx*rx*b*b+ry*ry*a*a)); k=math.sqrt(q)*(-1 if fa==fs else 1)
    cx1,cy1=k*rx*b/ry,-k*ry*a/rx; cx,cy=c*cx1-s*cy1+(x1+x2)/2,s*cx1+c*cy1+(y1+y2)/2
    t1=math.atan2((b-cy1)/ry,(a-cx1)/rx); t2=math.atan2((-b-cy1)/ry,(-a-cx1)/rx); d=t2-t1
    if fs and d<0: d+=2*math.pi
    if not fs and d>0: d-=2*math.pi
    n=max(1,math.ceil(abs(d)/(math.pi/2)-1e-6)); o=[]; h=d/n; k=4/3*math.tan(h/4)
    for i in range(n):
        u,v=t1+i*h,t1+(i+1)*h
        P=[(math.cos(u)-k*math.sin(u),math.sin(u)+k*math.cos(u)),(math.cos(v)+k*math.sin(v),math.sin(v)-k*math.cos(v)),(math.cos(v),math.sin(v))]
        o.append(sum([(cx+rx*x*c-ry*y*s,cy+rx*x*s+ry*y*c) for x,y in P],()))
    return o
def path(d):
    t=re.findall(r'[a-zA-Z]|[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?',d); i=0; o=[]; x=y=sx=sy=0; cmd=''; px=py=0; last=''
    def nums(n):
        nonlocal i
        v=[float(q) for q in t[i:i+n]]; i+=n; return v
    while i<len(t):
        if t[i].isalpha(): cmd=t[i]; i+=1
        r=cmd.islower(); C=cmd.upper(); ox,oy=(x,y) if r else (0,0)
        if C=='M': a=nums(2); x,y=a[0]+ox,a[1]+oy; sx,sy=x,y; o.append(('M',x,y)); cmd='l' if r else 'L'
        elif C=='L': a=nums(2); x,y=a[0]+ox,a[1]+oy; o.append(('L',x,y))
        elif C=='H': x=nums(1)[0]+ox; o.append(('L',x,y))
        elif C=='V': y=nums(1)[0]+oy; o.append(('L',x,y))
        elif C in 'CSQT':
            if C=='C': a=nums(6)
            elif C=='S': a=nums(4); a=[(2*x-px if last in 'CS' else x)-ox,(2*y-py if last in 'CS' else y)-oy]+a
            elif C=='Q': a=nums(4); qx,qy=a[0]+ox,a[1]+oy; a=[x+2/3*(qx-x)-ox,y+2/3*(qy-y)-oy,a[2]+2/3*(qx-ox-a[2]),a[3]+2/3*(qy-oy-a[3]),a[2],a[3]]
            else: raise SystemExit('T')
            v=[a[k]+(ox if k%2==0 else oy) for k in range(6)]; o.append(('C',*v)); px,py,x,y=v[2:6]
        elif C=='A':
            a=nums(7); nx,ny=a[5]+ox,a[6]+oy
            for s in arc(x,y,*a[:5],nx,ny): o.append(('C',*s))
            x,y=nx,ny
        elif C=='Z': o.append(('Z',)); x,y=sx,sy
        last=C
    return o
def shape(e):
    n=e.tag.split('}')[1]; g=lambda k,d=0.0: float(re.sub('[a-z%]+$','',e.get(k,str(d))))
    if n=='path': return path(e.get('d',''))
    if n in('circle','ellipse'):
        cx,cy=g('cx'),g('cy'); rx=g('r') if n=='circle' else g('rx'); ry=g('r') if n=='circle' else g('ry')
        return path(f'M{cx-rx} {cy}A{rx} {ry} 0 1 1 {cx+rx} {cy}A{rx} {ry} 0 1 1 {cx-rx} {cy}Z')
    if n=='rect':
        x,y,w,h=g('x'),g('y'),g('width'),g('height'); rx,ry=e.get('rx'),e.get('ry'); rx=float(rx or ry or 0); ry=float(ry or rx); rx,ry=min(rx,w/2),min(ry,h/2)
        if rx==0: return path(f'M{x} {y}h{w}v{h}h{-w}z')
        return path(f'M{x+rx} {y}h{w-2*rx}a{rx} {ry} 0 0 1 {rx} {ry}v{h-2*ry}a{rx} {ry} 0 0 1 {-rx} {ry}h{-(w-2*rx)}a{rx} {ry} 0 0 1 {-rx} {-ry}v{-(h-2*ry)}a{rx} {ry} 0 0 1 {rx} {-ry}z')
    return None
def read(f):
    root=ET.parse(f).getroot(); L='{http://www.inkscape.org/namespaces/inkscape}label'; out=[]
    def style(e,up):
        s=dict(up)
        for k in('fill','stroke','fill-opacity','opacity','display','stroke-width'):
            if e.get(k): s[k]=e.get(k)
        for q in (e.get('style') or '').split(';'):
            if ':' in q: k,v=q.split(':',1); s[k.strip()]=v.strip()
        return s
    def walk(e,m,btn,st):
        i=e.get('id') or ''; lab=e.get(L) or ''
        if not isinstance(e.tag,str) or e.tag.split('}')[1] in('defs','metadata','namedview','text','clipPath'): return
        if re.fullmatch(r'(button|led)\d+-(path|leader)',i) or i in('Buttons','LEDs') or lab in('Buttons','LEDs'): return
        s=style(e,{k:v for k,v in st.items() if k!='opacity'}); m=mul(m,tf(e.get('transform')))
        if s.get('display')=='none': return
        q=re.fullmatch(r'button(\d+)',i)
        if q: btn=int(q[1])
        p=shape(e)
        if p:
            p=[(c[0],*[ (m[0]*c[k]+m[2]*c[k+1]+m[4]) if (k%2==1) else (m[1]*c[k-1]+m[3]*c[k]+m[5]) for k in range(1,len(c))]) for c in p]
            out.append({'fill':s.get('fill','#000000'),'stroke':s.get('stroke','none'),'fo':float(s.get('fill-opacity',1))*float(s.get('opacity',1)),'b':btn,'p':p,'id':i})
        for k in e: walk(k,m,btn,s)
    walk(root,I,-1,{})
    return out
if __name__=='__main__':
    for f in sys.argv[1:]:
        o=read(f); xs=[v for a in o for c in a['p'] for v in c[1::2]]; ys=[v for a in o for c in a['p'] for v in c[2::2]]
        from collections import Counter
        print(f.split('/')[-1],len(o),'x %.0f..%.0f y %.0f..%.0f'%(min(xs),max(xs),min(ys),max(ys)),sorted({a['b'] for a in o}),dict(Counter(a['fill']+('/%.1f'%a['fo'] if a['fo']<1 else '') for a in o)))
