import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); os.environ['OMP_NUM_THREADS']='1'
from fit import *
import pickle,time
NN=['A','C','D#','F#']
def keyof(nm):
    N={'C':0,'C#':1,'D':2,'D#':3,'E':4,'F':5,'F#':6,'G':7,'G#':8,'A':9,'A#':10,'B':11}
    i=2 if nm[1]=='#' else 1; return 12*(int(nm[i:])+1)+N[nm[:i]]
def rms(o): return np.sqrt((o**2).mean())
def job(a):
    name,key,ref,layers,out=a; t0=time.time()
    X={}; 
    for l,f in layers.items():
        x=load(f,9 if key<70 else 5); X[l]=x[onset(x):]
    x=X[ref]; P,f1,B=find_partials(x,key); ps=[]
    for n,f,db in P:
        p=fit_partial(x,f,f1); 
        if p is not None: p['num']=n; ps.append(p)
    # extra modes: what still rings after the partials are gone (longitudinal and phantom partials, body)
    r=x-synth(ps,[p['A'] for p in ps],len(x))
    bad=[]
    for it in range(40):
        a,b=int(.03*SR),int(.03*SR)+int(.45*SR); w=np.hanning(b-a)[:,None]; nf=1<<16
        S=np.sqrt((np.abs(np.fft.rfft(r[a:b]*w,nf,axis=0))**2).sum(1)); S[:int(30/(SR/nf))]=0; S[int(9000/(SR/nf)):]=0
        for g in bad: S[max(0,int((g-6)/(SR/nf))):int((g+6)/(SR/nf))+1]=0
        k=int(np.argmax(S)); f=k*SR/nf; full=np.sqrt((np.abs(np.fft.rfft(x[a:b]*w,nf,axis=0))**2).sum(1)).max()
        if S[k]<full*10**(-52/20): break
        p=fit_partial(r,f,40 if key<60 else 90,2)
        if p is None: bad.append(f); continue
        s=synth([p],[p['A']],len(x)); r2=r-s
        if (r2[a:b]**2).sum()>(r[a:b]**2).sum()*.9995: bad.append(f); continue
        r=r2; p['num']=0; ps.append(p)
    res={};gains={}
    for l,xl in X.items():
        if l==ref: As=[p['A'] for p in ps]; rr=xl-synth(ps,As,len(xl))
        else:   # the partials first, then what rings beside them, from what is left (as they were found)
            As=[amps(xl,p) if p['num'] else 0*p['A'] for p in ps]; rr=xl-synth(ps,As,len(xl))
            seen=[]
            for i,p in enumerate(ps):
                if p['num']: continue
                if any(abs(p['f0']-g)<p['bw'] for g in seen): rr=xl-synth(ps,As,len(xl)); seen=[]
                As[i]=amps(rr,p); seen.append(p['f0'])
            rr=xl-synth(ps,As,len(xl))
        res[l]=(rr)[:int(.6*SR)].astype(np.float32); gains[l]=As
    er=rms(res[ref][int(.1*SR):])/rms(x[int(.1*SR):int(.6*SR)]); er0=rms(res[ref][:int(.1*SR)])/rms(x[:int(.1*SR)])
    pickle.dump(dict(key=key,f1=f1,B=B,ps=ps,gains=gains,res=res,ref=ref),open(out,'wb'))
    return f"{name} {key} part {sum(p['num']>0 for p in ps)} extra {sum(p['num']==0 for p in ps)} modes {sum(len(p['f']) for p in ps)} resid 0-100ms {20*np.log10(er0):.1f} dB later {20*np.log10(er):.1f} dB  {time.time()-t0:.0f}s"
if __name__=='__main__':
    from multiprocessing import Pool
    S=os.environ['SALAMANDER']+'/Samples/'; os.makedirs('sal',exist_ok=True)
    names=['A0']+[n+str(o) for o in range(1,8) for n in ['C','D#','F#','A']]+['C8']
    if len(sys.argv)>1: names=sys.argv[1].split(',')
    J=[(n,keyof(n),13,{l:f'{S}{n}v{l}.flac' for l in (1,3,5,7,9,11,13,16)},f'sal/{keyof(n)}.pkl') for n in names]
    with Pool(4) as p:
        for r in p.imap_unordered(job,J): print(r,flush=True)
