#!/usr/bin/env python3
"""Writes native/app/mice/mice_data.cpp: the pictures of the mice in Settings > Arrange > Mouse tools.

Usage: make.py PIPER LIBRATBAG OPENRAZER     (three checkouts, git clone --depth 1)
  https://github.com/libratbag/piper          the traced drawings (data/svgs), GPL-2.0-or-later
  https://github.com/libratbag/libratbag      the USB and Bluetooth ids (data/devices), MIT
  https://github.com/openrazer/openrazer      Razer's ids (driver/razermouse_driver.h), GPL-2.0-or-later

Drawings that Piper does not have are our own (shapes.py). To add a mouse: a shape (P_ = Piper's, own = ours) and a line M(id,
brand, name, shape, colours, words of its name in small letters, ids, names of its buttons). A button is (what it sends, name):
0 left, 1 right, 2 the wheel, 3 back, 4 forward, -1 = the user presses it once in the settings, an empty name = not a button.
The colours are the body, the big buttons, the small ones, and the wheel, ball or light."""
import glob, os, re, sys

if len(sys.argv) != 4: sys.exit(__doc__)
PIPER, RATBAG, RAZER = sys.argv[1:]
import svg
from shapes import *

def norm(layers):
    L=[]
    for q in layers:
        r,b,p=q[:3]; c=q[3] if len(q)>3 else 0
        if isinstance(p,str): p=svg.path(p)
        L.append((r,b,p,c))
    xs=[v for r,b,p,c in L if not c for s in p for v in s[1::2]]; ys=[v for r,b,p,c in L if not c for s in p for v in s[2::2]]
    x0,x1,y0,y1=min(xs),max(xs),min(ys),max(ys); k=4000/max(y1-y0,(x1-x0)*.8); out=[]
    for r,b,p,c in L:
        d='';cx=cy=0;last=''
        for s in p:
            if s[0]=='Z': d+='z'; last='z'; cx,cy=sx,sy; continue
            v=[round((s[i]-(x0 if i%2 else y0))*k) for i in range(1,len(s))]
            rel=[v[i]-(cx if i%2==0 else cy) for i in range(len(v))]
            m=s[0].lower(); 
            if m=='l' and rel==[0,0]: continue
            t=''.join((' ' if n>=0 and i else '')+str(n) for i,n in enumerate(rel))
            if m==last and m!='m': t=(' ' if rel[0]>=0 else '')+t; d+=t
            else: d+=m+t
            last=m; cx,cy=v[-2],v[-1]
            if m=='m': sx,sy=cx,cy
        out.append((r,b,d,c))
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
M('e9','Solakaka','E9 and E9 Pro','e9','26272b 2f3035 3a3c42 3fdc5a',['e9 pro','solakaka','e9'],[],{**{3+i:('key',i) for i in range(7)},10:(-1,'Button 7'),11:(-1,'Button 8'),12:(-1,'Button 9'),13:(-1,'Button 10 (DPI)'),14:(-1,'Button 11 (DPI)')})  # it sends the numbers 0 to 6 as it comes; what 7, 8 and 9 send its maker says in two ways
M('mx-ergo',L,'MX Ergo','logitech-mx-ergo','303238 3b3d44 53565e 5b6a80',['mx ergo'],RAT['Logitech MX Ergo'],{5:(-1,'Precision button')})
M('m720',L,'M720 Triathlon','logitech-m720','2e3138 393d45 565a63 9da1aa',['m720','triathlon'],RAT['Logitech M720'],{8:(-1,'Switch button')})
own('m650',ambi(w=104,waist=97,back=106,yb=182,side=2,dpi=1)); own('basic',ambi(w=112,waist=104,back=113,length=380,yb=176,side=0,dpi=0)); own('basic5',ambi(w=106,waist=98,back=110,length=380,yb=176,side=2,dpi=0))
own('pebble',[('B',-1,spline(mirror([(0,0),(60,2),(92,24),(104,90),(106,200),(104,300),(90,366),(58,390),(0,392)])))]+[('P',0,'M-260 -60L0 -60L0 186L-260 186Z',1),('P',1,'M260 -60L0 -60L0 186L260 186Z',1)]+wheel(80,18,44,4))
M('m650',L,'Signature M650 and M750','m650',GRY,['m650','m750','m550'],[],{5:(-1,'Button behind the wheel')})
M('m585',L,'M585, M590 and M510','basic5','35373d 404249 5a5d65 9a9da5',['m585','m590','m510','m545','m705','m310'],RAT['Logitech M585/M590']+RAT['Logitech M545']+RAT['Logitech M705']+RAT['Logitech Marathon M705'])
M('m185',L,'M185, M325, B100 and the like','basic','2d2f34 3a3c42 50535b 8a8d94',['m185','m325','m235','m170','m220','m330','m90','b100','m100','m105','m110','m280','m317'],RAT['Logitech M325']+lg(0x4038,0x4054,0x4055,0xc077,0xc05a,0xc05b,0xc06c))
M('pebble',L,'Pebble M350','pebble',W,['pebble','m350'],lg(0x4080))
M('m500s',L,'M500s','logitech-m500s','2c2e33 383a40 53565d 8f929a',['m500'],RAT['Logitech M500s'])
own('m575',thumbball()); own('m570',thumbball())
M('ergo-m575',L,'Ergo M575 and M570','m575','33353a 3f4147 575a61 3f6fb5',['m575','m570'],RAT['Logitech M570'])
P_('logitech-g502',(9,10)); P_('logitech-g502-x',(6,7)); P_('logitech-g102-g203'); P_('logitech-g-pro-wireless',(5,)); P_('logitech-g-pro-x-wireless-superlight'); P_('logitech-g403'); P_('logitech-g402'); P_('logitech-g600',(3,4)); P_('logitech-g604',(11,12)); P_('logitech-g303-se'); P_('logitech-g705'); P_('logitech-g900',(9,10)); P_('logitech-g700',(11,12)); P_('logitech-g500',(6,7)); P_('logitech-mx518'); P_('logitech-g300'); P_('logitech-g9',(6,7,5))
S5={5:(-1,'Sniper button'),6:(-1,'DPI down'),7:(-1,'DPI up'),8:(-1,'Button behind the wheel')}
M('g502',L,'G502 Hero, Lightspeed and Proteus','logitech-g502','1d1e21 292a2e 3f4147 3f9fe0',['g502'],RAT['Logitech G502 Hero']+RAT['Logitech G502 Hero Wireless']+RAT['Logitech G502 Proteus Core']+RAT['Logitech G502 Proteus Spectrum'],S5)
M('g502-x',L,'G502 X and X Plus','logitech-g502-x',GM,['g502 x'],RAT['Logitech G502 X']+RAT['Logitech G502 X Wireless']+RAT['Logitech G502 X PLUS'],{4:(-1,'Sniper button'),5:(4,'Forward'),8:(-1,'Button behind the wheel'),9:(-1,'DPI up'),10:(-1,'DPI down')})
M('superlight',L,'G Pro X Superlight 1 and 2','logitech-g-pro-x-wireless-superlight',W,['superlight','pro x 2'],RAT['Logitech G Pro X Wireless Superlight']+lg(0xc09b,0x40a9))
M('g-pro-wireless',L,'G Pro Wireless','logitech-g-pro-wireless',GM,['pro wireless','g pro'],RAT['Logitech G Pro Wireless'],{6:(-1,'Right side, back'),7:(-1,'Right side, forward')})
M('g203',L,'G203, G102 and G Pro','logitech-g102-g203',GM,['g203','g102','g103','pro gaming mouse'],RAT['Logitech Gaming Mouse G102/G103/G203']+RAT['Logitech Gaming Mouse G Pro'],DPI)
own('g305',ambi(w=100,waist=92,back=104,length=386,yb=188,side=2,dpi=1))
M('g305',L,'G305 and G304','g305','202125 2a2c31 3f4148 c9ccd2',['g305','g304'],RAT['Logitech Gaming Mouse G305'],DPI)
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
own('magic',magic()); own('trackpad',trackpad())
AP='dcdde0 f3f4f6 cfd1d5 b0b3b9'
M('magic-mouse','Apple','Magic Mouse','magic','f1f2f4 f6f7f9 cfd1d5 b0b3b9',['magic mouse'],[0x05ac030d,0x05ac0269,0x004c0269,0x05ac0323,0x004c0323])
M('magic-trackpad','Apple','Magic Trackpad','trackpad','e6e7ea eeeff2 cfd1d5 b0b3b9',['magic trackpad'],[0x05ac0265,0x004c0265,0x05ac030e,0x05ac0324,0x004c0324])
# --- Razer
R='Razer'; RB='1c1d1f 262729 3a3c40 44d62c'
own('deathadder',ergo(bn=(4,3))); own('deathadder-v3',ergo(dpi=0,yb=200)); own('basilisk',ergo(rest=True,dpi=2,extra=[('S',7,rr(-118,142,22,34,6,-24))])); own('viper',ambi(w=100,waist=88,back=100,yb=196,side=2,dpi=0)); own('viper-both',ambi(w=100,waist=88,back=100,yb=196,side=2,both=True,dpi=1)); own('cobra',ambi(w=100,waist=90,back=102,length=372,yb=182)); own('orochi',ambi(w=98,waist=92,back=100,length=350,yb=172))
own('naga',ergo(side=0,dpi=2,extra=[(r,(b-1 if b==99 else b),p) for r,b,p in pad(3,4,5)]))
own('naga-6',ergo(side=0,dpi=2,extra=pad(3,2,5,y0=190,rh=40)))
own('proclick',ergo(side=2,dpi=1,yb=190))
M('deathadder',R,'DeathAdder Elite, V2 and Essential','deathadder',RB,['deathadder'],rz(r'DEATHADDER(?!_V[34]).*'),DPI)
M('deathadder-v3',R,'DeathAdder V3 and V4','deathadder-v3',RB,['deathadder v3','deathadder v4'],rz(r'DEATHADDER_V[34].*'))
M('basilisk',R,'Basilisk, V2, V3 and Ultimate','basilisk',RB,['basilisk'],rz('BASILISK.*'),{5:(-1,'DPI up'),6:(-1,'DPI down'),7:(-1,'Sniper button')})
M('viper',R,'Viper V2, V3 and V4 Pro','viper',RB,['viper v2','viper v3','viper v4'],rz(r'VIPER_V[234].*'))
M('viper-ultimate',R,'Viper, Mini and Ultimate','viper-both',RB,['viper'],rz(r'VIPER(?!_V[234]).*'),{5:(-1,'Right side, back'),6:(-1,'Right side, forward'),7:(-1,'DPI button')})
NG={3:(-1,'DPI up'),4:(-1,'DPI down'),**{i+4:(-1,'Side button %d'%i) for i in range(1,13)}}
M('naga',R,'Naga, Trinity, V2 and Pro','naga',RB,['naga'],rz(r'NAGA(?!_HEX).*'),NG)
M('naga-hex',R,'Naga Hex','naga-6',RB,['naga hex'],rz('NAGA_HEX.*'),NG)
M('cobra',R,'Cobra and Cobra Pro','cobra',RB,['cobra'],rz('COBRA.*'),DPI)
M('orochi',R,'Orochi V2 and Atheris','orochi',RB,['orochi','atheris'],rz('OROCHI.*','ATHERIS.*'),DPI)
M('pro-click',R,'Pro Click','proclick',W,['pro click'],rz(r'PRO_CLICK_(WIRED|RECEIVER|MINI.*|V2_WIRE.*)'),DPI)
M('mamba',R,'Mamba and Lancehead','deathadder',RB,['mamba','lancehead'],rz('MAMBA.*','LANCEHEAD.*'),DPI)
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
own('kensington',bigball()); own('slimblade',bigball(ring=False)); own('orbit',[('B',-1,rr(0,170,230,340,70)),('S',0,'M-102 60C-60 90 -70 200 -10 236L-10 320L-60 322C-100 320 -108 280 -110 240Z',1),('S',1,'M102 60C60 90 70 200 10 236L10 320L60 322C100 320 108 280 110 240Z',1),('T',-1,disc(0,128,90)),('O',-1,disc(0,128,72))])
BB={2:(2,'Top left button'),3:(3,'Top right button')}
M('expert','Kensington','Expert Mouse','kensington','2a2c30 35373c 3f4147 2b3f63',['expert mouse','kensington expert'],[0x047d1020,0x047d8018,0x047d8019],BB)
M('slimblade','Kensington','SlimBlade','slimblade','35373c 404248 4a4c53 a3262e',['slimblade'],[0x047d2041,0x047d80d4,0x047d80d5],BB)
M('orbit','Kensington','Orbit','orbit','2a2c30 35373c 3f4147 2b5fa8',['orbit','kensington'],[0x047d2048,0x047d1022])
P_('marsgaming-mm4')
RD='1f2023 2a2b2f 40424a d8323c'
M('redragon','Redragon','M908 Impact and M913','scimitar',RD,['redragon','m908','m913'],[],E12)
M('mm4','Mars Gaming','MM4','marsgaming-mm4','242529 303136 474a52 d8323c',['mars gaming','mm4'],RAT['Mars Gaming MM4'],{3:(-1,'Side button 1'),4:(-1,'Side button 2'),5:(-1,'Side button 3'),**{i:(-1,'Side button %d'%(i-6)) for i in range(10,19)},6:(-1,'Front button'),7:(-1,'DPI down'),8:(-1,'DPI up'),9:(-1,'Thumb button')})
# --- without a brand
G='Other mice'
own('gen2',ambi(w=96,waist=88,back=98,length=372,yb=176,side=0,dpi=0)); own('gen5',ambi(dpi=0)); own('gen6',ergo()); own('gen8',ergo(dpi=2,extra=[('S',7,tube([(-104,58),(-104,82),(-102,106)],[7,11,7]))]))
own('gen12',ambi(w=108,waist=100,back=112,length=390,yb=184,side=0,dpi=2,extra=pad(3,4,5)))
M('generic-3',G,'Two buttons and a wheel','gen2',GRY,[])
M('generic-5',G,'With two side buttons','gen5',GRY,[],RAT.get('Etekcity Scroll Alpha',[]))
M('generic-6',G,'With side buttons and a DPI button','gen6',GRY,[],[0x258a0027,0x258a0029,0x258a0051,0x258a1007,0x258a0012],DPI)
M('generic-8',G,'With eight buttons','gen8',GRY,[],[],{5:(-1,'DPI up'),6:(-1,'DPI down'),7:(-1,'Front side button')})
M('generic-12',G,'With twelve buttons for the thumb','gen12',GRY,[],[],E12)
M('generic-vertical',G,'A vertical mouse','logitech-mx-vertical',GRY,['vertical','evoluent','anker'],[],{5:(-1,'Button on top')})
M('generic-ball',G,'A trackball for the thumb','m575',GRY,['trackball'])
M('generic-bigball',G,'A trackball for the fingers','slimblade',GRY,[],[],BB)
M('generic-pad',G,'A trackpad','trackpad','8d9096 989ba1 cfd1d5 b0b3b9',['trackpad','touchpad','precision touch'])
def emit(out):
    used=[]; [used.append(m[4]) for m in MD if m[4] not in used]
    o=['// Fortuan Native: the mice, written by tools/native-app/mice/make.py. Do not change this file by hand.\n#include "core/ui/view.h"\n#include "mice/mice.h"\n\nnamespace fn::mice {\n\nconst std::vector<std::vector<Layer>>& shapes() {\n  static const std::vector<std::vector<Layer>> v = {']
    size={}
    for n in used:
        w,h,Ls=norm(SH[n]); size[n]=(w,h); o.append('      {  // '+n+(', from Piper' if os.path.exists(PIPER+'/data/svgs/'+n+'.svg') or n=='mx-master-4' else ''))
        for r,b,d,c in Ls: o.append(f"          {{'{r}', {b}, {'true' if c else 'false'}, \"{d}\"}},")
        o.append('      },')
    o.append('  };\n  return v;\n}\n\nconst std::vector<Model>& models() {\n  static const std::vector<Model> v = {')
    for i,br,nm,look,sh,bt,ids,ns in MD:
        w,h=size[sh]
        o.append('      {"%s", "%s", "%s", "%s", %d, %d, {%s}, {%s}, {%s}, %d},'%(i,br,nm,look,w,h,', '.join('{ui::kKeyButton + (int)Key::Num%d, "Button %d"}'%(b[1],b[1]) if b[0]=='key' else '{%d, "%s"}'%b for b in bt),', '.join('0x%08x'%x for x in ids),', '.join('"%s"'%x for x in ns),used.index(sh)))
    o.append('  };\n  return v;\n}\n\n}  // namespace fn::mice\n'); open(out,'w').write('\n'.join(o))
OUT=os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../../native/app/mice/mice_data.cpp')
if __name__=='__main__':
    emit(OUT); print(len(MD),'mice',os.path.getsize(OUT))
