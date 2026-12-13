# for: task SMH
"""Submenus open on hover (flyout, safe triangle, keys) + clip menu Warp / Warp off. Usage: python3 taskSMH.py <repo>  (needs playwright + /usr/bin/google-chrome)"""
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
repo=sys.argv[1] if len(sys.argv)>1 else '.';site='/tmp/smh/site';os.makedirs(site,exist_ok=True)
s=open(os.path.join(repo,'index.html'),encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8797'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8797','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[];fail=[];R={}
def ok(c,m):
  if not c: fail.append(m)
SETUP=r"""(()=>{ensureCtx();const sr=44100,buf=ctx.createBuffer(2,sr*8,sr);const id=addBuf(buf),t=mkTrack('audio',null,'A','#7ad');
 t.clips=[mkClip({start:0,len:16,name:'x',buf:id,dur:8,gain:0,fi:0,fo:0})];S.tracks.push(t);window.__t=t;window.__c=t.clips[0];return 1})()"""
OPEN=r"""(()=>{MENU=[];clipMenu(300,200,__t,__c);return MENU.map(i=>i&&(i.label||i.head)||'-').join('|')})()"""
def rowbox(pg,label,sel='#ctxm'):
  return pg.evaluate("""([l,sel])=>{const b=[...document.querySelectorAll(sel+' button[data-i]')].find(b=>{const m=b.querySelector('.mlab');return m&&m.firstChild&&m.firstChild.textContent.trim()===l});if(!b)return null;const r=b.getBoundingClientRect();return[r.left,r.top,r.width,r.height]}""",[label,sel])
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8797/index.html');pg.wait_for_timeout(6000)
  pg.evaluate("c=>__E(c)",SETUP)
  R['menu']=pg.evaluate("c=>__E(c)",OPEN)[:240];ok('|Warp|' in '|'+R['menu']+'|','Warp row when off: '+R['menu'])
  # hover the submenu row: flyout opens without a click
  wb=rowbox(pg,'Warp markers and quantize');ok(wb,'warp submenu row')
  pg.mouse.move(wb[0]+20,wb[1]+wb[3]/2);pg.wait_for_timeout(60);pg.mouse.move(wb[0]+40,wb[1]+wb[3]/2);pg.wait_for_timeout(350)
  fl=pg.evaluate("()=>{const f=document.querySelector('#ctxm .ovfly');if(!f)return null;const r=f.getBoundingClientRect();return[r.left,r.top,r.width,r.height,f.querySelectorAll('button').length]}")
  R['fly']=fl;ok(fl and fl[4]>3,'flyout opened on hover');ok(fl and fl[0]>=wb[0]+wb[2]-10,'flyout to the right')
  # safe triangle: move diagonally across the next row towards the flyout's lower part; it stays open
  if fl:
    sx,sy=wb[0]+wb[2]-30,wb[1]+wb[3]/2
    for k in range(1,9):
      pg.mouse.move(sx+(fl[0]+15-sx)*k/8,sy+(fl[1]+fl[3]*.6-sy)*k/8);pg.wait_for_timeout(25)
    pg.wait_for_timeout(400);ok(pg.evaluate("()=>!!document.querySelector('#ctxm .ovfly')"),'stays open through the safe triangle')
    # click a row inside the flyout: acts and closes
    pg.evaluate("()=>{window.__hit=0;const f=document.querySelector('#ctxm .ovfly');const it=f._items.find(x=>x&&x.label==='Reset warp markers');if(it){it.dis=false;it.act=()=>{window.__hit=1}}}")
    pg.evaluate("()=>{const f=document.querySelector('#ctxm .ovfly');const b=[...f.querySelectorAll('button[data-i]')].find(b=>/Reset warp/.test(b.textContent));b.disabled=false}")
    rb=rowbox(pg,'Reset warp markers','#ctxm .ovfly');pg.mouse.move(rb[0]+20,rb[1]+rb[3]/2);pg.mouse.click(rb[0]+20,rb[1]+rb[3]/2);pg.wait_for_timeout(100)
    ok(pg.evaluate("()=>__hit===1&&document.getElementById('ctxm').hidden"),'flyout row acts and closes the menu')
  # moving to a plain row closes the flyout
  pg.evaluate("c=>__E(c)",OPEN);wb=rowbox(pg,'Warp markers and quantize');pg.mouse.move(wb[0]+30,wb[1]+wb[3]/2);pg.wait_for_timeout(60);pg.mouse.move(wb[0]+32,wb[1]+wb[3]/2);pg.wait_for_timeout(300)
  ok(pg.evaluate("()=>!!document.querySelector('#ctxm .ovfly')"),'reopened');eb=rowbox(pg,'Split into stems…') or rowbox(pg,'Duplicate as linked copy')
  pg.mouse.move(wb[0]+30,eb[1]+eb[3]/2,steps=3);pg.wait_for_timeout(400);ok(pg.evaluate("()=>!document.querySelector('#ctxm .ovfly')"),'plain row closes flyout')
  # Edit audio opens on hover too
  ea=rowbox(pg,'Edit audio');ok(ea,'edit audio row')
  if ea:
    pg.mouse.move(ea[0]+30,ea[1]+ea[3]/2,steps=2);pg.wait_for_timeout(350);R['ea']=pg.evaluate("()=>{const f=document.querySelector('#ctxm .ovfly');return f?f.textContent.slice(0,60):null}");ok(R['ea'] and 'Strip silence' in R['ea'],'edit audio flyout')
  # keys: Esc closes flyout first, then ArrowRight on the row opens it and focuses inside, ArrowLeft goes back
  pg.keyboard.press('Escape');pg.wait_for_timeout(50);ok(pg.evaluate("()=>!document.querySelector('#ctxm .ovfly')&&!document.getElementById('ctxm').hidden"),'Esc closes flyout only')
  pg.evaluate("()=>{const b=[...document.querySelectorAll('#ctxm button[data-i]')].find(b=>/^Edit audio/.test(b.textContent.trim()));b.focus()}")
  pg.keyboard.press('ArrowRight');pg.wait_for_timeout(50);ok(pg.evaluate("()=>!!document.activeElement.closest('.ovfly')"),'→ focuses flyout')
  pg.keyboard.press('ArrowDown');ok(pg.evaluate("()=>!!document.activeElement.closest('.ovfly')"),'↓ stays in flyout')
  pg.keyboard.press('ArrowLeft');pg.wait_for_timeout(50);ok(pg.evaluate("()=>!document.querySelector('#ctxm .ovfly')&&/^Edit audio/.test(document.activeElement.textContent.trim())"),'← back to row')
  pg.keyboard.press('Escape');pg.wait_for_timeout(50)
  # Warp: on -> enters warp view; menu then shows tinted Warp off; Warp off turns it off and leaves the view
  pg.evaluate("()=>{const it=MENU.find(i=>i&&i.label==='Warp');(it||{act(){}}).act()}") if False else None
  pg.evaluate("c=>__E(c)",OPEN);wr=rowbox(pg,'Warp');pg.mouse.click(wr[0]+20,wr[1]+wr[3]/2);pg.wait_for_timeout(300)
  R['on']=pg.evaluate("()=>[!!(__c.warp&&__c.warp.on),__E('WZ.on'),__E('WZ.c')===__c]");ok(R['on'][0] and R['on'][1],'Warp turns on + warp view '+str(R['on']))
  pg.evaluate("c=>__E(c)",OPEN);R['tint']=pg.evaluate("()=>{const b=[...document.querySelectorAll('#ctxm button[data-i]')].find(b=>/^Warp off/.test(b.textContent.trim()));return b?[b.className,getComputedStyle(b).backgroundColor]:null}")
  ok(R['tint'] and 'ovtint' in R['tint'][0],'Warp off tinted '+str(R['tint']))
  pg.mouse.move(1400,900);pg.wait_for_timeout(150);pg.screenshot(path='/tmp/smh/warp-off.png',clip={'x':290,'y':190,'width':320,'height':200})
  wr=rowbox(pg,'Warp off');pg.mouse.click(wr[0]+20,wr[1]+wr[3]/2);pg.wait_for_timeout(300)
  R['off']=pg.evaluate("()=>[!!(__c.warp&&__c.warp.on),__E('WZ.on')]");ok(not R['off'][0] and not R['off'][1],'Warp off '+str(R['off']))
  pg.evaluate("c=>__E(c)",OPEN);wb=rowbox(pg,'Warp markers and quantize');pg.mouse.move(wb[0]+30,wb[1]+wb[3]/2,steps=2);pg.wait_for_timeout(350);pg.screenshot(path='/tmp/smh/flyout.png')
  # off switch: drill-in as before
  pg.evaluate("c=>__E(c)","UI.smhX=false");pg.evaluate("c=>__E(c)",OPEN);wb=rowbox(pg,'Edit audio');pg.mouse.click(wb[0]+30,wb[1]+wb[3]/2);pg.wait_for_timeout(100)
  ok(pg.evaluate("()=>!document.querySelector('#ctxm .ovfly')&&!!document.querySelector('#ctxm .ovback')"),'off switch drill-in');pg.evaluate("c=>__E(c)","UI.smhX=true;closeMenu()")
  b.close()
srv.kill();print(R);print('FAIL' if fail or errs else 'PASS',fail,errs[:3]);sys.exit(1 if fail or errs else 0)
