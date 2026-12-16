# for: task PRM
# A repeated clip in the clip piano roll (Ilja 16 Dec 2026): python3 tools/ui-tests/taskPRM.py index.html [shot-prefix]
# real drags: pull a MIDI clip out with the repeat tab, double-click a later repeat = the piano roll edits ONE whole repeat (the master),
# the others mirror it live; pulling the left/right tab or sliding the chain while it is open never hands the roll to a cut piece;
# an edit never grows a repeat past its seam; repeats show their number, the last one the count.
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/prmt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8873'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8873','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const A=mkTrack('inst','keys','Keys'),B=mkTrack('inst','keys','Lead');S.tracks=[A,B];
 const ns=[];for(let s=0;s<16;s+=.5)ns.push({p:60+((s*7)|0)%12,s,l:.4,v:.8});
 const ca=mkClip({start:20,len:16,name:'Saw lead',notes:ns}),cb=mkClip({start:4,len:8,name:'l',notes:[1,3,5].map(s=>({p:72,s,l:1,v:.8}))});
 A.clips.push(ca);B.clips.push(cb);window.__a=ca;UI.prHost='clip';UI.prmTold=1;V.x=0;V.ppb=20;V.th=90;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8873/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("(()=>{try{document.querySelectorAll('#splash,.ws,#ws').forEach(e=>e.remove())}catch(e){}})()")
  ev(SET);pg.wait_for_timeout(500)
  R=ev("(()=>{const r=arr.getBoundingClientRect();return [r.left,r.top,ZOOM]})()")
  C=lambda:"S.tracks[0].clips.slice().sort((a,b)=>a.start-b.start)"
  def tab(side):
    return ev("""(()=>{const ms=%s,c=ms[%s],G=clipGeom(0,c);const E=%s;for(let d=0;d<24;d++)for(let dy=0;dy<12;dy++){const x=E+(%s)*d,H=arrHit(x,G.y+dy);if(H&&H.zone==='%s')return [x+(%s)*3,G.y+dy]}return null})()"""%(C(),'ms.length-1' if side=='r' else '0','G.x+G.w' if side=='r' else 'G.x','1' if side=='r' else '-1','loopn' if side=='r' else 'loopl','1' if side=='r' else '-1'))
  def drag(pt,dx,up=True,steps=12):
    x=R[0]+pt[0]*R[2];y=R[1]+pt[1]*R[2];pg.mouse.move(x,y);pg.wait_for_timeout(40);pg.mouse.move(x+(1 if dx>0 else -1),y);pg.mouse.down();pg.mouse.move(x+dx*.2,y,steps=3);pg.mouse.move(x+dx,y,steps=steps)
    if up: pg.mouse.up()
    pg.wait_for_timeout(350)
  def geo(e):
    return json.loads(ev("(()=>{const c=%s,i=S.tracks.findIndex(t=>t.clips.includes(c)),G=clipGeom(i,c),r=arr.getBoundingClientRect(),z=ZOOM;return JSON.stringify({x:r.left+G.x*z,y:r.top+G.y*z,w:G.w*z,h:G.h*z,by:r.top+G.by*z})})()"%e))
  ch=lambda:ev("JSON.stringify(%s.map(c=>[c.start,c.len,+c.off||0,c.rg||null]))"%C())
  g=geo('__a');pg.mouse.click(g['x']+g['w']/2,g['y']+g['h']/2);pg.wait_for_timeout(250)
  drag(tab('r'),int(16*20*1.25))
  ms=json.loads(ch());print('chain',ms)
  ck('the repeat tab made one chain of 3 repeats (2.25)',len(ms)==3 and len({m[3] for m in ms})==1 and ms[0][3])
  print(ev("(()=>{const ms=%s,t=S.tracks[0];return ms.map(m=>clipSig(t,m).split('|').slice(-3).join('|'))})()"%C()))
  ck('repeats show their number, the last one the count',ev("(()=>{const ms=%s,t=S.tracks[0];return clipSig(t,ms[1]).includes('|prm2')&&clipSig(t,ms[2]).includes('|prm3×2.3')&&clipSig(t,ms[0]).includes('|prm1')})()"%C()))
  if shot: pg.screenshot(path=shot+'-chain.png',clip={'x':200,'y':60,'width':1300,'height':200})
  ck('a repeat is one clip in the menu sense (CRP chain)',ev("CRP_HOOKS.chain(%s[1].id).length===3"%C()))
  # double-click the SECOND repeat
  g=geo(C()+'[1]');pg.mouse.dblclick(g['x']+g['w']/2,g['y']+g['h']*.7);pg.wait_for_timeout(800)
  ck('double-click on a repeat opens the clip piano roll',ev("PIC.on&&PR.open"))
  ck('it edits ONE whole repeat: the first (the original)',ev("PIC.c===%s[0]&&prmFull(PIC.c)"%C()))
  bx=json.loads(ev("(()=>{const c=PIC.c,G=clipGeom(0,c),ar=arr.getBoundingClientRect(),pr=$('#pr').getBoundingClientRect(),z=ZOOM;return JSON.stringify({r:pr.right,cr:Math.min(ar.left+(X0+arrW)*z,ar.left+(G.x+G.w)*z)})})()"))
  ck('the roll stops at the repeat seam, no second roll over the other repeats %s'%bx,abs(bx['r']-bx['cr'])<1.5)
  ck('loop = the edited repeat',ev("S.loopRange.a===PIC.c.start&&S.loopRange.b===PIC.c.start+PIC.c.len"))
  ev("V.ppb=V.ppb*.45;V.x=PIC.c.start-24;dirty=true");pg.wait_for_timeout(400)
  if shot: pg.screenshot(path=shot+'-open.png')
  # click on another repeat: keeps the same master, no refit
  pb=ev('V.ppb');g=geo(C()+'[2]');pg.mouse.click(g['x']+g['w']*.5,g['y']+g['h']*.75);pg.wait_for_timeout(400)
  ck('a click on another repeat keeps editing the same repeat, no refit',ev("PIC.on&&PIC.c===%s[0]&&Math.abs(V.ppb-%f)<1e-9"%(C(),pb)))
  # live mirror: drag a note in the roll with the mouse
  n=json.loads(ev("""(()=>{const c=PIC.c,n=c.notes.find(q=>q.s>=c.off+8&&q.s<c.off+9&&q.p<70),r=prc.getBoundingClientRect(),z=ZOOM;return JSON.stringify({x:r.left+(KEYW+(n.s+n.l/2-PR.x)*PR.ppb)*z,y:r.top+(py(n.p)+PR.rh/2)*z,s:n.s,p:n.p,i:c.notes.indexOf(n)})})()"""))
  print('note',n,ev("(()=>{const r=prc.getBoundingClientRect();return [r.left,r.top,r.width,r.height,PR.tool,document.elementFromPoint(%f,%f).id]})()"%(n['x'],n['y'])))
  m0=ev("%s[2].notes[%d].p"%(C(),n['i']))
  pg.mouse.move(n['x'],n['y']);pg.mouse.down();pg.mouse.move(n['x'],n['y']-ev('PR.rh*ZOOM')*3,steps=6);pg.wait_for_timeout(250)
  mid=ev("(()=>{const ms=%s,t=S.tracks[0];const e=CLC.get(ms[1].id);return [PIC.c.notes[%d].p,!!prmMirror(t,ms[2]),clipSig(t,ms[2]).includes('|pm'+prmHash()),!e||e.key.includes('|pm'+prmHash())]})()"%(C(),n['i']))
  ck('while the note is dragged the other repeats draw the master notes (live mirror) %s'%mid,mid[0]!=n['p'] and mid[1] and mid[2] and mid[3])
  if shot: pg.screenshot(path=shot+'-mirror.png')
  pg.mouse.up();pg.wait_for_timeout(500)
  ck('after the edit every repeat holds the same notes',ev("(()=>{const ms=%s,j=JSON.stringify(PIC.c.notes.map(q=>[q.s,q.p,q.l]));return ms.every(m=>JSON.stringify(m.notes.map(q=>[q.s,q.p,q.l]))===j)})()"%C()) and ev("PIC.c.notes[%d].p"%n['i'])!=m0)
  # an edit past the end never grows a repeat
  L0=ch();ev("(()=>{pushUndo();const c=PIC.c;c.notes.push({p:64,s:c.off+c.len-.25,l:2,v:.8});fitClip(c);changed(false);dirty=true})()");pg.wait_for_timeout(400)
  ck('a note past the seam does not grow the repeat (chain stays whole)',ch()==L0)
  ev("(()=>{const c=PIC.c;c.notes.pop();changed(false)})()");pg.wait_for_timeout(300)
  # pull the LEFT tab out while open: a cut piece appears at the left, the roll stays on the whole repeat
  ms0=json.loads(ch());cid=ev("PIC.c.id");drag(tab('l'),-int(ev('V.ppb')*ms0[0][1]*.3))
  ms1=json.loads(ch());print('after left pull',ms1)
  st=json.loads(ev("(()=>{const c=PIC.c,G=clipGeom(0,c),ar=arr.getBoundingClientRect(),pr=$('#pr').getBoundingClientRect(),z=ZOOM;return JSON.stringify({on:PIC.on,full:prmFull(c),vis:$('#pr').style.visibility,w:pr.width,cw:G.w*z,s:c.start,lr:[S.loopRange.a,S.loopRange.b],l:c.len})})()"))
  ck('left tab pulled out: a cut piece at the left, chain longer',len(ms1)==4 and ms1[0][1]<ms0[0][1]-1)
  ck('the roll stays on a whole repeat at the same place, visible, loop follows %s'%st,st['on'] and st['full'] and st['vis']!='hidden' and st['w']>200 and abs(st['s']-ms0[0][0])<1e-6 and st['lr']==[st['s'],st['s']+st['l']])
  if shot: pg.screenshot(path=shot+'-left.png')
  # pull the right tab back in to fewer repeats
  ev("(()=>{const ms=%s;V.ppb=Math.min(V.ppb,(arrW-60)/(ms[ms.length-1].start+ms[ms.length-1].len-ms[0].start+6));V.x=ms[0].start-3;dirty=true})()"%C());pg.wait_for_timeout(400);n0=len(json.loads(ch()))
  drag(tab('r'),-int(ev('V.ppb')*16*1.1));print('after right pull in',ch())
  ck('right tab pulled in: fewer repeats, still open on a whole repeat',len(json.loads(ch()))<n0 and ev("PIC.on&&prmFull(PIC.c)&&$('#pr').style.visibility!=='hidden'"))
  # slide the chain sideways by its header (real drag) while open
  s0=ev("PIC.c.start");g=geo('PIC.c');q=[(g['x']-R[0])/R[2]+g['w']/2,(g['y']-R[1])/R[2]+5]
  print('slide zone',ev("arrHit(%f,%f).zone"%(q[0],q[1])))
  drag(q,int(ev('V.ppb')*4))
  st=json.loads(ev("JSON.stringify({on:PIC.on,s:PIC.c.start,full:prmFull(PIC.c),lr:[S.loopRange.a,S.loopRange.b],l:PIC.c.len,vis:$('#pr').style.visibility})"))
  ck('sliding the chain keeps the roll on the same repeat, loop follows %s (was %s)'%(st,s0),st['on'] and st['full'] and abs(st['s']-s0-4)<1e-6 and st['lr']==[st['s'],st['s']+st['l']] and st['vis']!='hidden')
  ck('chain still one chain after sliding',len({m[3] for m in json.loads(ch())})==1)
  # unlinking makes it a single clip that edits on its own
  ev("crpUnlock(S.tracks[0],%s.slice(-1)[0])"%C());pg.wait_for_timeout(300)
  ck('a repeat made single is no longer mirrored',ev("(()=>{const ms=%s,l=ms.find(m=>!m.rg);return !!l&&!prmMirror(S.tracks[0],l)})()"%C()))
  pg.keyboard.press('Escape');pg.keyboard.press('Escape');pg.wait_for_timeout(300)
  ck('Escape leaves',ev("!PIC.on"))
  ck('no page errors %s'%errs[:3],not errs)
  b.close()
srv.kill()
print('FAILED: %d'%len(fails) if fails else 'ALL OK');sys.exit(1 if fails else 0)
