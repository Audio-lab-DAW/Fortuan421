# for: task DKF
# Long clips fold in the docks (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskDKF.py index.html [shot.png]
# A 300-bar audio clip parked in the clip dock is drawn 8 bars wide, docked as a loop 16 bars wide, with a pleated end; its real length
# (c.len) is unchanged, the docks do not grow past their limits, a drag inside the clip dock keeps it folded, a drag onto a track puts the
# full 300-bar clip in the song, the loop still starts, the redraw stays cheap, and UI.dkfX=false brings back the old full-length look.
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 and sys.argv[2].lower().endswith('.png') else None;site='/tmp/dkf/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
if 'function dkfLen(' not in s:print('task DKF is not in this index.html yet: nothing to test');sys.exit(0)
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8814'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8814','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();S.bpm=120;const sr=8000,sec=600/* 300 bars at 120 bpm */;
 const b=ctx.createBuffer(1,sr*sec,sr),d=b.getChannelData(0);for(let i=0;i<d.length;i++){const t=i/sr,bar=Math.floor(t/2);d[i]=(bar%16<8?.6:.15)*Math.sin(t*2*Math.PI*110)*(1-((t*2)%1)*.7)}
 const id=addBuf(b),t=mkTrack('audio',null,'Long','#7a8fd8'),mk=()=>mkClip({start:0,len:1200,name:'0002 - Long file',buf:id,dur:sec,gain:0,fi:0,fo:0});t.clips=[mk(),mk()];t.clips[1].start=1200;
 const t2=mkTrack('audio',null,'Empty','#d8a07a');t2.clips=[];S.tracks=[t,t2];S.shelf=[];changed(false);V.ppb=14;V.th=90;layoutRows();renderHeaders();V.x=-odkLeft()-1;dirty=true;drawArr();await sl(300);
 V.y=Math.max(odkTopLim(),-260);dirty=true;drawArr();await sl(200);
 const xs=X0+(0-V.x)*V.ppb,py=AY-V.y-odkCH()-40,px=X0+(xs-X0)*.3;odkTake(t.clips[0].id,'shelf',{x:px,y:py});
 const ty=AY+TRY[0]-V.y+20;odkTake(t.clips[0].id,"dock",{x:xs-60,y:ty});odkFit();V.x=-odkLeft()-1;dirty=true;drawArr();await sl(2500);dirty=true;drawArr();await sl(300);
 const r=arr.getBoundingClientRect();return JSON.stringify({rx:r.left,ry:r.top,z:ZOOM})})()"""
INFO=r"""(()=>{dirty=true;drawArr();const bl=odkBar(),xs=X0+(0-V.x)*V.ppb,S0=ODK.SR[0],L0=ODK.LR[0],it=S.shelf[0],lp=odkSlots(S.tracks[0])[0];
 const cx=arr.getContext('2d'),dp=arr.width/arr.clientWidth;let pleat=0;if(S0){const y=Math.round((S0.y+S0.h*.6)*dp),x0=Math.round((S0.x+S0.w-15)*dp),im=cx.getImageData(x0,y,Math.round(15*dp),1).data;let mn=999,mx=0;for(let k=0;k<im.length;k+=4){const v=im[k]+im[k+1]+im[k+2];mn=Math.min(mn,v);mx=Math.max(mx,v)}pleat=mx-mn}
 return JSON.stringify({bl,ppb:V.ppb,xs,S:S0&&{x:S0.x,y:S0.y,w:S0.w,h:S0.h},L:L0&&{x:L0.x,y:L0.y,w:L0.w,h:L0.h},shelfLen:it&&it.c.len,shelfB:it&&it.b,loopLen:lp&&lp[1].len,bars:ODK.bars,shW:odkShW(),base:odkBase(),pleat,
  songClips:S.tracks.map(t=>t.clips.map(c=>c.len)),n:S.shelf.length,st:lp?ftF8bState(S.tracks[0].id,lp[0]):null})})()"""
COST=r"""(()=>{const f=()=>{CLC.clear&&0;dirty=true;drawArr()};for(let i=0;i<5;i++)f();const t0=performance.now();for(let i=0;i<40;i++)f();return(performance.now()-t0)/40})()"""
F=[];N=[0]
def ok(c,m,d=''):
  N[0]+=1;print(('ok   ' if c else 'FAIL ')+m+(('   '+str(d)[:300]) if d!='' else ''),flush=True)
  if not c:F.append(m)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1300}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8814/index.html');pg.wait_for_timeout(6000)
  pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
  pg.evaluate("c=>__E(c)","UI.lvbDock=false")  # task LVB: both toggles on = the Live page left of the song; this tests the launcher loops in the dock
  r=json.loads(pg.evaluate("c=>__E(c)",SET));z=r['z'];sx=lambda x:r['rx']+x*z;sy=lambda y:r['ry']+y*z
  pg.mouse.move(3,3);pg.wait_for_timeout(300)
  I=json.loads(pg.evaluate("c=>__E(c)",INFO));bl=I['bl'];pp=I['ppb'];print(json.dumps(I))
  ok(I['n']==1 and I['shelfLen']==1200,'the parked clip keeps its real length (300 bars)',I['shelfLen'])
  ok(I['S'] and abs(I['S']['w']-8*bl*pp)<1.5,'parked clip drawn 8 bars wide',I['S'])
  ok(I['S'] and I['S']['x']+I['S']['w']<=I['xs']+.5,'parked clip stays left of the song start')
  ok(I['shW']<=2*I['base']+1e-6,'clip dock width stays within its limit',(I['shW'],I['base']))
  ok(I['loopLen']==1200,'the docked loop keeps its real length',I['loopLen'])
  ok(I['L'] and abs(I['L']['w']-16*bl*pp)<1.5,'docked loop drawn 16 bars wide',I['L'])
  ok(I['bars']<=16,'loop dock grows to 16 bars at most',I['bars'])
  ok(I['pleat']>60,'pleated folded end is drawn',I['pleat'])
  if shot:
    S0=I['S'];L0=I['L'];y0=min(S0['y'],L0['y'])-12;y1=max(S0['y']+S0['h'],L0['y']+L0['h'])+12
    pg.screenshot(path=shot,clip={'x':sx(I['xs'])-max(S0['w'],L0['w'])-120,'y':sy(y0),'width':max(S0['w'],L0['w'])+200,'height':(y1-y0)*z})
  # cached picture: redraw cost with the folded clips
  ms=pg.evaluate("c=>__E(c)",COST);ok(ms<40,'arrangement redraw with both folded clips stays cheap (ms)',round(ms,2))
  # drag the parked clip inside the clip dock
  S0=I['S'];b0=I['shelfB'];pg.mouse.move(sx(S0['x']+30),sy(S0['y']+S0['h']*.6));pg.mouse.down();pg.mouse.move(sx(S0['x']+10),sy(S0['y']+S0['h']*.6),steps=6);pg.mouse.up();pg.wait_for_timeout(300)
  J=json.loads(pg.evaluate("c=>__E(c)",INFO))
  ok(J['n']==1 and J['shelfB']!=b0 and abs(J['S']['w']-8*bl*pp)<1.5 and J['shelfLen']==1200,'drag inside the clip dock moves it and keeps it folded',(b0,J['shelfB'],J['S']))
  # drag it onto the empty track inside the song: full length lands there
  ty=pg.evaluate("c=>__E(c)","AY+TRY[1]-V.y+lgzTh(S.tracks[1])/2");S0=J['S']
  pg.mouse.move(sx(S0['x']+20),sy(S0['y']+S0['h']*.6));pg.mouse.down();pg.mouse.move(sx(J['xs']+80),sy(ty),steps=10);pg.wait_for_timeout(100)
  gh=json.loads(pg.evaluate("c=>__E(c)","JSON.stringify({d:!!ODK.drag})"));pg.mouse.up();pg.wait_for_timeout(300)
  K=json.loads(pg.evaluate("c=>__E(c)",INFO))
  ok(K['songClips'][1]==[1200],'drag onto a track puts the full 300-bar clip in the song',K['songClips'])
  # launch the folded loop with a click on its play tab
  L0=K['L'];pg.mouse.click(sx(L0['x']+5),sy(L0['y']+L0['h']/2));pg.wait_for_timeout(300)
  st=json.loads(pg.evaluate("c=>__E(c)",INFO))['st'];ok(st in('play','queued'),'a click starts the folded loop',st)
  pg.evaluate("c=>__E(c)","try{ftF8bStopAll()}catch(e){}")
  # off switch
  pg.evaluate("c=>__E(c)","UI.dkfX=false;odkFit();dirty=true;drawArr()");pg.wait_for_timeout(200)
  O=json.loads(pg.evaluate("c=>__E(c)",INFO))
  ok(abs(O['S']['w']-1200*pp)<2,'UI.dkfX=false = old full-length look',O['S']['w'])
  b.close()
srv.kill()
ok(not errs,'no page errors',errs[:3])
print('%d checks, %d failed'%(N[0],len(F)));print('PASS' if not F else 'FAIL');sys.exit(0 if not F else 1)
