"""packs the fitted notes of three pianos and the mechanical noises into piano.pnm (read by piano_model.h)"""
import sys,os,glob,struct,pickle; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from fit import *
from scipy.signal import resample_poly
OUT=sys.argv[1]; LN=[1,3,5,7,9,11,13,16]; KR=32000; KN=int(.26*KR)
W=lambda f:20*np.log10(np.maximum(1e-6,(12194**2*f**4)/((f*f+20.6**2)*np.sqrt((f*f+107.7**2)*(f*f+737.9**2))*(f*f+12194**2)))) +2
def dB(x): return 20*np.log10(np.maximum(x,1e-9))
def ploud(p,A):  # rms of a partial over the first 0.25 s
    t=np.arange(0,.25,.002); z=np.exp((-p['d']+2j*np.pi*(p['f']-p['f0']))[None,:]*t[:,None])@A; return np.sqrt((np.abs(z)**2).mean())*np.sqrt(2)
def iso(y):
    y=list(map(float,y)); b=[[v,1] for v in y]; i=0
    while i<len(b)-1:
        if b[i][0]>b[i+1][0]+1e-12: v=(b[i][0]*b[i][1]+b[i+1][0]*b[i+1][1])/(b[i][1]+b[i+1][1]); b[i]=[v,b[i][1]+b[i+1][1]]; b.pop(i+1); i=max(i-1,0)
        else: i+=1
    return np.array([v for v,n in b for _ in range(n)])
def loadall(d): return [pickle.load(open(f,'rb')) for f in sorted(glob.glob(f'{d}/*.pkl'),key=lambda f:int(os.path.basename(f)[:-4]))]
sal=loadall('sal')
# the Yamaha's gains per partial and strength: dB against the reference layer, cleaned
def gains(d,layers):
    G=np.zeros((len(d['ps']),len(layers)))
    ref=np.array([ploud(p,p['A']) for p in d['ps']])
    for j,l in enumerate(layers): G[:,j]=[dB(ploud(p,A)) for p,A in zip(d['ps'],d['gains'][l])]
    return G-dB(ref)[:,None],ref
def clean(d,G):
    f=np.array([p['f0'] for p in d['ps']]); num=np.array([p['num'] for p in d['ps']]); lf=np.log2(f); H=G.copy()
    for i in range(len(f)):   # median over the neighbours in frequency (outliers), then monotone in strength
        w=np.exp(-.5*((lf-lf[i])/.3)**2)*np.where(num>0,1,.35); o=np.argsort(np.abs(lf-lf[i]))[:9]
        med=np.array([np.average(G[o,j],weights=w[o]) for j in range(G.shape[1])])
        lim=5; H[i]=np.clip(G[i],med-lim,med+lim)
        H[i]=iso(H[i])
    return H
SG=[]
for d in sal:
    G,ref=gains(d,LN); H=clean(d,G); SG.append((d['key'],np.log2([p['f0'] for p in d['ps']]),H,ref))
def generic(key,lf):  # smooth Yamaha curve at a key and frequency: 8 values, 0 at strength 13
    k=min(SG,key=lambda s:abs(s[0]-key)); w=np.exp(-.5*((k[1]-lf)/.35)**2)+1e-9*(1+0*k[1]); g=(k[2]*w[:,None]).sum(0)/w.sum(); return g-g[6]
def loud(ps,ref,g,f): return 10*np.log10((10**((dB(ref)+g+W(f))/10)).sum())
# target loudness over the keys (smoothed Yamaha at strength 13)
pts=[]
for d,s in zip(sal,SG): pts.append((d['key'],loud(d['ps'],s[3],s[2][:,6],2**s[1])))
pk=np.array(pts); c=np.polyfit(pk[:,0],pk[:,1],4); target=lambda k:np.polyval(c,k)
print('loudness by key',[(int(a),round(b,1),round(target(a),1)) for a,b in pts[::3]])
def rise(d):   # the strings' onset (delay, rise) that leaves the smallest knock
    r0=d['res'][d['ref']].astype(float); m=synth(d['ps'],[p['A'] for p in d['ps']],2400); best=None
    x=r0[:2400]+m
    for dl in np.arange(0,.0101,.001):
        for tr in (.0003,.0006,.001,.0015,.002,.003,.004,.006,.008):
            t=np.arange(2400)/SR; w=np.clip((t-dl)/tr,0,1); w=np.sin(np.pi/2*w)**2; e=((x-w[:,None]*m)**2).sum()
            if best is None or e<best[0]: best=(e,dl,tr)
    return best[1],best[2],10*np.log10(best[0]/(r0[:2400]**2).sum())
def ramp(n,dl,tr): t=np.arange(n)/SR; return np.sin(np.pi/2*np.clip((t-dl)/tr,0,1))**2
def bfp(x):  # block floating point: 32 samples share a scale; int8
    n=len(x)//32*32; b=x[:n].reshape(-1,32); s=np.abs(b).max(1)/127; e=np.clip(np.ceil(np.log2(np.maximum(s,2**-30))),-30,0).astype(np.int8); q=np.clip(np.round(b/2.0**e[:,None].astype(float)),-127,127).astype(np.int8)
    return e.tobytes()+q.tobytes()
KC=[]
def piano(name,notes,anch,every=1):
    """anch: {layer:strength}"""
    out=bytearray(); info=[]
    for d in notes:
        key=d['key']; ps=d['ps']; layers=list(d['gains']); f=np.array([p['f0'] for p in ps]); lf=np.log2(f)
        if name=='sal': G=[s for s in SG if s[0]==key][0][2]; ref=np.array([ploud(p,p['A']) for p in ps]); klay=(5,13)
        else:
            g0,ref=gains(d,layers); gen=np.array([generic(key,v) for v in lf]); a=[anch[l] for l in layers]
            ga=np.array([[np.interp(v,LN,gen[i]) for v in a] for i in range(len(ps))]); rj=layers.index(d['ref'])
            C=(g0-g0[:,[rj]])-(ga-ga[:,[rj]]); wt=10**((dB(ref)+W(f))/20)
            C-= (C*wt[:,None]).sum(0)/wt.sum()          # levels of the layers: from the Yamaha's curve (recordings are normalised)
            for j in range(C.shape[1]): C[:,j]=[np.average(C[:,j],weights=wt*np.exp(-.5*((lf-v)/.4)**2)+1e-12) for v in lf]
            C=np.clip(C,-10,10); G=np.array([gen[i]-ga[i,rj]+np.interp(LN,a,C[i]) for i in range(len(ps))]); G=np.array([iso(g) for g in G])
            klay=(layers[0],d['ref'])
        # level: half way to the smooth loudness curve for the Yamaha, all the way for the others
        L=loud(ps,ref,G[:,6],f); lev=(target(key)-L)*(.75 if name=='sal' else 1); gl=10**(lev/20)
        dl,tr,imp=rise(d)
        # partials and modes
        P=[];M=[]
        for i,p in enumerate(ps):
            keep=[j for j in range(len(p['f'])) if np.abs(p['A'][j]).max()*gl*10**((G[i].max())/20)>1.2e-5]
            if not keep: continue
            num=p['num']; ms=[(p['f'][j]-p['f0'],p['d'][j],*(2*gl*np.array([p['A'][j][0].real,p['A'][j][0].imag,p['A'][j][1].real,p['A'][j][1].imag]))) for j in keep]
            P.append(struct.pack('<fHH8f',p['f0'],num,len(ms),*G[i])); M+= [struct.pack('<6f',*m) for m in ms]
        # the knock: recording minus strings, two strengths
        K=b'';kg=[]
        for l in klay:
            A=d['gains'][l]; r=d['res'][l].astype(float); r=r+(1-ramp(len(r),dl,tr))[:,None]*synth(ps,A,len(r))
            n=int(.262*SR); r=r[:n]*np.where(np.arange(n)<.14*SR,1,np.cos(np.pi/2*np.clip((np.arange(n)/SR-.14)/.12,0,1))**2)[:,None]
            r=resample_poly(r,2,3,axis=0)[:KN]*gl; 
            if name=='st': r*=10**((np.interp(anch[l],LN,generic(key,np.log2(1500)))-0)/20) if l!=d['ref'] else 1
            e=np.sqrt((r**2).mean()); kg.append(e); K+=bfp(r[:,0])+bfp(r[:,1])
        if name=='sal': kn=[np.sqrt(((d['res'][l].astype(float)[:int(.2*SR)]+(1-ramp(int(.2*SR),dl,tr))[:,None]*synth(ps,d['gains'][l],int(.2*SR)))**2).mean())*gl for l in LN]; KC.append((key,dB(np.array(kn))-dB(kn[6])))
        else:
            kc=np.mean([c for k,c in sorted(KC,key=lambda q:abs(q[0]-key))[:7]],0); kn=[kg[1]*10**((v-np.interp(anch[klay[1]],LN,kc))/20) for v in kc]
        kn=10**(iso(dB(np.array(kn)))/20)
        ks=[5,13] if name=='sal' else [anch[klay[0]],anch[klay[1]]]
        out+=struct.pack('<iffffffii',key,d['f1'],d['B'],dl,tr,kg[0],kg[1],len(P),len(M))+struct.pack('<2f8f',*ks,*kn)+b''.join(P)+b''.join(M)+K
        info.append((key,len(M),round(dl*1e3,1),round(tr*1e3,1),round(imp,1),round(lev,1),[round(v) for v in dB(np.array(kn))][::3]))
    print(name,len(notes),'notes',len(out)//1024,'KB'); print(info[::4])
    return struct.pack('<ii',len(notes),len(out))+bytes(out)
body=piano('sal',sal,{})+piano('st',[n for i,n in enumerate(loadall('st')) if i%4!=2],{2:3,3:8,4:14})+piano('kn',loadall('kn'),{1:5,2:13})
# the mechanism's own sounds (Salamander's recordings of keys and pedals)
S=os.environ['SALAMANDER']+'/Samples/'
def noise(f,T,mono=True,g=1,start=-40):
    x=load(S+f,8); m=np.sqrt(np.convolve((x**2).sum(1),np.ones(96)/96,'same')); i=int(np.argmax(m>m.max()*10**(start/40)))
    i=max(0,i-96); x=x[i:i+int(T*SR)]; h=firwin(801,70,fs=SR,pass_zero=False); x=np.stack([fftconvolve(x[:,c],h,'same') for c in (0,1)],1)
    n=len(x); x*=np.minimum(1,np.arange(n)/48)[:,None]*np.where(np.arange(n)<.6*n,1,np.cos(np.pi/2*(np.arange(n)/n-.6)/.4)**2)[:,None]
    x=resample_poly(x,2,3,axis=0); x=x/np.abs(x).max()*.95; return x
N=[]
for r in (2,8,13,18,24,29,35,40,46,51,57,62,68,74,80,86): N.append(noise(f'rel{r}.flac',.30,start=-16).mean(1))
N=[n/np.abs(n).max()*.95 for n in N]
nb=struct.pack('<i',len(N)+8)
for n in N: nb+=struct.pack('<i',len(n)//32)+bfp(n)
for f,T in (('pedalD1',1.6),('pedalD2',1.6),('pedalU1',.6),('pedalU2',.55)):
    x=noise(f+'.flac',T,start=-24)
    for c in (0,1): nb+=struct.pack('<i',len(x)//32)+bfp(x[:,c])
z=b'PNM1'+struct.pack('<i',3)+body+nb; open(OUT,'wb').write(z+b'\0'*(-len(z)%4)); print('total',os.path.getsize(OUT)//1024,'KB noises',len(nb)//1024)
