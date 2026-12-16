# for: task QLV
# Quantize window live, movable, fixed size (Ilja 16 Dec 2026): python3 tools/ui-tests/qlv_window.py index.html [shot.png]
# opens below the piano roll bar (in-clip and window piano roll), drags and stays on screen, every tab the same size with no
# scrolling, slider drags quantize live with one undo step each and stay after closing, all notes when none selected,
# live dial above 0 lights up and quantizes, Groove pool / Humanize keep their change on close, Revert puts the notes back
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/qlvt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8859'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8859','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const A=mkTrack('inst','keys','Keys');S.tracks=[A];
 const ca=mkClip({start:8,len:8,name:'k',notes:[0,1,2,3,4,5,6,7].map(s=>({p:60+s,s:s+0.08*((s%3)-1),l:.5,v:.8}))});A.clips.push(ca);window.__a=ca;
 Object.assign(PQZ.o,{g:.25,mod:'s',str:100,sw:50,st:true,en:false,ln:false,rg:0,ob:0,ch:false,kf:0,src:'grid',au:false,rec:false});layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8859/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("(()=>{try{document.querySelectorAll('#splash,.ws,#ws').forEach(e=>e.remove())}catch(e){}})()")
  ev(SET);pg.wait_for_timeout(300)
  ev("openPR(S.tracks[0],__a)");pg.wait_for_timeout(500)
  ev("pqzOpen()");pg.wait_for_timeout(300)
  r=json.loads(ev("(()=>{const P=$('#feelP'),r=P.getBoundingClientRect(),b=document.querySelector('#pr>.prbar').getBoundingClientRect();return JSON.stringify({par:P.parentElement===document.body,t:r.top,bb:b.bottom,at:P.dataset.qlvAt,h:r.height,w:r.width})})()"))
  ck('window floats on the page, opens just below the bar %s'%r,r['par'] and r['at']=='below' and 0<=r['t']-r['bb']<=10)
  hs=json.loads(ev("(()=>{const P=$('#feelP'),o=[];for(const t of ['quant','groove','human','chords']){FEEL.tab=t;feelDraw();const B=P.querySelector('.fb'),cs=[...B.children];for(const c of cs)c.style.flexShrink='0';const g=parseFloat(getComputedStyle(B).rowGap)||0;let n=0;for(const c of cs)n+=c.getBoundingClientRect().height;for(const c of cs)c.style.flexShrink='';o.push([t,Math.round(P.getBoundingClientRect().height),Math.round(n+g*(cs.length-1)),B.clientHeight,getComputedStyle(B).overflowY])}PQZ.o.src='groove';FEEL.tab='quant';feelDraw();{const B=P.querySelector('.fb'),cs=[...B.children];for(const c of cs)c.style.flexShrink='0';let n=0;for(const c of cs)n+=c.getBoundingClientRect().height;for(const c of cs)c.style.flexShrink='';o.push(['quant-groove',Math.round(P.getBoundingClientRect().height),Math.round(n+6*(cs.length-1)),B.clientHeight,getComputedStyle(B).overflowY])}PQZ.o.src='grid';feelDraw();return JSON.stringify(o)})()"))
  print(hs)
  ck('every tab the same height',len(set(x[1] for x in hs))==1)
  ck('no tab needs scrolling (content fits, no scroller)',all(x[2]<=x[3]+1 and x[4]=='hidden' for x in hs))
  # drag by the header gap / padding
  r0=json.loads(ev("JSON.stringify($('#feelP').getBoundingClientRect())"))
  pg.mouse.move(r0['left']+5,r0['top']+5);pg.mouse.down();pg.mouse.move(r0['left']-300,r0['top']-150,steps=5);pg.mouse.up();pg.wait_for_timeout(100)
  r1=json.loads(ev("JSON.stringify($('#feelP').getBoundingClientRect())"))
  ck('drag moves the window %s -> %s'%((r0['left'],r0['top']),(r1['left'],r1['top'])),abs(r1['left']-(r0['left']-305))<3 and abs(r1['top']-(r0['top']-155))<3)
  pg.mouse.move(r1['left']+5,r1['top']+5);pg.mouse.down();pg.mouse.move(r1['left']+3000,r1['top']+3000,steps=3);pg.mouse.up()
  r2=json.loads(ev("JSON.stringify($('#feelP').getBoundingClientRect())"))
  ck('it stays on screen',r2['right']<=1500-3 and r2['bottom']<=900-3)
  # live slider drag: one undo step, notes move, they stay after close
  u0=ev("UNDO.length");s0=ev("__a.notes.map(n=>+(n.s*1000+n.l).toFixed(3))")
  ev("(()=>{const i=$('#feelP input[data-pq=str]');i.value=50;return 1})()")
  sl=json.loads(ev("JSON.stringify($('#feelP input[data-pq=str]').getBoundingClientRect())"))
  pg.mouse.move(sl['left']+sl['width']*.5,sl['top']+sl['height']/2);pg.mouse.down()
  for f in (.6,.7,.8,.9,1.0): pg.mouse.move(sl['left']+sl['width']*f,sl['top']+sl['height']/2)
  mid=ev("[!!PQZ.pv,UNDO.length]");pg.mouse.up();pg.wait_for_timeout(50)
  s1=ev("__a.notes.map(n=>+(n.s*1000+n.l).toFixed(3))");u1=ev("UNDO.length")
  ck('dragging the slider quantizes live while dragging %s'%mid,mid[0] or s1!=s0)
  ck('one undo step for the whole drag (%d -> %d)'%(u0,u1),u1==u0+1)
  ck('all notes quantized when none selected %s'%s1,s1==[i*1000+.5 for i in range(8)])
  ck('committed (no preview left)',ev("PQZ.pv===null"))
  ck('quantizing all notes sets the live dial and lights it',ev("__a.lq===100&&$('#prQl').classList.contains('on')&&$('#prQz').classList.contains('qlvOn')"))
  ev("feelOpen()");pg.wait_for_timeout(100)
  ck('closing keeps the quantize',ev("!$('#feelP')")and ev("__a.notes.map(n=>+(n.s*1000+n.l).toFixed(3))")==s1)
  # selection only
  ev("pqzPlayed();__a.notes.forEach((n,i)=>n.sel=i===2||i===3);delete __a.lq;pqlSync();pqzOpen()");pg.wait_for_timeout(200);sOpen=ev("__a.notes.map(n=>+(n.s*1000+n.l).toFixed(3))")
  ck('reopened below the bar again',ev("$('#feelP').dataset.qlvAt")=='below')
  ev("$('#feelP [data-qzt=en]').click()");pg.wait_for_timeout(50)
  s2=ev("__a.notes.map(n=>+(n.s*1000+n.l).toFixed(3))")
  ck('a click (End) applies at once, only on the selected notes %s'%s2,s2[2:4]==[2000.5,3000.5] and s2[5]==sOpen[5] and sOpen[2]!=2000.5)
  ck('selection: the live dial stays as it was',ev("!__a.lq"))
  # a new selection by a click on a note follows the settings live (the window was used)
  nb=json.loads(ev("(()=>{const n=__a.notes[5],r=prc.getBoundingClientRect();return JSON.stringify({x:r.left+(KEYW+(n.s+.1-PR.x)*PR.ppb)*ZOOM,y:r.top+(py(n.p)+PR.rh/2)*ZOOM})})()"))
  ev("pqzRestore()");pg.mouse.click(nb['x'],nb['y']);pg.wait_for_timeout(150)
  ck('clicking another note quantizes it live %s'%ev("[__a.notes[5].s,__a.notes[5].sel]"),ev("__a.notes[5].sel&&Math.abs(__a.notes[5].s-5)<1e-6"))
  ev("$('#feelP [data-pq=cancel]').click()");pg.wait_for_timeout(50)
  ck("Revert puts the notes back to how they were on open",ev("__a.notes.map(n=>+(n.s*1000+n.l).toFixed(3))")==sOpen and s2!=sOpen)
  ev("__a.notes.forEach(n=>n.sel=false);feelOpen()")
  # the live dial: above 0 = on, lit, quantizes; Strength follows
  ev("pqzOpen()");pg.wait_for_timeout(100)
  q=json.loads(ev("JSON.stringify(document.querySelector('#prQl input').getBoundingClientRect())"))
  pg.mouse.click(q['left']+q['width']*.45,q['top']+q['height']/2);pg.wait_for_timeout(100)
  lq=ev("__a.lq||0")
  ck('dial above 0 turns live on: value %s, lit, notes moved'%lq,lq>0 and ev("$('#prQl').classList.contains('on')&&$('#prQz').classList.contains('qlvOn')") and ev("__a.notes.some(n=>n.qo)"))
  ck('dial moves the window Strength',ev("PQZ.o.str")==lq and ev("+$('#feelP input[data-pq=str]').value")==lq)
  ck('the dial and Quantize key are lamps of the bar room',ev("(()=>{const r=LSP_HOOKS.roomOf('#pr.ptb>.prbar');return !!r&&r.lit.includes('#prQl.on')})()"))
  ev("pqlSet(prClip(),0)")
  ck('0% = off, played timing back',ev("!__a.lq&&!$('#prQl').classList.contains('on')&&!$('#prQz').classList.contains('qlvOn')&&__a.notes.every(n=>!n.qo)"))
  # groove pool / humanize keep on close
  ev("FEEL.tab='human';feelDraw()");v0=ev("__a.notes.map(n=>n.s+n.v)")
  hs=ev("(()=>{const i=$('#feelP input[data-fs=ht]');i.value=30;i.dispatchEvent(new Event('input',{bubbles:true}));return 1})()")
  v1=ev("__a.notes.map(n=>n.s+n.v)")
  ev("feelOpen()")
  ck('Humanize moves notes live and closing keeps it',v1!=v0 and ev("__a.notes.map(n=>n.s+n.v)")==v1 and ev("FEEL.orig===null"))
  if shot:
    ev("FEEL.tab='quant';pqzOpen()");pg.wait_for_timeout(300);pg.screenshot(path=shot);ev("feelOpen()")
  # window piano roll
  ev("document.getElementById('picWin').click()");pg.wait_for_timeout(600)
  ev("FEEL.tab='quant';pqzOpen()");pg.wait_for_timeout(200)
  w=json.loads(ev("(()=>{const P=$('#feelP'),r=P.getBoundingClientRect();return JSON.stringify({pr:$('#pr').className,at:P.dataset.qlvAt,in:r.top>=0&&r.bottom<=innerHeight&&r.left>=0&&r.right<=innerWidth})})()"))
  ck('window piano roll: opens on screen %s'%w,w['in'] and w['at'] in ('below','over'))
  if shot: pg.screenshot(path=shot.replace('.png','-win.png'))
  ev("closePR()");pg.wait_for_timeout(200)
  ck('closing the piano roll closes the window',ev("!$('#feelP')"))
  ck('no page errors %s'%errs,not errs)
  b.close()
srv.kill()
print('FAILS',fails) if fails else print('all ok')
sys.exit(1 if fails else 0)
