# task SPN (Ilja, 21 Dec 2026): Ilja's new splash picture (1920x2044, the axolotl in the water) had the title baked in.
# This paints "Fortuan", "4 : 2 : 1" and "v1.778 · Axolotl" out: the text is masked, the dark water is filled in smoothly
# (inpaint at full and quarter size, blended), and the floor grid behind the lower two lines is drawn back in: the
# horizontal rows copied from the columns left and right of the text, the vertical lines as straight lines that meet at
# the grid's vanishing point (959, 975), with the brightness measured where they leave the text. A little grain on top.
#   python3 -I tools/edits/spn/spn_clean.py tools/edits/spn/splash-source.png <out.png>     (pip: opencv-python-headless, numpy)
import cv2, numpy as np
import sys
SRC,OUT=sys.argv[1],sys.argv[2]
im=cv2.imread(SRC)
imf=im.astype(np.float32)
g=cv2.cvtColor(im,cv2.COLOR_BGR2GRAY).astype(np.int16)
bg=cv2.medianBlur(cv2.cvtColor(im,cv2.COLOR_BGR2GRAY),51).astype(np.int16)
d=g-bg
mask=np.zeros(g.shape,np.uint8)
boxes=[(630,1290,1310,1460),(600,1515,1345,1605),(580,1630,1345,1722)]
for i,(x0,y0,x1,y1) in enumerate(boxes):
    sub=(g[y0:y1,x0:x1]>62) if i==0 else (d[y0:y1,x0:x1]>(22 if i==1 else 20))
    mask[y0:y1,x0:x1]=sub.astype(np.uint8)*255
k=np.ones((5,5),np.uint8)
m0=mask.copy(); m0[1480:]=0; m1=mask.copy(); m1[:1480]=0
mask=cv2.dilate(m0,k,iterations=5)|cv2.dilate(m1,k,iterations=3)
# smooth base
low=cv2.GaussianBlur(imf,(0,0),4)
base=cv2.inpaint(np.clip(low,0,255).astype(np.uint8),mask,15,cv2.INPAINT_TELEA).astype(np.float32)
# downsample-inpaint for very smooth fill
sm=cv2.resize(np.clip(low,0,255).astype(np.uint8),None,fx=0.25,fy=0.25,interpolation=cv2.INTER_AREA)
msm=cv2.dilate((cv2.resize(mask,None,fx=0.25,fy=0.25,interpolation=cv2.INTER_AREA)>0).astype(np.uint8)*255,np.ones((3,3),np.uint8))
sm2=cv2.inpaint(sm,msm,6,cv2.INPAINT_NS)
big=cv2.resize(sm2,(im.shape[1],im.shape[0]),interpolation=cv2.INTER_CUBIC).astype(np.float32)
big=cv2.GaussianBlur(big,(0,0),6)
# match the fill to the real low-pass at the mask edge: use the inpainted base for detail, big for blotch-free
fill=0.5*base+0.5*big
fill=cv2.GaussianBlur(fill,(0,0),3)
# synthetic grid
hp=imf-cv2.GaussianBlur(imf,(0,0),4)
H,W=g.shape
grid=np.zeros_like(imf)
yy=np.arange(H)
# horizontal lines: per-row profile from flanks
left=hp[:,250:560].mean(1); right=hp[:,1370:1650].mean(1)
rowp=np.where((yy<1600)[:,None],np.minimum(left,right),(left+right)/2)
rowp=np.clip(rowp,0,None)
grid+=rowp[:,None,:]
# vertical lines converging at (959, 975)
ks=np.arange(-9,10)
amp1617={-5:3.0,-4:4.8,-3:6.2,-2:9.5,-1:11.7,0:15.6,1:13.5,2:9.8,3:6.4,4:3.4,5:2.8}
amp1738={-5:2.0,-4:3.0,-3:5.3,-2:9.5,-1:23.5,0:32.4,1:19.8,2:10.8,3:5.3,4:3.5,5:2.4}
xs=np.arange(W)[None,:].astype(np.float32)
for kk in ks:
    a1=amp1617.get(int(kk),2.0); a2=amp1738.get(int(kk),1.5)
    for y in range(1495,1735):
        s=69+(y-1617)*13/121.0
        x=959+kk*s
        t=(y-1617)/121.0
        a=a1+(a2-a1)*t if y>=1617 else a1*max(0.0,(y-1470)/147.0)
        a=max(a,0)
        prof=a*np.exp(-0.5*((np.arange(int(x)-4,int(x)+5)-x)/0.9)**2)
        x0=int(x)-4
        if 0<=x0 and x0+9<W:
            grid[y,x0:x0+9,:]+=prof[:,None]*np.array([1.0,1.0,0.9])[None,:]
# horizontal rows only where the floor exists (y>1495); above, rowp is noise -> drop
grid[:1495]=0
# grain
rng=np.random.default_rng(1)
grain=cv2.GaussianBlur(rng.normal(0,1,(H,W)).astype(np.float32),(0,0),0.7)*2.2
syn=fill+grid+grain[:,:,None]
fm=cv2.GaussianBlur(mask.astype(np.float32)/255,(0,0),2.5)[:,:,None]
out=imf*(1-fm)+syn*fm
out=np.clip(out,0,255).astype(np.uint8)
cv2.imwrite(OUT,out)
