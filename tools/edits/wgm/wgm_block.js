/* ===== task WGM (Ilja 16 Dec 2026, 01:12 Brussels): "select multiple audio files above each other ... right next to each other ... 1, 2, 3, or 4,
   maybe even 5 ... warp all 5 audio files at the same time ... for layered vocals ... it zooms them into the full screen, all 5 together".
   Builds on task WG (linked warp, c.wg). Picking 2 to 5 audio clips on tracks right next to each other that play at the same time (click +
   Shift-click, or a right-drag box) and pressing Warp opens ONE warp view for all of them: the whole stack is fitted to the width, the tracks of
   the stack share the height of the arrangement (same height each), the stack scrolls to the top and the warp bar sits under the last clip.
   Ilja 01:12: "be reasonable ... a few features should be turned off" when several clips are warped together:
   - work on the whole group: Mode (and Complex quality, Tones grain), A/B, A→B, Reset, Clear all, Quantize, Find Hit Markers (hits of the
     starred reference clip, else of all clips), Apply;
   - turned off on the linked clips while the view is open: the clip tools that cut or reshape one clip (Scissors, Glue, Fade, ...),
     with a short note saying why. Tooltips on every group control say what they do.
   No loop, timer, canvas or observer of its own: layout runs on open/switch/link changes, the mode copy inside changed(), the bar
   placement inside the warp bar's own placement. Off: UI.wgmX=false. Test: tools/ui-tests/taskWGM.py (port 8851). */
const WGM={max:5,tr:null,h:0,ho:0,pv:new Map(),ms:'',mc:null,hel:new Map(),tt:0,n:{lay:0,copy:0}};
function wgmOk(){return UI.wgmX!==false&&typeof wgOk==='function'&&wgOk()}
function wgmOver(a,b){return a.start<b.start+b.len-1e-6&&a.start+a.len>b.start+1e-6}
/* the clips that can be warped together with c: one audio clip per track, playing at the same time as c, on tracks right next to each other
   (a run around c's track), at most WGM.max. Returns {L, left} where left = picked clips that were left out. */
function wgmRun(c,L){const ci=wzTrackOf(c),by=new Map();let left=0;
  for(const q of L){const i=wzTrackOf(q);if(i<0||!wgAudio(q)){left++;continue}if(q!==c&&(i===ci||!wgmOver(q,c))){left++;continue}if(by.has(i)&&q!==c){left++;continue}by.set(i,q)}
  let a=ci,z=ci;while(z-a+1<WGM.max){const ca=by.has(a-1),cz=by.has(z+1);if(!ca&&!cz)break;if(ca&&(!cz||ci-a<=z-ci))a--;else z++}
  const out=[];for(let i=a;i<=z;i++)out.push(by.get(i));left+=by.size-out.length;return{L:out,left}}
function wgmNote(t){const now=performance.now();if(now-WGM.tt<3000)return;WGM.tt=now;toast(t)}
/* picking: only a run of stacked clips becomes a group */
{const _p=wgPicked;wgPicked=function(c){const L=_p.apply(this,arguments);if(!wgmOk()||L.length<2)return L;const R=wgmRun(c,L);
  if(R.left)wgmNote('Warp together takes up to '+WGM.max+' audio clips on tracks right next to each other that play at the same time. '+R.left+' picked clip'+(R.left>1?'s were':' was')+' left out.');
  return R.L.length>1?R.L:[]}}
/* ⌘/Ctrl-click: a clip can join only next to the stack, while it has fewer than WGM.max clips */
{const _t=wgToggle;wgToggle=function(q){const c=WZ.c;if(!wgmOk()||!c||!q||q===c||!wgAudio(q)||wgSame(q,c))return _t.apply(this,arguments);
  const M=c.wg?wgMembers(c):[c];if(M.length>=WGM.max){wgmNote('A linked warp holds up to '+WGM.max+' clips. Take one out first (⌘/Ctrl-click it).');return}
  const I=M.map(wzTrackOf).filter(i=>i>=0),qi=wzTrackOf(q);if(I.includes(qi)||qi<Math.min(...I)-1||qi>Math.max(...I)+1||!M.some(m=>wgmOver(m,q))){wgmNote('Only a clip on the track right above or below the linked clips, playing at the same time, can join them.');return}
  return _t.apply(this,arguments)}}
/* layout: fit the stack to the width, share the height, scroll it to the top */
function wgmLay(fit){const c=WZ.c,had=!!WGM.tr;WGM.tr=null;if(!wgmOk()||!WZ.on||!c||!wgOn()){if(had)wgmHdr();return 0}
  const M=wgMembers(c).filter(q=>wzTrackOf(q)>=0);if(M.length<2)return 0;const I=[...new Set(M.map(wzTrackOf))].sort((a,b)=>a-b);WGM.tr=new Set(I.map(i=>S.tracks[i]));
  /* Ilja 16 Dec 01:34: the open clip a little taller, the others 2/3 of it (2 clips) or 1/3 of it (3 to 5 clips) */
  const avail=(laneH>0?laneH:600)-WZBARH-14,n=I.length,k=n<=2?(UI.wgmK2||2/3):(UI.wgmK3||1/3);WGM.h=Math.max(UI.wgmMinH||72,Math.min(wfxTallH(V.th),Math.floor(avail/(1+(n-1)*k))));WGM.ho=Math.max(UI.wgmMinO||40,Math.floor(WGM.h*k));WGM.n.lay++;
  if(fit&&UI.wfxFit!==false&&arrW>100){let a=1e9,z=-1e9;for(const q of M){a=Math.min(a,q.start);z=Math.max(z,q.start+q.len)}
    if(z>a){const ppb=Math.max(.05,arrW*.92/(z-a)),x=Math.max(0,a-arrW*.04/ppb);V.ppb=ppb;V.x=x;if(WZ.sv){WZ.sv.x=x;WZ.sv.ppb=ppb}}}
  try{layoutRows();if(fit&&TRY[I[0]]!=null){V.y=TRY[I[0]];clampV();layoutRows()}WZ.sk='';wzGeom();V.ppb=WZ.pm;V.x=WZ.vx;renderHeaders();wzLoop(c)}catch(e){console.error('task WGM',e)}
  WZ.bk='';WZ.bpk='';try{wzBarPaint()}catch(e){}WGM.mc=c.id;WGM.ms=wgmSig(c.warp);UVT.force=1;dirty=true;return I.length}
{const _lz=lgzTh;lgzTh=function(x){if(WGM.tr&&WZ.on){const t=typeof x==='number'?S.tracks[x]:x;if(t&&WGM.tr.has(t))return t===WZ.t?WGM.h:WGM.ho}return _lz.apply(this,arguments)}}
/* the track headers of the stack follow their lanes (same way as the warped track's header, task WFX) */
function wgmHdr(){const want=new Map();if(WGM.tr&&WZ.on&&typeof hdrin!=='undefined'&&hdrin)for(const t of WGM.tr)want.set(String(t.id),t===WZ.t?WGM.h:WGM.ho);
  for(const[id,el]of WGM.hel){if(want.get(id)!==+el.dataset.wgmH||!el.isConnected){if(el.isConnected&&el!==lgzHdr.el&&el!==wfxHdr.el){el.style.removeProperty('--th');el.style.removeProperty('--mh');el.classList.remove('lgzbig')}delete el.dataset.wgmH;WGM.hel.delete(id)}}
  if(!want.size)return;for(const el of hdrin.children){if(!el.classList.contains('hdr')||!el.dataset)continue;const id=el.dataset.id,h=want.get(id);if(h==null)continue;
    if(el.dataset.wgmH===String(h)&&el.style.getPropertyValue('--th')===h+'px')continue;el.style.setProperty('--th',h+'px');el.style.setProperty('--mh',Math.max(4,h-7)+'px');el.classList.add('lgzbig');el.dataset.wgmH=h;WGM.hel.set(id,el)}}
{const _h=lgzHdr;lgzHdr=function(){const r=_h.apply(this,arguments);if(WGM.tr||WGM.hel.size)try{wgmHdr()}catch(e){console.error('task WGM header',e)}return r}}
/* open: the stack opens together and fitted; a click on another clip of the stack switches without zooming again */
{const _e=wzEnter;wzEnter=function(c){if(!wgmOk()||!c||c.notes)return _e.apply(this,arguments);
  if(WZ.on&&WZ.c&&c!==WZ.c&&wgSame(c,WZ.c)){const f=UI.wfxFit;UI.wfxFit=false;let r;try{r=_e.apply(this,arguments)}finally{UI.wfxFit=f}wgmLay(false);return r}
  const grp=!WZ.on&&(wgPicked(c).length>1||c.wg&&wgMembers(c).length>1);if(!grp)return _e.apply(this,arguments);
  const f=UI.wfxFit,t0=WGM.tt;UI.wfxFit=false;let r;try{WGM.tt=performance.now()/* the pick note was shown by the check above */;r=_e.apply(this,arguments)}finally{UI.wfxFit=f;WGM.tt=t0}
  if(r&&WZ.on)wgmLay(true);return r}}
{const _a=wgAfter;wgAfter=function(){const r=_a.apply(this,arguments);if(WZ.on&&wgmOk())wgmLay(true);return r}}
{const _lv=wzLeave;wzLeave=function(){const had=!!WGM.tr;WGM.tr=null;WGM.mc=null;const r=_lv.apply(this,arguments);if(had)try{wgmHdr();layoutRows();renderHeaders()}catch(e){}return r}}
{const _rs=restore;restore=function(){const r=_rs.apply(this,arguments);if(WZ.on&&wgmOk())wgmLay(false);else if(WGM.tr){WGM.tr=null;wgmHdr()}return r}}
/* the bar goes under the whole stack (it covered the second clip) */
{const _bp=wzBarPlace;wzBarPlace=function(){const G=WZ.G;if(!WGM.tr||!G||!WZ.on)return _bp.apply(this,arguments);let y0=1e9,y1=-1e9;
  for(const m of wgMembers(WZ.c)){const i=wzTrackOf(m);if(i<0)continue;const g=clipGeom(i,m);if(!g)continue;y0=Math.min(y0,g.y);y1=Math.max(y1,g.y+g.h)}
  if(y1<y0)return _bp.apply(this,arguments);WZ.G=Object.assign({},G,{y:y0,h:y1-y0});try{return _bp.apply(this,arguments)}finally{WZ.G=G;try{if(WZ.bar)wgmTips(WZ.bar,WZ.c,WGM.tr.size)}catch(e){}}}}
/* Ilja 16 Dec 01:34: while a marker is dragged the fast redraw covered only the open clip, so the group's marker lines drawn on the
   other clips piled up frame after frame ("all these lines"). The fast box now covers the whole stack, and every clip of the stack shows the
   same live drag look as the open one (source wave remapped through its markers, loud and quiet parts in colour) from the markers it
   will get (wgDerive of the open clip's live markers). One cached preview per clip, rebuilt only when its markers change. */
{const _f=wraFastG;wraFastG=function(){const r=_f.apply(this,arguments);if(!WGM.tr||!WZ.on||!WZ.G)return r;const G=r||WZ.G;let y0=G.y,y1=G.y+G.h,a=G.x,z=G.x+G.w;
  for(const m of wgMembers(WZ.c)){const i=wzTrackOf(m);if(i<0)continue;const g=clipGeom(i,m);if(!g)continue;y0=Math.min(y0,g.y);y1=Math.max(y1,g.y+g.h);a=Math.min(a,g.x);z=Math.max(z,g.x+g.w)}
  a=Math.max(a,WZ.xa);z=Math.min(z,WZ.xb);return z>a?{x:a,y:y0,w:z-a,h:y1-y0,by:WZ.G.by,wa:WZ.xa,wb:WZ.xb}:r}}
function wgmDrag(m){return !!(WGM.tr&&WZ.on&&WZ.dr&&WZ.pvOn&&WZ.c&&m&&m!==WZ.c&&m.warp&&m.warp.on&&m.wg&&wgSame(m,WZ.c)&&UI.wgmLive!==false)}
function wgmPrev(m){const L=WZ.c;let P=null;try{P=wgDerive(L,m)}catch(e){}if(!P)return null;const q=Object.assign({},m,{warp:Object.assign({},m.warp,{pts:P})}),e=WGM.pv.get(m.id)||{},sk=WZ.pvK,sv=WZ.pvV;
  WZ.pvK=e.k;WZ.pvV=e.v;try{const v=wzPrev(q);if(v)WGM.pv.set(m.id,{k:WZ.pvK,v});return v}finally{WZ.pvK=sk;WZ.pvV=sv}}
{const _sv=srcView;srcView=function(c){if(wgmDrag(c)){const v=wgmPrev(c);if(v)return v}return _sv.apply(this,arguments)}}
{const _s=clipSig;clipSig=function(t,c){const r=_s.apply(this,arguments);try{if(wgmDrag(c))return r+'|wgm'+WZ.c.warp.pts.map(q=>q.b.toFixed(4)+'/'+q.s.toFixed(4)).join(',')}catch(e){}return r}}
addEventListener('pointerup',()=>{if(WGM.pv.size)WGM.pv.clear()});
/* Mode, Complex quality, Tones grain and A/B: what is set on the open clip is set on every clip of the stack */
function wgmSig(w){return w?[w.on?1:0,w.mode||'',w.mp||'',w.q||'',w.tg||'',w.bp||''].join('|'):''}
function wgmCopy(c){const w=c.warp;if(!w)return 0;let n=0;for(const m of wgMembers(c)){if(m===c||!m.warp)continue;const v=m.warp;v.on=!!w.on;if(v.on&&!Array.isArray(v.pts))v.pts=warpDefault(m);
    for(const k of ['mode','mp','q','tg','bp']){if(w[k]==null||w[k]==='')delete v[k];else v[k]=w[k]}delete v.am;delete v.au;n++}WGM.n.copy+=n;return n}
{const _ch=changed;changed=function(){try{if(WGM.tr&&WZ.on&&WZ.c&&!WG.mute&&wgOn()){const c=WZ.c,s=wgmSig(c.warp);if(WGM.mc!==c.id){WGM.mc=c.id;WGM.ms=s}else if(s!==WGM.ms){WGM.ms=s;wgmCopy(c)}}}catch(e){console.error('task WGM',e)}return _ch.apply(this,arguments)}}
/* Reset puts every clip of the stack back to how it was when the view opened (each its own way, not copied from the open one) */
{const _a=wzBarAct;wzBarAct=function(id,el){const c=WZ.c;if(id==='rst'&&c&&WGM.tr&&wgOn()&&UI.wfxX!==false){const M=wgMembers(c),ch=M.filter(m=>{const o=WZ.org.get(m.id);return o!=null&&o!==wzSig(m.warp)});
    if(!ch.length){toast('Nothing to reset: the linked clips are as they were when you opened the warp view.');return}pushUndo();
    wgMute(()=>{for(const m of ch){const w=JSON.parse(WZ.org.get(m.id));m.warp=w||{on:false,pts:warpDefault(m)};m.warp.on=true}});for(const m of M)WG.last.set(m.id,wgPtsKey(m));WGM.ms=wgmSig(c.warp);
    WZ.abA=0;WZ.sel.clear();WZ.hsel.clear();changed(false);dirty=true;WZ.bk='';wzBarPaint();toast('Reset: the '+M.length+' linked clips are back to how they were when you opened the warp view. Undo with ⌘Z.');return}
  return _a.apply(this,arguments)}}
/* clip tools that cut or reshape one clip do nothing on the linked clips while they are warped together */
{const _la=lgtAct;lgtAct=function(tool,e,x,y){if(WGM.tr&&WZ.on&&tool!=='warp'&&tool!=='pointer'){let H=null;try{H=arrHit(x,y)}catch(_){}if(H&&H.c&&H.c!==WZ.c&&wgSame(H.c,WZ.c)){
    wgmNote('This tool is off on linked clips while they are warped together, so they stay in phase. Close the warp view (or Unlink) to use it.');return false}}return _la.apply(this,arguments)}}
/* tooltips: every control that works on the whole stack says so */
function wgmTips(b,c,n){const T={wfm:'Mode: how the audio is stretched. Set here, it is used by all '+n+' linked clips.',wse:'Mode: how the audio is stretched. Set here, it is used by all '+n+' linked clips.',
    snap:'Where a marker lands while you drag it. One setting for every linked clip.',q:'Quantize: pulls the hits onto the grid. The markers it makes are shared, so all '+n+' clips move together.',
    hits:'Find Hit Markers: puts markers on the hits. With a ★ reference clip only its hits count, otherwise the hits of all linked clips.',clr:'Clear all: removes every warp marker on all '+n+' linked clips.',
    'ab:a':'A: hear all linked clips as recorded (warp off).','ab:b':'B: hear all linked clips warped.','ab:copy':'A→B: start again from the unwarped clips. Undo with ⌘Z.',
    rst:'Reset: puts all '+n+' linked clips back to how they were when you opened the warp view.',apply:'Apply: keeps the warp on all '+n+' linked clips.',
    wg:'Linked: these clips are warped together. One set of warp markers moves all of them, so layered takes stay in time with each other. Click to pick a reference clip or Unlink.'};
  for(const el of b.querySelectorAll('[data-wz]')){const t=T[el.dataset.wz];if(t&&el.title!==t)el.title=t}}
{const _bp=wzBarPaint;wzBarPaint=function(){const r=_bp.apply(this,arguments);try{const b=WZ.bar,c=WZ.c;if(!b||!c||!WGM.tr)return r;const n=WGM.tr.size,k=c.id+'|'+n+'|'+b.childElementCount+'|'+(b.querySelector('[data-wz]')||{}).textContent;
    if(b.dataset.wgm!==k||!b.querySelector('[data-wz="wg"][title^="Linked: these"]')){b.dataset.wgm=k;wgmTips(b,c,n)}}catch(e){console.error('task WGM tips',e)}return r}}
/* the Linked menu in plain words */
wgMenu=function(c){const M=wgMembers(c);openMenu(WZ.bx||200,(WZ.by||200)+34,[{head:'Linked: one set of markers, kept in phase'},
  ...M.map(q=>({label:(q.wg.r?'★ ':'')+wgName(q)+(q===c?' (open)':''),check:!!q.wg.r,sub:q.wg.r?'The reference: Find Hit Markers and Quantize use only its hits. Click to use the hits of all linked clips again.':'Make this the reference: Find Hit Markers and Quantize use only its hits. Pick your tightest take.',act:()=>wgStar(q)})),
  '-',{label:'Unlink',sub:'Each clip keeps the warp it has now; from then on you warp it on its own.',act:wgUnlink},{head:'⌘/Ctrl-click a clip right above or below: add it or take it out (up to '+WGM.max+')'}])};
/* Ilja 16 Dec 01:43: the clip menu's Warp row says how many clips it warps: "Warp 3 clips" when several stacked clips are picked,
   "Warp 2 linked clips" when the clip belongs to a linked group, plain "Warp" for one clip on its own */
function wgmCount(c){if(!wgmOk()||!c||c.notes||!c.buf)return null;const t0=WGM.tt;WGM.tt=performance.now()/* no pick note while a menu is built */;let L=[];try{L=wgPicked(c)}catch(e){}finally{WGM.tt=t0}
  if(L.length>1)return{n:L.length,k:'sel'};if(c.wg){const M=wgMembers(c);if(M.length>1)return{n:M.length,k:'lnk'}}return null}
function wgmLab(c){const r=wgmCount(c);return r?'Warp '+r.n+(r.k==='lnk'?' linked clips':' clips'):null}
function wgmSub(c){const r=wgmCount(c);if(!r)return null;return r.k==='lnk'?'These '+r.n+' clips share one set of warp markers and open together, so they stay in phase. Unlink them in the warp bar\'s Linked menu.':'Open the '+r.n+' picked clips together in one warp view: one set of markers moves all of them in phase.'}
if(typeof smhWarpItem==='function'){const _wi=smhWarpItem;smhWarpItem=function(c){const r=_wi.apply(this,arguments);try{if(r&&/^Warp$/.test(r.label)){const l=wgmLab(c);if(l){r.label=l;r.sub=wgmSub(c)}}}catch(e){console.error('task WGM menu',e)}return r}}
{const _ws=ovWarpSub;ovWarpSub=function(L){const R=_ws.apply(this,arguments);try{const c=WZ.menuC;const l=c&&wgmLab(c);if(l&&Array.isArray(R))for(const it of R)if(it&&it.label==='Warp in the arrangement'){it.label=l+' in the arrangement';it.sub=wgmSub(c)}}catch(e){}return R}}
if(window.WZ_HOOKS)Object.assign(window.WZ_HOOKS,{enter:wzEnter,leave:wzLeave});
window.WGM_HOOKS={lab:wgmLab,lay:wgmLay,run:wgmRun,state:()=>({tr:WGM.tr?[...WGM.tr].map(t=>S.tracks.indexOf(t)):null,h:WGM.h,ho:WGM.ho,pv:WGM.pv.size,n:Object.assign({},WGM.n)})};
/* ===== end task WGM ===== */
