/* ===== task FUP (Ilja, 15 Dec 2026, 04:06 Brussels: "every time you update, everything is updated, not just a part of the program").
   In the native app an update is always the whole app (app shell, 421Thalamus, page), never the page alone. Why the Updates window said
   "You are up to date" at 1.479 while a full build (native app 441, page 1.516) existed: it only compared the page with the release branch, and
   the full build was never mentioned in that sentence. Now: (1) when a full build is on offer the Updates window never says "up to date" and
   has no "Page update only" button; (2) a page update that arrives (release branch) is not offered alone: the app asks for the full build
   and shows it as soon as one with the same or a newer page exists (the release gate now starts that build itself, .github/workflows/release-gate.yml);
   while the build is being made the Updates window says so; (3) task FUA (Ilja, 16 Dec 2026, 22:07: "always download the full app ... so you never have an app shell that is too old"): a page
   update is never installed alone in the native app any more (it used to be after 12 h without a full build); the app keeps asking, hourly after 12 h. Off switch: UI.fupX=true. One recheck timer (network only, every 10 min, at most 72 times, only after a page update arrived). ===== */
const FUP={want:'',tm:0,n:0};
function fupOn(){return typeof asuOn==='function'&&asuOn()&&!(typeof UI!=='undefined'&&UI.fupX)}
function fupFull(){const r=typeof NBU!=='undefined'&&NBU.r;return r&&r.nativeTest&&r.decision&&r.decision.kind==='full'&&r.canInstall&&r.offered?r:null}
function fupFinish(orig,t,a){clearTimeout(FUP.tm);FUP.tm=0;FUP.n=0;try{orig.apply(t,a)}catch(e){}}
{const H=window.audiolabHost,_u=H&&H.updateReady;if(_u)H.updateReady=function(v,notes){if(!fupOn())return _u.apply(this,arguments);const t=this,a=arguments,want=updV(String(v));
  UPD.ready={v:String(v),notes:notes||''};FUP.want=want;
  const look=async()=>{FUP.tm=0;let r=null;try{r=await asuCheck(true)}catch(e){}
    const b=r&&r.offered;if(b&&r.canInstall&&r.decision&&r.decision.kind==='full'&&updCmp(updV(String(b.page||b.version||'0')),want)>=0)return;   /* the full window is open */
    ++FUP.n;FUP.tm=setTimeout(look,FUP.n>72?36e5:6e5)};   /* task FUA (Ilja, 16 Dec 22:07): never a page-only update in the native app; keeps asking (hourly after 12 h) until the full build is there */
  clearTimeout(FUP.tm);FUP.n=0;look();return true}}
/* the Updates window: full build on offer = no "up to date", no page-only button; a page update without its full build says so */
try{const _upF=updPaint;updPaint=function(){const ret=_upF.apply(this,arguments);try{const dl=document.getElementById('updDlg');
  if(!dl||!window.audiolabDesktop||!fupOn()||UPD.busy||(typeof UPDV2!=='undefined'&&UPDV2.rev)||typeof NBU==='undefined'||!NBU.r||!NBU.r.nativeTest)return ret;
  const full=fupFull(),st=(UPD.r||{}).status||'',sp=dl.querySelector('.upds>span:last-child'),bx=dl.querySelector('.upds');
  const gos=dl.querySelectorAll('.cdb [data-up="go"]');
  if(full){gos.forEach(x=>x.remove());if(sp&&!UPD.msg&&(st==='current'||st==='available'||st==='ready')){bx.className='upds new';sp.textContent='A new full update is ready: version '+updV(String(full.offered.page||full.offered.version))+'. It replaces the whole app, the app shell, 421Thalamus and the page together, and your projects stay.'}}
  else if(st==='available'||st==='ready'){gos.forEach(x=>x.remove());if(sp&&!UPD.msg){bx.className='upds info';sp.textContent='Version '+updV(String((UPD.r||{}).latest||''))+' is out. Fortuan installs updates as the whole app, so it waits for the full app of that version, which is being built now (about 20 minutes). Check again in a moment.'}
    const cb=dl.querySelector('.cdb');if(cb&&!cb.querySelector('[data-up="again"]'))cb.insertAdjacentHTML('beforeend','<button data-up="again" class="pri">Check again</button>')}}catch(e){}return ret}}catch(e){}
window.FUP_HOOKS={on:fupOn,full:fupFull,state:()=>({want:FUP.want,n:FUP.n,timer:!!FUP.tm})};   /* tests (tools/feature-lab/fup/fup_test.py) */
/* ===== end of task FUP ===== */
