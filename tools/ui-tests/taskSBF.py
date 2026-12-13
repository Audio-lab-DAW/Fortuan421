"""Task SBF: "Find similar samples" from a clip, the Sampler and a sample pad (right-click) opens the Samples tab ranked by likeness.
Uses 6 small generated sounds (kicks, hats, pads). A kick clip must find the kicks first.
python3 tools/ui-tests/taskSBF.py [index.html]"""
# for: task SBF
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
FILES={'Kick deep.wav':kick(45,9),'Kick tight.wav':kick(60,16),'Kick round.wav':kick(52,11),
 'Hat closed.wav':hat(60,2),'Hat bright.wav':hat(45,3),'Pad C major.wav':pad([60,64,67])}
B64={k:base64.b64encode(wav(v)).decode() for k,v in FILES.items()}
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':120,'tracks':[{'name':'Keys','preset':'pluck','clips':[{'start':0,'len':4,'notes':[{'p':60,'s':0,'l':.5,'v':.8}]}]}]})
R=al.run;W=al.page.wait_for_timeout;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)) if info else ''))
    if not cond:bad.append(name)
ok('hooks are in place',R("typeof SBF_HOOKS==='object'&&typeof SBD_HOOKS==='object'"))
# a kick clip on an audio track, kick part in the first half, then silence
R("window.__K=%s;1"%json.dumps(np.round(kick(50,10)/np.abs(kick(50,10)).max()*.8,4).tolist()))
R("""(()=>{ensureCtx();const sr=44100,x0=window.__K,b=new AudioBuffer({length:x0.length,sampleRate:sr,numberOfChannels:1});b.getChannelData(0).set(x0);
 const id=addBuf(b);const t=S.tracks[0];window.__clip={id:'sbfc',start:0,len:1,off:0,buf:id,dur:b.duration,name:'My kick'};t.clips.push(window.__clip);changed(false);return 1})()""")
# empty library: opens the Samples tab and does not crash
R("SBF_HOOKS.clip(S.tracks[0],window.__clip);1");W(300)
ok('empty library opens the Samples tab',R("SBD_HOOKS.state().open===true"))
R("SBD_HOOKS.close();1")
R("window.__B=%s;1"%json.dumps(B64))
R("""(async()=>{const L=Object.entries(window.__B).map(([n,b])=>{const s=atob(b),u=new Uint8Array(s.length);for(let i=0;i<s.length;i++)u[i]=s.charCodeAt(i);return new File([u],n,{type:'audio/wav'})});
  ftsbOpen();await FT_HOOKS.sampleBrowser.addFiles(L);return 1})()""")
for i in range(60):
    W(500)
    if R("FTSB.files.length&&FTSB.files.every(e=>e.a&&e.a.v===2)&&!SBX.run"):break
# the item is in the clip menu (read from the open menu)
HAS="ctxm.innerText.includes('Find similar samples')"
R("clipMenu(100,100,S.tracks[0],window.__clip);1")
ok('the clip menu has "Find similar samples"',R(HAS))
R("[...ctxm.querySelectorAll('*')].filter(e=>e.textContent.includes('Find similar samples')).pop().click();1");W(500)
r=json.loads(R("JSON.stringify({open:SBD_HOOKS.state().open,seed:!!SBD_HOOKS.state().seed,name:SBD_HOOKS.state().seed&&SBD_HOOKS.state().seed.name,top:FT_HOOKS.sampleBrowser.similarTo(SBD_HOOKS.state().seed.an,{n:3}).map(p=>p.e.n)})"))
ok('the Samples tab opens "Similar to My kick"',r['open'] and r['name']=='My kick',r)
ok('a kick clip finds the kicks first',all(n.startswith('Kick') for n in r['top']),r['top'])
# off switch
R("UI.sbfX=false;clipMenu(100,100,S.tracks[0],window.__clip);1")
ok('off switch removes the item',R("!("+HAS+")"))
R("UI.sbfX=true;1")
# cut: first 20 s only
n=R("(()=>{const b=new AudioBuffer({length:44100*40,sampleRate:44100,numberOfChannels:1});return sbfCut(b,0,40).length})()")
ok('a long sound is cut to 20 s',n==44100*20,n)
# audio MIDI clip has no item
R("clipMenu(100,100,S.tracks[0],S.tracks[0].clips.find(c=>c.notes));1")
ok('a MIDI clip has no item',R("!("+HAS+")"))
# the Sampler's picture and a sample pad
al.build({'bpm':120,'tracks':[{'name':'S','preset':'sampler','clips':[]},{'name':'D','preset':'drums','clips':[]}]})
rc="cv.dispatchEvent(new MouseEvent('contextmenu',{bubbles:true,cancelable:true,clientX:50,clientY:50}));return ctxm.innerText.includes('Find similar samples')"
ok('the Sampler picture has the item',R("(()=>{selT=S.tracks[0].id;renderFx();const cv=fxin.querySelector('canvas.ivz[data-k=samp]');if(!cv)return false;"+rc+"})()"))
ok('a sample pad has the item',R("(()=>{selT=S.tracks[1].id;const I=S.tracks[1].inst,b=new AudioBuffer({length:22050,sampleRate:44100,numberOfChannels:1});b.getChannelData(0).fill(.1);ensurePads(I);Object.assign(I.pads[0],{type:'smp',buf:addBuf(b),s:0,e:.5,name:'Snap'});renderFx();const cv=fxin.querySelector('button.pad[data-pad=\"0\"]');if(!cv)return false;"+rc+"})()"))
ok('no page errors',not al.errors,al.errors[:3])
al.stop();print('task SBF:',len(bad),'failed');sys.exit(1 if bad else 0)
