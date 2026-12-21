# task SPN (Ilja, 21 Dec 2026): Ilja's new About picture (2816x1408, the axolotl on the right) had the title baked in under
# the axolotl. This paints "Fortuan", "4 : 2 : 1" and "v1.778 · Axolotl" out: the letters are masked (thin grid lines that
# pass the threshold are dropped by size), the perspective floor grid is rebuilt by OpenCV's FSR inpainting (it rebuilds
# regular patterns), and its low frequencies are replaced by a smooth fill so no dark blotches stay where the glow was.
#   python3 -I tools/edits/spn/spn_about_clean.py tools/edits/spn/about-source.png <out.png>   (pip: opencv-contrib-python-headless)
import cv2, numpy as np, sys, time
SRC,OUT=sys.argv[1],sys.argv[2]
im=cv2.imread(SRC)
g=cv2.cvtColor(im,cv2.COLOR_BGR2GRAY).astype(np.int16)
bg=cv2.medianBlur(cv2.cvtColor(im,cv2.COLOR_BGR2GRAY),51).astype(np.int16); d=g-bg
mask=np.zeros(g.shape,np.uint8)
x0,x1=1835,2400
mask[880:1010,x0:x1]=((g[880:1010,x0:x1]>95)*255).astype(np.uint8)          # Fortuan (white)
mask[1040:1112,x0:x1]=((d[1040:1112,x0:x1]>40)*255).astype(np.uint8)        # 4 : 2 : 1
mask[1125:1185,x0:x1]=((d[1125:1185,x0:x1]>40)*255).astype(np.uint8)        # v1.778 · Axolotl
# the thin grid lines also pass the threshold: keep only blobs that are part of letters (big connected parts)
n,lab,st,_=cv2.connectedComponentsWithStats(mask)
keep=np.zeros_like(mask)
for i in range(1,n):
    if st[i,cv2.CC_STAT_AREA]>=40 and st[i,cv2.CC_STAT_HEIGHT]>=8: keep[lab==i]=255
mask=cv2.dilate(keep,np.ones((3,3),np.uint8),iterations=3)
Y0,Y1,X0,X1=840,1240,1780,2460
crop=im[Y0:Y1,X0:X1].copy(); m=mask[Y0:Y1,X0:X1]
t=time.time()
dst=np.zeros_like(crop)
cv2.xphoto.inpaint(crop,(255-m).astype(np.uint8),dst,cv2.xphoto.INPAINT_FSR_BEST)
out=im.copy(); out[Y0:Y1,X0:X1]=dst
# low frequencies from a smooth fill (no dark blotches), high frequencies (grid, grain) from the FSR fill
fsr=out.astype(np.float32)
big=cv2.dilate(mask,np.ones((5,5),np.uint8),iterations=4)
low=cv2.GaussianBlur(im.astype(np.float32),(0,0),6)
sm=cv2.resize(np.clip(low,0,255).astype(np.uint8),None,fx=.25,fy=.25,interpolation=cv2.INTER_AREA)
msm=cv2.dilate((cv2.resize(big,None,fx=.25,fy=.25,interpolation=cv2.INTER_AREA)>0).astype(np.uint8)*255,np.ones((3,3),np.uint8))
sm2=cv2.inpaint(sm,msm,6,cv2.INPAINT_NS)
fill=cv2.GaussianBlur(cv2.resize(sm2,(im.shape[1],im.shape[0]),interpolation=cv2.INTER_CUBIC).astype(np.float32),(0,0),6)
hpf=fsr-cv2.GaussianBlur(fsr,(0,0),6)
syn=fill+hpf
fm=cv2.GaussianBlur(big.astype(np.float32)/255,(0,0),4)[:,:,None]
res=np.clip(im.astype(np.float32)*(1-fm)+syn*fm,0,255).astype(np.uint8)
cv2.imwrite(OUT,res)
