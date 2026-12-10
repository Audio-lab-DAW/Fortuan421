# for: task AAP  (serve a patched copy in /tmp/aapt/site with window.__E=(c)=>eval(c) added)
import subprocess,time,json
from playwright.sync_api import sync_playwright
subprocess.run('pkill -f "http.server 8799"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/aapt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required','--no-sandbox'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.on('console',lambda m:m.type=='error' and errs.append(m.text[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  print(ev(pg,"(()=>{S.tracks.push(mkTrack('inst','venom'));S.tracks.push(mkTrack('inst',Object.keys(PRESETS)[0]));renderHeaders();layoutRows();return S.tracks.map(t=>t.name+':'+(t.inst&&t.inst.preset)).join(', ')})()"))
  print(ev(pg,"""(()=>{const t=S.tracks[S.tracks.length-1];t.fx=t.fx||[];const t0=S.tracks.find(x=>x.inst&&x.inst.preset==='venom');window.__t=t0;
    const id='t:'+t0.id+':pan';S.pauto=S.pauto||{};S.pauto[id]=[{b:0,v:.2},{b:4,v:.8}];t0.lanes=['vol'];selectTrack(t0.id);layoutRows();renderHeaders();V.y=Math.max(0,TRY[S.tracks.indexOf(t0)]-20);dirty=true;
    AAPT.set('i:'+t0.id+':'+Object.keys(VNP)[3],performance.now()-30000);return document.querySelectorAll('.lhd .aapP').length})()"""))
  pg.wait_for_timeout(400)
  pg.locator('.lhd .aapP').first.click();pg.wait_for_timeout(300)
  print(ev(pg,"ctxm.hidden+' '+ctxm.className+' rows:'+ctxm.querySelectorAll('.aapR').length+' | '+[...ctxm.querySelectorAll('.aapH')].map(x=>x.textContent).join(',')+' | sug: '+[...ctxm.querySelectorAll('.aapR')].slice(0,6).map(x=>x.textContent).join(' / ')"))
  pg.screenshot(path='/tmp/aapt/plus.png')
  print('focus',ev(pg,"document.activeElement&&document.activeElement.className"))
  pg.keyboard.type('cut');pg.wait_for_timeout(200)
  print('search',ev(pg,"[...ctxm.querySelectorAll('.aapR')].slice(0,5).map(x=>x.textContent).join(' / ')+' play:'+play.on"))
  pg.keyboard.press(' ');pg.keyboard.press('Backspace');pg.wait_for_timeout(100);print('space ok, play:',ev(pg,'play.on'))
  pg.keyboard.press('ArrowDown');pg.keyboard.press('Enter');pg.wait_for_timeout(300)
  print('after',ev(pg,"ctxm.hidden+' lanes:'+JSON.stringify(__t.lanes)+' hist:'+JSON.stringify(UI.aapHist)"))
  pg.screenshot(path='/tmp/aapt/after.png')
  # right-click menu
  pg.locator('.hdr[data-id="%s"] .lnb'%ev(pg,'__t.id')).first.click(button='right');pg.wait_for_timeout(300)
  print('rc',ev(pg,"ctxm.hidden+' | '+[...ctxm.querySelectorAll('.mh,button')].map(x=>x.textContent.trim().slice(0,40)).join(' | ')"))
  pg.screenshot(path='/tmp/aapt/rc.png')
  pg.locator('#ctxm button[data-i="1"]').click();pg.wait_for_timeout(400)
  print('add from rc',ev(pg,"ctxm.hidden+' '+ctxm.className"));pg.screenshot(path='/tmp/aapt/rc_add.png')
  pg.keyboard.press('Escape');pg.wait_for_timeout(100);print('esc',ev(pg,'ctxm.hidden'))
  # other track (non venom) not current: c: params should appear
  print(ev(pg,"(()=>{const t=S.tracks[S.tracks.length-1];t.lanes=['vol'];selectTrack(S.tracks[0].id);renderHeaders();layoutRows();V.y=Math.max(0,TRY[S.tracks.indexOf(t)]-20);dirty=true;return t.id})()"))
  pg.wait_for_timeout(300)
  tid=ev(pg,"S.tracks[S.tracks.length-1].id")
  pg.locator('.lhd[data-id="%s"] .aapP'%tid).click();pg.wait_for_timeout(300)
  print('other',ev(pg,"ctxm.querySelectorAll('.aapR').length+' | '+[...ctxm.querySelectorAll('.aapH')].map(x=>x.textContent).join(',')+' cur:'+(curT().id===S.tracks[S.tracks.length-1].id)"))
  pg.locator('#ctxm .aapR').nth(2).click(modifiers=['Shift']);pg.wait_for_timeout(200)
  print('shift keeps open',ev(pg,"ctxm.hidden+' '+JSON.stringify(S.tracks[S.tracks.length-1].lanes)"))
  pg.screenshot(path='/tmp/aapt/other.png')
  print('errors',errs[:8])
  b.close()
srv.kill()
