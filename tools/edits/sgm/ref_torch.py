import numpy as np, onnxruntime as ort, torch, json, sys, onnx
f=sys.argv[1]; out=sys.argv[2]
m=onnx.load(f,load_external_data=False); md={p.key:p.value for p in m.metadata_props}; del m
x=np.fromfile('clip.f32',dtype=np.float32).reshape(-1,2).T.copy()
L=int(md['segment_samples']); Lc=int(md.get('logical_segment_samples',L)); N=int(md['stft_n_fft']); hop=int(md['stft_hop_length'])
win=torch.hann_window(N) if md['stft_window']=='hann' else torch.ones(N); nm=md['stft_normalized']=='true'
comp=md.get('output_complement')=='true'
s=ort.InferenceSession(f,providers=['CPUExecutionProvider'])
total=x.shape[1]; ST=int(Lc*.75); half=Lc//2; pk=max(half,Lc-half)
wt=np.array([(i+1 if i<half else Lc-i)/pk for i in range(Lc)],dtype=np.float32)
nso=2 if comp else int(md.get('num_stems',len(json.loads(md['sources'])))); out_=np.zeros((nso,2,total),np.float32); ws=np.zeros(total,np.float32)
for s0 in range(0,total,ST):
  cl=min(Lc,total-s0); d=Lc-cl; a0=s0-d//2
  seg=np.zeros((2,L),np.float32)
  for i in range(Lc):
    q=a0+i
    if 0<=q<total: seg[:,i]=x[:,q]
  sp=torch.stft(torch.from_numpy(seg),N,hop,N,window=win,center=True,normalized=nm,return_complex=True)
  r=s.run(None,{'spec_real':sp.real.numpy()[None].astype(np.float32),'spec_imag':sp.imag.numpy()[None].astype(np.float32)})
  oc=torch.complex(torch.from_numpy(r[0][0]),torch.from_numpy(r[1][0]))  # S,2,F,T
  y=torch.istft(oc.reshape(-1,oc.shape[-2],oc.shape[-1]),N,hop,N,window=win,center=True,normalized=nm,length=L).reshape(oc.shape[0],2,L).numpy()
  if comp: y=np.concatenate([y,seg[None]-y],0)
  out_[:,:,s0:s0+cl]+=y[:,:,d//2:d//2+cl]*wt[:cl]
  ws[s0:s0+cl]+=wt[:cl]
  print('chunk',s0,flush=True)
out_/=np.maximum(ws,1e-8); out_.tofile(out)
