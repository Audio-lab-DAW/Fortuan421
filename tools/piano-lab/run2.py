import sys;from run import *
import glob,re
from multiprocessing import Pool
which=sys.argv[1]; Z=os.environ['VCSL']+'/Chordophones/Zithers/'
J=[]
if which=='kn':
    os.makedirs('kn',exist_ok=True); D=Z+'Upright Piano, Knight/Sustains/'
    ks=sorted({re.search(r'rr1_(.*)\.wav',f).group(1) for f in glob.glob(glob.escape(D)+'*vl2*')},key=lambda n:n)
    for i,n in enumerate(ks):
        nn=n.replace('-1','_1'); 
        name=n; m=re.match(r'([A-G]#?)(-?\d)',n); N={'C':0,'C#':1,'D':2,'D#':3,'E':4,'F':5,'F#':6,'G':7,'G#':8,'A':9,'A#':10,'B':11}
        key=12*(int(m.group(2))+2)+N[m.group(1)]
        L={l:D+f'Player_vl{l}_rr1_{n}.wav' for l in (1,2)}; L={l:f for l,f in L.items() if os.path.exists(f)}
        J.append((n,key,2,L,f'kn/{key}.pkl'))
else:
    os.makedirs('st',exist_ok=True); D=Z+'Grand Piano, Steinway B/Sus/'
    for f in glob.glob(glob.escape(D)+'*vl4*'):
        n=re.search(r'Close_(.*)_vl4',f).group(1); m=re.match(r'([A-G]#?)(-?\d)',n); N={'C':0,'C#':1,'D':2,'D#':3,'E':4,'F':5,'F#':6,'G':7,'G#':8,'A':9,'A#':10,'B':11}
        key=12*(int(m.group(2))+1)+N[m.group(1)]
        L={l:f.replace('vl4','vl%d'%l) for l in (2,3,4)}; L={l:g for l,g in L.items() if os.path.exists(g)}
        J.append((n,key,3 if 3 in L else 4,L,f'st/{key}.pkl'))
J.sort(key=lambda j:j[1]); print(len(J),[j[1] for j in J])
if len(sys.argv)>2: J=J[::int(sys.argv[2])]
with Pool(4) as p:
    for r in p.imap_unordered(job,J): print(r,flush=True)
