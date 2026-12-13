# for: task CDM
"""Audio clip edit commands (strip silence, split at hits, crop, consolidate, bounce in place). Usage: python3 taskCDM.py <repo>  (needs playwright + /usr/bin/google-chrome)"""
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
repo=sys.argv[1] if len(sys.argv)>1 else '.';site='/tmp/cdm/site';os.makedirs(site,exist_ok=True)
s=open(os.path.join(repo,'index.html'),encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8798'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8798','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
JS=r"""(async()=>{const R={},fail=[],sl=ms=>new Promise(r=>setTimeout(r,ms)),ok=(c,m)=>{if(!c)fail.push(m)};
 ensureCtx();S.bpm=120;const sr=44100,buf=ctx.createBuffer(2,sr*8,sr);
 for(const at of [1,3,5,7]){for(let ch=0;ch<2;ch++){const d=buf.getChannelData(ch);for(let i=0;i<sr*.3;i++)d[at*sr+i]=Math.sin(i*.11)*.8*Math.exp(-i/(sr*.15))}}
 const mk=()=>{const id=addBuf(buf),t=mkTrack('audio',null,'A','#7ad');t.clips=[mkClip({start:0,len:16,name:'x',buf:id,dur:8,gain:0,fi:0,fo:0})];S.tracks.push(t);return t};
 let t=mk(),c=t.clips[0];
 /* menu */
 clipMenu(100,100,t,c);const em=MENU.find(i=>i&&i.label==='Edit audio');ok(em&&em.kids.length>=4,'Edit audio submenu');R.menu=MENU.map(i=>i&&(i.label||i.head)||'-').join('|').slice(0,200);
 ok(MENU.some(i=>i&&i.label==='Consolidate'&&i.dis)&&MENU.some(i=>i&&i.label==='Bounce in place'&&!i.dis),'consolidate greyed, bounce on');
 UI.cdmX=false;clipMenu(100,100,t,c);ok(!MENU.some(i=>i&&i.label==='Edit audio'),'off switch');UI.cdmX=true;closeMenu();
 /* strip silence through the popup */
 cdmStripOpen(t,c);await sl(100);const w=document.getElementById('cdmWin');ok(w&&!w.hidden,'popup');R.info=w.querySelector('.cdmi').textContent;ok(/4 parts kept/.test(R.info),'info '+R.info);
 w.querySelector('[data-cd=ok]').click();await sl(100);R.strip=t.clips.map(k=>[+k.start.toFixed(2),+k.len.toFixed(2)]);ok(t.clips.length===4,'4 pieces '+JSON.stringify(R.strip));
 ok(t.clips.every(k=>k.len>.55&&k.len<.85),'piece lengths');ok(Math.min(...t.clips.map(k=>k.start))>1.9&&Math.min(...t.clips.map(k=>k.start))<2.05,'first piece near 1 s (2 beats)');
 undo();t=S.tracks.find(q=>q.name==='A');ok(t.clips.length===1&&t.clips[0].len===16,'undo strip');c=t.clips[0];
 /* split at hits */
 for(let i=0;i<40&&!Array.isArray(WRPON.get(c.buf));i++){wrpOns(c);await sl(250)}R.hits=WRPON.get(c.buf);ok(Array.isArray(R.hits),'hits found');
 cdmHits(t,c);R.split=t.clips.length;ok(t.clips.length>=4&&t.clips.length<=6,'split count '+t.clips.length);undo();t=S.tracks.find(q=>q.name==='A');c=t.clips[0];
 /* crop to clip */
 c.off=4;c.len=8;cdmCrop(t,c,false);const nb=BUFS.get(c.buf).buf;R.crop=[nb.duration,c.off,c.dur];ok(Math.abs(nb.duration-4)<.01&&c.off===0&&Math.abs(c.dur-4)<.01,'crop '+R.crop);
 undo();t=S.tracks.find(q=>q.name==='A');c=t.clips[0];c.off=0;c.len=16;
 /* crop to selection */
 SELR={b0:4,b1:10,r0:0,r1:0};cdmCrop(t,c,true);R.cropsel=t.clips.map(k=>[k.start,k.len,+BUFS.get(k.buf).buf.duration.toFixed(2)]);ok(t.clips.length===1&&t.clips[0].start===4&&Math.abs(t.clips[0].len-6)<.01&&Math.abs(BUFS.get(t.clips[0].buf).buf.duration-3)<.01,'crop sel '+JSON.stringify(R.cropsel));SELR=null;
 undo();t=S.tracks.find(q=>q.name==='A');c=t.clips[0];c.off=0;c.len=16;
 /* crop with warp markers */
 c.warp={on:true,pts:[{s:0,b:0},{s:4,b:6},{s:8,b:16}]};c.off=3;c.len=8;cdmCropOne(c);R.warp=JSON.stringify(c.warp.pts);const P=c.warp.pts;ok(P[0].s===0&&P[0].b===0&&Math.abs(P[P.length-1].b-8)<1e-9&&Math.abs(P[P.length-1].s-BUFS.get(c.buf).buf.duration)<1e-6&&P.length===3,'warp crop '+R.warp);
 undo();t=S.tracks.find(q=>q.name==='A');c=t.clips[0];
 /* consolidate two clips */
 const c2=mkClip({start:4,len:4,off:0,name:'y',buf:c.buf,dur:8,gain:0,fi:0,fo:0});c.len=4;t.clips.push(c2);SELCS=new Set([c.id,c2.id]);selC=c.id;
 await cdmConsolidate(t,c);R.cons=t.clips.map(k=>[k.start,k.len,+BUFS.get(k.buf).buf.duration.toFixed(2),k.name]);ok(t.clips.length===1&&Math.abs(t.clips[0].len-8)<.01&&Math.abs(BUFS.get(t.clips[0].buf).buf.duration-4)<.1,'consolidate '+JSON.stringify(R.cons));
 const pk=(()=>{const d=BUFS.get(t.clips[0].buf).buf.getChannelData(0);let m=0;for(let i=0;i<d.length;i++)m=Math.max(m,Math.abs(d[i]));return m})();ok(pk>.3,'consolidated audio not silent '+pk);
 /* bounce in place */
 SELCS.clear();const n0=S.tracks.length;await cdmBounce(t,t.clips[0]);R.bounce=[n0,S.tracks.length,t.clips[0].mute];ok(S.tracks.length===n0+1&&t.clips[0].mute===true,'bounce '+R.bounce);
 const nt=S.tracks[S.tracks.indexOf(t)+1];ok(nt&&nt.kind==='audio'&&nt.clips.length===1&&nt.clips[0].start===0,'new track clip');
 return JSON.stringify({R,fail})})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1800,'height':1100}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8798/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",JS));print(r['R']);print('FAIL' if r['fail'] or errs else 'PASS',r['fail'],errs[:3])
  b.close()
srv.kill();sys.exit(1 if r['fail'] or errs else 0)
