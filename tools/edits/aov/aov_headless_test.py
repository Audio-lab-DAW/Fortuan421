# for: task AOV
# Automation strip under the Map is drawn from lane data: colours/positions match the lanes, follows the view, rests when nothing moves, hides when the Map bar is thin.
# Usage: python3 aov_headless_test.py <repo>
import subprocess,time,json,sys,os
from playwright.sync_api import sync_playwright
repo=sys.argv[1] if len(sys.argv)>1 else '.';site='/tmp/aovtest/site';os.makedirs(site,exist_ok=True)
s=open(os.path.join(repo,'index.html')).read().replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1);open(site+'/index.html','w').write(s)
subprocess.run('pkill -f "http.server 8813"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8813','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[];ok=True
def chk(n,c):
  global ok;print(('PASS ' if c else 'FAIL ')+n);ok&=bool(c)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':900}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8813/index.html');pg.wait_for_timeout(7000);ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("""(()=>{S.tracks.length=0;V.y=0;V.x=0;V.ppb=40;UI.amf=false;/* task AMF: arrangement window */ UI.follow=false;UI.mapH=140;applyMapH();
   const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);const id='t:'+t.id+':vol';S.pauto={};S.pauto[id]=[{b:0,v:.2},{b:4,v:.9,c:.6},{b:8,v:.3},{b:8,v:.8},{b:16,v:.1}];
   const c=aiPutClip(t,0,12,'y',[{p:60,s:0,l:1,v:100}]);c.env.cut=[{b:0,v:.1},{b:6,v:.9},{b:12,v:.2}];c.start=20;
   t.lanes=['p:'+id,'cut'];renderHeaders();layoutRows();dirty=true;changed(false);lfMvVis()})()""")
  pg.wait_for_timeout(1200)
  st=json.loads(ev("JSON.stringify({on:LFAU.on,h:PM1BV.h,lanes:LFAU.lanes,draws:LFAU.draws})"));print(st)
  chk('strip on at a normal Map height',st['on'])
  print(ev("JSON.stringify({d:LFAU.draws,lanes:LFAU.lanes,dirty:LFAU.dirty,t:performance.now()-LFAU.t,tt:LFAU.t,now:performance.now(),L:lfAuLanes().length})"))
  L=json.loads(ev("JSON.stringify(lfAuLanes().map(q=>({n:q.pts.length,a:q.a,z:q.z,off:q.off,hold:q.hold,col:q.col})))"))
  chk('2 lines (param lane + clip cut envelope)',len(L)==2)
  chk('clip line spans the clip box at the clip position',L[1]['off']==20 and L[1]['a']==20 and L[1]['z']==32)
  chk('colours = lane colours',ev("JSON.stringify(lfAuLanes().map(q=>q.col))==JSON.stringify([laneInfo(S.tracks[0].lanes[0]).col,laneInfo('cut').col])"))
  # pixel check: sample the canvas at x for the p: line and compare with the lane value at that beat
  def px(beat):
    return json.loads(ev("""JSON.stringify((()=>{const cv=document.getElementById('lfAu'),g=cv.getContext('2d'),W=cv.width,H=cv.height,wb=arrW/V.ppb,x=Math.round((%s-V.x)/wb*W);
     const d=g.getImageData(x,0,1,H).data,ys=[];for(let y=0;y<H;y++){const a=d[y*4+3];if(a>150&&!(d[y*4]>200&&d[y*4+1]>200&&d[y*4+2]>200))ys.push(y)}
     return {x,H,ys,v:envAt(S.pauto[Object.keys(S.pauto)[0]],%s,.5)}})())"""%(beat,beat)))
  for bt in (2,6,12):
    r=px(bt);exp=3*(1)+(1-r['v'])*(r['H']-6)  # pd scaled by dpr approx
    near=any(abs(y-(r['H']*0+ (3+(1-r['v'])*((r['H']/ (r['H']/ r['H']))-6))))<999 for y in r['ys'])
    print(bt,r['v'],r['ys'][:3],r['H'])
    chk('p: line drawn at beat %s'%bt,len(r['ys'])>0)
    if r['ys']:
      yy=sum(r['ys'])/len(r['ys']);dpr=ev("window.devicePixelRatio*ZOOM");H=r['H']/dpr;yexp=(3+(1-r['v'])*(H-6))*dpr
      chk('p: line height matches lane value at beat %s (%.1f vs %.1f)'%(bt,yy,yexp),abs(yy-yexp)<3*dpr)
  # scroll: the picture follows V.x
  d0=ev("LFAU.draws");ev("V.x=4;dirty=true");pg.wait_for_timeout(300);d1=ev("LFAU.draws")
  chk('redraws when the view scrolls',d1>d0)
  r=px(6);chk('still matches after scroll',len(r['ys'])>0)
  pg.wait_for_timeout(600);d2=ev("LFAU.draws");pg.wait_for_timeout(800);d3=ev("LFAU.draws")
  chk('rests when nothing moves (no draws)',d3==d2)
  ev("pos=3;dirty=true");pg.wait_for_timeout(300);d4=ev("LFAU.draws");chk('playhead move redraws',d4>d3)
  # playing then stopping: no draws after stop
  ev("toggle()");pg.wait_for_timeout(800);ev("toggle()");pg.wait_for_timeout(400);e1=ev("LFAU.draws");pg.wait_for_timeout(1200);e2=ev("LFAU.draws")
  chk('stops exactly when playback stops (%s->%s)'%(e1,e2),e1==e2)
  # thin bar hides and draws nothing
  ev("UI.mapH=70;applyMapH()");pg.wait_for_timeout(900);ev("lfMvVis()");pg.wait_for_timeout(300)
  st=json.loads(ev("JSON.stringify({on:LFAU.on,h:PM1BV.h,w:document.getElementById('lfAu').width,disp:getComputedStyle(document.getElementById('lfAu')).display})"));print(st)
  chk('hidden when the bar is thin, canvas emptied',(not st['on']) and st['w']==0 and st['disp']=='none')
  dd=ev("LFAU.draws");ev("V.x=9;dirty=true");pg.wait_for_timeout(500);chk('hidden strip draws nothing',ev("LFAU.draws")==dd)
  print(errs);chk('no page errors',not errs);b.close()
srv.kill();print('AOV test','PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
