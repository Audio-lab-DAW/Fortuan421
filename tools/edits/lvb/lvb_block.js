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
{const _c=clampV;clampV=function(){const p0=V.ppb,r=_c.apply(this,arguments);if(lvbOn()&&arrW>0){/* the song's zoom limit can be tighter than a long page: the whole page always fits */const mn=arrW/(lvbBeats()*1.1);if(p0<V.ppb&&p0>=mn-1e-9)V.ppb=p0;if(LVB.fit)V.x=0;
    /* Ilja 16 Dec 05:31: the page's first bar never slides under the track headers or away from them (the playhead ran under the headers and a
       blank box without grid showed left of the page): bar 1 sits at the arrangement's left edge; a page longer than the screen scrolls only to its end */
    const vis=arrW/V.ppb,span=lvbBeats()*1.04;V.x=span<=vis+1e-9?0:clamp(V.x,0,span-vis)}return r}}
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
{const _dl=drawLanes;drawLanes=function(g,w,h){if(lvbOn())try{if(lvbPadsOn())lvbSlots(g,h);lvbTitle(g)}catch(e){console.error('Fortuan Live',e)}return _dl.apply(this,arguments)}}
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
{const tip=()=>{const b=document.querySelector('#clvTg [data-t="clip"]');if(!b||!lvbOk())return;const t='Live: turn on alone for the Live page (one playhead loops the bars you pick; your song stays untouched). With Arrangement too: the Live page left of the song. Tab switches.';if(b.title!==t){b.title=t;b.setAttribute('aria-label','Live')}};setTimeout(tip,0);
  const _p=clvSwPaint;clvSwPaint=function(){const r=_p.apply(this,arguments);try{tip()}catch(e){}return r}}
/* ---- stage 2b (task LVB 2b, Ilja 16 Dec 04:45 + 04:55): the 8 pads ----
   Live opens on the pads: every track row is 8 pads over the page, like steps on the Push (16 bars = 2 bars a pad). A pad with music under
   it lights in the clip's colour at the Pads brightness of Settings > Push 1 (Low / Medium / Full = dim, mid, bright base); the column under
   the playhead ramps from that base to full while the playhead passes, slice by slice: a pad holding 2 loops is split in 2 slices and each
   rises in turn, so you can count them. Empty pads in the playing column get a faint white. Odd lengths (3.3): a pad is the smallest
   power-of-two step that fits the page into 8 pads or fewer (3 bars = 6 pads of half a bar); the pads past the page end are dark and inert.
   The pads do not catch the mouse (Ilja 04:53): you drag clips in, double-click to make MIDI clips or import audio, and select as in
   the arrangement. Clips are drawn in front of the pad slots (05:21), the playing column only adds outlines. lvbTap (fill / empty a pad) is kept for the Push.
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
/* Ilja 16 Dec 05:21: clips stay in front, fully clear (waves, notes and the repeat partitions as in the arrangement). So the pad slots are
   drawn UNDER the clips, on the arrangement canvas (lvbSlots), and the pad canvas holds only the playing column's light: an outline per
   slice that ramps from the Pads brightness to full while the playhead passes, never a fill over a clip. */
function lvbSlots(g,h){const G=lvbGrid();lvbRows((t,y,_h)=>{if(y>h||y+_h<AY)return;for(let k=0;k<8;k++){const a=k*G.sb,x0=X0+(a-V.x)*V.ppb+2,w=G.sb*V.ppb-4,yy=y+3,hh=Math.max(4,_h-7);if(w<2||x0>X0+arrW||x0+w<X0)continue;
  if(k>=G.cnt){g.fillStyle='rgba(0,0,0,.28)';rr(g,x0,yy,w,hh,3);g.fill();continue}g.fillStyle=lvbInk(.03);rr(g,x0,yy,w,hh,3);g.fill();g.strokeStyle=lvbInk(.07);g.lineWidth=1;rr(g,x0+.5,yy+.5,w-1,hh-1,3);g.stroke()}})}
function lvbPad(g,t,y,h,k,G,ph,base){if(ph<0||k>=G.cnt)return;const a=k*G.sb,b=a+G.sb,x0=X0+(a-V.x)*V.ppb+2,w=G.sb*V.ppb-4,yy=y+3,hh=Math.max(4,h-7);if(w<2)return;
  const S2=lvbSegs(t,a,Math.min(b,G.E));if(!S2.length){g.fillStyle=lvbInk(.07);rr(g,x0,yy,w,hh,3);g.fill();return}
  g.lineWidth=2;for(const s of S2){const sx=Math.max(x0,X0+(s.a-V.x)*V.ppb+1),ex=Math.min(x0+w,X0+(s.e-V.x)*V.ppb-1);if(ex-sx<2)continue;let al=base*.45;
    if(ph>=s.a){const r=clamp((ph-s.a)/Math.max(1e-6,s.e-s.a),0,1);al=al+(1-al)*r*(2-r)}g.strokeStyle=`rgba(255,255,255,${al.toFixed(3)})`;rr(g,sx+1,yy+1,ex-sx-2,hh-2,3);g.stroke()}}
function lvbRows(f){S.tracks.forEach((t,i)=>{if(HIDT.has(t))return;const _h=lgzTh(t),y=AY+TRY[i]-V.y;f(t,y,_h)})}
function lvbPadAll(){const on=lvbPadsOn();if(!on){if(LVB.cv&&LVB.cv.style.display!=='none'){LVB.cv.style.display='none'}LVB.pkp=-2;return}
  const g=lvbPadCtx();if(LVB.cv.style.display==='none')LVB.cv.style.display='';const w=arr.width/((window.devicePixelRatio||1)*ZOOM),h=arr.height/((window.devicePixelRatio||1)*ZOOM);g.clearRect(0,0,w,h);
  const G=lvbGrid(),ph=lvbPh(),kp=ph>=0?Math.floor(ph/G.sb):-1,base=lvbBase();g.save();g.beginPath();g.rect(X0,AY,arrW,h-AY);g.clip();
  if(kp>=0)lvbRows((t,y,_h)=>{if(y>h||y+_h<AY)return;lvbPad(g,t,y,_h,kp,G,ph,base)});g.restore();LVB.pkp=kp;LVB.G=G}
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
/* ---- Live beside the song (Ilja 16 Dec 05:26): with both toggles on, the space left of the song start (where the loop dock was) shows the
   Live page exactly like Live alone: the same track rows, the page's clips at their places, the pad slots and the big grey "Live" title,
   the song to its right. The page sits at the dock's start (odkStart, the dock is made as long as the page) and ends one bar before the
   song start. The page has its own zoom there (at least half the arrangement's width for the whole page, more when the song is zoomed in
   further), so it reads like Live alone even when the song is zoomed out; the space left of the song grows to fit it. Drawn inside the arrangement's own full redraw, in place of the docked loops (the launcher loops stay in the Clips grid and
   on the Push); nothing per frame. The page's clips stay in S.live.pg[cur].t (S.live.on is 0 here), so the song tools never see them.
   Mouse: drag a page clip to move it inside the page (or onto another fitting track); drop it on the song = a copy in the song; a song clip
   dragged into the page = a copy in the page; files and samples dropped on the page land at that bar; double-click = open Live alone (the
   clip selected) for editing; right-click = Open Live / Remove from Live. Off: UI.lvbDock=false (the loop dock as before). */
function lvbDock(){try{return lvbOk()&&UI.lvbDock!==false&&!lvbOn()&&clvOn()&&!clvGridOn()&&clvView()==='both'&&UI.odkX!==false}catch(e){return false}}
/* the page's geometry left of the song: its zoom Z (pixels per beat), its left edge xa, vx = the view start that puts page beat 0 at xa */
function lvbDockX(){const E=lvbBeats(),bl=odkBar(),xs=X0+(0-V.x)*V.ppb,Z=Math.max(V.ppb,Math.min(arrW*.5,1100)/(E+1.75*bl)),xa=xs-(E+bl)*Z;return{xs,E,bl,Z,xa,vx:(X0-xa)/Z}}
{const _l=odkLeft;odkLeft=function(){const r=_l.apply(this,arguments);if(!lvbDock()||!(V.ppb>0))return r;const{E,bl,Z}=lvbDockX();return Math.max(r,(E+1.75*bl)*Z/V.ppb)}}
function lvbDockDraw(g,w,h){const{xs,E,Z,xa,vx:px}=lvbDockX();if(xs<=X0)return;const xe=xa+E*Z,l=Math.max(X0,xa),r=Math.min(xs-1,xe,w);if(r<=l)return;
  const P=lvbPg(),vx=V.x,pp=V.ppb;g.save();g.beginPath();g.rect(l,AY,r-l,h-AY);g.clip();
  /* the dock's own grid is at the song's zoom: under the page, the rows are cleared and the page's bar lines drawn at its zoom */
  lvbRows((t,y,_h)=>{if(y>h||y+_h<AY)return;const i=S.tracks.indexOf(t);g.fillStyle=t.id===selT?TH.laneSel:(i%2?TH.lane1:TH.lane0);g.fillRect(l,y,r-l,_h-1)});
  V.x=px;V.ppb=Z;/* the page's own beats and zoom map onto the dock */
  try{const ye=Math.min(h,AY+TOTH-V.y);g.fillStyle=lvbInk(.07);for(let n=0;n<=P.bars;n++){const x=Math.round(xa+lvbBeats(n)*Z);if(x>=l-1&&x<=r+1)g.fillRect(x,AY,1,ye-AY)}
    if(UI.lvbPads!==false)lvbSlots(g,h);
    if(UI.lvbT!==false){g.save();g.font='700 56px Inter,system-ui,sans-serif';g.textBaseline='top';try{g.letterSpacing='3px'}catch(e){}g.fillStyle=lvbInk(.08);g.fillText('Live',xa+16,AY+8);g.restore()}
    S.tracks.forEach((t,i)=>{if(HIDT.has(t))return;const L=P.t[t.id];if(!Array.isArray(L)||!L.length)return;const th=lgzTh(t),y=AY+TRY[i]-V.y;if(y>h||y+th<AY)return;
      for(const c of L){if(!(c.start<E-1e-9))continue;try{const G=clipGeom(i,c);if(G.x>r||G.x+G.w<l)continue;drawClip(g,t,c,G,w);if(LVB.dd&&LVB.dd.c===c&&LVB.dd.moved){g.strokeStyle='rgba(255,255,255,.85)';g.lineWidth=1.5;rr(g,G.x+.75,G.y+.75,G.w-1.5,G.h-1.5,4);g.stroke()}}catch(e){}}})}
  finally{V.x=vx;V.ppb=pp;g.restore()}
  if(xe<xs-1&&xe>X0){g.fillStyle=lvbInk(.34);g.fillRect(xe,AY,1.5,h-AY)}}
{const _ol=odkLoops;odkLoops=function(g,w,h){if(lvbDock()){ODK.LR=[];ODK.ER=[];try{lvbDockDraw(g,w,h)}catch(e){console.error('Fortuan Live dock',e)}return}return _ol.apply(this,arguments)}}
/* the clip-view add routes (CVA) would make launcher loops that are not shown here: the page takes them instead */
if(typeof cvaInDock==='function'){const _o=cvaInDock;cvaInDock=function(){if(lvbDock())return false;return _o.apply(this,arguments)}}
/* a canvas point over the page: its track, the page beat, the clip under it */
function lvbDockB(p,G){return(p.x-G.xa)/G.Z}
/* snapping inside the page follows the page's zoom, not the song's */
function lvbSnap(b,G){const pp=V.ppb;V.ppb=G.Z;try{return gsnSnap(b)}catch(e){return b}finally{V.ppb=pp}}
function lvbDockPt(p){if(!lvbDock()||!p)return null;const G=lvbDockX();if(!(p.x>X0&&p.x<G.xs-2&&p.y>=AY))return null;const yy=p.y-AY+V.y;if(yy<0||yy>=TOTH)return null;
  const i=trackAt(yy),t=S.tracks[i];if(!t||HIDT.has(t))return null;return{t,i,b:lvbDockB(p,G),E:G.E}}
function lvbDockHit(p){const Q=lvbDockPt(p);if(!Q)return null;const L=lvbPg().t[Q.t.id];Q.c=null;if(Array.isArray(L))for(let k=L.length-1;k>=0;k--){const c=L[k];if(Q.b>=c.start&&Q.b<Math.min(c.start+c.len,Q.E)){Q.c=c;break}}return Q}
function lvbDockList(t){const P=lvbPg();return Array.isArray(P.t[t.id])?P.t[t.id]:(P.t[t.id]=[])}
function lvbDockCopy(c,start){const n=JSON.parse(JSON.stringify(c));n.id=rid();delete n.link;n.start=start;return n}
function lvbOpen(c){clvSetView('clips');if(c&&lvbOn()){selC=c.id;dirty=true}}
const lvbEat=e=>{e.preventDefault();e.stopImmediatePropagation()};
addEventListener('pointerdown',e=>{if(e.target!==arr||e.button!==0||!lvbDock())return;const p=arrPt(e),H=lvbDockHit(p);if(!H||!H.c)return;lvbEat(e);
  LVB.dd={t:H.t,c:H.c,dx:H.b-H.c.start,s0:H.c.start,x0:p.x,y0:p.y,moved:0,out:0};try{arr.setPointerCapture(e.pointerId)}catch(x){}},true);
addEventListener('pointermove',e=>{const D=LVB.dd;if(!D)return;lvbEat(e);const p=arrPt(e);if(!D.moved){if(Math.hypot(p.x-D.x0,p.y-D.y0)<=4)return;D.moved=1;pushUndo()}
  const G=lvbDockX(),E=G.E;D.out=p.x>=G.xs-2;if(!D.out){const s=lvbSnap(lvbDockB(p,G)-D.dx,G);D.c.start=clamp(s,0,Math.max(0,E-Math.min(D.c.len,E)))}else D.c.start=D.s0;D.p=p;dirty=true},true);
function lvbDockUp(e,cancel){const D=LVB.dd;if(!D)return;LVB.dd=null;lvbEat(e);try{arr.releasePointerCapture(e.pointerId)}catch(x){}if(!D.moved)return;if(cancel){D.c.start=D.s0;dirty=true;return}
  const p=arrPt(e),yy=p.y-AY+V.y;let tt=yy>=0&&yy<TOTH?S.tracks[trackAt(yy)]:null;if(!tt||HIDT.has(tt)||!ftF8Fits(tt,D.c))tt=D.t;
  if(D.out){D.c.start=D.s0;let b=V.x+(p.x-X0)/V.ppb-D.dx;try{b=gsnSnap(b)}catch(x){}tt.clips.push(lvbDockCopy(D.c,Math.max(0,b)));changed(false);toast('Copied to the song.');return}
  if(tt!==D.t){const a=lvbDockList(D.t),i=a.indexOf(D.c);if(i>=0)a.splice(i,1);lvbDockList(tt).push(D.c)}changed(false)}
addEventListener('pointerup',e=>lvbDockUp(e,false),true);
addEventListener('pointercancel',e=>lvbDockUp(e,true),true);
addEventListener('dblclick',e=>{if(e.target!==arr||!lvbDock())return;const p=arrPt(e),H=lvbDockHit(p);if(!H)return;lvbEat(e);lvbOpen(H.c)},true);
addEventListener('contextmenu',e=>{if(e.target!==arr||!lvbDock())return;const p=arrPt(e),H=lvbDockHit(p);if(!H)return;lvbEat(e);const P=lvbPg(),c=H.c;
  openMenu(e.clientX,e.clientY,[{head:'Live · page '+P.id+' · '+P.bars+(P.bars===1?' bar':' bars')},{label:'Open Live',sub:'only the Clips toggle on, to edit and play the page',act:()=>lvbOpen(c)}].concat(c?[{label:'Remove from Live',act:()=>{pushUndo();const a=lvbDockList(H.t),i=a.indexOf(c);if(i>=0)a.splice(i,1);changed(false)}}]:[]))},true);
/* files from the computer and samples from the sample browser dropped on the page land at that bar */
function lvbDockImport(src,t,b){const seen=new Set();for(const q of S.tracks)for(const c of q.clips||[])seen.add(c);const tid=t&&t.kind==='audio'?t.id:null,idx=t?S.tracks.indexOf(t)+1:S.tracks.length;
  const mv=()=>{let n=0;for(const q of S.tracks){const keep=[];for(const c of q.clips||[]){if(seen.has(c)){keep.push(c);continue}c.start=Math.max(0,b+c.start);lvbDockList(q).push(c);n++}q.clips=keep}if(n){changed(true);toast(n===1?'Added to Live.':'Added '+n+' clips to Live.')}};
  const go=files=>{const r=importFiles(files,tid,0,idx);if(r&&typeof r.then==='function')r.then(mv,x=>{mv();throw x});else mv()};
  if(Array.isArray(src))go(src);else ftsbFile(src).then(f=>{if(f)go([f])})}
addEventListener('drop',e=>{if(e.target!==arr||!lvbDock())return;const p=arrPt(e),Q=lvbDockPt(p);if(!Q)return;const en=typeof FTSB==='object'&&FTSB.drag,files=e.dataTransfer?[...e.dataTransfer.files]:[];if(!en&&!files.length)return;
  lvbEat(e);try{FDRAG=null}catch(x){}dirty=true;let b=lvbSnap(Q.b,lvbDockX());b=clamp(b,0,Math.max(0,Q.E-1e-3));if(en){FTSB.drag=null;lvbDockImport(en,Q.t,b)}else lvbDockImport(files,Q.t,b)},true);
/* a song clip dragged into the page: a copy lands at that bar (the song keeps it) */
{const _t=odkTake;odkTake=function(id,z,p){if(z!=='dock'||!lvbDock())return _t.apply(this,arguments);let t=null,c=null;for(const q of S.tracks){const k=(q.clips||[]).find(x=>x.id===id);if(k){t=q;c=k;break}}if(!c)return;
  const G=lvbDockX(),E=G.E,yy=p.y-AY+V.y;let d=yy>=0&&yy<TOTH?S.tracks[trackAt(yy)]:null;if(!d||HIDT.has(d)||!ftF8Fits(d,c))d=t;if(!ftF8Fits(d,c)){toast('This clip does not fit this track.');return}
  let b=lvbSnap(lvbDockB(p,G)-(ODK.zdx||0),G);b=clamp(b,0,Math.max(0,E-1e-3));pushUndo();lvbDockList(d).push(lvbDockCopy(c,b));changed(false);toast('Copied to Live (page '+lvbPg().id+').')}}
window.LVB_HOOKS={dock:lvbDock,dockHit:lvbDockHit,dockDraw:lvbDockDraw,open:lvbOpen,tap:lvbTap,grid:lvbGrid,pads:lvbPadsOn,padAll:lvbPadAll,st:LVB,on:lvbOn,view:lvbView,sync:lvbSync,setLen:lvbSetLen,beats:lvbBeats,step:lvbStep,copy:lvbCopy,double:lvbDouble,act:()=>{}};
/* ===== end task LVB ===== */
