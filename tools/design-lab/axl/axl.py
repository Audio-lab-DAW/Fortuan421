"""task AXL: original axolotl illustrations for release 1 'Axolotl' (Ilja, 11 Dec 2026).
Generates SVGs: side view and top view, in colour morphs and a white line style.
Run: python3 tools/design-lab/axl/axl.py OUTDIR"""
import math, sys, os

MORPHS = {
 # body light, body dark, belly, gill, gill dark, eye, speckle
 'leucistic': dict(b1='#fbe3df', b2='#e9b3ae', bel='#fff3ef', g1='#ff6b7f', g2='#c8324c', eye='#231a1d', sp=None),
 'wild':      dict(b1='#7b7c52', b2='#3f4228', bel='#9a9468', g1='#8a6a5a', g2='#4c3a34', eye='#141310', sp='#d9c26a'),
 'golden':    dict(b1='#ffd77a', b2='#e3a23e', bel='#fff0b8', g1='#ff9a86', g2='#e0605a', eye='#f3a1a8', sp='#fff6c8'),
 'melanoid':  dict(b1='#3b3d44', b2='#17181c', bel='#4a4b52', g1='#4d3d4f', g2='#221a24', eye='#060607', sp=None),
 'copper':    dict(b1='#e7b48a', b2='#b0704a', bel='#f6d6ba', g1='#e98a7a', g2='#a9524a', eye='#c0504a', sp='#a2583c'),
}

def bez(p0,p1,p2,p3,t):
    u=1-t
    return (u**3*p0[0]+3*u*u*t*p1[0]+3*u*t*t*p2[0]+t**3*p3[0],
            u**3*p0[1]+3*u*u*t*p1[1]+3*u*t*t*p2[1]+t**3*p3[1])
def bezd(p0,p1,p2,p3,t):
    u=1-t
    return (3*u*u*(p1[0]-p0[0])+6*u*t*(p2[0]-p1[0])+3*t*t*(p3[0]-p2[0]),
            3*u*u*(p1[1]-p0[1])+6*u*t*(p2[1]-p1[1])+3*t*t*(p3[1]-p2[1]))

def gill(p0,p1,p2,p3,side,n=11,L=22,w=3.2,col='#fff',col2=None,line=False):
    """one ramus with fimbriae (feathery filaments) on both sides, longest near the base"""
    out=[]
    stem=f'M{p0[0]:.1f},{p0[1]:.1f} C{p1[0]:.1f},{p1[1]:.1f} {p2[0]:.1f},{p2[1]:.1f} {p3[0]:.1f},{p3[1]:.1f}'
    fil=[]
    for i in range(n):
        t=0.12+0.86*i/(n-1)
        x,y=bez(p0,p1,p2,p3,t);dx,dy=bezd(p0,p1,p2,p3,t);m=math.hypot(dx,dy) or 1;dx/=m;dy/=m
        nx,ny=-dy,dx
        l=L*(1.05-0.55*t)
        for s in (1,-1):
            # filaments lean toward the tip
            ex=x+(nx*s*0.85+dx*0.55)*l; ey=y+(ny*s*0.85+dy*0.55)*l
            cx=x+(nx*s*0.6+dx*0.1)*l*0.6; cy=y+(ny*s*0.6+dy*0.1)*l*0.6
            fil.append(f'M{x:.1f},{y:.1f} Q{cx:.1f},{cy:.1f} {ex:.1f},{ey:.1f}')
    if line:
        out.append(f'<path d="{" ".join(fil)}" stroke-width="1.3" opacity=".7"/>')
        out.append(f'<path d="{stem}" stroke-width="2.4"/>')
    else:
        out.append(f'<path d="{" ".join(fil)}" fill="none" stroke="{col}" stroke-width="{w}" stroke-linecap="round"/>')
        out.append(f'<path d="{stem}" fill="none" stroke="{col2 or col}" stroke-width="{w*1.9:.1f}" stroke-linecap="round"/>')
    return out

# ---------- side view, facing left, viewBox 0 0 600 300 ----------
BODY_SIDE=('M48,156 C46,128 66,106 104,103 C140,100 176,106 204,122 '
           'C250,128 300,128 350,130 C420,133 500,142 584,152 '
           'C540,160 470,170 420,178 C400,182 390,184 378,186 '
           'C340,196 300,204 252,202 C220,201 200,196 186,194 '
           'C150,196 108,196 82,188 C60,182 49,172 48,156 Z')
FIN_SIDE=('M206,122 C250,110 320,100 392,92 C462,84 536,104 594,150 '
          'C560,176 504,198 444,204 C410,207 388,202 368,190 C330,170 260,140 206,122 Z')
FIN_RAYS=' '.join(f'M{x},{126+(x-206)*0.02:.0f} L{x+14},{102-(x-206)*0.0:.0f}' for x in range(240,560,22))

def legs_side(near=True):
    if near:
        return ['M196,186 C192,204 186,218 178,232 C174,238 168,240 162,240',  # front near
                'M358,182 C362,200 360,216 352,232 C348,238 342,240 336,240']
    return ['M232,192 C238,206 244,218 250,228', 'M392,180 C400,196 404,210 404,224']
def toes(x,y,n,dirx=-1):
    s=[]
    for i in range(n):
        a=math.radians(200-i*(50/(n-1)) if dirx<0 else -20+i*(50/(n-1)))
        s.append(f'M{x:.1f},{y:.1f} l{math.cos(a)*9:.1f},{-math.sin(a)*9+4:.1f}')
    return s

def side(m=None,line=False,uid='a'):
    c=MORPHS.get(m) if m else None
    S=[]
    if line:
        S.append('<g fill="none" stroke="#fff" stroke-linecap="round" stroke-linejoin="round">')
        # far gills
        for g in [((170,116),(182,80),(206,58),(232,46)),((176,124),(196,98),(222,84),(248,80))]:
            S+= [f'<g opacity=".45">{x}</g>' for x in gill(*g,1,n=9,L=16,line=True)]
        S.append(f'<path d="{FIN_SIDE}" stroke-width="1.6" opacity=".55"/>')
        for d in legs_side(False): S.append(f'<path d="{d}" stroke-width="7" opacity=".35"/>')
        S.append(f'<path d="{BODY_SIDE}" stroke-width="2.6"/>')
        for d in legs_side(True): S.append(f'<path d="{d}" stroke-width="2.6"/>')
        S.append(f'<path d="{" ".join(toes(162,240,4)+toes(336,240,5))}" stroke-width="2"/>')
        # costal grooves
        S.append('<path d="' + ' '.join(f'M{x},{134+ (x-220)*0.02:.0f} q4,30 0,58' for x in range(232,352,16)) + '" stroke-width="1" opacity=".35"/>')
        S.append('<path d="M56,162 C74,174 98,178 120,170 C124,168 127,165 128,162" stroke-width="2.2"/>')  # smile
        S.append('<circle cx="96" cy="134" r="6.5" fill="#fff" stroke="none"/>')
        for g in [((182,128),(200,92),(226,66),(254,54)),((188,140),(214,116),(246,102),(278,100)),((192,152),(222,142),(256,138),(288,144))]:
            S+=gill(*g,1,n=11,L=20,line=True)
        S.append('</g>')
        return S
    # colour
    S.append(f'<defs><linearGradient id="bd{uid}" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="{c["b1"]}"/><stop offset=".62" stop-color="{c["b2"]}"/><stop offset="1" stop-color="{c["bel"]}"/></linearGradient>'
             f'<linearGradient id="fn{uid}" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="{c["b1"]}" stop-opacity=".9"/><stop offset="1" stop-color="{c["bel"]}" stop-opacity=".7"/></linearGradient>'
             f'<radialGradient id="hl{uid}" cx=".3" cy=".25" r=".6"><stop offset="0" stop-color="#fff" stop-opacity=".35"/><stop offset="1" stop-color="#fff" stop-opacity="0"/></radialGradient></defs>')
    for g in [((170,116),(182,80),(206,58),(232,46)),((176,124),(196,98),(222,84),(248,80))]:
        S+=gill(*g,1,n=9,L=16,w=2.6,col=c['g2'])
    for d in legs_side(False): S.append(f'<path d="{d}" fill="none" stroke="{c["b2"]}" stroke-width="12" stroke-linecap="round"/>')
    S.append(f'<path d="{FIN_SIDE}" fill="url(#fn{uid})" stroke="{c["b1"]}" stroke-opacity=".5" stroke-width="1.2"/>')
    S.append(f'<path d="{BODY_SIDE}" fill="url(#bd{uid})"/>')
    S.append(f'<path d="{BODY_SIDE}" fill="url(#hl{uid})"/>')
    S.append('<path d="' + ' '.join(f'M{x},{136+(x-220)*0.02:.0f} q4,28 0,56' for x in range(232,352,16)) + f'" fill="none" stroke="{c["b2"]}" stroke-width="1.4" opacity=".5"/>')
    if c['sp']:
        import random; r=random.Random(7)
        dots=''.join(f'<circle cx="{r.uniform(70,520):.0f}" cy="0" r="{r.uniform(1.2,3):.1f}"/>' for _ in range(0))
        pts=[]
        for _ in range(70):
            x=r.uniform(64,500); top=110+ (x-64)*0.06 if x<210 else 124+(x-210)*0.07; bot=188 if x<380 else 188-(x-380)*0.12
            y=r.uniform(top+4,top+(bot-top)*0.6)
            pts.append(f'<circle cx="{x:.0f}" cy="{y:.0f}" r="{r.uniform(1.1,2.8):.1f}"/>')
        S.append(f'<g fill="{c["sp"]}" opacity=".75">{"".join(pts)}</g>')
    for d in legs_side(True): S.append(f'<path d="{d}" fill="none" stroke="{c["b1"]}" stroke-width="13" stroke-linecap="round"/>')
    S.append(f'<path d="{" ".join(toes(162,240,4)+toes(336,240,5))}" fill="none" stroke="{c["b1"]}" stroke-width="4.5" stroke-linecap="round"/>')
    S.append(f'<path d="M56,162 C74,174 98,178 120,170 C124,168 127,165 128,162" fill="none" stroke="{c["b2"]}" stroke-width="2.6" stroke-linecap="round"/>')
    S.append(f'<circle cx="96" cy="134" r="7" fill="{c["eye"]}"/><circle cx="93.5" cy="131.5" r="2.2" fill="#fff" opacity=".85"/>')
    for g in [((182,128),(200,92),(226,66),(254,54)),((188,140),(214,116),(246,102),(278,100)),((192,152),(222,142),(256,138),(288,144))]:
        S+=gill(*g,1,n=11,L=20,w=3.4,col=c['g1'],col2=c['g2'])
    return S

# ---------- top view, head up, viewBox 0 0 400 600 ----------
def mirror(d):
    import re
    return re.sub(r'(-?\d+\.?\d*),(-?\d+\.?\d*)',lambda mm:f'{400-float(mm.group(1)):.1f},{mm.group(2)}',d)
HEAD_TOP_L='M200,60 C160,60 128,78 124,112 C120,140 132,164 156,178 C166,184 174,192 176,206'
BODY_TOP_L='M176,206 C170,240 168,290 176,340 C182,380 190,420 196,470 C198,510 199,545 200,585'
FIN_TOP='M200,230 C206,300 212,380 214,440 C216,500 208,550 200,588 C192,550 184,500 186,440 C188,380 194,300 200,230 Z'
def top(m=None,line=False,uid='t'):
    c=MORPHS.get(m) if m else None
    outline=HEAD_TOP_L+' '+BODY_TOP_L[BODY_TOP_L.index('C'):]
    right=mirror(outline)
    # closed body: left side down, right side up
    import re
    pts_r=right
    body=f'{outline} L200,588 ' + 'Z'
    # build symmetric path: left outline then reversed right outline
    def rev(d):
        segs=re.findall(r'C(-?[\d.]+),(-?[\d.]+) (-?[\d.]+),(-?[\d.]+) (-?[\d.]+),(-?[\d.]+)',d)
        st=re.match(r'M(-?[\d.]+),(-?[\d.]+)',d).groups()
        P=[st]+[(s[4],s[5]) for s in segs]
        out=f'M{P[-1][0]},{P[-1][1]}'
        for i in range(len(segs)-1,-1,-1):
            s=segs[i];out+=f' C{s[2]},{s[3]} {s[0]},{s[1]} {P[i][0]},{P[i][1]}'
        return out
    full=outline+' '+rev(right)[rev(right).index('C'):]+' Z'
    S=[]
    gl=[((150,150),(120,120),(92,96),(66,84)),((146,162),(112,150),(82,146),(58,150)),((150,174),(118,182),(92,196),(70,214))]
    gr=[tuple((400-p[0],p[1]) for p in g) for g in gl]
    legs=['M174,236 C150,240 132,252 120,272','M182,372 C160,380 146,396 138,418']
    legs+= [mirror(l) for l in legs]
    tt=[(120,272,-1),(138,418,-1),(280,272,1),(262,418,1)]
    if line:
        S.append('<g fill="none" stroke="#fff" stroke-linecap="round" stroke-linejoin="round">')
        S.append(f'<path d="{FIN_TOP}" stroke-width="1.4" opacity=".5"/>')
        for l in legs: S.append(f'<path d="{l}" stroke-width="2.4"/>')
        S.append(f'<path d="{full}" stroke-width="2.6"/>')
        S.append('<path d="M200,222 L200,560" stroke-width="1" opacity=".35" stroke-dasharray="2 7"/>')
        S.append('<circle cx="158" cy="104" r="6" fill="#fff" stroke="none"/><circle cx="242" cy="104" r="6" fill="#fff" stroke="none"/>')
        for g in gl+gr: S+=gill(*g,1,n=10,L=18,line=True)
        S.append('</g>');return S
    S.append(f'<defs><radialGradient id="tb{uid}" cx=".5" cy=".3" r=".75"><stop offset="0" stop-color="{c["b1"]}"/><stop offset="1" stop-color="{c["b2"]}"/></radialGradient></defs>')
    for l in legs: S.append(f'<path d="{l}" fill="none" stroke="{c["b2"]}" stroke-width="14" stroke-linecap="round"/>')
    S.append(f'<path d="{FIN_TOP}" fill="{c["b1"]}" opacity=".35"/>')
    S.append(f'<path d="{full}" fill="url(#tb{uid})"/>')
    if c['sp']:
        import random; r=random.Random(3);pts=[]
        for _ in range(60):
            y=r.uniform(80,520);half=60 if y<200 else max(8,30-(y-200)*0.06)
            x=200+r.uniform(-half,half)*0.8
            pts.append(f'<circle cx="{x:.0f}" cy="{y:.0f}" r="{r.uniform(1.1,2.8):.1f}"/>')
        S.append(f'<g fill="{c["sp"]}" opacity=".75">{"".join(pts)}</g>')
    S.append(f'<circle cx="158" cy="104" r="7" fill="{c["eye"]}"/><circle cx="242" cy="104" r="7" fill="{c["eye"]}"/>')
    for g in gl+gr: S+=gill(*g,1,n=10,L=18,w=3.2,col=c['g1'],col2=c['g2'])
    return S

def svg(vb,parts,extra=''):
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{vb}"{extra}>'+''.join(parts)+'</svg>'

if __name__=='__main__':
    out=sys.argv[1];os.makedirs(out,exist_ok=True)
    for m in MORPHS:
        open(f'{out}/axl-side-{m}.svg','w').write(svg('0 0 600 300',side(m,uid=m)))
        open(f'{out}/axl-top-{m}.svg','w').write(svg('0 0 400 600',top(m,uid=m)))
    open(f'{out}/axl-side-line.svg','w').write(svg('0 0 600 300',side(line=True)))
    open(f'{out}/axl-top-line.svg','w').write(svg('0 0 400 600',top(line=True)))
    print('ok')
