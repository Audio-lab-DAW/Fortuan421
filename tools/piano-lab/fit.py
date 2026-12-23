"""Fits one struck piano note: each partial = K damped complex exponentials shared by L and R.
 fit.py NOTEKEY refwav layerwavs... ; library use from run.py"""
import numpy as np, soundfile as sf
from scipy.signal import firwin, fftconvolve
SR=48000
def load(f,maxs=12.0):
    x,s=sf.read(f,always_2d=True,frames=int(48000*(maxs+1)))
    if x.shape[1]==1: x=np.repeat(x,2,1)
    if s!=SR:
        from scipy.signal import resample_poly
        from math import gcd
        g=gcd(s,SR); x=resample_poly(x,SR//g,s//g,axis=0)
    return x
def onset(x):
    # start of the sound: 1 ms energy first above -34 dB of the peak in the first 0.3 s
    m=np.convolve((x[:int(.4*SR)]**2).sum(1),np.ones(24)/24,'same'); pk=m.max()
    i=int(np.argmax(m>pk*10**(-3.0)))
    return max(0,i-24)
def find_partials(x,key,nmax=110,fmax=14000,floor=-78):
    """x from the onset. returns list of (n,f), f0,B"""
    f0=440*2**((key-69)/12)
    N=int(min(len(x),SR*max(.7,min(2.5,60/f0)))); a=int(.02*SR)
    seg=(x[a:a+N]).copy(); w=np.hanning(len(seg)); nf=1<<int(np.ceil(np.log2(len(seg)*4)))
    S=np.sqrt((np.abs(np.fft.rfft(seg*w[:,None],nf,axis=0))**2).sum(1))+1e-12
    df=SR/nf; ref=S.max(); out=[]; B=max(1e-5,10**(-4.0+.04*(key-48)) if key>=48 else 10**(-4+.033*max(0,36-key))); f1=f0
    ns=[];fs=[]
    for n in range(1,nmax+1):
        fp=n*f1*np.sqrt(1+B*n*n)
        if fp>min(fmax,.46*SR): break
        tol=max(.028*f0*(1+ .12*min(n,10)) if n>3 else .035*f0*n**.5, 1.5)
        tol=min(tol,.33*f0)
        lo,hi=int((fp-tol)/df),int((fp+tol)/df)+2
        k=lo+int(np.argmax(S[lo:hi])); db=20*np.log10(S[k]/ref)
        # contrast with the surroundings
        b1,b2=int((fp-.5*f0)/df),int((fp+.5*f0)/df); med=np.median(S[max(b1,0):b2])
        if db>floor and S[k]>4*med:
            p=.5*(S[k-1]-S[k+1])/(S[k-1]-2*S[k]+S[k+1]); f=(k+p)*df
            ns.append(n);fs.append(f);out.append((n,f,db))
            if len(ns)>=3:   # refit f1,B on (f/n)^2 = f1^2 (1+B n^2), weighted
                nn=np.array(ns,float);yy=(np.array(fs)/nn)**2; W=np.sqrt(nn)
                for _ in range(3):
                    A=np.stack([np.ones_like(nn),nn**2],1); c=np.linalg.lstsq(A*W[:,None],yy*W,rcond=None)[0]
                    r=(A@c-yy)/yy; W=np.sqrt(nn)/(1+(r/3e-4)**2)
                if c[0]>0 and c[1]/c[0]>0 and c[1]/c[0]<.05: f1=np.sqrt(c[0]);B=c[1]/c[0]
    return out,f1,B
NF=1<<19
_H={};_X={}
def spec(x):
    k=id(x)
    if k not in _X or _X[k][0] is not x:
        if len(_X)>10: _X.clear()
        _X[k]=(x,np.fft.fft(np.pad(x,((0,NF-len(x)),(0,0))),axis=0))
    return _X[k][1]
def base(x,f,D,bw):
    """band around f, moved to 0 Hz, one value every D samples; D and f are returned exact (bin aligned)"""
    X=spec(x); c=int(round(f*NF/SR)); Nd=int(round(NF/D)); Nd+=Nd&1; D=NF/Nd
    if bw not in _H:
        L=int(3.2*SR/bw)|1; h=firwin(L,bw/2,fs=SR,window=('kaiser',8.)); hh=np.zeros(NF); hh[:L]=h; hh=np.roll(hh,-(L//2)); _H[bw]=(np.fft.fft(hh).real,L//2)
    H,pad=_H[bw]; k=np.arange(-(Nd//2),Nd//2)
    Y=X[(c+k)%NF]*H[k%NF][:,None]
    y=np.fft.ifft(np.fft.ifftshift(Y,axes=0),axis=0)*(Nd/NF)
    return y[:int(len(x)/D)],pad,D,c*SR/NF
def esprit(Y,K,L=None):
    M=len(Y); L=L or M//2
    H=np.concatenate([np.lib.stride_tricks.sliding_window_view(Y[:,c],L) for c in range(Y.shape[1])],0)  # (rows,L)
    R=H.conj().T@H; w,V=np.linalg.eigh(R); V=V[:,::-1][:,:K].conj()
    z=np.linalg.eigvals(np.linalg.lstsq(V[:-1],V[1:],rcond=None)[0]); return z,w[::-1]
def ls_amp(Y,z,k0,D,w=None):
    """complex amplitudes at t=0 of poles z (per decimated sample) for baseband Y from sample k0"""
    m=np.arange(k0,k0+len(Y)); V=z[None,:]**m[:,None]; s=np.linalg.norm(V,axis=0)+1e-30
    
    if w is None: A=np.linalg.lstsq(V/s,Y,rcond=1e-4)[0]/s[:,None]
    else: s=np.linalg.norm(V*w[:,None],axis=0)+1e-30; A=np.linalg.lstsq(V*w[:,None]/s,Y*w[:,None],rcond=1e-4)[0]/s[:,None]
    return A,V@A
def fit_partial(x,f,f0,KM=4):
    bw=float(np.clip(.8*f0,20,110 if f<2500 else 160 if f0<700 else 260 if f0<1500 else 500)); D=int(SR/(bw*1.25)); y,pad,D,f=base(x,f,D,bw)
    k0=int(np.ceil(pad/D)) ; e=(np.abs(y)**2).sum(1)
    if len(e)<k0+12: return None
    # noise floor from the end, keep to 45 dB below the peak or the floor
    es=np.convolve(e,np.ones(5)/5,'same'); pk=es[k0:].max(); nfl=np.median(e[-max(8,len(e)//12):]); th=max(pk*10**-5.0,nfl*3)
    ab=np.nonzero(es[k0:]>th)[0]; end=k0+max(14,(ab[-1] if len(ab) else 0)+1); end=min(end,len(y),k0+460)
    Y=y[k0:end]; best=None; ev=np.convolve((np.abs(Y)**2).sum(1),np.ones(7)/7,'same'); W=(ev+ev.max()*1e-6+nfl)**-.35; W/=W.max(); en=((np.abs(Y)*W[:,None])**2).sum()
    # poles from the whole note and from its tail (the quiet, slow part the whole fit does not see)
    def poles(Q,K):
        if len(Q)<4*K+4: return np.zeros(0,complex)
        z,_=esprit(Q,K); r=np.abs(z); fo=np.angle(z)*SR/D/2/np.pi
        ok=(np.abs(fo)<bw*.45)&(r>np.exp(-D/((.016 if f<2500 else .010)*SR)))&(r>1e-3); z=z[ok]; r=np.abs(z)
        return np.minimum(r,np.exp(-6.9*D/(45*SR)))*np.exp(1j*np.angle(z)) if len(z) else z
    c=np.cumsum(ev)/ev.sum(); tails=[int(np.argmax(c>q)) for q in (.9,.985)]
    P1=[poles(Y,K) for K in range(1,KM+1)]; P2=[np.zeros(0,complex)]+[poles(Y[t:],K) for t in tails for K in (1,2)]
    for a1 in P1:
        for a2 in P2:
            z=list(a1)
            for q in a2:
                if all(abs(np.angle(q/u))*SR/D/2/np.pi>.12 or abs(np.log(abs(q)/abs(u)))*SR/D>.35 for u in z): z.append(q)
            if not z or len(z)>KM+1: continue
            z=np.array(z); A,Yh=ls_amp(Y,z,k0,D,W); er=((np.abs(Y-Yh)*W[:,None])**2).sum()/en
            if np.abs(A).max()/(np.sqrt(pk)+1e-30)>4: continue
            sc=np.log10(er+1e-5)+.10*len(z)
            if best is None or sc<best[0]: best=(sc,z,A,er)
    if best is None: return None
    _,z,A,er=best
    return dict(f=f+np.angle(z)*SR/D/2/np.pi, d=-np.log(np.abs(z))*SR/D, A=A, er=er, f0=f, bw=bw, D=D, n=end-k0, k0=k0)
def amps(x,p):
    """amplitudes of a fitted partial's modes in another layer"""
    y,pad,_,_=base(x,p['f0'],p['D'],p['bw']); k0=p['k0']; end=min(len(y),k0+p['n']); m=min(end-k0,len(y)-k0)
    z=np.exp((-p['d']+2j*np.pi*(p['f']-p['f0']))/SR*p['D']); A,_=ls_amp(y[k0:end],z,k0,p['D']); return A
def synth(ps,As,N):
    o=np.zeros((N,2)); B=512; nb=N//B+1; tb=np.arange(B)/SR
    out=np.zeros((nb*B,2))
    s1=[];A1=[]
    for p,A in zip(ps,As):
        for i in range(len(p['f'])): s1.append(-p['d'][i]+2j*np.pi*p['f'][i]); A1.append(A[i])
    s1=np.array(s1);A1=np.array(A1); inner=np.exp(np.outer(tb,s1)); step=np.exp(s1*B/SR); st=np.ones(len(s1),complex)
    for b in range(nb):
        out[b*B:(b+1)*B]=2*np.real(inner@(A1*st[:,None])); st*=step
    return out[:N]
