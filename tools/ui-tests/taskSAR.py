"""Task SAR: record computer audio. A fake loopback (getDisplayMedia answered by a tone made in the page: 0.6 s silence,
1 s tone, silence) stands in for the system's sound. Checks the track menu item, the one-step Record computer audio, the quiet
song while recording, the trimmed and named clip, the Sample browser entry, no monitoring, a silent take, the Record button's
right-click and the off switch. The real loopback (Windows WASAPI, macOS Core Audio tap / ScreenCaptureKit) needs a real machine.
python3 tools/ui-tests/taskSAR.py [index.html]"""
# for: task SAR
import sys,os,json
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':120,'tracks':[{'name':'Keys','preset':'pluck','clips':[{'start':0,'len':4,'notes':[{'p':60,'s':0,'l':.5,'v':.8}]}]}]})
R=al.run;W=al.page.wait_for_timeout;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)) if info else ''))
    if not cond:bad.append(name)
ok('hooks are in place',R("typeof SAR_HOOKS==='object'&&typeof sarOpen==='function'"))
# the fake system sound: silence; __beep() plays a 1 s tone 0.6 s later
R("""(()=>{window.__gdm=0;navigator.mediaDevices.getDisplayMedia=async function(c){window.__gdm++;window.__gdmC=c;const a=new AudioContext(),d=a.createMediaStreamDestination(),o=a.createOscillator(),g=a.createGain();
 o.frequency.value=330;g.gain.value=0;o.connect(g);g.connect(d);o.start();window.__beep=()=>{const t=a.currentTime;g.gain.setValueAtTime(0,t);g.gain.setValueAtTime(.5,t+.6);g.gain.setValueAtTime(0,t+1.6)}
 const cv=document.createElement('canvas');cv.width=cv.height=16;const v=cv.captureStream(1).getVideoTracks()[0];return new MediaStream([v,...d.stream.getAudioTracks()])};return 1})()""")
r=json.loads(R("""(async()=>{const s=await navigator.mediaDevices.getUserMedia({audio:{deviceId:{exact:SAR_HOOKS.id}}});const o={a:s.getAudioTracks().length,v:s.getVideoTracks().length,live:s.getAudioTracks()[0].readyState};s.getTracks().forEach(x=>x.stop());return JSON.stringify(o)})()"""))
ok('the virtual input opens the loopback (sound only, picture dropped)',r=={'a':1,'v':0,'live':'live'},r)
ok('the share asks for system audio',R("!!(window.__gdmC&&window.__gdmC.audio&&window.__gdmC.systemAudio==='include')"))
# track menu
R("(()=>{const t=S.tracks[0];trackMenu(100,100,t,0);return 1})()")
ok('an instrument track has no Record computer audio item',R("!ctxm.innerText.includes('Record computer audio')"))
R("(()=>{addAudioTrack();const t=S.tracks[S.tracks.length-1];window.__A=t.id;trackMenu(100,100,t,0);return 1})()")
ok('an audio track menu has Record computer audio',R("ctxm.innerText.includes('Record computer audio')"))
R("(()=>{[...ctxm.querySelectorAll('*')].filter(e=>e.textContent.trim().startsWith('Record computer audio')).pop().click();return 1})()");W(300)
ok('the item turns the track to computer audio',R("!!S.tracks.find(t=>t.id===window.__A).sar"))
R("(async()=>{await sarSet(S.tracks.find(t=>t.id===window.__A),false);return 1})()")
ok('and back',R("!S.tracks.find(t=>t.id===window.__A).sar"))
# one step: Record computer audio
m0=R("S.master")
R("(async()=>{await sarQuick();return 1})()");W(400)
st=json.loads(R("JSON.stringify((()=>{const t=S.tracks.find(x=>x.sar);return{has:!!t,name:t&&t.name,arm:!!(t&&t.arm),rec:!!REC.on,master:S.master,mon:t&&ltMonMode(t),icon:!!document.querySelector('.hdr[data-id=\"'+(t&&t.id)+'\"] .sarI')}})())"))
ok('one step makes a "Computer audio" track, armed and recording',st['has'] and st['name']=='Computer audio' and st['arm'] and st['rec'],st)
ok('the song is quiet while it records',st['master']<=-60,st['master'])
ok('the track is never monitored',st['mon']=='off',st['mon'])
ok('the header marks the track',st['icon'])
R("window.__beep();1");W(2600)
R("(async()=>{await recStop();stop();return 1})()");W(1500)
c=json.loads(R("""JSON.stringify((()=>{const t=S.tracks.find(x=>x.sar),c=t.clips[t.clips.length-1];if(!c)return{n:0};const B=BUFS.get(c.buf);let pk=0;if(B){const d=B.buf.getChannelData(0),sr=B.buf.sampleRate,i0=Math.floor(c.off/(S.bpm/60)*sr),i1=Math.floor((c.off+c.len)/(S.bpm/60)*sr);for(let i=i0;i<i1;i++)pk=Math.max(pk,Math.abs(d[i]))}
 return{n:t.clips.length,name:c.name,start:c.start,len:c.len,off:c.off,pk,master:S.master}})())"""))
ok('the song volume is back after Stop',c.get('master')==m0,(c.get('master'),m0))
ok('one clip was recorded',c['n']==1,c)
ok('it is named "Computer audio HH:MM"',str(c.get('name','')).startswith('Computer audio ') and ':' in c.get('name',''),c.get('name'))
ok('silence trimmed: the clip is about the 1 s tone (2 beats at 120)',1.6<c.get('len',0)<2.4,c)
ok('the clip starts where the tone began, not at the take start',c.get('off',0)>0.6,c)
ok('the clip plays sound',c.get('pk',0)>0.2,c.get('pk'))
W(800)
e=json.loads(R("""(async()=>{const e=FTSB.files.find(x=>x.d==='sarrec');if(!e)return JSON.stringify({});const f=await ftsbFile(e);return JSON.stringify({n:e.n,size:f&&f.size,dir:(FTSB.dirs.find(d=>d.id==='sarrec')||{}).name})})()"""))
ok('the take is in the Sample browser under Computer recordings',e.get('dir')=='Computer recordings' and (e.get('size') or 0)>44100*3*.8,e)
# a silent take is left out
R("(async()=>{const t=S.tracks.find(x=>x.sar);await sarSet(t,false);await sarSet(t,true);return 1})()");W(300)
n0=R("S.tracks.find(x=>x.sar).clips.length")
R("(async()=>{const t=S.tracks.find(x=>x.sar);if(!t.arm)await armTrack(t);recStart();return 1})()");W(1500)
R("(async()=>{await recStop();stop();return 1})()");W(800)
ok('a silent take is left out',R("S.tracks.find(x=>x.sar).clips.length")==n0)
# the Record button's right-click
R("(()=>{const b=document.getElementById('bRec'),r=b.getBoundingClientRect();b.dispatchEvent(new MouseEvent('contextmenu',{bubbles:true,cancelable:true,clientX:r.x+3,clientY:r.y+3}));return 1})()");W(200)
ok('right-click on Record offers Record computer audio',R("!ctxm.hidden&&ctxm.innerText.includes('Record computer audio')&&ctxm.innerText.includes('Song plays while recording')"))
R("document.body.click();1")
ok('the command list has Record computer audio',R("SCM.has('rec.computer')"))
# off switch
R("UI.sarX=false;1")
R("(()=>{trackMenu(100,100,S.tracks.find(x=>x.sar),0);return 1})()")
ok('off switch removes the menu item',R("!ctxm.innerText.includes('Record computer audio')"))
ok('off switch: the track is an ordinary audio track again',R("!SAR_HOOKS.on(S.tracks.find(x=>x.sar))"))
R("UI.sarX=true;document.body.click();1")
errs=[x for x in al.errors if 'SAR' in x or 'sar' in x]
ok('no page errors from the block',not errs,errs[:2])
al.stop()
print('\n'+('ALL OK' if not bad else 'FAILED: '+', '.join(bad)));sys.exit(1 if bad else 0)
