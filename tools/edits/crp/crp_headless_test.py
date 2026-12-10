# for: task CRP
"""task CRP headless test: serve a copy of index.html with the __E eval hook in /tmp/crpt/site (see crp_edit.py), then run this.
Drags the right and left notches of a MIDI clip, checks one group of repeats, selection of all, moving together, shared
envelope edit, unlock from the menu, and that old clips without rg are untouched. Screenshots in /tmp/crpt."""
import subprocess,time,json
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8797','-d','/tmp/crpt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[];res={}
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required'])
  c0=b.new_context(service_workers='block',viewport={'width':1600,'height':1000});pg=c0.new_page()
  pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.on('console',lambda m:m.type=='error' and errs.append(m.text[:300]))
  pg.goto('http://localhost:8797/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{const t=mkTrack('inst','saw','Riff');S.tracks.unshift(t);const c=mkClip({start:4,len:4,name:'Riff',notes:[{s:0,p:60,l:.5,v:.8},{s:1,p:64,l:.5,v:.8},{s:2.5,p:67,l:1,v:.8}]});c.env={vol:[{b:0,v:.2},{b:4,v:.9}]};t.clips.push(c);
    const o=mkClip({start:12,len:4,name:'Old',notes:[{s:0,p:50,l:1,v:.8}]});t.clips.push(o);window.__t=t;window.__c=c;window.__o=JSON.stringify(o);V.x=0;V.y=0;V.ppb=40;layoutRows();renderHeaders();changed(true);return 1})()""")
  pg.wait_for_timeout(800)
  def geo(cid):return json.loads(ev(pg,"""(()=>{const t=window.__t,i=S.tracks.indexOf(t),c=t.clips.find(q=>q.id==='%s'),G=clipGeom(i,c),r=arr.getBoundingClientRect(),z=ZOOM;return JSON.stringify({x:r.left+G.x*z,y:r.top+G.y*z,w:G.w*z,h:G.h*z,z})})()"""%cid))
  cid=ev(pg,"window.__c.id");g=geo(cid)
  pg.mouse.move(g['x']+60,g['y']+g['h']/2);pg.wait_for_timeout(200)
  pg.screenshot(path='/tmp/crpt/0-hover.png',clip={'x':g['x']-60,'y':g['y']-20,'width':900,'height':g['h']+40})
  # right notch: drag 2.5 repeats to the right (to beat 18 -> 4 + 14 = 3.5 repeats)
  x0=g['x']+g['w']-3;y0=g['y']+3;pg.mouse.move(x0,y0);pg.mouse.down();
  for k in range(1,11):pg.mouse.move(x0+k*(6*40*g['z'])/10,y0);pg.wait_for_timeout(20)
  pg.mouse.up();pg.wait_for_timeout(300)
  res['right']=json.loads(ev(pg,"""JSON.stringify(window.__t.clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start).map(q=>[q.start,q.len,q.off,q.rg.slice(0,3),!!q.link,q.fi,q.fo]))"""))
  # left notch on the group's first clip: drag 2 beats to the left
  g=geo(cid);x0=g['x']+3;y0=g['y']+3;pg.mouse.move(x0,y0);pg.mouse.down()
  for k in range(1,11):pg.mouse.move(x0-k*(2*40*g['z'])/10,y0);pg.wait_for_timeout(20)
  pg.mouse.up();pg.wait_for_timeout(300)
  res['left']=json.loads(ev(pg,"""JSON.stringify(window.__t.clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start).map(q=>[q.start,q.len,q.off]))"""))
  res['sel_after_drag']=ev(pg,"SELCS.size")
  pg.mouse.move(10,10);ev(pg,"selC=null;SELCS.clear();dirty=true");pg.wait_for_timeout(300)
  pg.screenshot(path='/tmp/crpt/1-group.png',clip={'x':g['x']-140,'y':g['y']-20,'width':1000,'height':g['h']+40})
  # click a middle repeat: all selected
  ids=json.loads(ev(pg,"JSON.stringify(window.__t.clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start).map(q=>q.id))"))
  gm=geo(ids[2]);pg.mouse.click(gm['x']+gm['w']/2,gm['y']+gm['h']*.7);pg.wait_for_timeout(300)
  res['click_selects']=ev(pg,"SELCS.size")
  pg.screenshot(path='/tmp/crpt/2-selected.png',clip={'x':g['x']-140,'y':g['y']-20,'width':1000,'height':g['h']+40})
  # drag the middle repeat 4 beats right: all move
  st0=json.loads(ev(pg,"JSON.stringify(window.__t.clips.filter(q=>q.rg).map(q=>q.start).sort((a,b)=>a-b))"))
  pg.mouse.move(gm['x']+gm['w']/2,gm['y']+gm['h']*.7);pg.mouse.down()
  for k in range(1,11):pg.mouse.move(gm['x']+gm['w']/2+k*(1*40*g['z'])/10,gm['y']+gm['h']*.7);pg.wait_for_timeout(20)
  pg.mouse.up();pg.wait_for_timeout(300)
  st1=json.loads(ev(pg,"JSON.stringify(window.__t.clips.filter(q=>q.rg).map(q=>q.start).sort((a,b)=>a-b))"))
  res['moved_together']=[round(b2-a2,4) for a2,b2 in zip(st0,st1)]
  # envelope edit on one repeat goes to all (content time)
  ev(pg,"""(()=>{const ms=window.__t.clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start),m=ms.find(q=>Math.abs(q.len-4)<1e-6);m.env.vol=[{b:0,v:.5},{b:2,v:1},{b:4,v:.5}];changed(false);return 1})()""")
  pg.wait_for_timeout(600)
  res['env_shared']=json.loads(ev(pg,"""JSON.stringify(window.__t.clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start).map(q=>(q.env.vol||[]).map(o=>+(o.b+(+q.off||0)).toFixed(3)+':'+o.v).join(' ')))"""))
  # right-click a repeat -> Make this repeat a single clip
  ids=json.loads(ev(pg,"JSON.stringify(window.__t.clips.filter(q=>q.rg).sort((a,b)=>a.start-b.start).map(q=>q.id))"))
  gm=geo(ids[1]);pg.mouse.click(gm['x']+gm['w']/2,gm['y']+gm['h']*.7,button='right');pg.wait_for_timeout(400)
  pg.screenshot(path='/tmp/crpt/3-menu.png')
  labels=ev(pg,"JSON.stringify([...document.querySelectorAll('.menu *, #ovMenu *, [role=menu] *')].map(e=>e.textContent).filter(t=>/repeat/i.test(t)).slice(0,6))")
  res['menu_labels']=labels
  ok=ev(pg,"""(()=>{const el=[...document.querySelectorAll('*')].find(e=>e.children.length<4&&/^Make this repeat a single clip/.test(e.textContent||''));if(!el)return 'no item';(el.closest('button,[data-i],li,.mi')||el).click();return 'clicked'})()""")
  pg.wait_for_timeout(400);res['unlock']=ok
  res['after_unlock']=json.loads(ev(pg,"""JSON.stringify(window.__t.clips.slice().sort((a,b)=>a.start-b.start).map(q=>[q.name,q.start,q.len,q.rg?1:0,q.link?1:0]))"""))
  res['old_untouched']=ev(pg,"(()=>{const o=JSON.parse(window.__o);const n=window.__t.clips.find(q=>q.id===o.id);return JSON.stringify(n)===window.__o})()")
  # undo restores
  ev(pg,"selC=null;SELCS.clear();dirty=true");pg.mouse.move(10,10);pg.wait_for_timeout(300)
  pg.screenshot(path='/tmp/crpt/4-unlocked.png',clip={'x':g['x']-140,'y':g['y']-20,'width':1100,'height':g['h']+40})
  b.close()
srv.kill()
print(json.dumps(res,indent=1));print('errors',errs[:8])
