#!/usr/bin/env python3
"""task RSV (Ilja, 14 Dec 2026): close Fortuan with unsaved work and nothing is asked or lost; open it again and every
tab comes back as it was, saved songs and never-saved ones alike. Run on a fresh index.html (and desktop/main.js); idempotent."""
import sys, pathlib
root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else '.')
ix = root / 'index.html'
s = ix.read_text()
ANCHOR = "window.UPD_HOOKS={state:()=>({st:UPDZ.st,msg:UPDZ.msg,v:UPDZ.v})};"
MARK = '/* ===== task RSV'
BLOCK = r'''
/* ===== task RSV (Ilja, 14 Dec 2026: "close the program and nothing is lost, without clicking anything; open it again and the whole
   project comes back, also when it was never saved"). Fortuan already kept the open tabs in localStorage ('audiolab-projects') and
   the recovery journal (task PF) for saved and never-saved songs. What changes:
   1. Quitting (or closing the window) no longer asks "Save before quitting?": every tab is stored, the journal takes a last version
      of each changed song (never-saved ones too, key p:<id>), then the app closes. The song FILE is only written by Save, as before.
   2. The tabs are also kept in IndexedDB ('fortuan-session', key 'last'), so a big session that does not fit localStorage's limit
      (its write failed silently before) still comes back; at start the newer of the two copies wins.
   3. When the last session ended with unsaved tabs, the start screen is skipped: the app opens straight into them, with one toast.
   Costs: no loop, no drawing; at most one IndexedDB write per 2.5 s while editing (the JSON saveProjects already makes).
   Switches: UI.rsvAsk=true brings the old quit question back; UI.rsvWs=false keeps the start screen. Hooks: window.RSV_HOOKS. */
const RSV={db:null,s:null,t:0,timer:0,lsOk:true,saved:0,err:null,back:0,recovered:0};
function rsvDB(){return RSV.db||(RSV.db=new Promise((res,rej)=>{const r=indexedDB.open('fortuan-session',1);r.onupgradeneeded=()=>{const d=r.result;if(!d.objectStoreNames.contains('tabs'))d.createObjectStore('tabs')};
  r.onsuccess=()=>res(r.result);r.onerror=()=>rej(r.error);r.onblocked=()=>rej(new Error('blocked'))}))}
function rsvPack(){PJ.list.forEach(p=>{if(p.id===PJ.cur)p.S=S});const t=Date.now(),sv=p=>({id:p.id,name:p.name,S:p.S,view:p.view,file:p.file,path:p.path,fileId:p.fileId,saveSeq:p.saveSeq,created:p.created,savedAt:p.savedAt,dirty:p.dirty,tOpen:p.tOpen||0,tAct:p.tAct||0});
  return{t,s:JSON.stringify({t,cur:PJ.cur,list:PJ.list.map(sv),win:(PJ.win||[]).map(sv)})}}
async function rsvWrite(){clearTimeout(RSV.timer);RSV.timer=0;const s=RSV.s,t=RSV.t;if(!s||t<=RSV.saved)return true;
  try{const db=await rsvDB(),tx=db.transaction('tabs','readwrite');tx.objectStore('tabs').put({t,s},'last');
    await new Promise((res,rej)=>{tx.oncomplete=res;tx.onerror=()=>rej(tx.error);tx.onabort=()=>rej(tx.error||new Error('aborted'))});RSV.saved=Math.max(RSV.saved,t);RSV.err=null;return true}
  catch(e){RSV.err=String(e&&e.message||e);return false}}
/* saveProjects as before (same localStorage copy, now with its time t), plus the throttled IndexedDB copy */
if(!CHILD){saveProjects=function(){try{if(!PJ||!Array.isArray(PJ.list))return;const P=rsvPack();RSV.s=P.s;RSV.t=P.t;
  try{localStorage.setItem('audiolab-projects',P.s);RSV.lsOk=true}catch(e){RSV.lsOk=false}
  if(!RSV.timer)RSV.timer=setTimeout(rsvWrite,RSV.lsOk?2500:200)}catch(e){}}}
function rsvNow(){try{saveProjects()}catch(e){}return rsvWrite()}
/* at start: the IndexedDB copy is newer than localStorage's (its write did not fit): bring those tabs back instead */
async function rsvBoot(){if(CHILD||!PJ)return;const lsT=RSV_T0;
  let r=null;try{const db=await rsvDB();r=await new Promise((res,rej)=>{const q=db.transaction('tabs').objectStore('tabs').get('last');q.onsuccess=()=>res(q.result);q.onerror=()=>rej(q.error)})}catch(e){return 0}
  if(!r||!r.s||!(r.t>lsT+1000))return 0;RSV.saved=r.t;let L;try{L=JSON.parse(r.s)}catch(e){return 0}
  const list=(L.list||[]).concat(Array.isArray(L.win)?L.win:[]).filter(q=>q&&q.id&&q.S&&Array.isArray(q.S.tracks)&&!q.frxHold);if(!list.length)return 0;
  try{stop()}catch(e){}const c=list.find(p=>p.id===L.cur)||list[0];PJ.list=list;PJ.win=[];PJ.cur='';switchProject(c.id);try{renderTabs()}catch(e){}
  RSV.recovered=list.length;try{saveProjects()}catch(e){}return list.length}
/* quitting: store everything, a last journal version of each changed song, then go (no question) */
try{const H=window.audiolabHost,_qr=H.quitCheck;H.quitCheck=async function(){if(UI.rsvAsk===true)return _qr.apply(this,arguments);
  const w=ms=>new Promise(r=>setTimeout(r,ms));try{saveUINow()}catch(e){}
  try{if(typeof autosaveTick==='function')await Promise.race([autosaveTick(true),w(2500)])}catch(e){}
  try{await Promise.race([rsvNow(),w(1500)])}catch(e){}
  return true}}catch(e){}
/* the page is closing some other way (browser tab, reload): store what is there */
if(!CHILD)addEventListener('pagehide',()=>{try{rsvNow()}catch(e){}});
/* start: unsaved tabs from last time open straight away, no start screen */
if(!CHILD){try{const n=PJ&&PJ.list?PJ.list.filter(p=>p.dirty&&!p.wsBlank&&p.S&&Array.isArray(p.S.tracks)).length:0;
  if(n&&UI.rsvWs!==false&&typeof WS==='object'&&WS.pend){WS.pend=false;RSV.back=n}}catch(e){}
  setTimeout(()=>{rsvBoot().then(k=>{const n=k||RSV.back;if(n)toast(n===1?'Your unsaved song is back, just as you left it.':'Your '+n+' unsaved songs are back, just as you left them.',{settings:'files'})}).catch(()=>{})},1200)}
window.RSV_HOOKS={state:()=>({t:RSV.t,saved:RSV.saved,lsOk:RSV.lsOk,err:RSV.err,back:RSV.back,recovered:RSV.recovered}),now:rsvNow,boot:rsvBoot};
/* ===== end task RSV ===== */'''
A0 = "function initProjects(){try{PJ=JSON.parse(localStorage.getItem('audiolab-projects'))}catch(e){PJ=null}"
B0 = ("/* task RSV: the time of the stored tabs, read before the start stores them again (rsvBoot compares it with the IndexedDB copy) */\n"
      "const RSV_T0=(()=>{try{const m=/^\\{\"t\":(\\d+)/.exec((localStorage.getItem('audiolab-projects')||'').slice(0,40));return m?+m[1]:0}catch(e){return 0}})();\n" + A0)
if MARK not in s:
    assert s.count(A0) == 1, 'anchor 0'
    s = s.replace(A0, B0, 1)
    assert s.count(ANCHOR) == 1, 'anchor'
    s = s.replace(ANCHOR, ANCHOR + BLOCK, 1)
    ix.write_text(s)
    print('index.html: block added')
else:
    print('index.html: already there')

mj = root / 'desktop' / 'main.js'
m = mj.read_text()
A1 = "}).then((ok) => { if (ok) goOnce(); else noOnce(); }).catch(() => goOnce());"
B1 = "}).then((ok) => { if (ok) { rsvFlush(); goOnce(); } else noOnce(); }).catch(() => { rsvFlush(); goOnce(); });"
A2 = "function hardExitSoon() {"
B2 = ("// task RSV: the tabs the page just stored (localStorage) reach the disk before the app ends\n"
      "function rsvFlush() { try { if (win && !win.isDestroyed()) win.webContents.session.flushStorageData(); } catch (e) { /* ignore */ } }\n"
      "function hardExitSoon() {")
A3 = "  quitOK = true; quitting = true; hardExitSoon();\n  Promise.race"
B3 = "  quitOK = true; quitting = true; rsvFlush(); hardExitSoon();\n  Promise.race"
if 'rsvFlush' not in m:
    for a, b in ((A1, B1), (A2, B2), (A3, B3)):
        assert m.count(a) == 1, a
        m = m.replace(a, b, 1)
    mj.write_text(m)
    print('main.js: flush added')
else:
    print('main.js: already there')
