import numpy as np, json, sys
from PIL import Image, ImageFilter
W=Image.open('/mnt/project-files/axolotl/v6/waterline-gold-round27-A-fade.jpg').convert('RGB')
H=Image.open('/mnt/project-files/axolotl/v5/hero-yellow-nose-transparent.png').convert('RGBA')
TINT=(206,214,232)
def smooth(x,a,b): t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
def bake(name,src,box,cssw,key='water',floor=.16,gamma=1.15,peak=.34,fade=(.22,.0,.0,.0),flip=False,rot=0,extra=None):
    """box in source px; cssw = shown width in CSS px (baked at 2x). fade = feathered fraction top,right,bottom,left"""
    im=src.crop(box)
    if flip: im=im.transpose(Image.FLIP_LEFT_RIGHT)
    w=cssw*2; h=round(im.size[1]*w/im.size[0]); im=im.resize((w,h),Image.LANCZOS)
    a=np.asarray(im).astype(np.float32)/255
    if key=='water':
        R=a[...,0]; b0=.72*R+.23*a[...,1]+.05*a[...,2]      # red-heavy: body light, teal water dark
        sat=np.clip((R-np.maximum(a[...,1],a[...,2]))/(R+1e-3),0,1)*smooth(R,.04,.12)*(1-smooth(a[...,1]/(R+1e-3),.28,.42))*smooth((a[...,2]-a[...,1])/(R+1e-3),-.12,.02)   # crimson only (blue >= green): the orange mouth is not lifted
        g=np.maximum(b0,np.clip(sat*(.25+R*3.2),0,.85))     # the dark red gill fringe lifted by its hue, strands kept
        org=np.clip((R-a[...,2])/(R+1e-3),0,1)*smooth(R,.45,.7)*smooth((a[...,1]-a[...,2])/(R+1e-3),.18,.34)*(1-smooth(a[...,1]/(R+1e-3),.5,.62))
        g=g*(1-.55*org)                                      # the saturated orange inside the mouth reads as a soft dark line
        g=np.clip((g-floor)/(1-floor),0,1)
    else:
        g=(.5*a[...,0]+.35*a[...,1]+.15*a[...,2]); g=np.clip((g-floor)/(1-floor),0,1)*a[...,3]+.10*a[...,3]
    g=np.clip(g/min(1,np.percentile(g,99.7)+.05),0,1)**gamma
    yy,xx=np.mgrid[0:h,0:w]; yy=yy/h; xx=xx/w; m=np.ones((h,w),np.float32)
    t,r,b,l=fade
    if t: m*=smooth(yy,0,t)
    if b: m*=smooth(1-yy,0,b)
    if l: m*=smooth(xx,0,l)
    if r: m*=smooth(1-xx,0,r)
    if extra is not None: m*=extra(xx,yy)
    al=np.clip(g*m*peak,0,1)
    out=np.zeros((h,w,4),np.uint8); out[...,0]=TINT[0]; out[...,1]=TINT[1]; out[...,2]=TINT[2]; out[...,3]=(al*255+.5).astype(np.uint8)
    Image.fromarray(out,'RGBA').save(f'bg/{name}.webp',quality=62,method=6,alpha_quality=70,exact=False)
    return w//2,h//2
O={}
def add(k,title,note,wh,css): O[k]=dict(title=title,note=note,w=wh[0],h=wh[1],css=css)
# A gills close-up, bleeding off the right and bottom edge
wh=bake('A',W,(1000,270,1640,960),560,floor=.13,fade=(.2,.1,0,0)); add('A','A  Gills close-up','one eye and the gills, the face cut by the left edge',wh,'left:-140px;bottom:-110px')
# B face, large, half off the right edge
wh=bake('B',W,(640,400,1560,1237),620,fade=(.2,0,0,.12)); add('B','B  Face, half off frame','large face, cut by the right edge and the bottom',wh,'left:40px;bottom:-150px')
# C water line across the panel
wh=bake('C',W,(660,0,1500,1237),380,floor=.15,gamma=.95,peak=.46,fade=(.3,0,.05,0)); add('C','C  Water line','the surface across the panel, rays above, head below, the tail ending at the top of the suggestions',wh,'left:0;bottom:86px')
# D peek: eyes over the message box
wh=bake('D',W,(560,280,1480,640),440,fade=(.3,.12,0,.12)); add('D','D  Peek over the message box','only eyes, forehead and gill tips above the suggestions',wh,'left:-30px;bottom:86px')
# E tail (older blue model)
wh=bake('E',H,(240,560,1300,1100),640,key='alpha',floor=.0,gamma=.9,peak=.30,fade=(0,.25,0,0)); add('E','E  Tail','the wavy tail fin sweeping in from the left edge',wh,'left:-150px;bottom:40px')
# F hand reaching in
wh=bake('F',W,(250,840,1010,1237),520,floor=.2,fade=(.25,.1,0,0)); add('F','F  Hand','the webbed hand reaching in from the bottom corner',wh,'left:-120px;bottom:-40px')
json.dump(O,open('bg/opts.json','w'),indent=1)
import os
for k in O: print(k,O[k]['w'],O[k]['h'],os.path.getsize(f'bg/{k}.webp'))
