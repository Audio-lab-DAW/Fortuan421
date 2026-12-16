# for: task PIC
# Piano roll inside the clip, stage 1 (Ilja 16 Dec 2026): python3 tools/ui-tests/taskPIC1.py index.html [shot.png]
# double-click a MIDI clip = piano roll on the clip's row (fills width + height), notes line up with the arrangement,
# zoom / scroll keep it open, click another MIDI clip switches, Shift-click = ghost, Window <-> Back to clip, X restores the view
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/pict/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8857'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8857','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const A=mkTrack('inst','keys','Keys'),B=mkTrack('inst','keys','Lead'),C=mkTrack('inst','keys','Pad');S.tracks=[A,B,C];
 const ca=mkClip({start:8,len:8,name:'k',notes:[0,2,4,6].map(s=>({p:60+s,s,l:1,v:.8}))}),cb=mkClip({start:8,len:8,name:'l',notes:[1,3,5].map(s=>({p:72,s,l:1,v:.8}))}),cc=mkClip({start:24,len:4,name:'p',notes:[{p:48,s:0,l:2,v:.8}]});
 A.clips.push(ca);B.clips.push(cb);C.clips.push(cc);const sr=44100,n=sr*8,ab=ctx.createBuffer(2,n,sr);for(let k=0;k<16;k++){const L=ab.getChannelData(0);for(let i=0;i<2000;i++)L[k*sr/2+i]=Math.sin(i*.1)*Math.exp(-i/400)}const D=mkTrack('audio',null,'Drums');S.tracks.push(D);const cd=mkClip({start:8,len:16,off:0,name:'Drums',buf:addBuf(ab),dur:8});D.clips.push(cd);window.__d=cd;window.__a=ca;window.__b=cb;window.__cc=cc;UI.prHost='clip';V.x=0;V.ppb=20;V.th=90;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8857/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("(()=>{try{document.querySelectorAll('#splash,.ws,#ws').forEach(e=>e.remove())}catch(e){}})()")
  ev(SET);pg.wait_for_timeout(600)
  v0=ev("[V.x,V.ppb,V.y]")
  def clipxy(cn):
    return json.loads(ev("(()=>{const c=%s,i=S.tracks.findIndex(t=>t.clips.includes(c)),G=clipGeom(i,c),r=arr.getBoundingClientRect(),z=ZOOM;return JSON.stringify({x:r.left+(G.x+G.w/2)*z,y:r.top+(G.y+G.h/2)*z})})()"%cn))
  q=clipxy('__a');pg.mouse.dblclick(q['x'],q['y']);pg.wait_for_timeout(700)
  st=ev("PIC_HOOKS.state()");print(st)
  ck('double-click opens the piano roll on the clip',st['on'] and st['cid']==ev('__a.id'))
  ck('pr is in clip mode, not a window',ev("(()=>{const e=$('#pr');return e.classList.contains('pic')&&!e.classList.contains('float')&&PR.open})()"))
  ck('the clip fills the width',.8<ev('__a.len*V.ppb/arrW')<.97)
  ck('the track fills the height (minus the tracks around it)',ev('lgzTh(0)>=Math.max(160,laneH-2*V.th-PICBAR)-1'))
  ck('loop follows the clip',ev('S.loop&&S.loopRange.a===__a.start&&S.loopRange.b===__a.start+__a.len'))
  bx=json.loads(ev("""(()=>{const c=__a,i=0,G=clipGeom(i,c),ar=arr.getBoundingClientRect(),pr=$('#pr').getBoundingClientRect(),z=ZOOM,n=c.notes[0];
   return JSON.stringify({l:pr.left,r:pr.right,cl:ar.left+G.x*z,cr:ar.left+(G.x+G.w)*z,t:pr.top,ct:ar.top+G.by*z,nx:prc.getBoundingClientRect().left+(KEYW+(n.s-PR.x)*PR.ppb)*z,kx:ar.left+(G.x+(n.s-c.off)*V.ppb)*z})})()"""))
  ck('the piano roll is the clip plus the keys just left of it %s'%bx,abs(bx['l']+ev('KEYW*ZOOM')-bx['cl'])<1.5 and abs(bx['r']-bx['cr'])<1.5 and abs(bx['t']-bx['ct'])<1.5)
  ck('notes line up exactly with the arrangement',abs(bx['nx']-bx['kx'])<1)
  ck('rows use the arrangement theme colours',ev("picRow(0,false,null)===TH.laneSel&&picBg()===TH.bg"))
  ck('ghost button hidden in the clip',ev("getComputedStyle(document.getElementById('prGhost')).display==='none'"))
  ck('velocity lane hidden the first time',ev('UI.prvHide===true&&VELH===0'))
  ev('prvHideSet(false)');pg.wait_for_timeout(200)
  ck('Window button shown',ev("getComputedStyle(document.getElementById('picWin')).display!=='none'"))
  if shot: pg.screenshot(path=shot)
  ck('no own resize handles in the clip',ev("!document.getElementById('picRz')&&[...document.querySelectorAll('#pr .rzh')].every(e=>getComputedStyle(e).display==='none')"))
  hb=ev("[lgzTh(0),lgzTh(1),lgzTh(2),V.th]");r=ev("(()=>{const q=document.querySelector('#hdrin .rsz[data-ri=\"0\"]:not(.top)').getBoundingClientRect();return [q.left+q.width/2,q.top+q.height/2]})()")
  pg.mouse.move(r[0],r[1]);pg.mouse.down();pg.mouse.move(r[0],r[1]+40,steps=4);pg.mouse.up();pg.wait_for_timeout(300)
  ha=ev("[lgzTh(0),lgzTh(1),lgzTh(2),V.th]")
  ck('header bottom handle down = taller, only this track %s -> %s'%(hb,ha),ha[0]>hb[0]+20 and ha[1:]==hb[1:])
  pg.click('#prGen');pg.wait_for_timeout(400)
  g=ev("(()=>{const r=FTG.el.getBoundingClientRect();return [r.top,r.bottom,innerHeight,FTG.el.hidden]})()")
  ck('Generate window stays inside the screen %s'%g,(not g[3]) and g[1]<=g[2]+.5 and g[0]>=0)
  ev("(()=>{const x=FTG.el.querySelector('[data-x],.x,button[aria-label=Close]');if(x)x.click();else FTG.el.hidden=true;FTG.open=false})()");pg.wait_for_timeout(200)
  # zoom with ctrl+wheel over the clip keeps it open and in line
  pr=ev("(()=>{const r=prc.getBoundingClientRect();return [r.left+r.width/2,r.top+r.height/3]})()")
  zb=ev('V.ppb');rb=ev('[lgzTh(0)/V.th,PR.rh]');pg.mouse.move(pr[0],pr[1]);pg.keyboard.down('Control');pg.mouse.wheel(0,200);pg.keyboard.up('Control');pg.wait_for_timeout(700)
  ck('zoom keeps it open',ev("PIC.on"))
  ra=ev('[lgzTh(0)/V.th,PR.rh]');ck('zoom scales the clip track like every track, rows keep their height (cut off, not squished) %s %s'%(rb,ra),abs(ra[0]-rb[0])<.05 and ra[1]==rb[1])
  ck('zoom reached the arrangement (%s -> %s)'%(zb,ev('V.ppb')),abs(ev('V.ppb')-zb)>1e-6)
  pg.mouse.wheel(300,0);pg.wait_for_timeout(500)
  bx=json.loads(ev("""(()=>{const c=__a,G=clipGeom(0,c),ar=arr.getBoundingClientRect(),pr=$('#pr').getBoundingClientRect(),z=ZOOM;
   return JSON.stringify({l:pr.left,r:pr.right,cl:Math.max(ar.left+X0*z,ar.left+(G.x-KEYW)*z),cr:Math.min(ar.left+(X0+arrW)*z,ar.left+(G.x+G.w)*z)})})()"""))
  ck('still the clip (keys left) after zoom + sideways scroll %s'%bx,abs(bx['l']-bx['cl'])<1.5 and abs(bx['r']-bx['cr'])<1.5 and ev("PIC.on"))
  # Shift-click another clip = ghost, click = switch
  ev("(()=>{V.y=0;dirty=true})()");pg.wait_for_timeout(300)
  ev("(()=>{PIC.c&&picFit();dirty=true})()");pg.wait_for_timeout(300)
  q=clipxy('__b');q['y']=ev("(()=>{const G=clipGeom(1,__b),r=arr.getBoundingClientRect();return r.top+(G.y+G.h-5)*ZOOM})()")
  pg.keyboard.down('Shift');pg.mouse.click(q['x'],q['y']);pg.keyboard.up('Shift');pg.wait_for_timeout(300)
  ck('Shift-click picks a ghost clip',ev("PIC.pick.has(__b.id)&&PIC.c===__a&&PR.ghost&&!PR.ghostOff.has(S.tracks[1].id)&&PR.ghostOff.has(S.tracks[2].id)"))
  if shot: pg.screenshot(path=shot.replace('.png','-ghost.png'))
  pg.mouse.click(q['x'],q['y']);pg.wait_for_timeout(500)
  ck('click switches to the other clip and fits it',ev("PIC.c===__b&&PR.cid===__b.id")and .8<ev('__b.len*V.ppb/arrW')<.97)
  al=ev("(()=>{const b=$('#pr.pic>.prbar').getBoundingClientRect(),x=$('#prClose').getBoundingClientRect();return [(b.top+b.bottom)/2,(x.top+x.bottom)/2]})()")
  ck('the bar ✕ is lined up with the bar %s'%al,abs(al[0]-al[1])<2)
  # Window and back
  pg.click('#picWin');pg.wait_for_timeout(500)
  ck('Window button opens the window',ev("!PIC.on&&PR.open&&$('#pr').classList.contains('float')&&UI.prHost==='win'"))
  ck('view restored when going to the window',ev("Math.abs(V.ppb-%f)<1e-6"%v0[1]))
  pg.click('#picBack');pg.wait_for_timeout(500)
  ck('Back to clip returns to the clip',ev("PIC.on&&UI.prHost==='clip'"))
  pg.keyboard.press('Escape');pg.keyboard.press('Escape');pg.wait_for_timeout(400)
  ck('Escape leaves and restores the view + loop',ev("!PIC.on&&!PR.open&&Math.abs(V.ppb-%f)<1e-6"%v0[1]))
  q=clipxy('__a');pg.mouse.dblclick(q['x'],q['y']);pg.wait_for_timeout(600)
  ck('re-entered',ev('PIC.on'))
  ev('wzEnter(__d)');pg.wait_for_timeout(500)
  ck('opening warp closes the clip piano roll first',ev('!PIC.on&&!PR.open&&WZ.on'))
  ev('wzLeave()');pg.wait_for_timeout(300)
  q=clipxy('__a');pg.mouse.dblclick(q['x'],q['y']);pg.wait_for_timeout(600)
  th=ev('V.th');pg.click('#prClose');pg.wait_for_timeout(300)
  pg.mouse.move(700,200);pg.mouse.wheel(200,0);pg.wait_for_timeout(500)
  ck('✕ really leaves: track back to normal height, nothing comes back after moving',ev("!PIC.on&&!PR.open&&lgzTh(0)===V.th&&!$('#pr').classList.contains('pic')&&$('#pr').getBoundingClientRect().height<2"))
  ck('no page errors %s'%errs[:3],not errs)
  b.close()
srv.kill()
print('FAILED: %d'%len(fails) if fails else 'ALL OK');sys.exit(1 if fails else 0)
