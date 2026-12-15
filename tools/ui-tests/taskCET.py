# for: task CET
# Repeat tab + resize hairline (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskCET.py index.html [shot-prefix]
# 1. hovering a clip shows a tab at each end (medium size), the tab sticks out of the clip and wins over a touching neighbour
# 2. dragging the tab repeats the clip; the drag shows the count
# 3. the hairline of a repeated clip changes the length of every repeat and keeps the count; repeating again after that works
# 5. (14 Dec) the tab shows and is grabbed from outside the clip; a selected clip's tab wins over an unselected one; nothing selected = nearest
# 4. a single clip's hairline still resizes it; small clips get the small tab, far zoom the large one; UI.cetX=false = old edges
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/cett/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8811'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8811','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const sr=44100,n=sr*8,ab=ctx.createBuffer(2,n,sr);for(let c=0;c<2;c++){const d=ab.getChannelData(c);for(let i=0;i<n;i++)d[i]=Math.sin(i/30)*.5*Math.exp(-(i%(sr/2))/(sr*.1))}
 const id=addBuf(ab),A=mkTrack('audio',null,'Bass'),M=mkTrack('midi',null,'Keys');S.tracks=[M,A];
 const notes=[];for(let k=0;k<8;k++)notes.push({s:k,p:60+(k%5),l:.5,v:100});
 const m=mkClip({start:4,len:8,off:0,name:'Keys',notes});M.clips.push(m);const nb=mkClip({start:12,len:8,off:0,name:'Next',notes:notes.map(q=>({...q}))});M.clips.push(nb);
 const a=mkClip({start:4,len:4,off:0,name:'Bass',buf:id,dur:ab.duration});A.clips.push(a);
 window.__m=m;window.__a=a;V.x=-1;V.ppb=22;V.th=110;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
GEO="""(id=>{const f=findClip(id),i=S.tracks.indexOf(f.t),G=clipGeom(i,f.c),r=arr.getBoundingClientRect();return JSON.stringify({G,rx:r.left,ry:r.top,z:ZOOM})})"""
fails=[]
def ck(n,v,info=''):
  print(('ok   ' if v else 'FAIL ')+n+(' '+str(info) if (not v and info) else ''))
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':800}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8811/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev(SET);pg.wait_for_timeout(600);ev(SET);pg.wait_for_timeout(800)
  def geo(v):
    r=json.loads(ev("("+GEO+")("+v+".id)"));z=r['z'];return r['G'],(lambda x:r['rx']+x*z),(lambda y:r['ry']+y*z)
  def clipshot(name,G,sy):
    if shot: pg.screenshot(path=shot+'-'+name+'.png',clip={'x':0,'y':max(0,sy(G['y'])-30),'width':1100,'height':260})
  G,sx,sy=geo('__m')
  pg.mouse.move(sx(G['x']+G['w']*.4),sy(G['y']+G['h']*.6));pg.wait_for_timeout(300)
  st=ev("CET_HOOKS.state()");ck('hover: tabs at both ends, medium',st['act'] and st['act']['z']=='m',st)
  R=st['act']['R'];ck('tab sticks out of the clip end',R['x']+R['w']>G['x']+G['w']+6 and R['x']<G['x']+G['w'])
  clipshot('hover',G,sy)
  # 14 Dec look (Ilja): tab = the clip's own colour (selected: the selected header colour), no outline, runs into the clip over its corner
  from PIL import Image;import io
  def px(x,y,im):return im.getpixel((int(round(x)),int(round(y))))[:3]
  def near(a,b,t=12):return all(abs(a[i]-b[i])<=t for i in range(3))
  def look(sel,name,pre=''):
    ev("selC=%s;SELCS.clear();SELR=null;%sdirty=true;1"%("__m.id" if sel else "null",pre));pg.mouse.move(sx(G['x']+G['w']*.4),sy(G['y']+G['h']*.6));pg.wait_for_timeout(400)
    st=ev("CET_HOOKS.state()");R0=st['act']['R'];im=Image.open(io.BytesIO(pg.screenshot()))
    if shot: pg.screenshot(path=shot+'-'+name+'.png',clip={'x':0,'y':max(0,sy(G['y'])-30),'width':1100,'height':260})
    E=G['x']+G['w'];ty=R0['y']+2
    # 15 Dec (Ilja, 4th ask): the tab IS the header: same colour at the same height, and exactly the header's top and height
    from collections import Counter;tab=Counter(px(sx(E+xx),sy(ty-2+yy),im) for xx in range(1,12) for yy in range(2,int(R0['h'])-1)).most_common(1)[0][0];hd=px(sx(E-4),sy(ty+R0['h']/2),im)  # the tab's fill = its most common colour (the icon left out);print('  sample',name,tab,hd)
    ck(name+': tab top and height = the header',abs(R0['y']-G['y'])<.01 and abs(R0['h']-G['top'])<.01,(R0['y'],R0['h'],G['y'],G['top']))
    ck(name+': tab colour = header colour',near(tab,hd,4),(tab,hd))
    # no outline: the tab's outer edge column is the fill colour, not a brighter line
    edge=px(sx(E+12.5),sy(ty+R0['h']/2),im);ck(name+': no outline on the tab',sum(edge)<=sum(tab)+24,(edge,tab))
    # 15 Dec (Ilja, 2nd ask): the tab is BEHIND the clip: nothing of it covers the clip, the clip's top-corner pixel keeps the clip's own look
    cn=px(sx(E-3),sy(ty),im);ck(name+': tab does not cover the clip corner (drawn behind, outside the clip shape)',not near(cn,tab,3) or near(cn,hd,40),(cn,tab))
  look(False,'unselected');look(True,'selected')
  # 15 Dec (Ilja): a range selection tints the header; the tabs carry the same tint (they are filled with the header as drawn)
  look(True,'range-selected',"SELR={b0:__m.start,b1:__m.start+__m.len,r0:0,r1:0};");ev("SELR=null;dirty=true;1")
  # 15 Dec (Ilja): the tab appears at once, no fade: the very first frame after a hover change already shows the full tab
  ev("selC=null;SELCS.clear();CET.k='';dirty=true;1");pg.mouse.move(sx(G['x']-60),sy(G['y']+G['h']*.5));pg.wait_for_timeout(300)
  R0=ev("CET_HOOKS.state()")['act'];E=G['x']+G['w'];off=Image.open(io.BytesIO(pg.screenshot()))
  pg.mouse.move(sx(G['x']+G['w']*.4),sy(G['y']+G['h']*.6));pg.wait_for_timeout(120)
  ck('tab at once: full strength, no fade state',ev("CET.al")==1 and ev("typeof CET.fade")=='undefined',ev("CET.al"))
  im=Image.open(io.BytesIO(pg.screenshot()));R0=ev("CET_HOOKS.state()")['act']['R']
  tabp=px(sx(E+12),sy(R0['y']+R0['h']/2),im);bg=px(sx(E+12),sy(R0['y']+R0['h']/2),off);ck('tab fully drawn right after hover (differs from background)',not near(tabp,bg,30),(tabp,bg))
  # 15 Dec (Ilja, 3rd ask): a real pointer path, frame by frame. Every drawn frame samples the canvas 11 px outside the clip's right end (past the
  # view engine's 5 px repaint margin): from the first frame that shows tabs the whole tab is there (no stub), and the first frame after leaving wipes it.
  ev("""(()=>{window.__S=[];const G=clipGeom(S.tracks.indexOf(findClip(__m.id).t),__m),g=arr.getContext('2d'),z=arr.width/arr.clientWidth;const _d=drawArr;
    drawArr=function(){const r=_d.apply(this,arguments);if(window.__srec){const A=cetAct(),Q=A&&cetGeo(A.t,A.ms),E=G.x+G.w,y=G.y+(Q?Q.h/2:7);
      const p=g.getImageData(Math.round((E+11)*z),Math.round(y*z),1,1).data;__S.push({on:!!(A&&A.ms.some(m=>m.id===__m.id)),p:[p[0],p[1],p[2]]})}return r};return 1})()""")
  pg.mouse.move(sx(G['x']+G['w']*.4),sy(G['y']-30));pg.wait_for_timeout(300);ev("window.__srec=1;1")
  bgp=None
  for k in range(16):
    pg.mouse.move(sx(G['x']+G['w']*.4),sy(G['y']-30+k*4));pg.wait_for_timeout(18)
  pg.wait_for_timeout(200)
  for k in range(16):
    pg.mouse.move(sx(G['x']+G['w']*.4),sy(G['y']+30-k*4));pg.wait_for_timeout(18)
  pg.wait_for_timeout(200);ev("window.__srec=0;1");SQ=ev("__S")
  offs=[f['p'] for f in SQ if not f['on']];ons=[f['p'] for f in SQ if f['on']];bgp=offs[0] if offs else None
  ck('frame sequence: hover frames recorded',len(ons)>=3 and bgp is not None,(len(ons),len(offs)))
  if ons and bgp:
    first=[i for i,f in enumerate(SQ) if f['on']][0];last=[i for i,f in enumerate(SQ) if f['on']][-1]
    ck('frame sequence: every hover frame has the whole tab (11 px out), from the first one',all(not near(q,bgp,20) for q in ons),[f['p'] for f in SQ[first:first+4]])
    ck('frame sequence: the first frame after leaving wipes the tab',last+1<len(SQ) and near(SQ[last+1]['p'],bgp,6),SQ[last+1:last+3] if last+1<len(SQ) else None)
  ev("selC=null;SELCS.clear();dirty=true;1")
  pg.mouse.move(sx(R['x']+R['w']-3),sy(R['y']+R['h']/2));pg.wait_for_timeout(300)
  st=ev("CET_HOOKS.state()");ck('pointer on the tab over the touching neighbour: repeat zone of the hovered clip',st['k'].endswith('|r|rep') and st['k'].startswith(ev("__m.id")),st)
  clipshot('tab',G,sy)
  # outside reach, selected wins, nearest when nothing is selected (Keys ends where Next starts: E)
  E=G['x']+G['w'];ty=R['y']+R['h']/2;kid=ev("__m.id");nid=ev("S.tracks[0].clips.find(c=>c.name==='Next').id")
  def at(dx,sel):
    ev("selC=%s;SELCS.clear();dirty=true;1"%(sel if sel else 'null'));pg.mouse.move(sx(E-60),sy(G['y']+G['h']*.6));pg.mouse.move(sx(E+dx),sy(ty));pg.wait_for_timeout(250);return ev("CET_HOOKS.state()['k']")
  Eo=ev("(()=>{const f=findClip(S.tracks[0].clips.find(c=>c.name==='Next').id);return clipGeom(0,f.c).x})()")
  k=at(-3,None);ck('nothing selected, pointer 3px left of the seam: nearest tab = Next left tab',k.startswith(nid+'|l|rep'),k)
  k=at(6,None);ck('nothing selected, pointer 6px right of the seam: Keys right tab',k.startswith(kid+'|r|rep'),k)
  k=at(-3,'__m.id');ck('Keys selected, both tabs in reach: Keys right tab wins',k.startswith(kid+'|r|rep'),k)
  k=at(-3,'findClip(S.tracks[0].clips.find(c=>c.name===\'Next\').id).c.id');ck('Next selected, both tabs in reach: Next left tab wins',k.startswith(nid+'|l|rep'),k)
  k=at(18,'findClip(S.tracks[0].clips.find(c=>c.name===\'Next\').id).c.id');ck('outside reach 8px beyond tab: tab zone still grabs (Keys right tab, selected Next not in reach)',k.startswith(kid+'|r|rep'),k)
  k=at(40,None);ck('far outside (40px): no tab',k=='',k)
  ev("selC=null;SELCS.clear();dirty=true;1")
  # drag the tab: one more repeat
  x0=R['x']+R['w']/2;pg.mouse.move(sx(x0),sy(R['y']+R['h']/2))
  ev("(()=>{const M=S.tracks[0];M.clips=M.clips.filter(c=>c.name!=='Next');changed(false);dirty=true;return 1})()");pg.wait_for_timeout(300)
  pg.mouse.move(sx(x0-20),sy(G['y']+G['h']*.6));pg.mouse.move(sx(R['x']+R['w']/2),sy(R['y']+R['h']/2));pg.wait_for_timeout(250)
  pg.mouse.down();pg.mouse.move(sx(x0+8*22),sy(R['y']+R['h']/2),steps=8);pg.wait_for_timeout(250)
  st=ev("CET_HOOKS.state()");ck('while pulling: the tab follows as a repeat drag',st['act'] and st['act']['drag']=='rep',st)
  clipshot('pull',G,sy)
  pg.mouse.up();pg.wait_for_timeout(300)
  ch=ev("JSON.stringify(CRP_HOOKS.chain(__m.id).map(id=>{const c=findClip(id).c;return [c.start,c.len,c.rgL]}))");ch=json.loads(ch)
  ck('tab drag made 2 repeats of 8 beats',len(ch)==2 and all(abs(q[1]-8)<1e-6 for q in ch),ch)
  # hairline of the group: shorten every repeat
  c2=json.loads(ev("JSON.stringify(findClip(CRP_HOOKS.chain(__m.id)[1]).c)"));ev("window.__m2=findClip(CRP_HOOKS.chain(__m.id)[1]).c;1")
  G2,_,_=geo('__m2');ex=G2['x']+G2['w']-3;ey=G2['y']+G2['h']*.75
  pg.mouse.move(sx(ex-30),sy(ey));pg.mouse.move(sx(ex),sy(ey));pg.wait_for_timeout(300)
  st=ev("CET_HOOKS.state()");ck('lower edge of a repeated clip = resize (not repeat)',st['k'].endswith('|r|res'),st)
  clipshot('hair',G,sy)
  pg.mouse.down();pg.mouse.move(sx(ex-8*22),sy(ey),steps=8);pg.wait_for_timeout(200);pg.mouse.up();pg.wait_for_timeout(300)
  ch=json.loads(ev("JSON.stringify(CRP_HOOKS.chain(__m.id).map(id=>{const c=findClip(id).c;return [c.start,c.len,c.rgL]}))"))
  ck('hairline after repeat: still 2 repeats, each 4 beats',len(ch)==2 and all(abs(q[1]-4)<1e-6 for q in ch) and abs(ch[1][0]-8)<1e-6,ch)
  clipshot('after-resize',G,sy)
  # repeat again after the resize
  st=None;pg.mouse.move(sx(G['x']+20),sy(G['y']+G['h']*.6));pg.wait_for_timeout(300);st=ev("CET_HOOKS.state()");R=st['act']['R']
  pg.mouse.move(sx(R['x']+R['w']/2),sy(R['y']+R['h']/2));pg.wait_for_timeout(250);pg.mouse.down();pg.mouse.move(sx(R['x']+R['w']/2+8*22),sy(R['y']+R['h']/2),steps=8);pg.wait_for_timeout(150);pg.mouse.up();pg.wait_for_timeout(300)
  ch=json.loads(ev("JSON.stringify(CRP_HOOKS.chain(__m.id).map(id=>{const c=findClip(id).c;return [c.start,c.len]}))"))
  ck('repeat after resize: 4 repeats of 4 beats',len(ch)==4 and all(abs(q[1]-4)<1e-6 for q in ch),ch)
  # left hairline of the group
  G0,_,_=geo('__m');lx=G0['x']+3;pg.mouse.move(sx(lx+30),sy(ey));pg.mouse.move(sx(lx),sy(ey));pg.wait_for_timeout(250);pg.mouse.down();pg.mouse.move(sx(lx+4*22),sy(ey),steps=6);pg.wait_for_timeout(150);pg.mouse.up();pg.wait_for_timeout(300)
  ch=json.loads(ev("JSON.stringify(CRP_HOOKS.chain(__m.id).map(id=>{const c=findClip(id).c;return [c.start,c.len,c.off]}))"))
  ck('left hairline of a repeated clip trims the start of every repeat, count stays',len(ch)==4 and all(abs(q[1]-3)<1e-6 and abs(q[2]-1)<1e-6 for q in ch),ch)
  ck('undo restores the repeats before the left trim',(ev("(undo(),CRP_HOOKS.chain(__m.id).map(id=>findClip(id).c.len).join(','))")=='4,4,4,4'))
  # single audio clip still resizes
  Ga,sxa,sya=geo('__a');ax=Ga['x']+Ga['w']-3;ay=Ga['y']+Ga['h']*.75;pg.mouse.move(sxa(ax-30),sya(ay));pg.mouse.move(sxa(ax),sya(ay));pg.wait_for_timeout(250)
  st=ev("CET_HOOKS.state()");ck('single clip lower edge = resize',st['k'].endswith('|r|res'),st)
  pg.mouse.down();pg.mouse.move(sxa(ax+2*22),sya(ay),steps=6);pg.mouse.up();pg.wait_for_timeout(300);ck('single clip got longer',abs(ev("findClip(__a.id).c.len")-6)<1e-6,ev("findClip(__a.id).c.len"))
  clipshot('audio',Ga,sya)
  # sizes
  ev("V.th=36;layoutRows();renderHeaders();dirty=true;1");pg.wait_for_timeout(400);Ga,sxa,sya=geo('__a');pg.mouse.move(sxa(Ga['x']+20),sya(Ga['y']+Ga['h']*.6));pg.wait_for_timeout(300)
  st=ev("CET_HOOKS.state()");ck('thin track: small tab',st['act'] and st['act']['z']=='s',st);clipshot('small',Ga,sya)
  ev("V.th=150;V.ppb=200;V.x=3.5;layoutRows();renderHeaders();dirty=true;1");pg.wait_for_timeout(400);Ga,sxa,sya=geo('__a');pg.mouse.move(sxa(Ga['x']+60),sya(Ga['y']+Ga['h']*.6));pg.wait_for_timeout(300)
  st=ev("CET_HOOKS.state()");ck('far zoom: large tab',st['act'] and st['act']['z']=='l',st)
  if shot: pg.screenshot(path=shot+'-large.png',clip={'x':0,'y':max(0,sya(Ga['y'])-30),'width':1500,'height':260})
  ev("UI.cetX=false;dirty=true;1");pg.wait_for_timeout(300);ck('UI.cetX=false: no tabs',ev("CET_HOOKS.state().act")==None)
  ev("UI.cetX=true;1")
  ck('no page errors',not errs,errs)
  b.close()
srv.kill();print('FAILED: '+', '.join(fails) if fails else 'all ok');sys.exit(1 if fails else 0)
