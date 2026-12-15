# Warp audit (15 Dec 2026): reproduces the warp bugs Ilja reported. Not a gate test: it PRINTS what happens, it asserts nothing.
#   python3 tools/edits/wau/wau_repro.py index.html [only]      (needs: pip install playwright, /usr/bin/google-chrome)
# Findings and root causes: docs/warp/warp-audit.md
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';only=sys.argv[2] if len(sys.argv)>2 else '';shot=sys.argv[3] if len(sys.argv)>3 else None;site='/tmp/wau/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8823'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8823','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
# a 16-beat drum loop at 120 BPM: 32 eighth-note hits, each off the grid by 12-32 ms, plus quiet ghost hits in between
SET=r"""(()=>{ensureCtx();S.bpm=120;const sr=44100,beats=16,spb=.5,n=Math.round(beats*spb*sr),ab=ctx.createBuffer(2,n,sr),L=ab.getChannelData(0),R=ab.getChannelData(1);
 let seed=7;const rnd=()=>{seed=(seed*16807)%2147483647;return seed/2147483647};window.__true=[];
 for(let k=0;k<beats*2;k++){const jit=(k%2?1:-1)*(0.012+0.02*rnd()),t=k*spb/2+(k?jit:0),i0=Math.round(t*sr);__true.push(t);for(let i=0;i<sr*.18&&i0+i<n;i++){const e=Math.exp(-i/(sr*.03)),v=(k%4==0?Math.sin(2*Math.PI*60*i/sr)*.9:(rnd()*2-1)*.5)*e;L[i0+i]+=v;R[i0+i]+=v}
   if(GHOST){const t2=t+spb/4+.01*rnd(),j0=Math.round(t2*sr);for(let i=0;i<sr*.05&&j0+i<n;i++){const v=(rnd()*2-1)*.16*Math.exp(-i/(sr*.01));L[j0+i]+=v;R[j0+i]+=v}}}
 const id=addBuf(ab),A=mkTrack('audio',null,'Bass'),t=mkTrack('audio',null,'Drums');S.tracks=[A,t];
 const c=mkClip({start:16,len:beats,off:0,name:'Drums',buf:id,dur:ab.duration});t.clips.push(c);A.clips.push(mkClip({start:0,len:48,off:0,name:'Bass',buf:id,dur:ab.duration}));
 window.__c=c;V.x=-2;V.ppb=18;V.th=150;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
GEO="""(()=>{const c=WZ.c||__c,i=S.tracks.findIndex(t=>t.clips.includes(c)),G=clipGeom(i,c),r=arr.getBoundingClientRect(),z=ZOOM,st=WZ_HOOKS.state();
 return JSON.stringify({G:{x:G.x,y:G.y,w:G.w,h:G.h,by:G.by},rx:r.left,ry:r.top,z,st,ppb:V.ppb,vx:V.x,arrW,X0,AY,TY,mode:c.warp&&c.warp.mode||'',pts:c.warp?c.warp.pts.map(q=>({s:q.s,b:q.b,hit:!!q.hit})):null,ons:(()=>{const o=WRPON.get(c.buf);return Array.isArray(o)?o:null})(),og:c.start-c.off})})()"""
# how the markers sit on screen: groups of markers closer than 6 px (the grab radius of warpMarkerAt)
def stacks(r):
  P=r['pts'][1:-1];xs=[r['X0']+(r['og']+q['b']-r['vx'])*r['ppb'] for q in P];g=[];cur=[]
  for x in xs:
    if cur and x-cur[-1]<1.0:cur.append(x)
    else:
      if len(cur)>1:g.append(len(cur))
      cur=[x]
  if len(cur)>1:g.append(len(cur))
  return {'markers':len(P),'lines_with_more_than_one_marker':len(g),'biggest_pile':max(g) if g else 1,'piles':g[:20]}
out={}
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  def page(ghost=True):
    pg=b.new_context(service_workers='block',viewport={'width':1500,'height':800}).new_page();pg.errs=[];pg.on('pageerror',lambda e:pg.errs.append(str(e)[:200]))
    pg.goto('http://localhost:8823/index.html');pg.wait_for_timeout(6000);ev=lambda c:pg.evaluate("c=>__E(c)",c)
    ev(SET.replace('GHOST','true' if ghost else 'false'));pg.wait_for_timeout(600);return pg,ev
  def geo(ev):return json.loads(ev(GEO))
  def open_(pg,ev):
    ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(1200);r=geo(ev)
    for _ in range(30):
      if r['ons']:break
      pg.wait_for_timeout(300);r=geo(ev)
    return r
  def tools(r):
    z=r['z'];return (lambda x:r['rx']+x*z),(lambda y:r['ry']+y*z),(lambda bt:r['X0']+(bt-r['vx'])*r['ppb'])
  def run(name,f):
    if only and only!=name:return
    try:out[name]=f()
    except Exception as e:out[name]={'error':str(e)[:300]}
    print(name,json.dumps(out[name],indent=1),flush=True)

  # A. Quantize piles markers on top of each other
  def A():
    res={}
    for grid in ('1','0.5','0.25'):
      pg,ev=page();r=open_(pg,ev);n_on=len(r['ons'])
      ev("warpQuantize(WZ.c,%s,1);dirty=true"%grid);pg.wait_for_timeout(300);r=geo(ev);st=stacks(r)
      # right-clicks needed to clear the fullest line
      sx,sy,xb=tools(r);P=r['pts'][1:-1];bs=[round(q['b'],2) for q in P];top=max(set(bs),key=bs.count);x=xb(r['og']+top);clicks=0
      for _ in range(30):
        n=len(geo(ev)['pts']);pg.mouse.click(sx(x),sy(r['G']['y']+r['G']['h']*.5),button='right');pg.wait_for_timeout(120)
        ev("document.querySelector('.ctxm')&&closeMenu&&0");r2=geo(ev)
        if len(r2['pts'])==n:break
        clicks+=1
      sq=sum(b2['s']-a2['s'] for a2,b2 in zip(r['pts'],r['pts'][1:]) if b2['b']-a2['b']<0.01)
      res['grid '+grid]={'hits_found':n_on,'seconds_of_audio_squeezed_into_piles':round(sq,2),'mode_after':r['mode'],**st,'right_clicks_to_clear_one_line':clicks};pg.close()
    return res
  run('A_quantize_piles',A)

  # B. dragging two neighbour markers onto the same grid line leaves two markers 0.001 beat apart; the lower one can then no longer be dragged to the right
  def B():
    pg,ev=page(False);r=open_(pg,ev);ev("UI.wzSnap='1';UI.wzHits=false");sx,sy,xb=tools(r);G=r['G'];ym=sy(G['y']+G['h']*.5)
    ev("(()=>{const c=WZ.c,P=c.warp.pts;P.splice(1,0,{s:1.5,b:3},{s:1.75,b:3.5});changed(false);dirty=true})()");pg.wait_for_timeout(300)
    r=geo(ev);a=[q['b'] for q in r['pts'][1:-1]]
    for q in r['pts'][1:-1]:
      x=xb(r['og']+q['b']);pg.mouse.move(sx(x),ym);pg.mouse.down();pg.mouse.move(sx(xb(r['og']+4.0)),ym,steps=8);pg.mouse.up();pg.wait_for_timeout(200)
    r=geo(ev);bb=[q['b'] for q in r['pts'][1:-1]];st=stacks(r)
    # grab the pile and drag right by 1 beat: which marker moves?
    x=xb(r['og']+3.4995);pg.mouse.move(sx(x),ym);pg.mouse.down();pg.mouse.move(sx(xb(r['og']+4.5)),ym,steps=8);pg.mouse.up();pg.wait_for_timeout(200)
    r2=geo(ev);cc=[q['b'] for q in r2['pts'][1:-1]]
    pg.close();return {'before':a,'after_both_dragged_to_beat_4':bb,**st,'after_drag_pile_right_one_beat':cc,'pile_moved':len(cc)==len(bb) and max(abs(x-y) for x,y in zip(bb,cc))>.5}
  run('B_drag_piles',B)

  # C. every press-drag on the clip body makes a NEW marker (wrpGrab), 7 px next to an existing one too
  def C():
    pg,ev=page(False);r=open_(pg,ev);ev("UI.wzSnap='1';UI.wzHits=false");sx,sy,xb=tools(r);G=r['G'];ym=sy(G['y']+G['h']*.5);n0=len(r['pts'])
    x=xb(r['og']+6.05)
    for k in range(5):  # five short drags on the wave, 14 px apart, all between beat 6 and 7, snap 1/4
      pg.mouse.move(sx(x+k*14),ym);pg.mouse.down();pg.mouse.move(sx(x+k*14+5),ym,steps=3);pg.mouse.up();pg.wait_for_timeout(150)
    r=geo(ev);bs=[round(q['b'],4) for q in r['pts'][1:-1]]
    pg.close();return {'markers_before':n0-2,'markers_after_5_short_drags_on_the_wave':len(r['pts'])-2,'marker_beats':bs,**stacks(r)}
  run('C_grab_makes_markers',C)

  # D. the same markers rendered in every mode: where do the hits land in the rendered audio, and how different is the picture
  def D():
    pg,ev=page(False);r=open_(pg,ev)
    ev("(()=>{const c=WZ.c;c.warp.pts=[{s:0,b:0},...__true.slice(1).map((t,k)=>({s:t,b:(k+1)*.5,hit:1})),{s:c.dur,b:16}];c.warp.mp=1;changed(false)})()")
    res={}
    for m,q in (('beats',''),('cx',''),('cx','h'),('',''),('pitch','')):
      ev("(()=>{const c=WZ.c;if('%s')c.warp.mode='%s';else delete c.warp.mode;if('%s')c.warp.q='%s';else delete c.warp.q;c.warp.mp=1;changed(false);warpSync(true)})()"%(m,m,q,q))
      t0=time.time();ok=False
      for _ in range(240):
        pg.wait_for_timeout(250)
        if ev("WARPBUF.has(warpKey(WZ.c))"):ok=True;break
      if not ok:res[m+q or 'smooth']={'error':'no render'};continue
      res[(m+q) or 'smooth']=json.loads(ev("""(()=>{const c=WZ.c,W=WARPBUF.get(warpKey(c)),x=W.buf.getChannelData(0),sr=W.buf.sampleRate,o=audioOnsets(W.buf),err=[];
        for(let k=0;k<32;k++){const t=k*.25;let bd=1e9;for(const s of o)if(Math.abs(s-t)<Math.abs(bd))bd=s-t;err.push(bd*1000)}
        err.shift();const a=err.map(Math.abs).sort((p,q)=>p-q),mean=err.reduce((p,q)=>p+q,0)/err.length;let pk=0;for(let i=0;i<x.length;i++)pk=Math.max(pk,Math.abs(x[i]));
        window.__pk=window.__pk||{};__pk[(c.warp.mode||'smooth')+(c.warp.q||'')]=Array.from(W.peaks).map(Math.abs);
        return JSON.stringify({length_s:+W.buf.duration.toFixed(4),hits_found:o.length,mean_offset_ms:+mean.toFixed(2),median_abs_ms:+a[15].toFixed(2),worst_ms:+a[30].toFixed(2),source_peak:+(()=>{const y=BUFS.get(c.buf).buf.getChannelData(0);let m=0;for(let i=0;i<y.length;i++)m=Math.max(m,Math.abs(y[i]));return m})().toFixed(3),peak:+pk.toFixed(3)})})()"""))
      res[(m+q) or 'smooth']['render_wait_s']=round(time.time()-t0,2)
    res['picture_difference_vs_beats_percent']=json.loads(ev("""(()=>{const B=__pk.beats,o={};for(const k in __pk){if(k==='beats')continue;const A=__pk[k];let d=0,s=0;for(let i=0;i<B.length;i++){d+=Math.abs(A[i]-B[i]);s+=B[i]}o[k]=+(100*d/s).toFixed(1)}return JSON.stringify(o)})()"""))
    # the picture of the unwarped source next to the warped one with NO moved marker (warp just switched on)
    pg.close();return res
  run('D_modes',D)

  # E. warp just switched on, no marker moved: is the audio still the same in each mode?
  def E():
    pg,ev=page(False);r=open_(pg,ev);res={}
    for m in ('beats','cx','','pitch'):
      ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);if('%s')c.warp.mode='%s';else delete c.warp.mode;c.warp.mp=1;changed(false);warpSync(true)})()"%(m,m))
      for _ in range(200):
        pg.wait_for_timeout(250)
        if ev("WARPBUF.has(warpKey(WZ.c))"):break
      res[m or 'smooth']=json.loads(ev("""(()=>{const c=WZ.c,W=WARPBUF.get(warpKey(c)),x=W.buf.getChannelData(0),y=BUFS.get(c.buf).buf.getChannelData(0),n=Math.min(x.length,y.length);let d=0,s=0;for(let i=0;i<n;i++){d+=(x[i]-y[i])**2;s+=y[i]*y[i]}
        let best=0,bc=-1;for(let lag=-2000;lag<=2000;lag+=4){let cc=0;for(let i=4000;i<n-4000;i+=16)cc+=x[i+lag]*y[i];if(cc>bc){bc=cc;best=lag}}
        return JSON.stringify({difference_db:+(10*Math.log10(d/s+1e-12)).toFixed(1),shift_ms:+(best/W.buf.sampleRate*1000).toFixed(2)})})()"""))
    pg.close();return res
  run('E_no_edit_identity',E)

  # F. opening: how long until the hits are known and the first render is back; right-click the way a Mac sends it (menu event before the button is released)
  def F():
    pg,ev=page(False);res={}
    ev("window.__t0=performance.now();WZ_HOOKS.enter(__c)");t={}
    for _ in range(200):
      pg.wait_for_timeout(50);q=json.loads(ev("JSON.stringify({ons:Array.isArray(WRPON.get(__c.buf)),buf:!!(__c.warp&&WARPBUF.has(warpKey(__c))),mode:__c.warp&&__c.warp.mode||'',t:performance.now()-__t0,jobs:WARPQ.jobs.size})"))
      for k in ('ons','buf'):
        if q[k] and k not in t:t[k]=round(q['t'])
      if 'buf' in t:break
    res['ms_until_hits_known']=t.get('ons');res['ms_until_first_render']=t.get('buf');res['auto_mode']=q['mode']
    r=geo(ev);sx,sy,xb=tools(r);G=r['G']
    pg.mouse.dblclick(sx(xb(r['og']+5.2)),sy(G['y']+G['h']-8));pg.wait_for_timeout(250);r=geo(ev);q=r['pts'][1];x=sx(xb(r['og']+q['b']));y=sy(G['y']+G['h']*.5)
    # right-click that moves 6 px between press and release: remove, or a range drag?
    n=len(r['pts']);pg.mouse.move(x,y);pg.mouse.down(button='right');pg.mouse.move(x+6,y+1);pg.mouse.up(button='right');pg.wait_for_timeout(200)
    res['right_click_with_6px_slip_removes_marker']=len(geo(ev)['pts'])<n
    n=len(geo(ev)['pts']);pg.mouse.click(x,y,button='right');pg.wait_for_timeout(700);res['clean_right_click_0.2s_after_the_slip_removes_marker']=len(geo(ev)['pts'])<n
    n=len(geo(ev)['pts']);pg.mouse.click(x,y,button='right');pg.wait_for_timeout(200);res['clean_right_click_1s_later_removes_marker']=len(geo(ev)['pts'])<n
    res['markers_picked_by_the_slip']=ev('WZ_HOOKS.sel().size')
    pg.close();return res
  run('F_open_and_right_click',F)

  # G. Find hits: does the slider change what is shown at once; what does 'Make markers on all' and Quantize use
  def G():
    pg,ev=page(True);r=open_(pg,ev);res={'hits_found':len(r['ons'])}
    for hs in (.2,.5,1):
      res['shown_at_%d%%'%(hs*100)]=ev("(()=>{WZ.c.warp.hs=%s;return WZ_HOOKS.sug(WZ.c).length})()"%hs)
    ev("WZ.c.warp.hs=.2");n=ev("WZ_HOOKS.addHits(WZ.c,WZ_HOOKS.sug(WZ.c))");res['make_markers_on_all_at_20%']=n
    ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);changed(false)})()")
    pg.mouse.move(0,0);ev("(()=>{const c=WZ.c,P=c.warp.pts;P.splice(1,0,{s:1.0,b:2.0});changed(false)})()")  # one hand-made marker, no hit marker yet
    ev("warpQuantize(WZ.c,.25,1)");res['quantize_at_20%_sensitivity_made_markers']=len(geo(ev)['pts'])-2
    pg.close();return res
  run('G_find_hits',G)

  # H. left-click tool other than the pointer while the warp view is open
  def H():
    pg,ev=page(False);r=open_(pg,ev);sx,sy,xb=tools(r);G=r['G'];n=ev("S.tracks[1].clips.length")
    ev("lgtSet('l','scissors')");pg.mouse.click(sx(xb(r['og']+6.3)),sy(G['y']+G['h']*.5));pg.wait_for_timeout(300)
    res={'clips_on_track_before':n,'after_click_with_scissors_tool_in_warp_view':ev("S.tracks[1].clips.length"),'view_still_open':ev("WZ_HOOKS.state().on")};pg.close();return res
  run('H_other_tool',H)
  # I. a 3-minute stereo clip: how long the page freezes / waits, and what five quick edits queue up
  def I():
    pg,ev=page(False);res={}
    ev("""(()=>{const sr=44100,sec=180,n=sr*sec,ab=ctx.createBuffer(2,n,sr),L=ab.getChannelData(0),R=ab.getChannelData(1);let seed=3;const rnd=()=>{seed=(seed*16807)%2147483647;return seed/2147483647};
      for(let k=0;k<sec*4;k++){const i0=Math.round((k*.25+(k?(rnd()-.5)*.03:0))*sr);for(let i=0;i<sr*.12&&i0+i<n;i++){const v=(k%4==0?Math.sin(2*Math.PI*60*i/sr)*.9:(rnd()*2-1)*.5)*Math.exp(-i/(sr*.03))+.2*Math.sin(2*Math.PI*220*(i0+i)/sr);L[i0+i]+=v;R[i0+i]+=v}}
      const id=addBuf(ab),t=S.tracks[1];t.clips.length=0;const c=mkClip({start:0,len:sec*2,off:0,name:'Long',buf:id,dur:ab.duration});t.clips.push(c);window.__c=c;
      for(let k=0;k<6;k++){const T=mkTrack('audio',null,'Stem '+k);T.clips.push(mkClip({start:0,len:sec*2,off:0,name:'Stem',buf:addBuf(ab),dur:ab.duration}));S.tracks.push(T)}changed(false);return 1})()""");pg.wait_for_timeout(500)
    res['page_freeze_ms_find_hits_on_main_thread(warpTransients)']=ev("(()=>{const t=performance.now();audioOnsets(BUFS.get(__c.buf).buf);return Math.round(performance.now()-t)})()")
    ev("window.__t0=performance.now();WZ_HOOKS.enter(__c)");t={}
    for _ in range(600):
      pg.wait_for_timeout(100);q=json.loads(ev("JSON.stringify({ons:Array.isArray(WRPON.get(__c.buf)),buf:!!(__c.warp&&__c.warp.on&&__c.warp.mode!==undefined&&WARPBUF.has(warpKey(__c))),mode:__c.warp&&__c.warp.mode||'',t:performance.now()-__t0})"))
      for k in ('ons','buf'):
        if q[k] and k not in t:t[k]=round(q['t'])
      if 'buf' in t:break
    res['open: ms until this clip hits known (7 long clips nearby)']=t.get('ons');res['open: ms until first render']=t.get('buf');res['auto_mode']=q['mode']
    for m in ('cx','beats'):
      ev("(()=>{const c=WZ.c;c.warp.mode='%s';c.warp.mp=1;c.warp.pts=warpDefault(c);changed(false);warpSync(true)})()"%m)
      for _ in range(600):
        pg.wait_for_timeout(100)
        if ev("WARPBUF.has(warpKey(WZ.c))"):break
      ev("window.__n=0;window.__t0=performance.now();window.__last=0;{const w=WARPQ.w,o=w.onmessage;w.onmessage=e=>{if(!e.data.t){__n++;__last=performance.now()-__t0}return o(e)}}")
      for k in range(5):  # five marker edits, 0.4 s apart
        ev("(()=>{const c=WZ.c,P=c.warp.pts;if(P.length<3)P.splice(1,0,{s:10,b:20});P[1].b=20+%s*.05;changed(false);warpSync(true)})()"%(k+1));pg.wait_for_timeout(400)
      for _ in range(900):
        pg.wait_for_timeout(100)
        if ev("WARPBUF.has(warpKey(WZ.c))&&WARPQ.jobs.size===0"):break
      res[m+': full renders run for 5 quick edits']=ev("__n");res[m+': s until the last edit is heard']=round(ev("__last")/1000,1)
      ev("WARPQ.w.onmessage=warpDone")
    pg.close();return res
  run('I_long_clip',I)
  # J. the real path: right-click the clip, click Warp in the menu, drag a marker at once
  def J():
    pg,ev=page(False);res={}
    ev("(()=>{const c=__c;c.warp={on:false,pts:[{s:0,b:0},{s:2,b:4,hit:1},{s:c.dur,b:16}]};changed(false);dirty=true})()");pg.wait_for_timeout(300)
    r=geo(ev);sx,sy,xb=tools(r);G=r['G'];pg.mouse.click(sx(G['x']+G['w']*.5),sy(G['y']+G['h']*.5),button='right');pg.wait_for_timeout(400)
    rows=json.loads(ev("JSON.stringify([...document.querySelectorAll('#ctxm button')].map(b=>({t:b.textContent.trim().slice(0,60),r:(q=>[q.left,q.top,q.width,q.height])(b.getBoundingClientRect()),sw:(q=>q?(z=>[z.left,z.width])(q.getBoundingClientRect()):null)(b.querySelector('.swt'))})))"))
    w=[q for q in rows if q['t'].startswith('Warp')];res['menu_rows_with_warp']=[q['t'] for q in w]
    if shot:pg.screenshot(path=shot+'_menu.png')
    if w:
      q=w[0];res['switch_share_of_row_width_percent']=round(100*q['sw'][1]/q['r'][2]) if q['sw'] else None
      # a click on the right end of the row (on the switch)
      if q['sw']:
        pg.mouse.click(q['sw'][0]+q['sw'][1]/2,q['r'][1]+q['r'][3]/2);pg.wait_for_timeout(400);res['click_on_the_switch: view_open']=ev("WZ_HOOKS.state().on");res['click_on_the_switch: warp_on']=ev("!!(__c.warp&&__c.warp.on)");res['click_on_the_switch: menu_still_open']=ev("!!document.querySelector('#ctxm button')&&getComputedStyle(document.querySelector('#ctxm')).display!=='none'")
        ev("try{closeMenu()}catch(e){}");pg.keyboard.press('Escape');pg.wait_for_timeout(200)
        pg.mouse.click(sx(G['x']+G['w']*.5),sy(G['y']+G['h']*.5),button='right');pg.wait_for_timeout(400)
        rows=json.loads(ev("JSON.stringify([...document.querySelectorAll('#ctxm button')].map(b=>({t:b.textContent.trim().slice(0,60),r:(q=>[q.left,q.top,q.width,q.height])(b.getBoundingClientRect())})))"));q=[z for z in rows if z['t'].startswith('Warp')][0]
      pg.mouse.click(q['r'][0]+30,q['r'][1]+q['r'][3]/2);t0=time.time();pg.wait_for_timeout(60);res['click_on_the_row: view_open']=ev("WZ_HOOKS.state().on")
      r=geo(ev);sx,sy,xb=tools(r);G=r['G'];ev("UI.wzSnap='free';UI.wzHits=false");x=xb(r['og']+4);ym=sy(G['y']+G['h']*.5)
      pg.mouse.move(sx(x),ym);pg.mouse.down();pg.mouse.move(sx(x+40),ym,steps=4);pg.mouse.up();res['drag_started_ms_after_open']=round((time.time()-t0)*1000);pg.wait_for_timeout(300)
      r2=geo(ev);res['marker_beats_after_drag_right_40px']=[round(z['b'],3) for z in r2['pts'][1:-1]];res['expected_about']=round(4+40/r['ppb'],3)
    pg.close();return res
  run('J_menu_path',J)
  b.close()
srv.terminate()
json.dump(out,open('/tmp/wau/result.json','w'),indent=1)
