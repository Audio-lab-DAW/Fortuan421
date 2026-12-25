#!/usr/bin/env python3
"""Writes native/app/mice/mice_data.cpp: the pictures of the mice in Settings > Shortcuts > Mouse tools.

Usage: make.py PIPER LIBRATBAG OPENRAZER SOLAAR USB.IDS LSUSB.md     (pip install skia-pathops; four checkouts, git clone --depth 1, and two files: known.py)
  https://github.com/libratbag/piper          the traced drawings (data/svgs), GPL-2.0-or-later
  https://github.com/libratbag/libratbag      the USB and Bluetooth ids (data/devices), MIT
  https://github.com/openrazer/openrazer      Razer's ids (driver/razermouse_driver.h), GPL-2.0-or-later

Drawings that Piper does not have are our own (shapes.py). To add a mouse: a shape (P_ = Piper's, own = ours) and a line M(id,
brand, name, shape, colours, words of its name in small letters, ids, names of its buttons). A button is (what it sends, name):
0 left, 1 right, 2 the wheel, 3 back, 4 forward, -1 = the user presses it once in the settings, an empty name = not a button.
The colours are the body, the big buttons, the small ones, and the wheel, ball or light.
A new brand also gets its group in OF_BRAND, a mouse that is unlike its brand one in OF_MOUSE."""
import glob, os, re, sys
import pathops  # pip install skia-pathops

if len(sys.argv) != 7: sys.exit(__doc__)
PIPER, RATBAG, RAZER, SOLAAR, USBIDS, LSUSB = sys.argv[1:]
import known, svg
from shapes import *

# The parts are cut to the body and the outline of the whole is made here: the Skia of the web build has no path operations.
def pen(p):
    o=pathops.Path()
    for s in p:
        if s[0]=='M': o.moveTo(*s[1:])
        elif s[0]=='L': o.lineTo(*s[1:])
        elif s[0]=='C': o.cubicTo(*s[1:])
        else: o.close()
    return o
def segs(o):
    q=[]
    for v,p in o:
        n={pathops.PathVerb.MOVE:'M',pathops.PathVerb.LINE:'L',pathops.PathVerb.QUAD:'Q',pathops.PathVerb.CUBIC:'C',pathops.PathVerb.CLOSE:'Z'}[v]  # no conics: the arcs are cubics already
        q.append((n,)+tuple(x for a in p for x in a))
    return q
def whole(L):
    A=pathops.PathOp; body=pathops.Path(); al=pathops.Path(); out=[]
    for r,b,p,c in L:
        if c: p=segs(pathops.op(pen(p),body,A.INTERSECTION))
        out.append((r,b,p))
        if r not in 'LH': al=pathops.op(al,pen(p),A.UNION)
        if r=='B': body=pathops.op(body,pen(p),A.UNION)
    return out+[('X',-1,segs(al))]
def norm(layers):
    L=[]
    for q in layers:
        r,b,p=q[:3]; c=q[3] if len(q)>3 else 0
        if isinstance(p,str): p=svg.path(p)
        L.append((r,b,p,c))
    xs=[v for r,b,p,c in L if not c for s in p for v in s[1::2]]; ys=[v for r,b,p,c in L if not c for s in p for v in s[2::2]]
    x0,x1,y0,y1=min(xs),max(xs),min(ys),max(ys); k=4000/max(y1-y0,(x1-x0)*.8); out=[]
    L=[(r,b,[(s[0],)+tuple((v-(x0 if i%2==0 else y0))*k for i,v in enumerate(s[1:])) for s in p],c) for r,b,p,c in L]
    for r,b,p in whole(L):
        d='';cx=cy=0;last=''
        for s in p:
            if s[0]=='Z': d+='z'; last='z'; cx,cy=sx,sy; continue
            v=[round(q) for q in s[1:]]
            rel=[v[i]-(cx if i%2==0 else cy) for i in range(len(v))]
            m=s[0].lower(); 
            if m=='l' and rel==[0,0]: continue
            t=''.join((' ' if n>=0 and i else '')+str(n) for i,n in enumerate(rel))
            if m==last and m!='m': t=(' ' if rel[0]>=0 else '')+t; d+=t
            else: d+=m+t
            last=m; cx,cy=v[-2],v[-1]
            if m=='m': sx,sy=cx,cy
        out.append((r,b,d))
    return round((x1-x0)*k),round((y1-y0)*k),out

SH={}; MD=[]
RAT={}
for f in sorted(glob.glob(RATBAG+'/data/devices/*.device')):
    t=open(f,errors='replace').read(); n=re.search(r'^Name=(.*)$',t,re.M); m=re.search(r'^DeviceMatch=(.*)$',t,re.M)
    if n and m: RAT[n[1].strip()]=[int(a,16)<<16|int(b,16) for _,a,b in re.findall(r'(usb|bluetooth):([0-9a-f]{4}):([0-9a-f]{4})',m[1])]
RZ={n:0x15320000|int(v,16) for n,v in re.findall(r'define USB_DEVICE_ID_RAZER_(\w+) (0x\w+)',open(RAZER+'/driver/razermouse_driver.h').read())}
def rz(*p): return [v for n,v in RZ.items() if any(re.fullmatch(q,n) for q in p)]
def lg(*p): return [0x046d0000|x for x in p]
ROLE={('logitech-mx-ergo','trackball'):'O',('logitech-mx-vertical','rect1071'):'S'}
BTN={('logitech-mx-vertical','path1183'):0,('logitech-mx-vertical','path1178'):1,('logitech-mx-vertical','path951'):2,('logitech-mx-vertical','path953'):2,('logitech-mx-vertical','rect146'):4,('logitech-mx-vertical','rect146-3'):3,('logitech-mx-vertical','rect1071'):5,
     ('logitech-m720','device-select-switch'):8,('logitech-mx-ergo','button-precision'):5}
SKIP={('logitech-m720','button7'),('logitech-m720','device-select-outline')}
def P_(name,drop=(),fix=None):
    o=[]
    for a in svg.read(PIPER+'/data/svgs/'+name+'.svg'):
        k=(name,a['id'])
        if k in SKIP: continue
        f=a['fill'].lstrip('#'); f=''.join(c*2 for c in f) if len(f)==3 else f
        line=f=='none' or a['fo']<.02 or not re.fullmatch('[0-9a-f]{6}',f)
        lum=0 if line else sum(int(f[i:i+2],16) for i in(0,2,4))/3
        b=BTN.get(k,a['b'])
        if b in drop: continue
        role='L' if line else 'W' if b==2 else 'P' if b in(0,1) else 'S' if b>=0 else 'T' if lum<0xc8 else 'P' if lum>=0xe0 else 'B'
        if line and a['stroke']=='none': role='H'
        if line and role=='L' and b>=0: role='H'
        if role=='H' and b<0: continue
        o.append((ROLE.get(k,role),b,a['p'],0))
    SH[name]=fix(o) if fix else o
    return name
def own(name,layers): SH[name]=layers; return name
BASE={0:(0,'Left button'),1:(1,'Right button'),2:(2,'Wheel, pressed'),3:(3,'Back'),4:(4,'Forward')}
DPI={5:(-1,'DPI button')}
def M(id,brand,name,shape,look,names,ids=(),b=None,only=None):
    n=dict(BASE); n.update(b or {})
    used=sorted({q[1] for q in SH[shape] if q[1]>=0}); bt=[]
    for i in range(max(used,default=-1)+1): bt.append(n.get(i,(-1,'Button %d'%(i+1))) if i in used else (-1,''))
    MD.append((id,brand,name,look,shape,bt,sorted(set(ids)),names))
swap={3:(4,'Forward'),4:(3,'Back')}
# colours: body, big buttons, small buttons, wheel / ball / light
MX='34353a 3f4046 55575e c4c7ce'; MXL='c9c9c7 d6d6d4 b4b4b2 c9ccd2'; GM='1f2024 292a2f 3b3d44 7f828a'; W='e4e5e7 eeeff1 cfd1d5 9a9da4'; GRY='3a3c41 45474d 5a5d64 8a8d94'
L='Logitech'
# --- Logitech
P_('logitech-mx-master-3s'); P_('logitech-mx-master-2s'); P_('logitech-mx-anywhere2',(5,6)); P_('logitech-mx-anywhere3'); P_('logitech-mx-vertical'); P_('logitech-mx-ergo',(6,7)); P_('logitech-m720',(5,6)); P_('logitech-m500s',(5,6))
def mm4(o): return o+[('G',7,rr(15,80,9,20,4,14))]
SH['mx-master-4']=mm4(list(SH['logitech-mx-master-3s']))
GEST={5:(-1,'Thumb button (gestures)'),6:(-1,'Button behind the wheel'),7:(-1,'Haptic panel')}
M('mx-master-4',L,'MX Master 4','mx-master-4',MX,['mx master 4'],RAT['Logitech MX Master 4'],GEST)
M('mx-master-3',L,'MX Master 3 and 3S','logitech-mx-master-3s',MX,['mx master 3'],RAT['Logitech MX Master 3']+RAT['Logitech MX Master 3S']+RAT['Logitech MX Master 3S for Business'],GEST)
M('mx-master-2',L,'MX Master and 2S','logitech-mx-master-2s','2c2f36 363a42 50545d b9bcc4',['mx master'],RAT['Logitech MX Master 2S']+RAT['Logitech MX Master'],GEST)
M('mx-anywhere-3',L,'MX Anywhere 3 and 3S','logitech-mx-anywhere3',MX,['mx anywhere 3'],RAT['Logitech MX Anywhere 3']+RAT['Logitech MX Anywhere 3S']+RAT['Logitech MX Anywhere 3B'],{5:(-1,'Button behind the wheel')})
M('mx-anywhere-2',L,'MX Anywhere 2 and 2S','logitech-mx-anywhere2','2b2e35 353941 50545d a9acb4',['mx anywhere','anywhere mx'],RAT['Logitech MX Anywhere 2']+RAT['Logitech MX Anywhere 2S'],{**swap,2:(2,'Button behind the wheel')})
M('mx-vertical',L,'MX Vertical','logitech-mx-vertical','3a3c42 45474e 5b5e66 a4a7ae',['mx vertical'],RAT['Logitech MX Vertical'],{5:(-1,'Button on top')})
M('lift',L,'Lift','logitech-mx-vertical','3d3f45 484a51 5f626a a4a7ae',['logitech lift','logi lift','lift'],lg(0xb031,0xb033),{5:(-1,'Button on top')})
own('e9',e9())
M('e9','Solakaka','E9 and E9 Pro','e9','26272b 2f3035 3a3c42 3fdc5a',['e9 pro','solakaka','e9 bt','e9'],[0x04f3026f,0x04f3026d],{**{3+i:('key',i) for i in range(7)},10:(-1,'Button 7'),11:(-1,'Button 8'),12:(-1,'Button 9'),13:(-1,'Button 10 (DPI)'),14:(-1,'Button 11 (DPI)')})  # it sends the numbers 0 to 6 as it comes; what 7, 8 and 9 send its maker says in two ways
M('mx-ergo',L,'MX Ergo','logitech-mx-ergo','303238 3b3d44 53565e 5b6a80',['mx ergo'],RAT['Logitech MX Ergo'],{5:(-1,'Precision button')})
M('m720',L,'M720 Triathlon','logitech-m720','2e3138 393d45 565a63 9da1aa',['m720','triathlon'],RAT['Logitech M720'],{8:(-1,'Switch button')})
own('m650',ambi(w=104,waist=97,back=106,yb=182,side=2,dpi=1)); own('basic',ambi(w=112,waist=104,back=113,length=380,yb=176,side=0,dpi=0)); own('basic5',ambi(w=106,waist=98,back=110,length=380,yb=176,side=2,dpi=0))
own('pebble',[('B',-1,spline(mirror([(0,0),(60,2),(92,24),(104,90),(106,200),(104,300),(90,366),(58,390),(0,392)])))]+[('P',0,'M-260 -60L0 -60L0 186L-260 186Z',1),('P',1,'M260 -60L0 -60L0 186L260 186Z',1)]+wheel(80,18,44,4))
M('m650',L,'Signature M650 and M750','m650',GRY,['m650','m750','m550'],[],{5:(-1,'Button behind the wheel')})
M('m585',L,'M585, M590 and M510','basic5','35373d 404249 5a5d65 9a9da5',['m585','m590','m510','m545','m705','m310'],RAT['Logitech M585/M590']+RAT['Logitech M545']+RAT['Logitech M705']+RAT['Logitech Marathon M705'])
M('m185',L,'M185, M325, B100 and the like','basic','2d2f34 3a3c42 50535b 8a8d94',['m185','m325','m235','m170','m220','m330','m90','b100','m100','m105','m110','m280','m317'],RAT['Logitech M325']+lg(0x4038,0x4054,0x4055,0xc05a,0xc05b,0xc06c))
M('pebble',L,'Pebble M350','pebble',W,['pebble','m350','m340'],lg(0x4080))
M('m500s',L,'M500s','logitech-m500s','2c2e33 383a40 53565d 8f929a',['m500'],RAT['Logitech M500s'])
own('m575',thumbball()); own('m570',thumbball())
M('ergo-m575',L,'Ergo M575 and M570','m575','33353a 3f4147 575a61 3f6fb5',['m575','m570'],RAT['Logitech M570']+lg(0x1028,0xb027,0x4096))
P_('logitech-g502',(9,10)); P_('logitech-g502-x',(6,7)); P_('logitech-g102-g203'); P_('logitech-g-pro-wireless',(5,)); P_('logitech-g-pro-x-wireless-superlight'); P_('logitech-g403'); P_('logitech-g402'); P_('logitech-g600',(3,4)); P_('logitech-g604',(11,12)); P_('logitech-g303-se'); P_('logitech-g705'); P_('logitech-g900',(9,10)); P_('logitech-g700',(11,12)); P_('logitech-g500',(6,7)); P_('logitech-mx518'); P_('logitech-g300'); P_('logitech-g9',(6,7,5))
S5={5:(-1,'Sniper button'),6:(-1,'DPI down'),7:(-1,'DPI up'),8:(-1,'Button behind the wheel')}
M('g502',L,'G502 Hero, Lightspeed and Proteus','logitech-g502','1d1e21 292a2e 3f4147 3f9fe0',['g502'],RAT['Logitech G502 Hero']+RAT['Logitech G502 Hero Wireless']+RAT['Logitech G502 Proteus Core']+RAT['Logitech G502 Proteus Spectrum'],S5)
M('g502-x',L,'G502 X and X Plus','logitech-g502-x',GM,['g502 x'],RAT['Logitech G502 X']+RAT['Logitech G502 X Wireless']+RAT['Logitech G502 X PLUS'],{4:(-1,'Sniper button'),5:(4,'Forward'),8:(-1,'Button behind the wheel'),9:(-1,'DPI up'),10:(-1,'DPI down')})
M('superlight',L,'G Pro X Superlight 1 and 2','logitech-g-pro-x-wireless-superlight',W,['superlight','pro x 2','superstrike','g pro x3','pro x wireless'],RAT['Logitech G Pro X Wireless Superlight']+lg(0xc09b,0x40a9))
M('g-pro-wireless',L,'G Pro Wireless','logitech-g-pro-wireless',GM,['pro wireless','g pro'],RAT['Logitech G Pro Wireless'],{6:(-1,'Right side, back'),7:(-1,'Right side, forward')})
M('g203',L,'G203, G102 and G Pro','logitech-g102-g203',GM,['g203','g102','g103','pro gaming mouse'],RAT['Logitech Gaming Mouse G102/G103/G203']+RAT['Logitech Gaming Mouse G Pro'],DPI)
own('g305',ambi(w=100,waist=92,back=104,length=386,yb=188,side=2,dpi=1))
M('g305',L,'G305 and G304','g305','202125 2a2c31 3f4148 c9ccd2',['g305','g304','g309'],RAT['Logitech Gaming Mouse G305'],DPI)
M('g403',L,'G403, G603 and G703','logitech-g403',GM,['g403','g603','g703'],sum((RAT[k] for k in RAT if re.search('G403|G603|G703',k)),[]),DPI)
M('g402',L,'G402 Hyperion Fury','logitech-g402','1d1e21 292a2e 3f4147 3f9fe0',['g402'],RAT['Logitech G402 Gaming Mouse'],S5)
M('g600',L,'G600','logitech-g600','24252a 303238 474a52 7f828a',['g600'],RAT['Logitech G600'],{5:(-1,'Ring finger button'),6:(-1,'G7'),7:(-1,'G8'),**{i:(-1,'G%d'%(i+1)) for i in range(8,20)}})
M('g604',L,'G604 and G602','logitech-g604',GM,['g604','g602'],RAT['Logitech G604']+RAT['Logitech G602'],{3:(3,'G4, Back'),4:(4,'G5, Forward'),5:(-1,'G6'),6:(-1,'G7'),7:(-1,'G8'),8:(-1,'G9'),9:(-1,'DPI down'),10:(-1,'DPI up')})
M('g900',L,'G903 and G900','logitech-g900',GM,['g903','g900'],sum((RAT[k] for k in RAT if re.search('G90[03]',k)),[]),{5:(-1,'Right side, back'),6:(-1,'Right side, forward'),7:(-1,'DPI down'),8:(-1,'DPI up')})
M('g303',L,'G303 and G302','logitech-g303-se',GM,['g303','g302'],sum((RAT[k] for k in RAT if re.search('G30[23]',k)),[]),{**swap,**DPI})
M('g705',L,'G705 Aurora','logitech-g705',W,['g705'],RAT['Logitech G705'],DPI)
M('g700',L,'G700 and G700s','logitech-g700',GM,['g700'],sum((RAT[k] for k in RAT if 'G700' in k),[]),{3:(-1,'G4'),4:(-1,'G5'),5:(-1,'G6'),6:(-1,'G7'),7:(-1,'G8'),8:(-1,'G9'),9:(-1,'G10'),10:(-1,'Button behind the wheel')})
M('g500',L,'G500, G500s and G5','logitech-g500',GM,['g500','g5 '],sum((RAT[k] for k in RAT if re.search('G500|G5$',k)),[]),{5:(-1,'Middle side button'),8:(-1,'DPI up'),9:(-1,'DPI down')})
M('mx518',L,'MX518','logitech-mx518','4a4e57 565b65 2a2c31 8f929a',['mx518','mx510'],RAT['MX518'],{5:(-1,'DPI down'),6:(-1,'DPI up'),7:(-1,'Button behind the wheel')})
M('g300',L,'G300 and G300s','logitech-g300',GM,['g300'],RAT['Logitech G300'],{3:(-1,'G4'),4:(-1,'G5'),5:(-1,'G6'),6:(-1,'G7'),7:(-1,'G9'),8:(-1,'G8')})
M('g9',L,'G9 and G9x','logitech-g9',GM,['g9x','g9 '],sum((RAT[k] for k in RAT if 'G9 ' in k+' ' or 'G9x' in k),[]),{8:(-1,'DPI down'),9:(-1,'DPI up')})
# --- Apple
own('magic',magic()); own('trackpad',trackpad()); own('mighty',mighty()); own('promouse',mighty(False)); own('puck',puck()); own('laptop-pad',laptop_pad())
A='Apple'; AW='f1f2f4 f6f7f9 cfd1d5 b0b3b9'; AB='26272a 2c2d31 3c3e43 6a6d74'
SQ={2:(2,'Little ball, pressed'),3:(3,'Both sides squeezed')}
M('magic-mouse',A,'Magic Mouse','magic',AW,['magic mouse'],[0x05ac030d,0x05ac0269,0x004c0269,0x05ac0323,0x004c0323])
M('magic-mouse-black',A,'Magic Mouse, black','magic',AB,[])
M('mighty-mouse',A,'Mighty Mouse','mighty',AW,['mighty mouse','apple optical usb mouse','apple mouse'],[0x05ac0304,0x05ac030c],SQ)
M('pro-mouse',A,'Pro Mouse','promouse','e9ebee eff1f3 cfd1d5 b0b3b9',['pro mouse'],[0x05ac0302,0x05ac0306])
M('pro-mouse-black',A,'Pro Mouse, black','promouse',AB,[])
M('puck',A,'iMac mouse, the round one','puck','dfe3e8 3f8fb0 cfd1d5 b0b3b9',[],[0x05ac0301])
M('magic-trackpad',A,'Magic Trackpad','trackpad','e6e7ea eeeff2 cfd1d5 b0b3b9',['magic trackpad'],[0x05ac0265,0x004c0265,0x05ac030e,0x05ac0324,0x004c0324])
M('magic-trackpad-black',A,'Magic Trackpad, black','trackpad',AB,[])
M('macbook-pad',A,"A MacBook's trackpad",'laptop-pad','3a3b3f 404145 cfd1d5 b0b3b9',['internal keyboard / trackpad','apple internal'],[0x05ac030a,0x05ac030b])
# --- Razer
R='Razer'; RB='1c1d1f 262729 3a3c40 44d62c'
own('deathadder',ergo(dpi=0)); own('deathadder-elite',ergo(dpi=2)); own('deathadder-mini',ergo(dpi=1,scale=.96)); own('deathadder-v3',ergo(dpi=0,yb=200))
SNIPE=[('S',7,rr(-118,142,22,34,6,-24))]
own('basilisk',ergo(rest=True,dpi=2,extra=SNIPE)); own('basilisk-x',ergo(rest=True,dpi=1)); own('basilisk-v3',ergo(rest=True,dpi=2,extra=SNIPE+[('A',-1,tube([(-118,350),(-60,392),(6,402),(70,388),(104,330)],[2,5,6,5,2]))]))
VP=dict(w=100,waist=88,back=100,yb=196,side=2)
own('viper',ambi(**VP,dpi=0)); own('viper-mini',ambi(w=98,waist=86,back=98,length=378,yb=186,side=2,dpi=1)); own('viper-both',ambi(**VP,both=True,dpi=1)); own('lancehead',ambi(w=104,waist=90,back=106,yb=194,side=2,both=True,dpi=2))
own('cobra',ambi(w=100,waist=90,back=102,length=372,yb=182)); own('orochi',ambi(w=98,waist=92,back=100,length=350,yb=172)); own('abyssus',ambi(w=104,waist=96,back=106,length=376,yb=184,side=0,dpi=0))
own('naga',ergo(side=0,dpi=2,extra=pad(3,4,5))); own('naga-6',ergo(side=0,dpi=2,extra=pad(3,2,5,y0=190,rh=40)))
own('naga-left',flipped(ergo(side=0,dpi=2,extra=pad(3,4,5))))
own('proclick',ergo(side=2,dpi=1,yb=190)); own('proclick-v2',ergo(rest=True,side=2,dpi=1,yb=190)); own('proclick-vertical',upright())
M('deathadder',R,'DeathAdder Essential, Chroma and 2013','deathadder',RB,['deathadder'],rz(r'DEATHADDER(?!_(V[234]|ELITE)).*'))
M('deathadder-elite',R,'DeathAdder Elite, V2 and V2 Pro','deathadder-elite',RB,['deathadder elite','deathadder v2'],rz(r'DEATHADDER_ELITE',r'DEATHADDER_V2(?!_(MINI|LITE)).*'),{5:(-1,'DPI up'),6:(-1,'DPI down')})
M('deathadder-mini',R,'DeathAdder V2 Mini and Lite','deathadder-mini',RB,['deathadder v2 mini','deathadder v2 lite'],rz(r'DEATHADDER_V2_(MINI|LITE)'),DPI)
M('deathadder-v3',R,'DeathAdder V3 and V4 Pro','deathadder-v3',RB,['deathadder v3','deathadder v4'],rz(r'DEATHADDER_V[34].*'))
M('basilisk',R,'Basilisk, V2 and Ultimate','basilisk',RB,['basilisk'],rz('BASILISK(?!_(V3|X_|ESS|MOB)).*'),{5:(-1,'DPI up'),6:(-1,'DPI down'),7:(-1,'Sniper button')})
M('basilisk-v3',R,'Basilisk V3, V3 Pro and Mobile','basilisk-v3',RB,['basilisk v3','basilisk mobile'],rz('BASILISK_(V3(?!_X)|MOB).*'),{5:(-1,'Wheel mode button'),6:(-1,'DPI button'),7:(-1,'Sniper button')})
M('basilisk-x',R,'Basilisk X, V3 X and Essential','basilisk-x',RB,['basilisk x','basilisk v3 x','basilisk essential'],rz('BASILISK_(X_|V3_X|ESS).*'),DPI)
M('viper',R,'Viper V2, V3 and V4 Pro','viper',RB,['viper v2','viper v3','viper v4'],rz(r'VIPER_V[234].*'))
M('viper-mini',R,'Viper Mini','viper-mini',RB,['viper mini'],rz(r'VIPER_MINI.*'),DPI)
RS={5:(-1,'Right side, back'),6:(-1,'Right side, front'),7:(-1,'DPI button')}
M('viper-ultimate',R,'Viper, Ultimate and 8K','viper-both',RB,['viper'],rz(r'VIPER(?!_(V[234]|MINI)).*'),RS)
NG={3:(-1,'DPI up'),4:(-1,'DPI down'),**{i+4:(-1,'Side button %d'%i) for i in range(1,13)}}
M('naga',R,'Naga, Trinity, X, V2 and Pro','naga',RB,['naga'],rz(r'NAGA(?!_(HEX|LEFT)).*'),NG)
M('naga-left',R,'Naga Left-Handed','naga-left',RB,['naga left'],rz(r'NAGA_LEFT.*'),NG)
M('naga-hex',R,'Naga Hex','naga-6',RB,['naga hex'],rz('NAGA_HEX.*'),NG)
M('cobra',R,'Cobra and Cobra Pro','cobra',RB,['cobra'],rz('COBRA.*'),DPI)
M('orochi',R,'Orochi V2 and Atheris','orochi',RB,['orochi','atheris'],rz('OROCHI.*','ATHERIS.*'),DPI)
M('mamba',R,'Mamba and Imperator','deathadder-elite',RB,['mamba','imperator'],rz('MAMBA.*','IMPERATOR'),{5:(-1,'DPI up'),6:(-1,'DPI down')})
M('lancehead',R,'Lancehead, Diamondback, Taipan and Ouroboros','lancehead',RB,['lancehead','diamondback','taipan','ouroboros'],rz('LANCEHEAD.*','DIAMONDBACK.*','TAIPAN','OUROBOROS'),{5:(-1,'Right side, back'),6:(-1,'Right side, front'),7:(-1,'DPI up'),8:(-1,'DPI down')})
M('abyssus',R,'Abyssus','abyssus',RB,['abyssus','salmosa'],rz('ABYSSUS.*'))
M('pro-click',R,'Pro Click','proclick',W,['pro click'],rz(r'PRO_CLICK_(WIRED|RECEIVER)'),DPI)
M('pro-click-v2',R,'Pro Click V2','proclick-v2',W,['pro click v2'],rz(r'PRO_CLICK_V2_WIRE.*'),DPI)
M('pro-click-vertical',R,'Pro Click V2 Vertical','proclick-vertical','2a2b2e 333438 484a50 7f828a',['pro click v2 vertical'],rz(r'PRO_CLICK_V2_VERT.*'),DPI)
M('pro-click-mini',R,'Pro Click Mini','orochi',W,['pro click mini'],rz(r'PRO_CLICK_MINI.*'),DPI)
# --- Microsoft
MS='Microsoft'
own('intelli',ergo(side=2,dpi=0,yb=180)); own('surface',[('B',-1,spline(mirror([(0,0),(58,1),(92,18),(102,80),(103,200),(101,310),(88,370),(54,390),(0,392)])))]+[('P',0,'M-260 -60L0 -60L0 172L-260 172Z',1),('P',1,'M260 -60L0 -60L0 172L260 172Z',1)]+wheel(78,16,42,4))
own('arc',[('B',-1,rr(0,200,190,400,34)),('P',0,'M-260 -60L0 -60L0 176L-260 176Z',1),('P',1,'M260 -60L0 -60L0 176L260 176Z',1)])
own('sculpt',[('B',-1,spline([(0,0),(60,4),(112,40),(140,110),(146,190),(132,270),(90,336),(20,358),(-60,348),(-122,300),(-148,226),(-138,160),(-110,110),(-100,60),(-60,14)])),('G',-1,spline([(-140,170),(-112,150),(-84,190),(-80,250),(-104,290),(-136,256)]))]+mains(170,30)+wheel(76)+[('A',3,rr(-96,120,22,30,6,-20)),('S',5,rr(0,142,22,30,6))])
M('surface-mouse',MS,'Surface and Modern Mobile Mouse','surface','c9cbd0 d6d8dc b4b7bd 8f929a',['surface mobile','modern mobile','surface mouse','designer mouse','bluetooth mouse'])
M('arc-mouse',MS,'Surface Arc Mouse','arc','c4c6cc d2d4d9 b4b7bd 8f929a',['arc mouse','arc touch'])
M('intellimouse',MS,'IntelliMouse','intelli','dfe0e3 e9eaec b9bcc2 c0392b',['intellimouse','pro intellimouse'])
M('sculpt',MS,'Sculpt Ergonomic Mouse','sculpt','26272b 313338 474a52 3d7fd6',['sculpt'],[],{3:(3,'Back'),5:(-1,'Windows button')})
# --- the others
CO='1d1e21 28292d 3d3f45 e9c62b'
own('scimitar',ambi(w=108,waist=100,back=112,length=390,yb=184,side=0,dpi=2,extra=pad(3,4,5))); own('m65',ergo(side=2,dpi=2,extra=[('A',7,rr(-108,176,18,44,6,-6))]))
E12={3:(-1,'DPI up'),4:(-1,'DPI down'),**{i+4:(-1,'Side button %d'%i) for i in range(1,13)}}
M('scimitar','Corsair','Scimitar','scimitar',CO,['scimitar'],[],E12)
M('m65','Corsair','M65 and Nightsabre','m65',CO,['m65','nightsabre'],[],{5:(-1,'DPI up'),6:(-1,'DPI down'),7:(-1,'Sniper button')})
M('corsair-5','Corsair','Harpoon, Katar and Ironclaw','deathadder',CO,['harpoon','katar','ironclaw','dark core','sabre'],[],DPI)
P_('steelseries-rival310'); P_('steelseries-rival600'); P_('steelseries-sensei310'); P_('steelseries-senseiten')
SS='SteelSeries'; SC='222327 2d2e33 42444b ef6a2f'
own('aerox5',ergo(side=2,dpi=1,extra=[('S',6,tube([(-104,64),(-104,88),(-101,112)],[7,11,7])),('S',7,rr(-88,232,12,40,5,-6)),('S',8,rr(-80,206,12,18,5))]))
own('aerox9',ergo(side=0,dpi=2,extra=pad(3,4,5)))
M('rival',SS,'Rival, Rival 3 and Aerox 3','steelseries-rival310',SC,['rival','aerox 3','prime'],sum((RAT[k] for k in RAT if re.search('SteelSeries Rival($|.*(100|310))',k)),[]),DPI)
M('rival-600',SS,'Rival 600 and 650','steelseries-rival600',SC,['rival 600','rival 650'],RAT['SteelSeries Rival 600']+RAT['SteelSeries Rival 650 Wireless'],{5:(-1,'Front side button'),6:(-1,'DPI button')})
M('sensei',SS,'Sensei 310 and Ten','steelseries-sensei310',SC,['sensei'],RAT['SteelSeries Sensei 310']+[0x10381832]+RAT['SteelSeries Sensei Raw'],{5:(-1,'Right side, back'),6:(-1,'Right side, forward'),7:(-1,'DPI button')})
M('aerox-9',SS,'Aerox 9','aerox9',SC,['aerox 9'],[],E12)
M('aerox-5',SS,'Aerox 5 and Rival 5','aerox5',SC,['aerox 5','rival 5'],[],{5:(-1,'DPI button'),6:(-1,'Front side button'),7:(-1,'Lower side button'),8:(-1,'Side paddle')})
P_('asus-rog-gladius2-origin',(3,4)); P_('asus-rog-chakram-x',(3,4)); 
M('asus','ASUS','ROG Gladius, Keris, Strix, TUF','asus-rog-gladius2-origin','222327 2e2f35 44474e d63b3b',['gladius','keris','strix impact','strix carry','harpe','pugio','tuf gaming m'],sum((RAT[k] for k in RAT if k.startswith('ASUS') and not re.search('Chakram|Spatha|Omni|Buzzard',k)),[]),{3:(-1,''),4:(-1,''),6:(3,'Back'),7:(4,'Forward'),5:(-1,'DPI button')})
M('chakram','ASUS','ROG Chakram','asus-rog-chakram-x','222327 2e2f35 44474e d63b3b',['chakram'],sum((RAT[k] for k in RAT if 'Chakram' in k),[]),{5:(-1,'DPI button'),**{i:(-1,'Side button %d'%(i-5)) for i in range(6,10)},**{i:(-1,'Joystick %d'%(i-9)) for i in range(10,14)}})
P_('glorious-model-o'); P_('glorious-model-d')
M('model-o','Glorious','Model O and I','glorious-model-o',GM,['model o','model i'],RAT['Glorious Model O/O-']+RAT['Glorious Model O Eternal'],{**swap,**DPI})
M('model-d','Glorious','Model D','glorious-model-d',GM,['model d'],RAT['Glorious Model D'],{**swap,**DPI})
def kone(o): return [q for q in o if q[1] not in(0,1)][:2]+[('P',0,'M100 0L256 0L256 188L100 188Z',1),('P',1,'M400 0L258 0L258 188L400 188Z',1)]+[q for q in o if q[1] not in(0,1)][2:]
P_('roccat-kone-pure',(),kone)
M('kone','Roccat','Kone','roccat-kone-pure','222327 2e2f35 44474e 3f9fe0',['kone'],sum((RAT[k] for k in RAT if 'Kone' in k),[]),{**swap,7:(-1,'DPI up'),8:(-1,'DPI down')})
own('haste',ambi(w=102,waist=90,back=104,length=392,yb=192))
M('pulsefire','HyperX','Pulsefire Haste, Core and Surge','haste','1f2023 292a2e 3e4046 e0334b',['pulsefire'],[],DPI)
own('zowie-ec',ergo(dpi=0,yb=188)); own('zowie-fk',ambi(w=98,waist=88,back=100,yb=188,dpi=0))
M('zowie-ec','Zowie','EC1, EC2 and EC3','zowie-ec','232427 2c2d31 3c3e43 b9433f',['zowie ec','ec1','ec2','ec3'])
M('zowie-fk','Zowie','FK, S and ZA','zowie-fk','232427 2c2d31 3c3e43 b9433f',['zowie','benq'])
own('kensington',bigball()); own('slimblade',bigball(ring=False)); own('orbit',orbit()); own('orbit-plain',[q for q in orbit(196) if q[0]!='T']); own('ergoball',ergoball()); own('ergoball-tilt',ergoball(True)); own('smallball',smallball()); own('smallball-2',smallball(0))
BB={2:(2,'Top left button'),3:(3,'Top right button')}; K='Kensington'
def kn(*p): return [0x047d0000|x for x in p]
M('expert',K,'Expert Mouse','kensington','2a2c30 35373c 3f4147 2b3f63',['expert mouse','kensington expert','expert wireless'],kn(0x1002,0x1005,0x1006,0x1014,0x1015,0x1020,0x1021,0x8018,0x8019),BB)
M('slimblade',K,'SlimBlade and SlimBlade Pro','slimblade','35373c 404248 4a4c53 a3262e',['slimblade'],kn(0x2041,0x80d4,0x80d5,0x80d6,0x80d7),BB)
M('orbit',K,'Orbit with the scroll ring','orbit','2a2c30 35373c 3f4147 2b5fa8',['orbit','kensington'],kn(0x2048))
M('orbit-plain',K,'Orbit','orbit-plain','3a3c42 404248 55575e 7f8fb0',['orbit optical','orbit wireless'],kn(0x1003,0x1009,0x1016,0x1022))
EB={5:(-1,'Lower left button'),6:(-1,'Lower right button'),7:(-1,'Button over the ball')}
M('pro-fit',K,'Pro Fit Ergo Vertical and TB675','ergoball-tilt','26282c 303237 474a51 8d2f36',['pro fit ergo vertical','tb675'],kn(0x8068),EB)
M('tb550',K,'Pro Fit Ergo TB450 and TB550','ergoball','26282c 303237 474a51 8d2f36',['tb450','tb550','pro fit ergo'])
own('trackman',thumbball(200,0)); own('marble',marble())
M('marble',L,'Trackman Marble','marble','565a63 6d727c 82878f 9c2730',['trackman marble','usb trackball','marble mouse'],lg(0xc408,0xc402))
M('trackman',L,'Trackman Wheel and Cordless Trackball','trackman','6d727c 7a7f89 8c919a 9c2730',['trackman','cordless trackball'],lg(0xc401,0xc403,0xc404,0xc508))
EL='Elecom'; EK='1f2023 292a2e 3b3d43 a3262e'
def el(*p): return [0x056e0000|x for x in p]
FN={5:(-1,'Fn1'),6:(-1,'Fn2'),7:(-1,'Fn3')}
own('huge',fingerball()); own('deft',fingerball('deft')); own('explorer',fingerball('explorer')); own('classic-ball',fingerball('classic')); own('exg',thumbball(204,2)+[('S',5,rr(-104,132,34,15,6,-28))]); own('exg-left',flipped(thumbball(204,2)+[('S',5,rr(-104,132,34,15,6,-28))]))
M('huge',EL,'HUGE and HUGE Plus','huge',EK,['huge','m-ht1'],el(0x010c,0x010d,0x011c,0x019b,0x01aa,0x01ab,0x01ac),FN)
M('deft',EL,'DEFT and DEFT Pro','deft',EK,['deft','m-dt1','m-dt2','m-dpt1'],el(0x00fe,0x00ff,0x018d,0x0131,0x0132,0x0133),FN)
M('ex-g',EL,'EX-G and EX-G Pro','exg',EK,['ex-g','m-xt1','m-xt2','m-xt3','m-xpt1','elecom trackball'],el(0x00f1,0x00f2,0x00f9,0x00fa,0x00fb,0x018f,0x00fc,0x018c,0x0128,0x0129,0x0130),{5:(-1,'Fn')})
M('ex-g-left',EL,'EX-G, left hand','exg-left',EK,['m-xt4'],el(0x00fd,0x018e),{5:(-1,'Fn')})
M('bitra',EL,'bitra and other small ones','smallball',EK,['bitra','m-mt1','m-mt2','m-mf1'])
PL='Ploopy'; PC='26272b 34363b 4b4e56 2f6fd0'
def pl(*p): return [0x50430000|x for x in p]
own('adept',adept())
M('ploopy-adept',PL,'Adept','adept',PC,['ploopy adept','madromys'],pl(0x5c47),{2:(2,'Top right, inner'),3:(3,'Top left, outer'),4:(4,'Top right, outer'),5:(-1,'Top left, inner')})
M('ploopy-classic',PL,'Classic','classic-ball',PC,['ploopy classic','classic trackball'],pl(0x5442),{3:(3,'Back'),4:(4,'Forward')})
M('ploopy-thumb',PL,'Thumb','m575',PC,['ploopy thumb','thumb trackball'],pl(0x5c46))
M('ploopy-mini',PL,'Trackball Mini','classic-ball',PC,['trackball mini'],pl(0x1eab))
own('ltrac',ltrac()); own('gameball',gameball())
TB='Trackballs'  # shown among the smaller brands, see BRANDS
M('ltrac',TB,'CST and X-keys L-Trac','ltrac','2a2b2e 35373b 3a3c41 b3262e',['l-trac','ltrac','x-keys','cst'],[],{2:(2,'Button over the ball'),5:(-1,'Wheel, pressed')},)
M('gameball',TB,'GameBall','gameball','1c1d20 27282c 3a3c42 e0592b',['gameball'],[],{5:(-1,'Settings button'),6:(-1,'Precision button')})
M('trackball-explorer','Microsoft','Trackball Explorer','explorer','8a8f99 a3a8b1 7a7f89 c0392b',['trackball explorer'],[0x045e0024])
M('trackball-optical','Microsoft','Trackball Optical','m575','8a8f99 a3a8b1 7a7f89 c0392b',['trackball optical'],[0x045e0023])
M('protoarc',TB,'ProtoArc, Nulea, Seenda and the like','exg','2b2d31 36383d 51545c 4a78c8',['protoarc','nulea','seenda','em01','em03','em04','em05','m501'],[],{5:(-1,'DPI button')})
M('perixx',TB,'Perixx, Sanwa and Adesso','exg','232428 2e3035 474a52 2f6fd0',['perimice','sanwa','adesso','imouse t'],[],{5:(-1,'DPI button')})
own('roller',roller())
M('rollermouse','Contour','RollerMouse','roller','1f2023 2a2b2f 40424a 9a9da4',['rollermouse'],[0x0b330401,0x0b330700,0x0b331000],{3:(3,'Copy'),4:(4,'Paste'),5:(-1,'Roller, pressed'),6:(-1,'Double-click')})
own('evoluent',upright(three=True)); own('evoluent-left',upright(three=True,left=True)); own('upright-left',upright(left=True)); own('upright',upright())
EV={2:(2,'Middle finger'),3:(3,'Thumb, lower'),4:(4,'Thumb, upper'),5:(-1,'Wheel, pressed'),6:(-1,'Pointer speed')}
M('evoluent','Evoluent','VerticalMouse 3, 4, C and D','evoluent','3a3c42 4a4d55 62656e a4a7ae',['evoluent','verticalmouse'],[0x1a7c0068,0x1a7c0168,0x1a7c0191,0x1a7c0195],EV)
M('evoluent-left','Evoluent','VerticalMouse, left hand','evoluent-left','3a3c42 4a4d55 62656e a4a7ae',['verticalmouse left'],[],EV)
P_('marsgaming-mm4')
RD='1f2023 2a2b2f 40424a d8323c'
M('redragon','Redragon','M908 Impact and M913','scimitar',RD,['redragon','m908','m913'],[],E12)
M('mm4','Mars Gaming','MM4','marsgaming-mm4','242529 303136 474a52 d8323c',['mars gaming','mm4'],RAT['Mars Gaming MM4'],{3:(-1,'Side button 1'),4:(-1,'Side button 2'),5:(-1,'Side button 3'),**{i:(-1,'Side button %d'%(i-6)) for i in range(10,19)},6:(-1,'Front button'),7:(-1,'DPI down'),8:(-1,'DPI up'),9:(-1,'Thumb button')})
# --- the light ones many players have (csdb.gg and prosettings.net, Dec 2026)
own('light',ambi(w=98,waist=88,back=100,length=386,yb=190,side=2,dpi=0)); own('light-ergo',ergo(dpi=0,yb=192,scale=.97)); own('light-holes',ambi(w=98,waist=86,back=100,length=386,yb=190,side=2,dpi=0,extra=holes()))
own('mouse-dpi',ambi(w=98,waist=88,back=100,length=386,yb=190,side=2,dpi=1)); own('holes-dpi',ambi(w=98,waist=86,back=100,length=386,yb=190,side=2,dpi=1,extra=holes(244)))
own('g8',ergo(dpi=2,extra=[('S',7,tube([(-104,58),(-104,82),(-102,106)],[7,11,7]))]))
own('trackpoint',[('B',-1,rr(0,60,380,120,14)),('P',0,rr(-116,60,136,70,10)),('S',2,rr(0,60,84,70,10)),('P',1,rr(116,60,136,70,10)),('L',-1,'M-24 60L24 60')])
M('superlight-dex',L,'G Pro X Superlight 2 Dex','light-ergo',GM,['superlight 2 dex','dex'])
M('g100s',L,'G100s and G90','abyssus',GM,['g100','g90 '],lg(0xc247))
M('pop',L,'POP Mouse and POP Icon','pebble','f2c84b f5d36b 2b2d31 2b2d31',['pop mouse','pop icon'],lg(0xb030))
LK='1f2023 292a2e 3d3f45 7f828a'
M('pulsar','Pulsar','X2, X2H and FS-1','light',LK,['pulsar','pulsar x2'],[])
M('pulsar-xlite','Pulsar','Xlite and ZywOo','light-ergo',LK,['xlite','zywoo'])
M('lamzu','Lamzu','Atlantis, Maya and Inca','light','e4e5e7 eeeff1 cfd1d5 9a9da4',['lamzu','atlantis','maya'])
M('lamzu-thorn','Lamzu','Thorn','light-ergo',LK,['thorn'])
M('wlmouse','WLMouse','Beast X','light-holes','2b2c30 36383d 4a4d55 9a9da4',['wlmouse','beast x'])
M('finalmouse','Finalmouse','UltralightX, Starlight and Ultralight 2','light-holes','e4e5e7 eeeff1 cfd1d5 9a9da4',['finalmouse','ultralight','starlight'])
M('vaxee','VAXEE','XE, NP-01 and ZYGEN','light',LK,['vaxee','zygen','np-01'])
M('vaxee-ergo','VAXEE','E1 and OUTSET AX','light-ergo',LK,['outset','vaxee e1'])
M('endgame','Endgame Gear','OP1 and XM2','light',LK,['endgame gear','op1','xm1','xm2'])
M('light-other','Light gaming mice','Ninjutso, Hitscan, ATK, VXE and the like','light',LK,['ninjutso','sora','hitscan','hyperlight','atk ','vxe','vgn','dragonfly','dareu','darmoshark','ajazz','mchose','incott','scyrox','sprime','fantech','g-wolves','hati','waizowl','rapoo'],[],None)
M('attack-shark','Light gaming mice','Attack Shark X3, X6 and R1','mouse-dpi',LK,['attack shark'],[],DPI)
M('xtrfy','Cherry Xtrfy','M4, M8 and MZ1','holes-dpi',LK,['xtrfy'],[],DPI)
M('model-o-pro','Glorious','Series One and Model O 2','light',GM,['series one','model o 2'])
# --- what stands beside most computers (linux-hardware.org, 332,025 computers, Dec 2026)
own('office',ambi(w=100,waist=96,back=106,length=370,yb=172,side=0,dpi=0)); own('office-dpi',ambi(w=100,waist=94,back=104,length=372,yb=176,side=2,dpi=1))
OF='26272a 2e3034 3f4147 6d7078'
M('dell','Dell','MS116, MS3320 and the like','office',OF,['dell','ms116'],[0x413c301a])
M('hp','HP','Optical Mouse','office',OF,['hp usb','hp optical','hp wireless','hewlett'],[0x03f0094a,0x03f0134a,0x04614d0f])
M('hp-5','HP','Comfort Mouse, 900 series','office-dpi',OF,['hp 5-button','hp comfort','hp 93','hp 43'],[],DPI)
M('lenovo','Lenovo','Optical Mouse','office',OF,['lenovo'],[0x17ef608d,0x17ef6019])
M('trackpoint','Lenovo','ThinkPad TrackPoint','trackpoint','2a2b2e 35363a 4a4c52 d5232e',['trackpoint'],[],{2:(2,'Middle button')})
M('ms-basic','Microsoft','Basic Optical and Wheel Mouse','office',W,['basic optical','wheel mouse optical','microsoft 3-button'],[0x045e00cb,0x045e0040])
M('genius','Genius','DX-110, DX-120 and NetScroll','office',OF,['genius','netscroll'],[0x0458003a,0x04580186])
M('a4tech','A4Tech','OP-620, Bloody and the like','office-dpi',OF,['a4tech','bloody'],[0x09da000a,0x09dac10a],DPI)
M('trust','Trust','Office and GXT','office-dpi',OF,['trust','gxt'],[],DPI)
M('cherry','Cherry','MC, MW and Stream','office-dpi',OF,['cherry'],[],DPI)
M('amazon','Amazon','Basics mouse','office',OF,['amazon'])
M('delux','Delux','M618 and Seeker, upright','upright','26272b 313338 474a52 3d7fd6',['delux','m618','seeker'],[],{5:(-1,'DPI button')})
M('swiftpoint','Swiftpoint','Z and Z2','g8',LK,['swiftpoint'],[],{5:(-1,'DPI up'),6:(-1,'DPI down'),7:(-1,'Front side button')})
M('cooler-master','Cooler Master','MM711, MM710 and MM720','holes-dpi',LK,['cooler master','mm710','mm711','mm720','mm731'],[],DPI)
M('msi','MSI','Clutch','deathadder-mini','1f2023 292a2e 3e4046 e0334b',['msi','clutch gm'],[],DPI)
# --- without a brand
G='Other mice'
own('gen2',ambi(w=96,waist=88,back=98,length=372,yb=176,side=0,dpi=0)); own('gen5',ambi(dpi=0)); own('gen6',ergo()); own('gen8',ergo(dpi=2,extra=[('S',7,tube([(-104,58),(-104,82),(-102,106)],[7,11,7]))]))
own('gen12',ambi(w=108,waist=100,back=112,length=390,yb=184,side=0,dpi=2,extra=pad(3,4,5)))
own('gen1',ambi(w=96,waist=88,back=98,length=372,yb=176,side=0,dpi=0)[:1]+[('H',0,'M-260 -60L260 -60L260 460L-260 460Z',1)])
M('generic-3',G,'Two buttons and a wheel','gen2',GRY,[])
M('generic-5',G,'With two side buttons','gen5',GRY,[],RAT.get('Etekcity Scroll Alpha',[]))
M('generic-6',G,'With side buttons and a DPI button','gen6',GRY,[],[0x258a0027,0x258a0029,0x258a0051,0x258a1007,0x258a0012],DPI)
M('generic-8',G,'With eight buttons','gen8',GRY,[],[],{5:(-1,'DPI up'),6:(-1,'DPI down'),7:(-1,'Front side button')})
M('generic-12',G,'With twelve buttons for the thumb','gen12',GRY,[],[],E12)
M('generic-vertical',G,'An upright mouse','upright',GRY,['vertical','anker'],[],{5:(-1,'DPI button')})
M('generic-vertical-left',G,'An upright mouse, left hand','upright-left',GRY,[],[],{5:(-1,'DPI button')})
M('generic-ball',G,'A trackball for the thumb','m575',GRY,['trackball'])
M('generic-bigball',G,'A trackball for the fingers','slimblade',GRY,[],[],BB)
M('generic-pad',G,'A trackpad','trackpad','8d9096 989ba1 cfd1d5 b0b3b9',['trackpad','touchpad','precision touch'])
# --- the groups over the list, and its order (Ilja, 25 Dec 2026: each brand together, groups to pick on top). One mouse can be in more than one.
#     P for work, G gaming, B a ball, U upright, E everyday, T trackpad. A mouse without an entry is in the group of its brand; a ball puts it in B by itself.
OF_BRAND={'Razer':'G','Corsair':'G','SteelSeries':'G','ASUS':'G','Glorious':'G','Roccat':'G','HyperX':'G','Zowie':'G','Redragon':'G','Mars Gaming':'G','Pulsar':'G','Lamzu':'G','WLMouse':'G',
  'Finalmouse':'G','VAXEE':'G','Endgame Gear':'G','Light gaming mice':'G','Cherry Xtrfy':'G','Cooler Master':'G','MSI':'G','Swiftpoint':'G','Evoluent':'U','Contour':'P','Dell':'E','HP':'E',
  'Lenovo':'E','Genius':'E','A4Tech':'E','Trust':'E','Cherry':'E','Amazon':'E','Microsoft':'E','Kensington':'','Elecom':'','Ploopy':'','Trackballs':'','Solakaka':''}
OF_MOUSE={'P':'mx-master-4 mx-master-3 mx-master-2 mx-anywhere-3 mx-anywhere-2 mx-ergo m720 m650 m500s pro-click pro-click-v2 pro-click-mini surface-mouse expert slimblade',
  'PG':'e9','PU':'mx-vertical pro-click-vertical evoluent evoluent-left','U':'lift delux sculpt pro-fit generic-vertical generic-vertical-left',
  'E':'m585 m185 pebble pop magic-mouse magic-mouse-black mighty-mouse pro-mouse pro-mouse-black puck generic-3 generic-5','T':'magic-trackpad magic-trackpad-black macbook-pad generic-pad',
  'G':'g502 g502-x superlight g-pro-wireless g203 g305 g403 g402 g600 g604 g900 g303 g705 g700 g500 mx518 g300 g9 superlight-dex g100s generic-6 generic-8 generic-12',
  '':'ergo-m575 marble trackman generic-ball generic-bigball trackball-explorer trackball-optical'}
GROUP={i:g for g,v in OF_MOUSE.items() for i in v.split()}
assert not set(GROUP)-{m[0] for m in MD}, set(GROUP)-{m[0] for m in MD}
def groups(m):
    g=GROUP[m[0]] if m[0] in GROUP else OF_BRAND[m[1]]
    if any(q[0]=='O' for q in SH[m[4]]): g+='B'
    assert g,m[0]+' is in no group'
    return g
FIRST=['Logitech','Apple','Razer','Microsoft']                 # the brands most people have, then A to Z
LAST=['Light gaming mice','Trackballs','Other mice']           # no brand of their own
def place(m): return (0,FIRST.index(m[1]),'') if m[1] in FIRST else (2,LAST.index(m[1]),'') if m[1] in LAST else (1,0,m[1].lower())
def emit(out):
    used=[]; [used.append(m[4]) for m in MD if m[4] not in used]
    o=['// Fortuan Native: the mice, written by tools/native-app/mice/make.py. Do not change this file by hand.\n#include "core/ui/view.h"\n#include "mice/mice.h"\n\nnamespace fn::mice {\n\nconst std::vector<std::vector<Layer>>& shapes() {\n  static const std::vector<std::vector<Layer>> v = {']
    MD.sort(key=place); size={}
    for n in used:
        w,h,Ls=norm(SH[n]); size[n]=(w,h); o.append('      {  // '+n+(', from Piper' if os.path.exists(PIPER+'/data/svgs/'+n+'.svg') or n=='mx-master-4' else ''))
        for r,b,d in Ls: o.append(f"          {{'{r}', {b}, \"{d}\"}},")
        o.append('      },')
    o.append('  };\n  return v;\n}\n\nconst std::vector<Model>& models() {\n  static const std::vector<Model> v = {')
    for i,br,nm,look,sh,bt,ids,ns in MD:
        w,h=size[sh]
        o.append('      {"%s", "%s", "%s", "%s", "%s", %d, %d, {%s}, {%s}, {%s}, %d},'%(i,br,nm,groups((i,br,nm,look,sh)),look,w,h,', '.join('{ui::kKeyButton + (int)Key::Num%d, "Button %d"}'%(b[1],b[1]) if b[0]=='key' else '{%d, "%s"}'%b for b in bt),', '.join('0x%08x'%x for x in ids),', '.join('"%s"'%x for x in ns),used.index(sh)))
    kn=known.collect(USBIDS,LSUSB,SOLAAR+'/lib/logitech_receiver/descriptors.py',RAT,RZ,{m[0] for m in MD},{x for m in MD for x in m[6]})
    o.append('  };\n  return v;\n}\n\nconst std::vector<Known>& knownMice() {\n  static const std::vector<Known> v = {')
    for x in sorted(kn): o.append('      {0x%08x, "%s", %d},'%(x,kn[x][0],[m[0] for m in MD].index(kn[x][1])))
    print(len(kn),'more numbers of mice')
    o.append('  };\n  return v;\n}\n\n}  // namespace fn::mice\n'); open(out,'w').write('\n'.join(o))
OUT=os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../../native/app/mice/mice_data.cpp')
if __name__=='__main__':
    emit(OUT); print(len(MD),'mice,',sum(len(m[6]) for m in MD),'numbers of their own,',os.path.getsize(OUT))
