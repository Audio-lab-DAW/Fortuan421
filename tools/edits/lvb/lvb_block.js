/* ===== task LVB (Ilja 16 Dec 2026): Live, one playhead over a page of N bars ===== */
/* Plan and Ilja's answers: docs/clips/live-bars-plan.md (section 0 and 3.3). Clips only (the Clip toggle alone) is now Live: a looping mini
   arrangement of N bars that belongs to the Live view, not to the song.
   Data: S.live={on, pg:[{id:'A',bars,t:{trackId:[clips]}}], cur, song, sl, nx}. While Live is shown (S.live.on) every track's t.clips IS the
   page's clip list and the song's lists wait in S.live.song; when the song is shown the page's lists wait in pg[cur].t. So every saved copy
   of S (file, undo, autosave, tabs) holds both, each exactly once, and every existing tool (drawing, editing, repeat tabs, scheduler, render
   ahead, 421Thalamus) works on the page without knowing about it. lvbSync puts the right set in place whenever the view and S disagree
   (view switch, undo/redo, opening a project, a tab switch).
   Playing: one playhead loops 0..N bars (the song loop range, held while Live is shown, the song's own loop is kept and restored), in the web
   engine and in 421Thalamus (its 'loop' command). A clip past the page end is cut there for both engines and drawn faded past the end line.
   A new length while playing applies at the end of the pass (a "next" mark shows it); stopped, at once.
   Lengths 1, 2, 4, 8, 16, 32 plus 3 and 6 (3.3); ×2 / ÷2 walk 1..64 and 3 → 6 → 12 → 24 → 48.
   Copy to Live: clip right-click in the song copies the clip (or the selected clips) into the page, from the first bar of the selection.
   CPU: nothing per frame. The title and the faded end are drawn inside the arrangement's own full redraw; the bar is DOM, written only when
   its state changes. Off: UI.lvbX=false (Clips only = the loop dock again). UI.lvbT=false hides the title. Hooks: window.LVB_HOOKS. */
const LVB={el:null,vs:null,busy:0,pk:'',nxT:0,menu:null,last:new Map(),sel:null};
const LVB_LENS=[1,2,4,8,16,32],LVB_ODD=[3,6];
function lvbOk(){return UI.lvbX!==false&&typeof clvView==='function'}
function lvbView(){try{return lvbOk()&&clvView()==='clips'&&!clvGridOn()}catch(e){return false}}
function lvbD(){let L=S.live;if(!L||typeof L!=='object'||!Array.isArray(L.pg)||!L.pg.length){L=S.live={on:L&&L.on?1:0,pg:[{id:'A',bars:8,t:{}}],cur:0,song:L&&L.song||null}}return L}
function lvbPg(){const L=lvbD();const i=clamp(L.cur|0,0,L.pg.length-1);const P=L.pg[i];if(!P.t||typeof P.t!=='object')P.t={};if(!(P.bars>=1))P.bars=8;return P}
function lvbOn(){return!!(S&&S.live&&S.live.on)&&lvbOk()}
function lvbBeats(n){if(n==null)n=lvbPg().bars;const b0=(sigList()[0]||{bar:0}).bar;return barStart(b0+n)-barStart(b0)}
/* ×2 / ÷2: powers of two stay powers of two (1..64), 3 and 6 walk 3, 6, 12, 24, 48 */
function lvbStep(n,up){n=n|0;let o=n;while(o>1&&o%2===0)o/=2;const lo=o===1?1:o;if(up)return n*2<=64?n*2:n;return n/2>=lo&&n%2===0?n/2:n}
/* ---- swapping the page in and out ---- */
function lvbIn(){const L=lvbD();if(L.on)return;if(play.on)stop();try{if(typeof FTL8B==='object'&&FTL8B.st.size)ftF8bBack()}catch(e){}
  const P=lvbPg();L.song={};for(const t of S.tracks){L.song[t.id]=t.clips;t.clips=Array.isArray(P.t[t.id])?P.t[t.id]:[]}P.t={};
  L.sl={lo:!!S.loop,r:S.loopRange?{a:S.loopRange.a,b:S.loopRange.b}:null,pos};L.on=1;delete L.nx;S.loop=true;S.loopRange={a:0,b:lvbBeats()};pos=0;
  lvbSel();if(!LVB.vs)LVB.vs={x:V.x,ppb:V.ppb};/* the page fits the screen: Follow would scroll it away */if(LVB.fol==null){LVB.fol=!!UI.follow;UI.follow=false}lvbFit();try{syncTransportUI()}catch(e){}changed(true)}
function lvbOut(){const L=S.live;if(!L||!L.on)return;if(play.on)stop();const P=lvbPg(),so=L.song||{};P.t={};
  for(const t of S.tracks){if(t.clips.length)P.t[t.id]=t.clips;t.clips=Array.isArray(so[t.id])?so[t.id]:[]}
  L.song=null;L.on=0;delete L.nx;const sl=L.sl||{};S.loop=!!sl.lo;S.loopRange=sl.r||null;if(sl.pos!=null)pos=sl.pos;delete L.sl;
  lvbSel();if(LVB.vs){V.x=LVB.vs.x;V.ppb=LVB.vs.ppb;LVB.vs=null;try{clampV()}catch(e){}}if(LVB.fol!=null){UI.follow=LVB.fol;LVB.fol=null}try{syncTransportUI()}catch(e){}changed(true)}
function lvbSel(){selC=null;try{selClear()}catch(e){}try{if(PR.open&&!prClip())closePR()}catch(e){}}
function lvbSync(){if(LVB.busy||!S)return;const want=lvbView(),on=!!(S.live&&S.live.on);if(want===on)return;LVB.busy=1;try{want?lvbIn():lvbOut()}catch(e){console.error('Fortuan Live',e)}finally{LVB.busy=0}lvbBar()}
/* the page fills the arrangement width (a little room past the end shows the faded part) */
function lvbFit(){if(!(arrW>0))return;V.ppb=arrW/(lvbBeats()*1.04);V.x=0;LVB.fit=1;try{clampV()}catch(e){}LVB.fit=0;dirty=true}
{const _c=clampV;clampV=function(){const p0=V.ppb,r=_c.apply(this,arguments);if(lvbOn()&&arrW>0){/* the song's zoom limit can be tighter than a long page: the whole page always fits */const mn=arrW/(lvbBeats()*1.1);if(p0<V.ppb&&p0>=mn-1e-9)V.ppb=p0;if(LVB.fit)V.x=0}return r}}
/* the loop range is the page while Live is shown */
function lvbHold(){if(!lvbOn())return;const b=lvbBeats(),R=S.loopRange;if(!S.loop||!R||R.a!==0||Math.abs(R.b-b)>1e-9){S.loop=true;S.loopRange={a:0,b};try{syncTransportUI()}catch(e){}}}
/* ---- length ---- */
function lvbSetLen(n){n=Math.round(+n);if(!(n>=1&&n<=64))return false;const L=lvbD(),P=lvbPg();
  if(L.on&&play.on){if(n===P.bars)delete L.nx;else L.nx=n;lvbBar();return true}
  if(n===P.bars&&L.nx==null)return true;pushUndo();P.bars=n;delete L.nx;if(L.on){S.loopRange={a:0,b:lvbBeats()};lvbFit()}lvbBar();changed(false);return true}
function lvbApplyNx(){const L=S.live;if(!L||L.nx==null)return;const n=L.nx;delete L.nx;pushUndo();lvbPg().bars=n;if(L.on){S.loopRange={a:0,b:lvbBeats()};lvbFit()}lvbBar();changed(false)}
/* the end of the pass: the scheduler has just wrapped. The new length is set a moment later, once the sound and the playhead are past the
   wrap too (the look-ahead), so neither engine sees the old pass grow or shrink. */
{const _t=tick;tick=function(){const p=play.pass,r=_t.apply(this,arguments);if(play.pass!==p&&S.live&&S.live.on&&S.live.nx!=null&&!LVB.nxT){LVB.nxT=setTimeout(()=>{LVB.nxT=0;if(play.on)lvbApplyNx()},Math.round((laSec()+.1)*1000))}return r}}
{const _s=stop;stop=function(){const r=_s.apply(this,arguments);if(S.live&&S.live.nx!=null&&!play.on){clearTimeout(LVB.nxT);LVB.nxT=0;lvbApplyNx()}return r}}
/* ---- clips are cut at the page end (both engines) ---- */
function lvbCut(fn,self,args){if(!lvbOn())return fn.apply(self,args);const E=lvbBeats(),sw=[];
  for(const t of S.tracks){let n=0;for(const c of t.clips)if(c.start+c.len>E+1e-9){n=1;break}if(!n)continue;sw.push([t,t.clips]);const o=[];
    for(const c of t.clips){if(c.start>=E-1e-9)continue;o.push(c.start+c.len>E+1e-9?Object.assign({},c,{len:E-c.start}):c)}t.clips=o}
  try{return fn.apply(self,args)}finally{for(const[t,c] of sw)t.clips=c}}
{const _sc=schedule;schedule=function(){return lvbCut(_sc,this,arguments)}}
{const _ns=nbScene;nbScene=function(lite){return lite?_ns.apply(this,arguments):lvbCut(_ns,this,arguments)}}
/* ---- the loop dock and the clip-view add routes are not part of Live ---- */
{const _o=odkOn;odkOn=function(){if(lvbView())return false;return _o.apply(this,arguments)}}
if(typeof cvaOn==='function'){const _o=cvaOn;cvaOn=function(){if(lvbView())return false;return _o.apply(this,arguments)}}
{const _v=clvSetView;clvSetView=function(){const r=_v.apply(this,arguments);lvbSync();return r}}
/* ---- drawing: the title behind the clips, the faded part past the page end ---- */
function lvbRgb(s){const m=String(s||'').match(/^#([0-9a-f]{6})$/i);if(m){const v=parseInt(m[1],16);return[v>>16,(v>>8)&255,v&255]}
  const h=String(s||'').match(/hsla?\(\s*([\d.]+)\s+([\d.]+)%\s+([\d.]+)%/);if(h){const H=+h[1]/360,Sa=+h[2]/100,Li=+h[3]/100,q=Li<.5?Li*(1+Sa):Li+Sa-Li*Sa,p=2*Li-q,f=t=>{t=(t+1)%1;return t<1/6?p+(q-p)*6*t:t<.5?q:t<2/3?p+(q-p)*(2/3-t)*6:p};return[f(H+1/3),f(H),f(H-1/3)].map(v=>Math.round(v*255))}
  return[16,18,24]}
function lvbLight(){const c=lvbRgb(TH.bg);return c[0]*.3+c[1]*.59+c[2]*.11>140}
function lvbInk(a){return lvbLight()?`rgba(0,0,0,${a})`:`rgba(255,255,255,${a})`}
function lvbBgA(a){const c=lvbRgb(TH.bg);return`rgba(${c[0]},${c[1]},${c[2]},${a})`}
function lvbTitle(g){if(UI.lvbT===false)return;g.save();g.font='700 56px Inter,system-ui,sans-serif';g.textBaseline='top';try{g.letterSpacing='3px'}catch(e){}g.fillStyle=lvbInk(.08);g.fillText('Live',(UI.tracksRight?0:X0)+16,AY+8);g.restore()}
{const _dl=drawLanes;drawLanes=function(g,w,h){if(lvbOn()&&!lvbPadsOn())try{lvbTitle(g)}catch(e){}return _dl.apply(this,arguments)}}
function lvbEnd(g,w,h){const xe=X0+(lvbBeats()-V.x)*V.ppb,xr=X0+arrW;if(xe>=xr)return;const x=Math.max(X0,xe);g.fillStyle=lvbBgA(.66);g.fillRect(x,AY,xr-x,h-AY);
  if(xe>X0){g.fillStyle=lvbInk(.34);g.fillRect(xe,AY,1.5,h-AY)}
  const L=S.live;if(L&&L.nx!=null){const xn=X0+(lvbBeats(L.nx)-V.x)*V.ppb;if(xn>X0&&xn<xr){g.save();g.setLineDash([4,4]);g.strokeStyle=lvbInk(.4);g.lineWidth=1;g.beginPath();g.moveTo(xn+.5,AY);g.lineTo(xn+.5,h);g.stroke();g.restore()}}}
{const _ol=odkLoops;odkLoops=function(g,w,h){if(lvbOn())try{lvbEnd(g,w,h)}catch(e){console.error('Fortuan Live',e)}return _ol.apply(this,arguments)}}
/* ---- the length bar, in the Tracks band above track 1, over the arrangement ---- */
function lvbBuild(){if(LVB.el)return;const m=document.getElementById('main');if(!m)return;const st=document.createElement('style');st.textContent=`
#lvbBar{position:absolute;top:0;left:0;z-index:13;display:flex;align-items:center;gap:3px;height:16px;pointer-events:auto;font:600 10px/1 Inter,system-ui,sans-serif}
#lvbBar[hidden]{display:none}
#lvbBar button{height:16px;min-width:20px;min-height:0;padding:0 5px;margin:0;border-radius:4px;border:1px solid rgba(255,255,255,.1);background:rgba(255,255,255,.04);color:#8d92a1;cursor:pointer;font:inherit;line-height:14px}
#lvbBar button:hover{color:#dde1ea;background:rgba(255,255,255,.09)}
#lvbBar button.on{color:var(--tm-accent,#5b9bff);border-color:rgba(91,155,255,.4);background:rgba(91,155,255,.13)}
#lvbBar button.odd{min-width:16px;padding:0 3px;font-size:9px;color:#6f7484}
#lvbBar button.nx{border-style:dashed;color:#c9cdd8}
#lvbBar .lvbL{color:#6f7484;margin:0 2px 0 0;letter-spacing:.04em}
#lvbBar .lvbS{width:6px}
#lvbBar .lvbNx{color:#c9cdd8;margin-left:3px;min-width:44px}
body.lvbLight #lvbBar button{border-color:rgba(0,0,0,.14);background:rgba(0,0,0,.04);color:#555a66}
body.lvbLight #lvbBar .lvbL{color:#666b77}`;document.head.appendChild(st);
  const d=document.createElement('div');d.id='lvbBar';d.hidden=true;d.setAttribute('role','group');d.setAttribute('aria-label','Live page length');
  const b=(a,t,x,c)=>`<button type="button" data-a="${a}" title="${t}"${c?` class="${c}"`:''}>${x}</button>`;
  d.innerHTML='<span class="lvbL">Bars</span>'+b('half','Half as long (at the end of the pass while playing)','÷2')+LVB_LENS.map(n=>b('n'+n,n+(n===1?' bar':' bars')+': the playhead loops over this many bars',n)).join('')+
    LVB_ODD.map(n=>b('n'+n,n+' bars (odd length: '+(n===3?'6 pads of half a bar':'6 pads of 1 bar')+')',n,'odd')).join('')+
    b('dbl','Twice as long: the new bars are empty. Right-click: Double page (copy the content into the new half)','×2')+'<span class="lvbNx" aria-live="polite"></span>'+b('pads','Pads: 8 pads per track, like steps on the Push. Off: the plain timeline for fine placing.','Pads');
  d.addEventListener('click',e=>{const x=e.target.closest('[data-a]');if(!x)return;e.stopPropagation();lvbAct(x.dataset.a)});
  d.addEventListener('contextmenu',e=>{const x=e.target.closest('[data-a="dbl"]');if(!x)return;e.preventDefault();e.stopPropagation();openMenu(e.clientX,e.clientY,[{head:'Live page'},{label:'Double page',sub:'twice as long, the content copied into the new half',dis:lvbPg().bars*2>64,act:lvbDouble}])});
  d.addEventListener('pointerdown',e=>e.stopPropagation());m.appendChild(d);LVB.el=d}
function lvbCur(){const L=lvbD();return L.nx!=null?L.nx:lvbPg().bars}
function lvbAct(a){const L=lvbD(),n=lvbCur();if(a==='half')lvbSetLen(lvbStep(n,false));else if(a==='dbl')lvbSetLen(lvbStep(n,true));else if(a==='pads'){UI.lvbPads=UI.lvbPads===false;try{saveUI()}catch(e){}LVB.pk='';lvbBar();dirty=true}else if(a[0]==='n')lvbSetLen(+a.slice(1));try{LVB_HOOKS.act(a)}catch(e){}}
/* Double page: the page gets twice as long and every clip in it is copied into the new half */
function lvbDouble(){const L=lvbD(),P=lvbPg(),n=P.bars;if(n*2>64)return;if(L.on&&play.on){toast('Double page works while stopped.');return}const B=lvbBeats(n);pushUndo();
  const each=f=>{if(L.on){for(const t of S.tracks)f(t.clips)}else for(const k in P.t)f(P.t[k])};
  each(list=>{const add=[];for(const c of list){if(c.start>=B-1e-9)continue;const k=JSON.parse(JSON.stringify(c));k.id=rid();delete k.link;k.start=c.start+B;add.push(k)}list.push(...add)});
  P.bars=n*2;if(L.on){S.loopRange={a:0,b:lvbBeats()};lvbFit()}lvbBar();changed(true)}
function lvbBar(){const on=lvbOn();if(on)lvbBuild();const d=LVB.el;if(!d)return;if(d.hidden===on)d.hidden=!on;document.body.classList.toggle('lvbLight',on&&lvbLight());if(!on)return;
  const L=lvbD(),n=lvbPg().bars,nx=L.nx,k=n+'|'+nx+'|'+(UI.lvbPads!==false);if(k!==LVB.pk){LVB.pk=k;for(const x of d.querySelectorAll('[data-a^="n"]')){const v=+x.dataset.a.slice(1);x.classList.toggle('on',v===n);x.classList.toggle('nx',nx!=null&&v===nx)}
    d.querySelector('[data-a="half"]').disabled=lvbStep(nx!=null?nx:n,false)===(nx!=null?nx:n);d.querySelector('[data-a="dbl"]').disabled=lvbStep(nx!=null?nx:n,true)===(nx!=null?nx:n);
    const pb=d.querySelector('[data-a="pads"]');if(pb){pb.classList.toggle('on',UI.lvbPads!==false);pb.setAttribute('aria-pressed',String(UI.lvbPads!==false))}const s=d.querySelector('.lvbNx');s.textContent=nx!=null?'next: '+nx:(LVB_LENS.includes(n)||LVB_ODD.includes(n)?'':n+' bars')}lvbBarPos()}
function lvbBarPos(){const d=LVB.el;if(!d||d.hidden)return;const top=(typeof AY==='number'?AY:0)-17,left=(UI.tracksRight?0:X0)+10,k=top+'|'+left;if(k===LVB.pos)return;LVB.pos=k;d.style.top=top+'px';d.style.left=left+'px'}
/* every full arrangement redraw: the right clips in place, the page's loop held, the bar placed (all cheap compares) */
{const _d=drawArr;drawArr=function(ph){if(!ph){lvbSync();if(lvbOn()){lvbHold();lvbBar()}else if(LVB.el&&!LVB.el.hidden)lvbBar()}return _d.apply(this,arguments)}}
/* ---- Copy to Live (song clip right-click) ---- */
function lvbCopy(t,c){const ids=SELCS.size>1&&SELCS.has(c.id)?new Set(SELCS):new Set([c.id]),items=[];for(const q of S.tracks)for(const k of q.clips)if(ids.has(k.id))items.push([q,k]);if(!items.length)return 0;
  const L=lvbD(),P=lvbPg();if(L.on)return 0;const b0=Math.min(...items.map(x=>x[1].start)),a=barPos(b0+1e-6).start;pushUndo();
  for(const[q,k] of items){const n=JSON.parse(JSON.stringify(k));n.id=rid();delete n.link;n.start=Math.max(0,k.start-a);(P.t[q.id]=Array.isArray(P.t[q.id])?P.t[q.id]:[]).push(n)}
  const E=lvbBeats(),past=items.some(([q,k])=>k.start-a+k.len>E+1e-6);changed(false);
  toast('Copied '+(items.length===1?'1 clip':items.length+' clips')+' to Live (page '+P.id+', '+P.bars+' bars).'+(past?' Some of it runs past the page end: it is kept, faded, until the page is longer.':'')+' Turn on only the Clips toggle to play it.');return items.length}
{const _cm=clipMenu;clipMenu=function(x,y,t,c){LVB.menu=lvbOk()&&!lvbOn()&&t&&c?{t,c}:null;try{return _cm.apply(this,arguments)}finally{LVB.menu=null}}}
{const _om=openMenu;openMenu=function(cx,cy,items){const M=LVB.menu;if(M&&Array.isArray(items)){LVB.menu=null;try{const n=SELCS.size>1&&SELCS.has(M.c.id)?SELCS.size:1;
    const it={label:n>1?'Copy '+n+' clips to Live':'Copy to Live',sub:'into the Live page, from the first bar',act:()=>lvbCopy(M.t,M.c)};let i=items.findIndex(o=>o&&o.label==='Copy');
    items=i>=0?items.slice(0,i+1).concat([it],items.slice(i+1)):items.concat(['-',it])}catch(e){console.error('Fortuan Live',e)}}return _om.call(this,cx,cy,items)}}
/* the Clip toggle's tooltip says what it is now */
{const tip=()=>{const b=document.querySelector('#clvTg [data-t="clip"]');if(!b||!lvbOk())return;const t='Live: turn on alone for the Live page (one playhead loops the bars you pick; your song stays untouched). With Arrangement too: the loop dock beside the song. Tab switches.';if(b.title!==t){b.title=t;b.setAttribute('aria-label','Live')}};setTimeout(tip,0);
  const _p=clvSwPaint;clvSwPaint=function(){const r=_p.apply(this,arguments);try{tip()}catch(e){}return r}}
/* ---- stage 2b (task LVB 2b, Ilja 16 Dec 04:45 + 04:55): the 8 pads ----
   Live opens on the pads: every track row is 8 pads over the page, like steps on the Push (16 bars = 2 bars a pad). A pad with music under
   it lights in the clip's colour at the Pads brightness of Settings > Push 1 (Low / Medium / Full = dim, mid, bright base); the column under
   the playhead ramps from that base to full while the playhead passes, slice by slice: a pad holding 2 loops is split in 2 slices and each
   rises in turn, so you can count them. Empty pads in the playing column get a faint white. Odd lengths (3.3): a pad is the smallest
   power-of-two step that fits the page into 8 pads or fewer (3 bars = 6 pads of half a bar); the pads past the page end are dark and inert.
   The pads do not catch the mouse (Ilja 04:53): you drag clips in, double-click to make MIDI clips or import audio, and select as in
   the arrangement; selected clips and the right-drag box are drawn on top of the pads. lvbTap (fill / empty a pad) is kept for the Push.
   The timeline stays the truth (pads only draw and edit clips) and shows faint under the pads; "Pads" in the bar switches to the plain
   timeline. CPU: one canvas over the arrangement (cpu_rules_check accepted); drawn in full only with the arrangement's own full redraw;
   while playing only the playing column (and the one it left) is redrawn, at most 30/s, from the playhead's own per-frame call. Nothing
   when stopped. Off: UI.lvbPads=false (plain timeline). */
/* the in-clip editors (piano roll in the clip, task PIC; audio edit, task AED; warp zoom WZ) zoom into one clip: the pads step aside */
function lvbEdit(){try{return(typeof PIC==='object'&&PIC.on)||(typeof AED==='object'&&AED.on)||(typeof WZ==='object'&&(WZ.on||WZ.a))}catch(e){return false}}
function lvbPadsOn(){return lvbOn()&&UI.lvbPads!==false&&!(typeof OVW==='object'&&(OVW.on||OVW.a))&&!lvbEdit()}
/* the pad step in beats and how many pads the page uses */
function lvbGrid(){const n=lvbPg().bars,E=lvbBeats(n);let st;if((n&(n-1))===0)st=n/8;else{st=.5;while(n/st>8)st*=2}const cnt=Math.min(8,Math.ceil(n/st-1e-9));return{sb:lvbBeats(1)*st,cnt,E}}
function lvbBase(){let v=2;try{v=p1gLv('pad')}catch(e){}return[.26,.4,.56][clamp(v|0,0,2)]}
function lvbSegs(t,a,b){const o=[];for(const c of t.clips){if(c.mute)continue;const sa=Math.max(a,c.start),se=Math.min(b,c.start+c.len);if(se-sa>1e-6)o.push({a:sa,e:se,c})}o.sort((p,q)=>p.a-q.a);return o}
function lvbPadMake(){if(LVB.cv&&LVB.cv.isConnected)return LVB.cv;const c=document.createElement('canvas');c.id='lvbPad';c.setAttribute('aria-hidden','true');c.style.cssText='position:absolute;left:0;top:0;width:100%;height:100%;pointer-events:none';arr.after(c);LVB.cv=c;LVB.cp=null;return c}
function lvbPadCtx(){const c=lvbPadMake();if(c.width!==arr.width||c.height!==arr.height){c.width=arr.width;c.height=arr.height}const g=c.getContext('2d'),d=(window.devicePixelRatio||1)*ZOOM;g.setTransform(d,0,0,d,0,0);
  if(typeof GB==='object'&&LVB.cp!==GB.clip){LVB.cp=GB.clip;c.style.clipPath=GB.clip||''}return g}
function lvbPh(){if(!play.on)return-1;const E=lvbBeats(),b=curDisp();return b>=0&&b<E?b:-1}
/* one pad of one row; ph = playhead beat when this column is playing */
function lvbPad(g,t,y,h,k,G,ph,base){const a=k*G.sb,b=a+G.sb,x0=X0+(a-V.x)*V.ppb+2,w=G.sb*V.ppb-4,yy=y+3,hh=Math.max(4,h-7);if(w<2)return;
  if(k>=G.cnt){g.fillStyle=lvbBgA(.9);rr(g,x0,yy,w,hh,3);g.fill();return}
  g.fillStyle=lvbBgA(.8);rr(g,x0,yy,w,hh,3);g.fill();const S2=lvbSegs(t,a,Math.min(b,G.E));
  if(!S2.length){g.fillStyle=ph>=0?lvbInk(.11):lvbInk(.035);rr(g,x0,yy,w,hh,3);g.fill();return}
  const n=S2.length,sp=n>1?1:0;for(const s of S2){const sx=x0+(s.a-a)*V.ppb,sw=(s.e-s.a)*V.ppb;let al=base;
    if(ph>=0&&ph>=s.a){const r=clamp((ph-s.a)/Math.max(1e-6,s.e-s.a),0,1);al=base+(1-base)*r*(2-r)}
    g.globalAlpha=al;g.fillStyle=s.c.color||t.color||'#5b9bff';rr(g,Math.max(x0,sx+sp),yy,Math.min(sw-2*sp,x0+w-sx),hh,3);g.fill();g.globalAlpha=1}
  if(n>1){g.fillStyle='rgba(0,0,0,.45)';for(let i=1;i<n;i++){const sx=x0+(S2[i].a-a)*V.ppb;if(sx>x0+1&&sx<x0+w-1)g.fillRect(sx-.5,yy+1,1,hh-2)}}}
function lvbRows(f){S.tracks.forEach((t,i)=>{if(HIDT.has(t))return;const _h=lgzTh(t),y=AY+TRY[i]-V.y;f(t,y,_h)})}
function lvbPadAll(){const on=lvbPadsOn();if(!on){if(LVB.cv&&LVB.cv.style.display!=='none'){LVB.cv.style.display='none'}LVB.pkp=-2;return}
  const g=lvbPadCtx();if(LVB.cv.style.display==='none')LVB.cv.style.display='';const w=arr.width/((window.devicePixelRatio||1)*ZOOM),h=arr.height/((window.devicePixelRatio||1)*ZOOM);g.clearRect(0,0,w,h);
  const G=lvbGrid(),ph=lvbPh(),kp=ph>=0?Math.floor(ph/G.sb):-1,base=lvbBase();g.save();g.beginPath();g.rect(X0,AY,arrW,h-AY);g.clip();
  lvbRows((t,y,_h)=>{if(y>h||y+_h<AY)return;for(let k=0;k<8;k++)lvbPad(g,t,y,_h,k,G,k===kp?ph:-1,base)});lvbSelDraw(g,h);g.restore();lvbTitle(g);LVB.pkp=kp;LVB.G=G}
/* the selection on top of the pads: selected clips outlined, the right-drag marquee box or time range (task RSL) */
function lvbSelDraw(g,h){const sel=new Set(SELCS);if(selC)sel.add(selC);g.lineWidth=1.5;g.strokeStyle='rgba(255,255,255,.9)';
  if(sel.size)S.tracks.forEach((t,i)=>{if(HIDT.has(t))return;for(const c of t.clips){if(!sel.has(c.id))continue;const G=clipGeom(i,c);if(G.y>h||G.y+G.h<AY)continue;g.strokeRect(G.x+.75,G.y+.75,Math.max(1,G.w-1.5),Math.max(1,G.h-1.5))}});
  const R=typeof RS!=='undefined'?RS:null;if(R&&!R.fake&&R.rect){const q=R.rect;g.fillStyle='rgba(120,170,255,.14)';g.fillRect(q.x0,q.y0,q.x1-q.x0,q.y1-q.y0);g.strokeStyle='rgba(150,190,255,.95)';g.lineWidth=1;g.strokeRect(q.x0+.5,q.y0+.5,q.x1-q.x0-1,q.y1-q.y0-1)}
  else if(typeof SELR==='object'&&SELR){const x0=X0+(SELR.b0-V.x)*V.ppb,x1=X0+(SELR.b1-V.x)*V.ppb,r0=Math.min(SELR.r0,SELR.r1),r1=Math.max(SELR.r0,SELR.r1),t0=S.tracks[r0],t1=S.tracks[r1];if(t0&&t1){const y0=AY+TRY[r0]-V.y,y1=AY+TRY[r1]-V.y+lgzTh(t1);g.fillStyle='rgba(120,170,255,.16)';g.fillRect(x0,y0,x1-x0,y1-y0)}}}
/* while playing: only the playing column (and the one it just left) */
function lvbPadCol(){if(!lvbPadsOn()||!LVB.cv||LVB.pkp===-2)return;const now=performance.now();if(now-(LVB.pt||0)<32)return;LVB.pt=now;
  const G=LVB.G||lvbGrid(),ph=lvbPh(),kp=ph>=0?Math.floor(ph/G.sb):-1,g=lvbPadCtx(),h=arr.height/((window.devicePixelRatio||1)*ZOOM),base=lvbBase();
  const cols=kp===LVB.pkp?[kp]:[LVB.pkp,kp];g.save();g.beginPath();g.rect(X0,AY,arrW,h-AY);g.clip();
  for(const k of cols){if(k<0||k>=8)continue;const x=X0+(k*G.sb-V.x)*V.ppb;g.clearRect(x+1,AY,G.sb*V.ppb-2,h-AY);lvbRows((t,y,_h)=>{if(y>h||y+_h<AY)return;lvbPad(g,t,y,_h,k,G,k===kp?ph:-1,base)})}
  g.restore();if(LVB.pkp!==kp&&LVB.pkp>=0&&kp>=0){}LVB.pkp=kp;LVB.n=(LVB.n||0)+1}
{const _ph=arrPH;arrPH=function(){const r=_ph.apply(this,arguments);if(play.on&&LVB.cv&&LVB.pkp!==-2)try{lvbPadCol()}catch(e){console.error('Fortuan Live pads',e)}return r}}
{const _d=drawArr;drawArr=function(ph){const r=_d.apply(this,arguments);if(!ph||(LVB.cv&&LVB.cv.style.display!=='none'&&!lvbPadsOn()))try{lvbPadAll()}catch(e){console.error('Fortuan Live pads',e)}lvbLastSel();return r}}
/* the clip a tap puts in: the track's last selected clip (any view), noted when the selection changes */
function lvbLastSel(){if(selC===LVB.sel)return;LVB.sel=selC;if(!selC)return;const f=findClip(selC);if(f)LVB.last.set(String(f.t.id),JSON.stringify(f.c))}
function lvbSrc(t){const j=LVB.last.get(String(t.id));if(j)try{return JSON.parse(j)}catch(e){}if(t.clips.length)return JSON.parse(JSON.stringify(t.clips[0]));
  const so=S.live&&S.live.song&&S.live.song[t.id];if(so&&so.length)return JSON.parse(JSON.stringify(so[0]));
  if(t.kind!=='audio'&&t.inst)return{name:t.name,off:0,mute:false,env:{},envShow:null,notes:[]};return null}
function lvbTap(t,k){const G=lvbGrid();if(k>=G.cnt)return false;const a=k*G.sb,b=Math.min(a+G.sb,G.E);
  if(lvbSegs(t,a,b).length){pushUndo();for(const c of[...t.clips]){if(c.start<a-1e-6&&c.start+c.len>a+1e-6)splitClip(t,c,a)}for(const c of[...t.clips]){if(c.start<b-1e-6&&c.start+c.len>b+1e-6)splitClip(t,c,b)}
    t.clips=t.clips.filter(c=>!(c.start>=a-1e-6&&c.start+c.len<=b+1e-6));selC=null;changed(false);return true}
  const src=lvbSrc(t);if(!src){toast('Nothing to put in yet: add or select a clip on '+t.name+' first.');return false}pushUndo();
  const L=src.len>0?src.len:G.sb,mk=(st,len)=>{const n=JSON.parse(JSON.stringify(src));n.id=rid();delete n.link;delete n.rg;delete n.rgL;delete n.rgO;n.start=st;n.len=len;if(!n.notes&&src.notes==null)n.off=src.off||0;t.clips.push(n);return n};
  if(L<=b-a+1e-6){for(let p=a;p<b-1e-6;p+=L)mk(p,Math.min(L,b-p))}else mk(a,Math.min(L,G.E-a));changed(false);return true}
/* pointer (Ilja 16 Dec 04:53): the pads never catch the mouse. Clicks, drags, right-drag select, drops and double-clicks go to the
   arrangement under them as in the song (double-click an empty row = new MIDI clip / sample picker, drag clips in), and the pads follow the
   clips. lvbTap stays for controllers (Push mirror, stage 2c). */
window.LVB_HOOKS={tap:lvbTap,grid:lvbGrid,pads:lvbPadsOn,padAll:lvbPadAll,st:LVB,on:lvbOn,view:lvbView,sync:lvbSync,setLen:lvbSetLen,beats:lvbBeats,step:lvbStep,copy:lvbCopy,double:lvbDouble,act:()=>{}};
/* ===== end task LVB ===== */
