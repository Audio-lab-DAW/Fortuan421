# for: task TLA
import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  print(ev(pg,"""(async()=>{const t=mkTrack('inst','venom','A','#7ad');const cov=()=>({vol:[{by:'a',s:2,e:5,dots:[{b:3,v:.5}],ob:{s:0,e:8},ed:null}]});
   const a={id:'a',kind:'midi',start:0,len:8,notes:[],name:'a',env:{vol:[{b:0,v:.3},{b:2,v:.5},{b:5,v:.5},{b:8,v:.4}]},envCov:cov(),envBox:{vol:{s:0,e:8}}};
   const l={id:'l',kind:'midi',start:16,len:8,notes:[],name:'l',env:{vol:[{b:0,v:.9},{b:8,v:.1}]},envCov:{vol:[{by:'l',s:1,e:4,dots:[],ob:{s:0,e:8},ed:null}]},envBox:{vol:{s:3,e:6}}};
   t.clips=[a,l];t.lanes=['vol'];S.tracks.push(t);const r={};
   tlNormAll();a.envL.vol[0].s=1;a.envL.vol[0].e=6;tlDirty(a,'vol');tlNormAll();tlCopyExtra(a,l,'vol',0);tlNormAll();r.copy={layers:l.envL.vol.length,win:[l.envL.vol[0].s,l.envL.vol[0].e],sameId:l.envL.vol[0].id===a.envL.vol[0].id,box:l.envBox&&l.envBox.vol};
   tlCopyExtra({id:'x',env:{}},l,'vol',0);tlNormAll();r.cleared=[!l.envL,!l.envBox];
   splitClip(t,a,4);const c2=t.clips[t.clips.length-1];changed(false);r.split=[a.envL.vol.length,c2.envL.vol.length,JSON.stringify(a.envBox||null),JSON.stringify(c2.envBox||null)];
   dupClip(t,a);changed(false);const d=t.clips[t.clips.length-1];r.dup=d.envL.vol[0].id!==a.envL.vol[0].id;
   r.sel=[tlClipSel('#3a6edc').c,tlClipSel('#3ecf8e').c,tlClipSel('#ffc857').c,lkT().sel];
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print(errs[:3])
