# for: task LTC (19 Dec 2026). The lowest (D1) and highest (Dm) eigenvalue of the Lattice grid Laplacian K for every shape x grid x edge,
# the table DT in latt_core.h and lat_core.js. Edge rule as in the cores (Fixed counts a missing neighbour, Free does not, Clamped only
# on the left half). Prints the table.  python3 tools/native-lab/lat_geom.py
import numpy as np, json
def geom(shape, N, edge):
    if shape==3: C,R=2*N,1
    elif shape==1: C,R=N,N//2
    else: C,R=N,N
    act=np.zeros((R,C),bool)
    for y in range(R):
        for x in range(C):
            act[y,x]= ((x+.5-C/2)**2+(y+.5-R/2)**2 <= (C/2)**2) if shape==2 else True
    idx=-np.ones((R,C),int); pts=[]
    for y in range(R):
        for x in range(C):
            if act[y,x]: idx[y,x]=len(pts); pts.append((x,y))
    n=len(pts); K=np.zeros((n,n))
    dirs=[(-1,0),(1,0)] if shape==3 else [(-1,0),(1,0),(0,-1),(0,1)]
    for i,(x,y) in enumerate(pts):
        d=0.
        for dx,dy in dirs:
            xx,yy=x+dx,y+dy
            if 0<=xx<C and 0<=yy<R and act[yy,xx]:
                K[i,idx[yy,xx]]-=1; d+=1
            else:
                if edge==0 or (edge==2 and x < C/2 and (dx==-1 or shape==2)): d+=1
        K[i,i]=d
    return K
out=[]
for s in range(4):
  row=[]
  for N in (8,12,16,24):
    r=[]
    for e in range(3):
      ev=np.linalg.eigvalsh(geom(s,N,e)); nz=ev[ev>1e-9]
      r.append([float('%.9g'%nz[0]), float('%.9g'%ev[-1])])
    row.append(r)
  out.append(row)
print(json.dumps(out))
