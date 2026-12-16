# for: task TCL
# Scissors cut line + slide glue (Ilja 16 Dec 2026): python3 tools/ui-tests/taskTCL.py index.html [shot.png]
# Scissors: hold, slide left/right (follows snap), up/down over tracks, release cuts every crossed clip at that time, one undo.
# Glue: press and slide over clips on several tracks, release glues each track's clips, one undo. Plain clicks work as before.
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/tclt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8872'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8872','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const sr=44100,mk=()=>{const n=sr*8,ab=ctx.createBuffer(2,n,sr);for(let k=0;k<16;k++){const L=ab.getChannelData(0),R=ab.getChannelData(1);for(let i=0;i<2000;i++){L[k*sr/2+i]=.5*Math.sin(i*.1)*Math.exp(-i/400);R[k*sr/2+i]=L[k*sr/2+i]}}return addBuf(ab)};
 const K=mkTrack('inst','keys','Keys'),M=mkTrack('inst','keys','Lead'),A=mkTrack('audio',null,'Drums'),B=mkTrack('audio',null,'Perc');S.tracks=[K,M,A,B];
 K.clips.push(mkClip({start:0,len:16,name:'k',notes:[{p:60,s:0,l:1,v:.8},{p:62,s:9,l:1,v:.8}]}));M.clips.push(mkClip({start:0,len:16,name:'m',notes:[{p:64,s:2,l:1,v:.8}]}));
 A.clips.push(mkClip({start:0,len:16,off:0,name:'Drums',buf:mk(),dur:8}));B.clips.push(mkClip({start:0,len:16,off:0,name:'Perc',buf:mk(),dur:8}));
 S.loop=false;S.loopRange=null;V.x=0;V.ppb=40;V.th=70;V.y=0;UI.arSnap='beat';UI.lgtL='scissors';UI.lgtR=undefined;layoutRows();renderHeaders();lgtPaint();changed(false);dirty=true;return 'ok'})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8872/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("(()=>{try{document.querySelectorAll('#splash,.ws,#ws').forEach(e=>e.remove())}catch(e){}})()")
  ev(SET);pg.wait_for_timeout(600)
  # screen point for beat b on track row i (middle of the row)
  P=lambda bb,i:json.loads(ev("(()=>{const r=arr.getBoundingClientRect(),z=ZOOM;return JSON.stringify([r.left+(X0+(%s-V.x)*V.ppb)*z,r.top+(AY+TRY[%d]-V.y+lgzTh(%d)*.5)*z])})()"%(bb,i,i)))
  cl=lambda:ev("S.tracks.map(t=>t.clips.map(c=>[+c.start.toFixed(3),+c.len.toFixed(3)]).sort((a,b)=>a[0]-b[0]))")
  # 1) scissors: hold on track 0 at beat 3.3, slide to 6.2 and down to track 2, release
  u0=ev('UNDO.length');x,y=P(3.3,0);pg.mouse.move(x,y);pg.mouse.down();pg.wait_for_timeout(80)
  st=ev('TCL_HOOKS.state()');ck('press shows the cut line on one track, snapped to the beat %s'%st,st and st['k']=='cut' and st['r0']==0 and st['r1']==0 and st['b']==3)
  x2,y2=P(6.2,2)
  for i in range(1,13):
    pg.mouse.move(x+(x2-x)*i/12,y+(y2-y)*i/12);pg.wait_for_timeout(16)
  st=ev('TCL_HOOKS.state()');ck('slide moves it to beat 6 and stretches it to track 3 %s'%st,st['b']==6 and st['r1']==2)
  ck('nothing is cut while holding',cl()==[[[0,16]]]*4)
  if shot: pg.screenshot(path=shot)
  pg.mouse.up();pg.wait_for_timeout(150)
  c=cl();print(c)
  ck('release cuts the three crossed clips at beat 6, not the fourth',c[0]==[[0,6],[6,10]] and c[1]==[[0,6],[6,10]] and c[2]==[[0,6],[6,10]] and c[3]==[[0,16]])
  ck('one undo step',ev('UNDO.length')==u0+1)
  ck('MIDI notes after the cut moved into the right half',ev("(()=>{const t=S.tracks[0],r=t.clips.find(c=>c.start===6);return r.off===6&&r.notes.some(n=>n.s===9)})()"))
  ev('undo()');pg.wait_for_timeout(100);ck('undo restores all clips',cl()==[[[0,16]]]*4)
  # 2) going back up shortens the line; Alt = no snap
  x,y=P(2,3);pg.mouse.move(x,y);pg.mouse.down();x2,y2=P(5.37,1);pg.keyboard.down('Alt')
  for i in range(1,9):
    pg.mouse.move(x+(x2-x)*i/8,y+(y2-y)*i/8);pg.wait_for_timeout(16)
  st=ev('TCL_HOOKS.state()');ck('drag up spans tracks 2-4, Alt gives a free time %s'%st,st['r0']==3 and st['r1']==1 and abs(st['b']-5.37)<.05)
  pg.mouse.up();pg.keyboard.up('Alt');pg.wait_for_timeout(100);c=cl()
  ck('free cut on tracks 2-4 only',c[0]==[[0,16]] and all(len(c[k])==2 and abs(c[k][1][0]-5.37)<.05 for k in (1,2,3)))
  ev('undo()');pg.wait_for_timeout(100)
  # 3) Escape cancels; plain click still cuts one clip
  x,y=P(4,0);pg.mouse.move(x,y);pg.mouse.down();pg.mouse.move(x+30,y+90);pg.keyboard.press('Escape');pg.mouse.up();pg.wait_for_timeout(100)
  ck('Escape cancels the cut',cl()==[[[0,16]]]*4 and not ev('TCL_HOOKS.state()'))
  x,y=P(8,1);pg.mouse.click(x,y);pg.wait_for_timeout(100);c=cl()
  ck('plain click cuts only the clip under it',c[1]==[[0,8],[8,8]] and c[0]==[[0,16]] and c[2]==[[0,16]])
  ev('undo()');pg.wait_for_timeout(100)
  # 4) right-click tool: hold right button, no menu
  ev("(()=>{UI.lgtL=undefined;UI.lgtR='scissors';lgtPaint()})()")
  x,y=P(10,0);pg.mouse.move(x,y);pg.mouse.down(button='right');x2,y2=P(12,3)
  for i in range(1,9):
    pg.mouse.move(x+(x2-x)*i/8,y+(y2-y)*i/8);pg.wait_for_timeout(16)
  pg.wait_for_timeout(1000);pg.mouse.up(button='right');pg.wait_for_timeout(200);c=cl()
  ck('right-button hold cuts all four at beat 12',all(c[k]==[[0,12],[12,4]] for k in range(4)))
  ck('no right-click menu opened',ev("ctxm.hidden"))
  ev('undo()');pg.wait_for_timeout(100)
  # 5) glue stroke: cut each track into 3 parts, then slide over them with the Glue tool
  ev("(()=>{pushUndo();for(const t of S.tracks){cutAt(t,4);cutAt(t,9)}changed(true);UI.lgtR=undefined;UI.lgtL='glue';lgtPaint();dirty=true})()");pg.wait_for_timeout(100)
  u0=ev('UNDO.length');n0=ev('BUFS.size')
  x,y=P(1,0);pg.mouse.move(x,y);pg.mouse.down();pts=[(5,0),(12,0),(12,1),(2,1),(2,2),(12,2),(6,3)]
  for bb,i in pts:
    xa,ya=P(bb,i)
    for k in range(1,7):
      pg.mouse.move(x+(xa-x)*k/6,y+(ya-y)*k/6);pg.wait_for_timeout(12)
    x,y=xa,ya
  st=ev('TCL_HOOKS.state()');ck('glue stroke marks 3+3+3+2 = 11 clips %s'%st,st and st['k']=='glue' and st['n']==11)
  pg.mouse.up();pg.wait_for_timeout(6000);c=cl();print(c)
  ck('every track glued: three tracks one clip, the fourth its last two (the stroke crossed them)',c[0]==[[0,16]] and c[1]==[[0,16]] and c[2]==[[0,16]] and c[3]==[[0,4],[4,12]])
  nn=ev("S.tracks[0].clips[0].notes.map(n=>n.s)");ck("MIDI glue keeps every note %s"%nn,sorted(nn)==[0,9])
  ck('one undo step for the whole stroke (%s -> %s)'%(u0,ev('UNDO.length')),ev('UNDO.length')==u0+1)
  ev('undo()');pg.wait_for_timeout(200);c=cl()
  ck('undo splits them all again',all(len(c[k])==3 for k in range(4)))
  # 6) plain glue click still joins with the next clip
  x,y=P(1,1);pg.mouse.click(x,y);pg.wait_for_timeout(200);c=cl()
  ck('plain glue click joins with the next clip',c[1]==[[0,9],[9,7]])
  ck('no page errors %s'%errs,not errs)
  b.close()
srv.kill()
print('FAILS:',fails) if fails else print('ALL OK')
sys.exit(1 if fails else 0)
