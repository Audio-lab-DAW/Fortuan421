# for: task CRO
# A repeated clip stays ONE clip when it is moved (Ilja, 16 Dec 2026): python3 tools/ui-tests/taskCRO.py index.html
# Real pointer drags: pull a MIDI and an audio clip out with the repeat tab, then grab a later repeat (body and name strip) and drag it
# left past the song start, right, and back. After every drag the chain is still one unbroken chain (every repeat touches the next,
# nothing overlaps, same group id) and all repeats moved by the same amount. Also: the arrow-key nudge with one repeat selected moves
# the whole chain, and a plain selection of two separate clips keeps its spacing at the song start.
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';site='/tmp/crot/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8834'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8834','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const sr=44100,n=sr*8,ab=ctx.createBuffer(2,n,sr);for(let c=0;c<2;c++){const d=ab.getChannelData(c);for(let i=0;i<n;i++)d[i]=Math.sin(i/30)*.5*Math.exp(-(i%(sr/2))/(sr*.1))}
 const id=addBuf(ab),M=mkTrack('midi',null,'Saw lead'),A=mkTrack('audio',null,'Drums'),Q=mkTrack('midi',null,'Pair');S.tracks=[M,A,Q];
 const notes=[];for(let k=0;k<16;k++)notes.push({s:k,p:60+(k%5),l:.5,v:100});
 const m=mkClip({start:0,len:16,off:0,name:'Saw lead',notes});M.clips.push(m);
 const a=mkClip({start:0,len:8,off:0,name:'Drums',buf:id,dur:ab.duration});A.clips.push(a);
 const p1=mkClip({start:2,len:4,off:0,name:'P1',notes:notes.slice(0,4).map(q=>({...q}))}),p2=mkClip({start:10,len:4,off:0,name:'P2',notes:notes.slice(0,4).map(q=>({...q}))});Q.clips.push(p1,p2);
 window.__m=m;window.__a=a;window.__p1=p1;window.__p2=p2;V.x=-1;V.ppb=14;V.th=110;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
fails=[]
def ck(n,v,info=''):
  print(('ok   ' if v else 'FAIL ')+n+(' '+str(info) if (not v and info) else ''))
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':800}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8834/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev(SET);pg.wait_for_timeout(600);ev(SET);pg.wait_for_timeout(600)
  RR=json.loads(ev("JSON.stringify((r=>({rx:r.left,ry:r.top,z:ZOOM}))(arr.getBoundingClientRect()))"));z=RR['z']
  sx=lambda x:RR['rx']+x*z;sy=lambda y:RR['ry']+y*z
  geo=lambda cid:json.loads(ev("(id=>{const f=findClip(id);return JSON.stringify(clipGeom(S.tracks.indexOf(f.t),f.c))})('%s')"%cid))
  chain=lambda ti:json.loads(ev("JSON.stringify(S.tracks[%d].clips.slice().sort((a,b)=>a.start-b.start).map(q=>({id:q.id,s:q.start,l:q.len,rg:q.rg||null})))"%ti))
  def one(ti,name,n=None):
    cs=chain(ti);rg={c['rg'] for c in cs};touch=all(abs(cs[i]['s']+cs[i]['l']-cs[i+1]['s'])<1e-6 for i in range(len(cs)-1))
    big=json.loads(ev("JSON.stringify(crpChain(S.tracks[%d],S.tracks[%d].clips[0]).length)"%(ti,ti)))
    ck(name+': still one clip (one group, every repeat touches the next, nothing overlaps)',len(rg)==1 and None not in rg and touch and big==len(cs) and (n is None or len(cs)==n),cs);return cs
  def drag(x0,y0,dx,steps=12):
    pg.mouse.move(x0,y0);pg.wait_for_timeout(120);pg.mouse.down()
    for k in range(1,steps+1):pg.mouse.move(x0+dx*k/steps,y0);pg.wait_for_timeout(20)
    pg.mouse.up();pg.wait_for_timeout(300)
  def pull(var,ti,beats):
    G=geo(ev(var+".id"));pg.mouse.move(sx(G['x']+G['w']*.4),sy(G['y']+G['h']*.6));pg.wait_for_timeout(300)
    R=ev("CET_HOOKS.state()")['act']['R'];drag(sx(R['x']+R['w']-3),sy(R['y']+R['h']/2),beats*14*z,20)
  for var,ti,L,beats,kind in (('__m',0,16,20,'MIDI'),('__a',1,8,12,'audio')):
    pull(var,ti,beats);cs=one(ti,kind+' after the repeat tab',3)
    pg.mouse.click(sx(700),sy(geo(cs[0]['id'])['y']+400));pg.wait_for_timeout(200)  # empty space: nothing selected
    for part,fy in (('body',.6),('name strip',None)):
      cs=chain(ti);g2=geo(cs[1]['id']);yy=g2['y']+(6 if fy is None else g2['h']*fy);s0=[c['s'] for c in cs]
      drag(sx(g2['x']+g2['w']*.3),sy(yy),-3*14*z)   # left, past the song start (the chain starts at beat 0)
      cs=one(ti,kind+' grab the right part by the '+part+', drag left at the song start')
      ck(kind+' '+part+': nothing moved (the chain already sits at the song start)',[c['s'] for c in cs]==s0,[c['s'] for c in cs])
    cs=chain(ti);g2=geo(cs[2]['id']);s0=[c['s'] for c in cs]
    drag(sx(g2['x']+g2['w']*.5),sy(g2['y']+g2['h']*.6),6*14*z)
    cs=one(ti,kind+' drag the last repeat right');d=[round(c['s']-a,3) for c,a in zip(cs,s0)]
    ck(kind+': every repeat moved by the same amount',len(set(d))==1 and d[0]>0,d)
    g2=geo(cs[1]['id']);drag(sx(g2['x']+g2['w']*.5),sy(g2['y']+g2['h']*.6),-30*14*z)
    cs=one(ti,kind+' drag far left past the song start');ck(kind+': the chain stops at the song start',abs(cs[0]['s'])<1e-6,cs[0]['s'])
  # arrow-key nudge with only one repeat selected moves the whole chain
  cs=chain(0);ev("SELR=null;SELCS.clear();selC='%s';dirty=true;1"%cs[1]['id']);s0=[c['s'] for c in cs]
  ev("ajMove(2,0,false);changed(false);1");pg.wait_for_timeout(200);cs=one(0,'arrow-key nudge with one repeat selected')
  ck('nudge: every repeat moved by 2 beats',[round(c['s']-a,3) for c,a in zip(cs,s0)]==[2]*len(cs),[c['s'] for c in cs])
  # a plain selection of two separate clips keeps its spacing at the song start
  ev("SELR=null;SELCS.clear();SELCS.add(__p1.id);SELCS.add(__p2.id);selC=__p2.id;dirty=true;1");pg.wait_for_timeout(200)
  g=geo(ev("__p2.id"));drag(sx(g['x']+g['w']*.5),sy(g['y']+g['h']*.6),-8*14*z)
  ps=json.loads(ev("JSON.stringify([__p1.start,__p2.start])"));ck('two selected clips dragged past the start keep their spacing',ps==[0,8],ps)
  ck('no page errors',not errs,errs)
  b.close()
srv.terminate()
print('FAILED: '+', '.join(fails) if fails else 'all passed');sys.exit(1 if fails else 0)
