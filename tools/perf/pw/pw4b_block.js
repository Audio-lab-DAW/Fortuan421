/* ---- v0.7xx (task PW 4b): automation that 421Brain plays costs the page nothing but the knobs moving. Before: every 33 ms
   paApply moved each automated value, then repainted EVERY control of the page (paintAll(document): 140 controls, about
   145 ms of main thread a second in Fractals, headless) and called changed(false): a web graph sync, the arrangement's
   helpers, a save timer and 421Brain's knob check, which sent the automated values again as 'params' that 421Brain
   overrides at its next quantum anyway (its own 'auto' list plays them). Now, while 421Brain is on and playing, for the
   lanes 421Brain plays itself (the ids nbAutoList sends, NBA.sent accepted with nothing missing): the value still moves
   (the knobs and the saved song show it as before), only the controls whose value changed are repainted, the web graph
   follows only for the path the web engine still plays (PW 1's selected path, the master) while it runs (sgSoon; the
   rest catches up when the selection changes, on Stop or with 421Brain off), and nothing is sent. A lane 421Brain
   does not play (macros, VST3, pads...) goes the old way (changed(false)). The 200 ms knob check of PW 4a no longer counts
   the automated parts of a value as a move (the rest of the value still does). Stop, 421Brain off or UI.pwAuto=false:
   one changed(false) catches up and everything is as before. pwStat() gives the counts. ---- */
const PWAU={src:null,gsKey:'',syncs:0,ids:new Set(),keys:new Map(),stale:false,gs:false,mask:false,paints:0,skipped:0,fast:0,slow:0,masked:0,flush:0};
function pwauOn(){if(UI.pwAuto===false||!play.on||!pwOn())return false;try{return!!NBA.sent&&!(NBA.miss&&NBA.miss.length)}catch(e){return false}}
/* which automation ids 421Brain plays, and which parts of nbVals' values they cover: rebuilt when the sent list changes */
function pwauMap(){if(PWAU.src===NBA.sent)return;const ids=new Set(),keys=new Map(),pa=S.pauto||{};
  const cover=(k,sub)=>{if(sub==null){keys.set(k,null);return}const c=keys.get(k);if(c===null)return;(c||keys.set(k,new Set()).get(k)).add(sub)};
  for(const id in pa){if(!pa[id]||!pa[id].length)continue;let L=[];const keep=S.pauto;try{S.pauto={[id]:pa[id]};L=nbAutoList()}catch(e){L=[]}finally{S.pauto=keep}
    const o=L[0];if(!o)continue;ids.add(id);
    if(o.k==='gain'||o.k==='vol'||o.k==='pan')cover(o.n+'|'+o.k,null);else if(o.k==='send')cover(o.n+'|send|'+o.from,null);
    else if(o.k==='fx')cover(o.n+'|fx|'+o.i,o.key);else if(o.k==='inst')cover(o.n+'|inst',o.key);else ids.delete(id)}
  PWAU.ids=ids;PWAU.keys=keys;PWAU.src=NBA.sent}
/* repaint only the controls whose value changed since this lane last painted them */
const PWAUP=new WeakMap();
function pwauPaint(){for(const el of document.querySelectorAll('[data-c]')){const C=CT.get(el.dataset.c);if(!C)continue;let v;try{v=C.get()}catch(e){continue}
  const o=PWAUP.get(el);if(o&&o.C===C&&o.v===v){PWAU.skipped++;continue}PWAUP.set(el,{C,v});PWAU.paints++;paintCtl(el)}}
function pwauFlush(){if(!PWAU.stale)return;PWAU.stale=false;PWAU.gs=false;PWAU.flush++;try{changed(false)}catch(e){}}
{const _pa=paApply;paApply=function(now,E){if(!pwauOn())return _pa.apply(this,arguments);pwauMap();
  const b=curDisp();let eng=false,web=false,sync=false,N=0;
  for(const e of E){const pts=S.pauto[e.id];if(!pts||!pts.length)continue;
    const s=PASESS.get(e.id);if(s&&now-s.t<350)continue;
    if(e.owner&&e.owner.read===false)continue;
    const n=envAt(pts,b,.5),cur=e.spec.n(e.get());if(Math.abs(cur-n)<.0005)continue;
    e.set(e.spec.v(n));PALAST.set(e.id,n);if(PWAU.ids.has(e.id)){eng=true;if(!sync&&!PWZ.on){if(N===0)N=pwNeed();sync=!e.owner||!N||N.has(String(e.owner.id))}}else web=true}
  if(web){PWAU.slow++;PWAU.stale=false;PWAU.gs=false;paintAll(document);changed(false);return}
  if(PWAU.gs&&!PWZ.on&&PWR.needKey!==PWAU.gsKey)sync=true;
  if(!eng&&!sync)return;if(sync){PWAU.gs=false;PWAU.syncs++;sgSoon()}if(!eng)return;
  PWAU.fast++;PWAU.stale=true;pwauPaint();dirty=true;if(!sync){PWAU.gs=true;PWAU.gsKey=PWR.needKey}}}
{const _pt=paTick;paTick=function(){const r=_pt.apply(this,arguments);if(PWAU.stale&&!pwauOn())pwauFlush();return r}}
/* PW 4a's unsignalled 200 ms check: the parts 421Brain automates are not a move (signalled checks send everything as before) */
{const _nk=nbKnobs;nbKnobs=function(){let m=false;try{m=pwauOn()&&PWAU.ids.size>0&&PWKN.gen===PWKN.seen&&performance.now()>=PWKN.hot&&!NBP.again&&UI.pwKnobs!==false}catch(e){}
  PWAU.mask=m;try{return _nk.apply(this,arguments)}finally{PWAU.mask=false}}}
{const _nv=nbVals;nbVals=function(){const P=_nv.apply(this,arguments);if(!PWAU.mask)return P;
  for(const[k,sub]of PWAU.keys){const was=NBP.vals[k];if(was===undefined||P[k]===undefined||was===P[k])continue;
    if(sub===null){P[k]=was;PWAU.masked++;continue}
    try{const a=JSON.parse(P[k]),z=JSON.parse(was);for(const x of sub){delete a[x];delete z[x]}if(JSON.stringify(a)===JSON.stringify(z)){P[k]=was;PWAU.masked++}}catch(e){}}
  return P}}
{const _ps=pwStat;pwStat=function(){const r=_ps.apply(this,arguments);try{r.autoFast=PWAU.fast;r.autoSlow=PWAU.slow;r.autoPaints=PWAU.paints;r.autoPaintSkips=PWAU.skipped;r.autoMasked=PWAU.masked;r.autoLanes=PWAU.ids.size;r.autoSyncs=PWAU.syncs}catch(e){}return r};PW_HOOKS.stat=pwStat}
PW_HOOKS.auto=()=>({on:pwauOn(),ids:[...PWAU.ids],stale:PWAU.stale});
/* ---- end task PW 4b ---- */
