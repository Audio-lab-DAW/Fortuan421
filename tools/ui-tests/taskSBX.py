"""Task SBX: the Sample browser's listening engine (fingerprint, character, Find similar, Fits this song).
Makes 12 small test sounds in memory (kicks, hats, pads, bass loops, drum loops), adds them as a folder, lets the background
analysis run, and checks that the likeness ranking groups them by family and that Fits this song follows the song's key/tempo.
python3 tools/ui-tests/taskSBX.py [index.html]"""
# for: task SBX
import sys,os,json,io,wave,base64
import numpy as np
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
from alab import AudioLab
SR=44100;rng=np.random.default_rng(7)
def wav(x):
    x=np.clip(x/max(1e-9,np.abs(x).max())*.8,-1,1);b=io.BytesIO();w=wave.open(b,'wb');w.setnchannels(1);w.setsampwidth(2);w.setframerate(SR);w.writeframes((x*32767).astype('<i2').tobytes());w.close();return b.getvalue()
t=lambda d:np.arange(int(SR*d))/SR
def kick(f0,dec):
    tt=t(.5);ph=2*np.pi*np.cumsum(f0+120*np.exp(-tt*30))/SR;return np.sin(ph)*np.exp(-tt*dec)
def hat(dec,hp):
    tt=t(.25);n=rng.standard_normal(len(tt));n=np.diff(n,n=hp,prepend=np.zeros(hp));return n*np.exp(-tt*dec)
def note(m):return 440*2**((m-69)/12)
def pad(ms,d=4):
    tt=t(d);x=sum(np.sin(2*np.pi*note(m)*tt)+.3*np.sin(4*np.pi*note(m)*tt) for m in ms);return x*np.minimum(1,tt*2)*np.minimum(1,(d-tt)*2)
def bassloop(root,bpm,bars=2):
    beat=60/bpm;d=bars*4*beat;tt=t(d);x=np.zeros(len(tt))
    for i in range(bars*8):
        a=int(i*beat/2*SR);n=int(beat/2*.8*SR);m=root+(0 if i%4 else 0)+(7 if i%8==6 else 0)+(12 if i%8==3 else 0)
        s=np.arange(n)/SR;w=np.sign(np.sin(2*np.pi*note(m)*s))*.5+np.sin(2*np.pi*note(m)*s);x[a:a+n]+=w*np.exp(-s*4)
    return x
def drumloop(bpm,bars=2,bright=1):
    beat=60/bpm;d=bars*4*beat;x=np.zeros(int(SR*d));k=kick(50,12);h=hat(40,1+bright)
    for i in range(bars*4):
        a=int(i*beat*SR);x[a:a+len(k)]+=k[:len(x)-a]
    for i in range(bars*8):
        a=int((i+.5)*beat/2*SR) if False else int(i*beat/2*SR);x[a:a+len(h)]+=.4*h[:len(x)-a]
    return x
FILES={'Kick deep.wav':kick(45,9),'Kick tight.wav':kick(60,16),'Kick round.wav':kick(52,11),
 'Hat closed.wav':hat(60,2),'Hat bright.wav':hat(45,3),'Hat soft.wav':hat(30,1),
 'Pad C major.wav':pad([60,64,67]),'Pad F major.wav':pad([65,69,72]),'Pad A minor.wav':pad([57,60,64]),
 'Bass A minor 120 bpm loop.wav':bassloop(33,120),'Bass E 128 bpm loop.wav':bassloop(28,128),
 'Drums 120 bpm loop.wav':drumloop(120),'Drums 96 bpm loop.wav':drumloop(96,bright=2)}
B64={k:base64.b64encode(wav(v)).decode() for k,v in FILES.items()}
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':120,'tracks':[{'name':'Keys','preset':'pluck','clips':[{'start':0,'len':8,'notes':[{'p':p,'s':i*.5,'l':.5,'v':.8} for i,p in enumerate([57,60,64,69,57,60,64,67,62,65,69,57])]}]}]})
R=al.run;W=al.page.wait_for_timeout;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)) if info else ''))
    if not cond:bad.append(name)
R("window.__B=%s;1"%json.dumps(B64))
R("""(async()=>{const L=Object.entries(window.__B).map(([n,b])=>{const s=atob(b),u=new Uint8Array(s.length);for(let i=0;i<s.length;i++)u[i]=s.charCodeAt(i);return new File([u],n,{type:'audio/wav'})});
  ftsbOpen();await FT_HOOKS.sampleBrowser.addFiles(L);return 1})()""")
for i in range(60):
    W(500)
    if R("FTSB.files.length&&FTSB.files.every(e=>e.a&&e.a.v===2)&&!SBX.run"):break
H="FT_HOOKS.sampleBrowser"
A=json.loads(R("JSON.stringify(FTSB.files.map(e=>({n:e.n,t:e.a.t,b:e.a.b,k:e.a.k&&ftaKeyName(e.a.k),w:e.a.w,br:e.a.br,pu:e.a.pu,nz:e.a.nz,lo:e.a.lo,pk:e.a.pk,fp:(e.a.fp||[]).length})))"))
for a in A:print('   ',a['n'][:30].ljust(30),a['t'].ljust(8),str(a['b']).ljust(6),str(a['k']).ljust(4),'br',a['br'],'pu',a['pu'],'nz',a['nz'],'lo',a['lo'],a['w'])
ok('every file listened to (v2, fingerprint, peaks)',len(A)==len(FILES) and all(a['fp']==34 and len(a['pk'] or '')==48 for a in A))
def top(n,k=2):return json.loads(R("JSON.stringify(%s.similar(FTSB.files.find(e=>e.n==%s),{n:%d}).map(p=>p.e.n))"%(H,json.dumps(n),k)))
fam=lambda n:n.split()[0]
for n in ['Kick deep.wav','Hat closed.wav','Pad C major.wav','Drums 120 bpm loop.wav']:
    tp=top(n);ok('Find similar: the nearest to %s is the same family'%n,fam(tp[0])==fam(n),tp)
ok('hats are bright, kicks are bassy',all('bright' in a['w'] or a['br']>.6 for a in A if a['n'].startswith('Hat c') or a['n'].startswith('Hat b')) and all(a['lo']>.4 for a in A if a['n'].startswith('Kick')))
so=json.loads(R(H+".song().key?JSON.stringify("+H+".song()):'null'"));ok('the song key comes from the notes (A minor / C)',so and so['src']=='notes' and so['key']['r'] in(9,0),so)
fits=json.loads(R("JSON.stringify(Object.fromEntries(FTSB.files.map(e=>[e.n,%s.fits(e)])))"%H))
ok('Fits: C major pad and A minor bass fit, 128 BPM bass does not',fits['Pad C major.wav']['key'] and fits['Hat closed.wav']['key'] is None and fits['Bass A minor 120 bpm loop.wav']['s']>.8 and fits['Bass E 128 bpm loop.wav']['tempo'] is False,{k:fits[k]['why'] for k in['Hat closed.wav','Pad C major.wav','Bass A minor 120 bpm loop.wav','Bass E 128 bpm loop.wav']})
R(H+".fitOnly(true);1");n1=R("FTSB.res.length");R(H+".fitOnly(false);1");ok('Fits this song filters the list',0<n1<len(A),n1)
R(H+".seed(FTSB.files.find(e=>e.n=='Hat soft.wav'));1");W(200);r=json.loads(R("JSON.stringify(FTSB.res.slice(0,2).map(e=>e.n))"));
ok('a seed ranks the list by likeness and shows the bar',fam(r[0])=='Hat' and R("!!FTSB.el.querySelector('.sbxb')&&FTSB.el.querySelector('.sbxb').textContent.includes('Similar to')"),r)
R(H+".seed(null);1")
c=json.loads(R("(()=>{const sr=44100,b=new AudioBuffer({length:sr/2,sampleRate:sr,numberOfChannels:1}),x=b.getChannelData(0);for(let i=0;i<x.length;i++){const tt=i/sr;x[i]=Math.sin(2*Math.PI*(48*tt+4*(1-Math.exp(-tt*30))))*Math.exp(-tt*10)}const a=%s.analyseBuffer(b,'clip');return JSON.stringify(%s.similarTo(a,{n:1}).map(p=>p.e.n))})()"%(H,H)))
ok('a buffer from outside the library (a clip) finds the kick',c and fam(c[0])=='Kick',c)
R("start();1");W(300);R("FTSB.files.forEach(e=>e.a=null);sbxRun();1");W(1500);ok('nothing is analysed while the song plays',R("FTSB.files.every(e=>!e.a)"))
R("stop();1");W(4000);ok('it resumes after stop',R("FTSB.files.filter(e=>e.a&&e.a.v===2).length")>0)
ok('no page errors',not al.errors,al.errors[:3])
al.stop();print('task SBX:',len(bad),'failed');sys.exit(1 if bad else 0)
